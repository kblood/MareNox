; Music player for the SID: three voices and a filter, from the tune data of tools/music.py (see README.md here).
; It writes the SID registers once a frame. The model of it is in tools/music.py (class Model): the same steps in
; the same order, from its own encoding. The tests compare the two frame by frame in mos-sim.
;
; Entries (A and X hold the address of the tune data for music_start and music_change, low and high):
;   music_start   begins a tune at its first pattern; all voices silent until their first note
;   music_change  switches to another tune at the end of the pattern that plays now (at once if the tune has ended)
;   music_frame   one frame, 1/50 s: call it from the interrupt, 50 times a second (PAL)
;   music_stop    silence: gates off, volume 0; music_frame does nothing after it
;   music_borrow3 A = frames: voice 3 is the game's for that many frames; the player does not write it
;
; Each voice has its own copy of the code (macros VOICE, UPD, ...) with absolute addresses of its record: no index
; or pointer for the state. Zero page holds the ROM pointers and the arithmetic temporaries.
; Registers: freq, pulse and control go out every frame; attack/decay and sustain/release only when a note starts
; (or after the game's borrow of voice 3). Fine pitch is a table of the tool (16 steps a half tone).
; At speeds 3 and up, voices 1, 2 and 3 read their track on frames 0, 1 and 2, respectively.

    .globl music_start, music_change, music_frame, music_stop, music_borrow3

; ---------------------------------------------------------------- the tune's header (tools/music.py, encode64)
H_SPEED = 0
H_ROWS = 1
H_VOL = 2
H_FLAGS = 3
H_LOOP = 4
H_PLEN = 5
H_ITAB = 10
H_PLAY = 12
H_FREQ = 16           ; 97 * 16 words: chip frequency of pitch n + k/16 half tones (n 0-96, k 0-15)

PITCH_TOP_HI = 94     ; A#7: pitch 94 * 256 + 255 is the top

; ---------------------------------------------------------------- the instrument's header (tools/music.py, inst_bytes)
I_AD = 0
I_FFROM = 17
I_LISTS = 22          ; wave forms, then arp half tones

; ---------------------------------------------------------------- zero page
    .section .zp.music,"aw",@nobits
mtb:    .fill 2       ; the tune
mft:    .fill 2       ; frequency table of the tune
mitab:  .fill 2       ; instrument addresses (offsets)
mplay:  .fill 2       ; next entry in the play list
v0_track: .fill 2     ; voice tracks of the current pattern
v1_track: .fill 2
v2_track: .fill 2
v0_inst: .fill 2      ; current instruments and their wave/arp lists in ROM
v1_inst: .fill 2
v2_inst: .fill 2
fp:     .fill 2       ; a table entry
nl:     .fill 1       ; temporaries from here
nh:     .fill 1
wt = nl               ; a header word, before the loop address calculation
tn:     .fill 1       ; note and gate duration of a cell that starts
tg:     .fill 1
za:     .fill 1       ; the arp half tone of this frame
pl_:    .fill 1       ; fraction of a half tone, in 1/256 units

; ---------------------------------------------------------------- the record of a voice (or the filter, f)
; Fields are absolute: v0_gate is the gate of voice 0. The filter record is f_*: its pulse is the cutoff.
    .macro REC p
\p\()_gate:   .byte 0
\p\()_gl:     .byte 0
\p\()_dead:   .byte 1
\p\()_cur:    .word 0
\p\()_tgt:    .byte 0
\p\()_slide:  .byte 0
\p\()_is:     .byte 0       ; instrument's initial slide step
\p\()_id:     .byte 0       ; instrument offset-table index
\p\()_arpi:   .byte 0       ; place in the arp list
\p\()_wavei:  .byte 0       ; place in the wave list
\p\()_wend:   .byte 0       ; instrument offsets for the ends of the wave and arp lists
\p\()_aend:   .byte 0
\p\()_arst:   .byte 0
\p\()_vd:     .byte 0
\p\()_vd0:    .byte 0
\p\()_vq:     .byte 0
\p\()_vc:     .byte 0
\p\()_vs:     .byte 0
\p\()_vstep:  .byte 0
\p\()_vv:     .word 0
\p\()_wval:   .word 0
\p\()_wdir:   .byte 0       ; bit 7: moving down toward wto, bit 0: on the return leg
\p\()_wstart: .word 0
\p\()_wdir0:  .byte 0       ; initial direction from the instrument
\p\()_wfrm:   .word 0
\p\()_wend0:  .word 0       ; original outbound endpoint
\p\()_wto:    .word 0       ; current endpoint
\p\()_wstep:  .byte 0
\p\()_rfreq:  .word 0
\p\()_lastp:  .word 0       ; the pitch rfreq was read for ($FFFF: none yet)
\p\()_rpw:    .word 0
\p\()_rctrl:  .byte 0
\p\()_rad:    .byte 0
\p\()_rsr:    .byte 0
\p\()_adp:    .byte 0       ; attack/decay and sustain/release to write
\p\()_fm:     .byte 0       ; instrument's filter mode
    .endm

; ---------------------------------------------------------------- data
    .section .data.music,"aw",@progbits
rec_block:
    REC v0
    REC v1
    REC v2
f_wval:     .byte 0       ; the filter's cutoff walk
f_wfrm:     .byte 0
f_wto:      .byte 0
f_wstep:    .byte 0
f_wdir:     .byte 0
f_wrnd:     .byte 0
f_fmode:    .byte 0
f_fres:     .byte 0       ; resonance and route, ready for the SID
f_route:    .byte 0       ; nonzero if an instrument takes the filter this frame
f_inst:     .word 0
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
mloop:      .word 0
v0_pos:     .byte 0       ; byte cursor in the current track
v1_pos:     .byte 0
v2_pos:     .byte 0
v0_empty:   .byte 0       ; remaining empty rows before the next event
v1_empty:   .byte 0
v2_empty:   .byte 0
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
    lda #$FF
    sta \p\()_id
    lda \p\()_rctrl
    and #$FE
    sta \p\()_rctrl
    .endm

; An empty-run token counts its own row. One-byte release, three-byte note.
    .macro CELL p
    lda \p\()_empty
    beq \p\()_cr
    dec \p\()_empty
    jmp \p\()_cd
\p\()_cr:
    ldy \p\()_pos
    lda (\p\()_track),y
    bmi \p\()_ce
    beq \p\()_co
    sec
    sbc #1
    sta tn
    iny
    lda (\p\()_track),y
    tax
    iny
    lda (\p\()_track),y
    sta tg
    iny
    sty \p\()_pos
    jsr \p\()_start
    jmp \p\()_cd
\p\()_co:
    sta \p\()_gate
    sta \p\()_gl
    beq \p\()_cp_end
\p\()_ce:
    and #$7F
    sta \p\()_empty
\p\()_cp_end:
    inc \p\()_pos
\p\()_cd:
    .endm

; the voice in a frame: its gate runs out; in the row's first frame of this voice the cell is read; then it moves on
    .macro VOICE p, rf
    lda \p\()_gl
    beq \p\()_g0
    dec \p\()_gl
    bne \p\()_g0
    lda #0
    sta \p\()_gate
\p\()_g0:
    lda fr
    cmp \rf
    bne \p\()_nr
    CELL \p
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

; Move the 12-bit pulse toward the current target. On arrival, exchange the two endpoints.
    .macro WALK p
    lda \p\()_wstep
    bne \p\()_ww
    jmp \p\()_wx
\p\()_ww:
    bit \p\()_wdir
    bmi \p\()_wd
    clc
    adc \p\()_wval
    tax
    lda \p\()_wval+1
    adc #0
    tay
    cpx \p\()_wto
    sbc \p\()_wto+1
    bcs \p\()_wa
    bcc \p\()_ws
\p\()_wd:
    lda \p\()_wval
    sec
    sbc \p\()_wstep
    tax
    lda \p\()_wval+1
    sbc #0
    bcc \p\()_wa
    tay
    cpx \p\()_wto
    sbc \p\()_wto+1
    bcc \p\()_wa
    bne \p\()_ws
    cpx \p\()_wto
    beq \p\()_wa
\p\()_ws:
    stx \p\()_wval
    sty \p\()_wval+1
    jmp \p\()_wx
\p\()_wa:
    lda \p\()_wto
    sta \p\()_wval
    tax
    lda \p\()_wto+1
    sta \p\()_wval+1
    tay
    lda \p\()_wdir
    and #1
    bne \p\()_wout
    txa
    cmp \p\()_wfrm
    tya
    sbc \p\()_wfrm+1
    lda #1
    bcc \p\()_wuin
    ora #$80
\p\()_wuin:
    sta \p\()_wdir
    lda \p\()_wfrm
    sta \p\()_wto
    lda \p\()_wfrm+1
    sta \p\()_wto+1
    jmp \p\()_wx
\p\()_wout:
    lda \p\()_wfrm
    cmp \p\()_wend0
    lda \p\()_wfrm+1
    sbc \p\()_wend0+1
    lda #0
    ror
    sta \p\()_wdir
    lda \p\()_wend0
    sta \p\()_wto
    lda \p\()_wend0+1
    sta \p\()_wto+1
\p\()_wx:
    .endm

; Slide toward an integer note. Clear the step on arrival until the next note starts.
    .macro SLIDE p
    lda \p\()_slide
    beq \p\()_sx
    ldx \p\()_cur+1
    cpx \p\()_tgt
    bcc \p\()_su
    bne \p\()_sd
    lda \p\()_cur
    beq \p\()_ss
\p\()_sd:
    lda \p\()_cur
    sec
    sbc \p\()_slide
    tay
    txa
    sbc #0
    bcc \p\()_ss
    cmp \p\()_tgt
    bcs \p\()_sp
    bcc \p\()_ss
\p\()_su:
    clc
    adc \p\()_cur
    tay
    txa
    adc #0
    cmp \p\()_tgt
    bcs \p\()_ss
\p\()_sp:
    sta \p\()_cur+1
    sty \p\()_cur
    jmp \p\()_sx
\p\()_ss:
    lda \p\()_tgt
    sta \p\()_cur+1
    lda #0
    sta \p\()_cur
    sta \p\()_slide
\p\()_sx:
    .endm

; the voice's frame: slide, arp, vibrato, pitch, frequency, pulse walk, wave
    .macro UPD p
    lda \p\()_slide
    beq \p\()_ns
    SLIDE \p
\p\()_ns:
    ; arp: the half tone of its place, then on to the next place
    lda \p\()_aend
    beq \p\()_an
    ldy \p\()_arpi
    lda (\p\()_inst),y
    iny
    cpy \p\()_aend
    bcc \p\()_ar
    ldy \p\()_arst
\p\()_ar:
    sty \p\()_arpi
\p\()_an:
    sta za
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
    bpl \p\()_p1
    lda #0
    sta pl_
    beq \p\()_p2
\p\()_p1:
    cmp #PITCH_TOP_HI+1
    bcc \p\()_p2
    lda #$F0
    sta pl_
    lda #PITCH_TOP_HI
\p\()_p2:
    tax
    ; frequency: only when the pitch changed. Table entry 16 * n + k (k = pitch / 16 mod 16), 2 bytes each: offset 32 * n + 2 * k
    lda pl_
    and #$F0
    cmp \p\()_lastp
    bne \p\()_nf
    cpx \p\()_lastp+1
    beq \p\()_fx
\p\()_nf:
    sta \p\()_lastp
    lsr
    lsr
    lsr
    stx \p\()_lastp+1
    ora freq_lo,x
    clc
    adc mft
    sta fp
    lda freq_hi,x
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
    ldy \p\()_wavei
    lda (\p\()_inst),y
    ora \p\()_gate
    sta \p\()_rctrl
    iny
    cpy \p\()_wend
    bcs \p\()_wv
    sty \p\()_wavei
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
    dec \p\()_vc
    bne \p\()_v4
    lda \p\()_vs
    sta \p\()_vc
    lda \p\()_vq
    clc
    adc #1
    and #3
    sta \p\()_vq
\p\()_v4:
    .endm

; A note starts: tn is the pitch, X is twice the instrument index, tg is the gate length.
    .macro START p, bit
\p\()_start:
    cpx \p\()_id
    beq \p\()_cached
    stx \p\()_id
    jsr \p\()_load_inst
\p\()_cached:
    lda #0
    sta \p\()_vq
    sta \p\()_vv
    sta \p\()_vv+1
    lda #1
    sta \p\()_gate
    sta \p\()_adp
    lda tg
    sta \p\()_gl
    lda #I_LISTS
    sta \p\()_wavei
    lda \p\()_wend
    sta \p\()_arpi
    ; The pitch starts at the note, unless it slides from a previous note.
    lda tn
    sta \p\()_tgt
    lda \p\()_is
    sta \p\()_slide
    beq \p\()_s1
    lda \p\()_dead
    beq \p\()_s2
\p\()_s1:
    lda #0
    sta \p\()_cur
    lda tn
    sta \p\()_cur+1
\p\()_s2:
    lda #0
    sta \p\()_dead
    lda \p\()_vd0
    sta \p\()_vd
    lda \p\()_vs
    sta \p\()_vc
    lda \p\()_wstart
    sta \p\()_wval
    lda \p\()_wdir0
    sta \p\()_wdir
    lda \p\()_wstart+1
    sta \p\()_wval+1
    lda \p\()_wend0
    sta \p\()_wto
    lda \p\()_wend0+1
    sta \p\()_wto+1
    ; Only the last filter instrument started in a frame needs to load its filter.
    lda \p\()_fm
    beq \p\()_s9
    sta f_fmode
    lda #\bit
    sta f_route
    lda \p\()_inst
    sta f_inst
    lda \p\()_inst+1
    sta f_inst+1
\p\()_s9:
    rts

\p\()_load_inst:
    txa
    tay
    lda (mitab),y
    clc
    adc mtb
    sta \p\()_inst
    iny
    lda (mitab),y
    adc mtb+1
    sta \p\()_inst+1
    ldy #I_AD
    lda (\p\()_inst),y
    sta \p\()_rad
    iny
    lda (\p\()_inst),y
    sta \p\()_rsr
    iny
    lda (\p\()_inst),y
    sta \p\()_wend
    iny
    lda (\p\()_inst),y
    sta \p\()_aend
    iny
    lda (\p\()_inst),y
    sta \p\()_arst
    iny
    lda (\p\()_inst),y
    sta \p\()_wstart
    iny
    lda (\p\()_inst),y
    tax
    and #$80
    sta \p\()_wdir0
    txa
    and #$0F
    sta \p\()_wstart+1
    iny
    lda (\p\()_inst),y
    sta \p\()_wstep
    iny
    lda (\p\()_inst),y
    sta \p\()_wfrm
    iny
    lda (\p\()_inst),y
    sta \p\()_wfrm+1
    iny
    lda (\p\()_inst),y
    sta \p\()_wend0
    iny
    lda (\p\()_inst),y
    sta \p\()_wend0+1
    iny
    lda (\p\()_inst),y
    sta \p\()_vd0
    iny
    lda (\p\()_inst),y
    sta \p\()_vs
    iny
    lda (\p\()_inst),y
    sta \p\()_vstep
    iny
    lda (\p\()_inst),y
    sta \p\()_is
    iny
    lda (\p\()_inst),y
    sta \p\()_fm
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
    lda $D412
    and #$FE
    sta $D412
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
2:  VOICE v0, rf0
    WRITE v0, 0
    VOICE v1, rf1
    WRITE v1, 7
    VOICE v2, rf2
    lda skip3
    bne 3f
    WRITE v2, 14
    jmp 4f
3:  lda #1                 ; the game has voice 3: it is written again when it comes back
    sta v2_adp
4:  lda f_route
    beq filter_write
    ldx f_inst
    stx fp
    ldx f_inst+1
    stx fp+1
    ldy #I_FFROM
    lda (fp),y
    sta f_wval
    sta f_wfrm
    iny
    lda (fp),y
    sta f_wto
    iny
    lda (fp),y
    sta f_wstep
    iny
    lda (fp),y
    ora f_route
    sta f_fres
    iny
    lda (fp),y
    sta f_wdir
    and #1
    sta f_wrnd
    lda #0
    sta f_route
filter_write:
    ; The filter emits an 8-bit cutoff, then walks to its current endpoint.
    lda #0
    sta $D415
    lda f_wval
    sta $D416
    lda f_fres
    sta $D417
    lda f_wstep
    beq filter_done
    bit f_wdir
    bmi filter_down
    clc
    adc f_wval
    bcs filter_arrived
    cmp f_wto
    bcc filter_put
    bcs filter_arrived
filter_down:
    lda f_wval
    sec
    sbc f_wstep
    bcc filter_arrived
    cmp f_wto
    beq filter_arrived
    bcs filter_put
filter_arrived:
    lda f_wto
    sta f_wval
    ldx f_wrnd
    bne filter_turn
    stx f_wstep
    beq filter_done
filter_turn:
    ldx f_wfrm
    sta f_wfrm
    stx f_wto
    lda f_wdir
    eor #$80
    sta f_wdir
    jmp filter_done
filter_put:
    sta f_wval
filter_done:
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
    ldy #H_ITAB
    jsr rel16_mitab
    ldy #H_PLAY
    jsr rel16_mplay
    ; mloop = mplay + 6 * t_loop
    lda #0
    sta nh
    lda t_loop
    asl
    rol nh
    clc
    adc t_loop
    bcc 2f
    inc nh
2:  asl
    rol nh
    clc
    adc mplay
    sta mloop
    lda mplay+1
    adc nh
    sta mloop+1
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

; mitab/mplay = tune + the word at (mtb),y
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

; Read one relative track address and reset that voice's track state.
    .macro TRACK p
    lda (mplay),y
    clc
    adc mtb
    sta \p\()_track
    iny
    lda (mplay),y
    adc mtb+1
    sta \p\()_track+1
    iny
    lda #0
    sta \p\()_pos
    sta \p\()_empty
    .endm

set_pattern:
    ldy #0
    TRACK v0
    TRACK v1
    TRACK v2
    tya
    clc
    adc mplay
    sta mplay
    bcc 1f
    inc mplay+1
1:  rts

; the tune moves on at the end of a row
advance:
    inc fr
    lda fr
    cmp t_speed
    bcc 9f
    lda #0
    sta fr
    inc row
    lda row
    cmp t_rows
    bcc 9f
    lda #0
    sta row
    lda ended
    bne 9f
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
    lda #$FF               ; finished tunes keep running effects but read no more cells
    sta rf0
    sta rf1
    sta rf2
    rts
3:  lda t_loop
    sta pidx
    lda mloop
    sta mplay
    lda mloop+1
    sta mplay+1
2:  jmp set_pattern
9:  rts

START v0, 1
START v1, 2
START v2, 4

; The low and high bytes of the byte offset for each integer note in the fine table.
freq_lo:
    .set note, 0
    .rept PITCH_TOP_HI+1
    .byte <(32*note)
    .set note, note+1
    .endr
freq_hi:
    .set note, 0
    .rept PITCH_TOP_HI+1
    .byte >(32*note)
    .set note, note+1
    .endr
