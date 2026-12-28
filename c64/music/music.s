; Music player for the SID: three voices and a filter, from the tune data of tools/music.py (see README.md here).
; It writes the SID registers once a frame. The model of it is in tools/music.py (class Model): the same steps in
; the same order, on the same bytes. The tests compare the two frame by frame, in mos-sim.
;
; Entries (A and X hold the address of the tune data for music_start and music_change, low and high):
;   music_start   begins a tune at its first pattern; all voices silent until their first note
;   music_change  switches to another tune at the end of the pattern that plays now (at once if the tune has ended)
;   music_frame   one frame, 1/50 s: call it from the interrupt, 50 times a second (PAL)
;   music_stop    silence: gates off, volume 0; music_frame does nothing after it
;   music_borrow3 A = frames: voice 3 is the game's for that many frames; the player does not write it
;
; Each voice has its own copy of the code (macros VOICE, UPD, ...) with absolute addresses of its record: no index
; or pointer for the state. Pointers in zero page are only the tune's tables and the instrument of a note starting.
; Registers: freq, pulse and control go out every frame; attack/decay and sustain/release only when a note starts
; (or after the game's borrow of voice 3). Fine pitch is a table of the tool (16 steps a half tone).
; Row reads are spread: voice 1 reads its cell in frame 1 and voice 3 in frame 2 when speed is 3 or more.

    .globl music_start, music_change, music_frame, music_stop, music_borrow3

; ---------------------------------------------------------------- the tune's header (tools/music.py, encode)
H_SPEED = 0
H_ROWS = 1
H_VOL = 2
H_FLAGS = 3
H_LOOP = 4
H_PLEN = 5
H_PTAB = 8
H_ITAB = 10
H_PLAY = 12
H_FREQ = 16           ; 97 * 16 words: chip frequency of pitch n + k/16 half tones (n 0-96, k 0-15)

PITCH_TOP_HI = 94     ; A#7: pitch 94 * 256 + 255 is the top

; ---------------------------------------------------------------- the instrument's header (tools/music.py, inst_bytes)
I_AD = 0
I_SR = 1
I_W = 2
I_A = 3
I_ARPFLAGS = 4
I_PSTART = 5
I_PSTEP = 7
I_PFROM = 8
I_PTO = 10
I_VDELAY = 12
I_VS = 13
I_VSTEP = 14
I_SLIDE = 15
I_FMODE = 16
I_FRES = 20
I_FFROM = 17
I_FTO = 18
I_FSTEP = 19
I_FROUND = 21
I_LISTS = 22          ; wave forms, then arp half tones

; ---------------------------------------------------------------- zero page
    .section .zp.music,"aw",@nobits
mtb:    .fill 2       ; the tune
mft:    .fill 2       ; frequency table of the tune
mitab:  .fill 2       ; instrument addresses (offsets)
mptab:  .fill 2       ; pattern addresses (offsets)
mplay:  .fill 2       ; play list
cellp:  .fill 2       ; cells of the row that plays
ip:     .fill 2       ; instrument of the note that starts
fp:     .fill 2       ; a table entry
wt:     .fill 2       ; target of a walk
nl:     .fill 1       ; temporaries from here
nh:     .fill 1
tn:     .fill 1       ; note, instrument and frames of a cell that starts
ti:     .fill 1
tg:     .fill 1
za:     .fill 1       ; the arp half tone of this frame
zc:     .fill 1
zt:     .fill 1
zt2:    .fill 1
pl_:    .fill 1       ; the pitch, 1/256 half tone
ph_:    .fill 1

; ---------------------------------------------------------------- the record of a voice (or the filter, f)
; Fields are absolute: v0_gate is the gate of voice 0. The filter record is f_*: its pulse is the cutoff.
    .macro REC p
\p\()_gate:   .byte 0
\p\()_gl:     .byte 0
\p\()_dead:   .byte 1
\p\()_hasp:   .byte 0
\p\()_cur:    .word 0
\p\()_tgt:    .word 0
\p\()_slide:  .byte 0
\p\()_arpi:   .byte 0       ; place in the arp list
\p\()_wavei:  .byte 0       ; place in the wave list
\p\()_nw:     .byte 0
\p\()_na:     .byte 0
\p\()_aflags: .byte 0
\p\()_lst:    .fill 32      ; the wave forms, then the arp half tones: copied when the note starts
\p\()_vd:     .byte 0
\p\()_vq:     .byte 0
\p\()_vc:     .byte 0
\p\()_vs:     .byte 0
\p\()_vstep:  .byte 0
\p\()_vv:     .word 0
\p\()_wval:   .word 0
\p\()_wph:    .byte 0
\p\()_wfrm:   .word 0
\p\()_wto:    .word 0
\p\()_wstep:  .byte 0
\p\()_wrnd:   .byte 0
\p\()_rfreq:  .word 0
\p\()_lastp:  .word 0       ; the pitch rfreq was read for ($FFFF: none yet)
\p\()_rpw:    .word 0
\p\()_rctrl:  .byte 0
\p\()_rad:    .byte 0
\p\()_rsr:    .byte 0
\p\()_adp:    .byte 0       ; attack/decay and sustain/release to write
\p\()_fmode:  .byte 0
\p\()_fres:   .byte 0
\p\()_froute: .byte 0
    .endm

; ---------------------------------------------------------------- data
    .section .data.music,"aw",@progbits
rec_block:
    REC v0
    REC v1
    REC v2
    REC f
rec_end:
stopped:    .byte 0
ended:      .byte 0
b3:         .byte 0
skip3:      .byte 0
pendf:      .byte 0
pend:       .fill 2, 1, 0
tsw:        .fill 2, 1, 0
t_speed:    .byte 0
t_rows:     .byte 0
t_vol:      .byte 0
t_once:     .byte 0
t_loop:     .byte 0
t_plen:     .byte 0
pidx:       .byte 0
row:        .byte 0
fr:         .byte 0
rf0:        .byte 0       ; the frame in which voice 0, 1, 2 reads its cell
rf1:        .byte 0
rf2:        .byte 0

; ---------------------------------------------------------------- macros, one copy per voice
; the voice is silent: its gate is off, its note ends, its tail sounds on
    .macro DISARM p
    lda #1
    sta \p\()_dead
    lda #0
    sta \p\()_gate
    sta \p\()_gl
    sta \p\()_hasp
    lda \p\()_rctrl
    and #$FE
    sta \p\()_rctrl
    .endm

; the cell of a voice in a row: note code 0 = goes on, 1 = release, 2 + n = note n (3 bytes each: code, instrument, frames)
    .macro CELL p, vn
    ldy #3*\vn
    lda (cellp),y
    beq \p\()_cd
    cmp #1
    bne \p\()_nn
    lda #0
    sta \p\()_gate
    sta \p\()_gl
    jmp \p\()_cd
\p\()_nn:
    sec
    sbc #2
    sta tn
    iny
    lda (cellp),y
    sta ti
    iny
    lda (cellp),y
    sta tg
    jsr \p\()_start
\p\()_cd:
    .endm

; the voice in a frame: its gate runs out; in the row's first frame of this voice the cell is read; then it moves on
    .macro VOICE p, vn, rf
    lda \p\()_gl
    beq \p\()_g0
    sec
    sbc #1
    sta \p\()_gl
    bne \p\()_g0
    lda #0
    sta \p\()_gate
\p\()_g0:
    lda fr
    cmp \rf
    bne \p\()_nr
    lda ended
    bne \p\()_nr
    CELL \p, \vn
\p\()_nr:
    lda \p\()_dead
    beq \p\()_up
    jmp \p\()_nu
\p\()_up:
    UPD \p
\p\()_nu:
    .endm

; the registers that go out every frame, and the attack/decay and sustain/release of a note that starts
    .macro WRITE p, base
    lda \p\()_adp
    beq \p\()_wr
    lda \p\()_rad
    sta $D405+\base
    lda \p\()_rsr
    sta $D406+\base
    lda #0
    sta \p\()_adp
\p\()_wr:
    lda \p\()_rfreq
    sta $D400+\base
    lda \p\()_rfreq+1
    sta $D401+\base
    lda \p\()_rpw
    sta $D402+\base
    lda \p\()_rpw+1
    and #$0F
    sta $D403+\base
    lda \p\()_rctrl
    sta $D404+\base
    .endm

; the pulse walk (or the filter's walk): from the start to the far end and back, as the model's _walk
    .macro WALK p
    lda \p\()_wph
    cmp #2
    bne \p\()_w0
    jmp \p\()_wx
\p\()_w0:
    lda \p\()_wstep
    bne \p\()_w1
    jmp \p\()_wx
\p\()_w1:
    lda \p\()_wph
    bne \p\()_wf
    lda \p\()_wto
    sta wt
    lda \p\()_wto+1
    sta wt+1
    jmp \p\()_wc
\p\()_wf:
    lda \p\()_wfrm
    sta wt
    lda \p\()_wfrm+1
    sta wt+1
\p\()_wc:
    lda \p\()_wval+1
    cmp wt+1
    bcc \p\()_wu
    bne \p\()_wd
    lda \p\()_wval
    cmp wt
    bcc \p\()_wu
    beq \p\()_wa
\p\()_wd:
    sec
    lda \p\()_wval
    sbc \p\()_wstep
    sta nl
    lda \p\()_wval+1
    sbc #0
    sta nh
    bcc \p\()_ws
    lda nh
    cmp wt+1
    bcc \p\()_ws
    bne \p\()_wk
    lda nl
    cmp wt
    bcs \p\()_wk
\p\()_ws:
    lda wt
    sta nl
    lda wt+1
    sta nh
\p\()_wk:
    lda nl
    sta \p\()_wval
    lda nh
    sta \p\()_wval+1
    jmp \p\()_wa
\p\()_wu:
    clc
    lda \p\()_wval
    adc \p\()_wstep
    sta nl
    lda \p\()_wval+1
    adc #0
    sta nh
    lda wt+1
    cmp nh
    bcc \p\()_wts
    bne \p\()_wkp
    lda wt
    cmp nl
    bcc \p\()_wts
\p\()_wkp:
    lda nl
    sta \p\()_wval
    lda nh
    sta \p\()_wval+1
    jmp \p\()_wa
\p\()_wts:
    lda wt
    sta \p\()_wval
    lda wt+1
    sta \p\()_wval+1
\p\()_wa:
    ; arrived: it turns round, or stops (wph 0 going up, 1 coming down, 2 stopped)
    lda \p\()_wval
    cmp wt
    bne \p\()_wx
    lda \p\()_wval+1
    cmp wt+1
    bne \p\()_wx
    lda \p\()_wph
    bne \p\()_wdn
    lda \p\()_wrnd
    beq \p\()_wsp
    lda #1
    sta \p\()_wph
    jmp \p\()_wx
\p\()_wsp:
    lda #2
    sta \p\()_wph
    jmp \p\()_wx
\p\()_wdn:
    lda #0
    sta \p\()_wph
\p\()_wx:
    .endm

; the pitch moves to the target by the slide (only when it is not there)
    .macro SLIDE p
    lda \p\()_cur+1
    cmp \p\()_tgt+1
    bcc \p\()_su
    bne \p\()_sd
    lda \p\()_cur
    cmp \p\()_tgt
    beq \p\()_sx
    bcc \p\()_su
\p\()_sd:
    ; above the target: cur - slide, not below the target
    sec
    lda \p\()_cur
    sbc \p\()_slide
    sta zt
    lda \p\()_cur+1
    sbc #0
    sta zt2
    bcc \p\()_sset
    lda zt2
    cmp \p\()_tgt+1
    bcc \p\()_sset
    bne \p\()_sput
    lda zt
    cmp \p\()_tgt
    bcs \p\()_sput
\p\()_sset:
    lda \p\()_tgt
    sta zt
    lda \p\()_tgt+1
    sta zt2
\p\()_sput:
    lda zt
    sta \p\()_cur
    lda zt2
    sta \p\()_cur+1
    jmp \p\()_sx
\p\()_su:
    ; below the target: cur + slide, not above the target
    clc
    lda \p\()_cur
    adc \p\()_slide
    sta zt
    lda \p\()_cur+1
    adc #0
    sta zt2
    lda \p\()_tgt+1
    cmp zt2
    bcc \p\()_sset
    bne \p\()_sput
    lda \p\()_tgt
    cmp zt
    bcs \p\()_sput
    jmp \p\()_sset
\p\()_sx:
    .endm

; the voice's frame: slide, arp, vibrato, pitch, frequency, pulse walk, wave
    .macro UPD p
    lda \p\()_slide
    beq \p\()_ns
    SLIDE \p
\p\()_ns:
    ; arp: the half tone of its place, then on to the next place
    lda #0
    sta za
    lda \p\()_na
    beq \p\()_an
    lda \p\()_arpi
    clc
    adc \p\()_nw
    tax
    lda \p\()_lst,x
    sta za
    lda \p\()_aflags
    and #1
    bne \p\()_ao
    lda \p\()_arpi
    clc
    adc #1
    cmp \p\()_na
    bcc \p\()_ar
    lda #0
\p\()_ar:
    sta \p\()_arpi
    jmp \p\()_an
\p\()_ao:
    lda \p\()_arpi
    clc
    adc #1
    cmp \p\()_na
    bcs \p\()_an
    sta \p\()_arpi
\p\()_an:
    ; pitch: cur + vibrato + arp (half tones, a byte), clamped to 0 .. A#7
    ; (the vibrato's value is read here, its step comes after the wave)
    clc
    lda \p\()_cur
    adc \p\()_vv
    sta pl_
    lda \p\()_cur+1
    adc \p\()_vv+1
    clc
    adc za
    sta ph_
    lda ph_
    bpl \p\()_p1
    lda #0
    sta pl_
    sta ph_
    jmp \p\()_p2
\p\()_p1:
    cmp #PITCH_TOP_HI
    bcc \p\()_p2
    beq \p\()_p2
    lda #PITCH_TOP_HI
    sta ph_
    lda #$FF
    sta pl_
\p\()_p2:
    ; frequency: only when the pitch changed. Table entry 16 * n + k (k = pitch / 16 mod 16), 2 bytes each: offset 32 * n + 2 * k
    lda pl_
    cmp \p\()_lastp
    bne \p\()_nf
    lda ph_
    cmp \p\()_lastp+1
    beq \p\()_fx
\p\()_nf:
    lda pl_
    sta \p\()_lastp
    lda ph_
    sta \p\()_lastp+1
    lda ph_
    and #7
    asl
    asl
    asl
    asl
    asl
    sta zt
    lda pl_
    and #$F0
    lsr
    lsr
    lsr
    ora zt
    sta zt
    lda ph_
    lsr
    lsr
    lsr
    sta zt2
    clc
    lda zt
    adc mft
    sta fp
    lda zt2
    adc mft+1
    sta fp+1
    ldy #0
    lda (fp),y
    sta \p\()_rfreq
    iny
    lda (fp),y
    sta \p\()_rfreq+1
\p\()_fx:
    ; pulse: what it is now goes out, then it walks
    lda \p\()_wval
    sta \p\()_rpw
    lda \p\()_wval+1
    sta \p\()_rpw+1
    WALK \p
    ; the wave of this frame (the last one stays), and on to the next
    ldx \p\()_wavei
    lda \p\()_lst,x
    ora \p\()_gate
    sta \p\()_rctrl
    lda \p\()_wavei
    clc
    adc #1
    cmp \p\()_nw
    bcs \p\()_wv
    sta \p\()_wavei
\p\()_wv:
    ; vibrato: a delay, then a triangle wave of vstep a frame, quarter waves of vs frames
    lda \p\()_vd
    beq \p\()_v1
    dec \p\()_vd
    jmp \p\()_v4
\p\()_v1:
    lda \p\()_vstep
    beq \p\()_v4
    lda \p\()_vq
    and #3
    beq \p\()_vup
    cmp #3
    beq \p\()_vup
    sec
    lda \p\()_vv
    sbc \p\()_vstep
    sta \p\()_vv
    lda \p\()_vv+1
    sbc #0
    sta \p\()_vv+1
    jmp \p\()_v3
\p\()_vup:
    clc
    lda \p\()_vv
    adc \p\()_vstep
    sta \p\()_vv
    lda \p\()_vv+1
    adc #0
    sta \p\()_vv+1
\p\()_v3:
    inc \p\()_vc
    lda \p\()_vc
    cmp \p\()_vs
    bne \p\()_v4
    lda #0
    sta \p\()_vc
    lda \p\()_vq
    clc
    adc #1
    and #3
    sta \p\()_vq
\p\()_v4:
    .endm

; a note starts: the record takes the instrument (tn note, ti instrument, tg frames)
    .macro START p, bit
\p\()_start:
    lda #0
    sta \p\()_dead
    lda #1
    sta \p\()_gate
    lda tg
    sta \p\()_gl
    jsr inst_addr
    ldy #I_AD
    lda (ip),y
    sta \p\()_rad
    ldy #I_SR
    lda (ip),y
    sta \p\()_rsr
    lda #1
    sta \p\()_adp
    ldy #I_SLIDE
    lda (ip),y
    sta \p\()_slide
    ldy #I_W
    lda (ip),y
    sta \p\()_nw
    ldy #I_A
    lda (ip),y
    sta \p\()_na
    ldy #I_ARPFLAGS
    lda (ip),y
    sta \p\()_aflags
    lda \p\()_nw
    clc
    adc \p\()_na
    sta zc
    ldy #I_LISTS
    ldx #0
\p\()_cp:
    lda (ip),y
    sta \p\()_lst,x
    iny
    inx
    cpx zc
    bne \p\()_cp
    ; the pitch starts at the note, unless it slides from the note before
    lda #0
    sta \p\()_tgt
    lda tn
    sta \p\()_tgt+1
    lda \p\()_slide
    beq \p\()_s1
    lda \p\()_hasp
    bne \p\()_s2
\p\()_s1:
    lda #0
    sta \p\()_cur
    lda tn
    sta \p\()_cur+1
\p\()_s2:
    lda #1
    sta \p\()_hasp
    lda #0
    sta \p\()_arpi
    sta \p\()_wavei
    sta \p\()_vq
    sta \p\()_vc
    sta \p\()_vv
    sta \p\()_vv+1
    ldy #I_VDELAY
    lda (ip),y
    sta \p\()_vd
    ldy #I_VS
    lda (ip),y
    sta \p\()_vs
    ldy #I_VSTEP
    lda (ip),y
    sta \p\()_vstep
    ; the pulse walk: from the start, to and from the ends, always round
    ldy #I_PSTART
    lda (ip),y
    sta \p\()_wval
    iny
    lda (ip),y
    sta \p\()_wval+1
    lda #0
    sta \p\()_wph
    ldy #I_PFROM
    lda (ip),y
    sta \p\()_wfrm
    iny
    lda (ip),y
    sta \p\()_wfrm+1
    ldy #I_PTO
    lda (ip),y
    sta \p\()_wto
    iny
    lda (ip),y
    sta \p\()_wto+1
    ldy #I_PSTEP
    lda (ip),y
    sta \p\()_wstep
    lda #1
    sta \p\()_wrnd
    ; a filter instrument takes the filter for this voice
    ldy #I_FMODE
    lda (ip),y
    beq \p\()_s9
    sta f_fmode
    ldy #I_FRES
    lda (ip),y
    sta f_fres
    lda #\bit
    sta f_froute
    lda #0
    sta f_wph
    sta f_wfrm+1
    sta f_wto+1
    sta f_wval+1
    ldy #I_FFROM
    lda (ip),y
    sta f_wval
    sta f_wfrm
    ldy #I_FTO
    lda (ip),y
    sta f_wto
    ldy #I_FSTEP
    lda (ip),y
    sta f_wstep
    ldy #I_FROUND
    lda (ip),y
    sta f_wrnd
\p\()_s9:
    rts
    .endm

; ---------------------------------------------------------------- entries
    .section .text.music,"ax",@progbits

; A, X: the tune. Starts it.
music_start:
    sta tsw
    stx tsw+1
    lda #0
    sta stopped
    sta ended
    sta b3
    sta pendf
    ; the records are zero (the model starts them fresh)
    lda #<rec_block
    sta fp
    lda #>rec_block
    sta fp+1
1:  lda #0
    tay
    sta (fp),y
    inc fp
    bne 2f
    inc fp+1
2:  lda fp
    cmp #<rec_end
    bne 1b
    lda fp+1
    cmp #>rec_end
    bne 1b
    ; the attack/decay and sustain/release of the three voices go out in the first frame
    lda #1
    sta v0_adp
    sta v1_adp
    sta v2_adp
    lda #$FF
    sta v0_lastp
    sta v0_lastp+1
    sta v1_lastp
    sta v1_lastp+1
    sta v2_lastp
    sta v2_lastp+1
    jmp do_switch

; A, X: the next tune. At the end of the pattern that plays now, or at once when the tune has ended.
music_change:
    sta tsw
    stx tsw+1
    lda stopped
    bne 9f
    lda ended
    beq 2f
    jmp do_switch
2:  lda #1
    sta pendf
    lda tsw
    sta pend
    lda tsw+1
    sta pend+1
9:  rts

music_borrow3:
    sta b3
    rts

music_stop:
    lda #1
    sta stopped
    lda $D404
    and #$FE
    sta $D404
    lda $D40B
    and #$FE
    sta $D40B
    lda b3
    bne 1f
    lda $D411
    and #$FE
    sta $D411
1:  lda #0
    sta $D418
    rts

; ---------------------------------------------------------------- one frame
music_frame:
    lda stopped
    beq 1f
    rts
1:  lda #0
    sta skip3
    lda b3
    beq 2f
    dec b3
    lda #1
    sta skip3
2:  VOICE v0, 0, rf0
    WRITE v0, 0
    VOICE v1, 1, rf1
    WRITE v1, 7
    VOICE v2, 2, rf2
    lda skip3
    bne 3f
    WRITE v2, 14
    jmp 4f
3:  lda #1                 ; the game has voice 3: it is written again when it comes back
    sta v2_adp
4:  ; the filter: its value goes out, then it walks
    lda f_wval
    sta f_rpw
    lda f_wval+1
    sta f_rpw+1
    WALK f
    lda #0
    sta $D415
    lda f_rpw
    sta $D416
    lda f_fres
    asl
    asl
    asl
    asl
    ora f_froute
    sta $D417
    lda f_fmode
    ora t_vol
    sta $D418
    jmp advance

; ---------------------------------------------------------------- the tune
; tsw -> the tune: the tables and the first pattern. The voices are silent (their gates go off, their tails sound on).
do_switch:
    lda tsw
    sta mtb
    lda tsw+1
    sta mtb+1
    lda mtb
    clc
    adc #H_FREQ
    sta mft
    lda mtb+1
    adc #0
    sta mft+1
    ldy #H_SPEED
    lda (mtb),y
    sta t_speed
    ldy #H_ROWS
    lda (mtb),y
    sta t_rows
    ldy #H_VOL
    lda (mtb),y
    sta t_vol
    ldy #H_FLAGS
    lda (mtb),y
    and #1
    sta t_once
    ldy #H_LOOP
    lda (mtb),y
    sta t_loop
    ldy #H_PLEN
    lda (mtb),y
    sta t_plen
    ldy #H_PTAB
    jsr rel16_mptab
    ldy #H_ITAB
    jsr rel16_mitab
    ldy #H_PLAY
    jsr rel16_mplay
    DISARM v0
    DISARM v1
    DISARM v2
    lda #0
    sta pidx
    sta row
    sta fr
    sta ended
    sta pendf
    ; the row reads: one voice a frame when the speed allows it, else all in frame 0
    sta rf0
    sta rf1
    sta rf2
    lda t_speed
    cmp #3
    bcc 1f
    lda #1
    sta rf1
    lda #2
    sta rf2
1:  jmp set_pattern

; mptab/mitab/mplay = tune + the word at (mtb),y
rel16_mptab:
    jsr word_at
    lda wt
    clc
    adc mtb
    sta mptab
    lda wt+1
    adc mtb+1
    sta mptab+1
    rts
rel16_mitab:
    jsr word_at
    lda wt
    clc
    adc mtb
    sta mitab
    lda wt+1
    adc mtb+1
    sta mitab+1
    rts
rel16_mplay:
    jsr word_at
    lda wt
    clc
    adc mtb
    sta mplay
    lda wt+1
    adc mtb+1
    sta mplay+1
    rts

; wt = the word at (mtb),y (y is the low byte's place)
word_at:
    lda (mtb),y
    sta wt
    iny
    lda (mtb),y
    sta wt+1
    rts

; cellp = the cells of the row pidx of the play list
set_pattern:
    ldy pidx
    lda (mplay),y
    asl
    tay
    lda (mptab),y
    clc
    adc mtb
    sta cellp
    iny
    lda (mptab),y
    adc mtb+1
    sta cellp+1
    rts

; the tune moves on at the end of a row
advance:
    inc fr
    lda fr
    cmp t_speed
    bcc 9f
    lda #0
    sta fr
    inc row
    lda cellp
    clc
    adc #9
    sta cellp
    lda cellp+1
    adc #0
    sta cellp+1
    lda row
    cmp t_rows
    bcc 9f
    lda #0
    sta row
    inc pidx
    lda pendf
    beq 1f
    lda #0
    sta pendf
    lda pend
    sta tsw
    lda pend+1
    sta tsw+1
    jmp do_switch
1:  lda pidx
    cmp t_plen
    bne 2f
    lda t_once
    beq 3f
    lda #1
    sta ended
    rts
3:  lda t_loop
    sta pidx
2:  jmp set_pattern
9:  rts

; instrument of the note: ip = tune + the instrument address of ti
inst_addr:
    lda ti
    asl
    tay
    lda (mitab),y
    clc
    adc mtb
    sta ip
    iny
    lda (mitab),y
    adc mtb+1
    sta ip+1
    rts

START v0, 1
START v1, 2
START v2, 4
