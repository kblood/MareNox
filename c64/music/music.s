; Music player for the SID: three voices and a filter, from the tune data of tools/music.py (see README.md here).
; It writes all 25 registers of the chip, once a frame, in the order the chip has them. The model of it is in
; tools/music.py (class Model): the same steps in the same order. The tests compare the two frame by frame.
;
; Entries (A and X hold the address of the tune data for music_start and music_change, low and high):
;   music_start   begins a tune at its first pattern; all voices silent until their first note
;   music_change  switches to another tune at the end of the pattern that plays now (at once if the tune has ended)
;   music_frame   one frame, 1/50 s: call it from the interrupt, 50 times a second (PAL)
;   music_stop    silence: gates off, volume 0; music_frame does nothing after it
;   music_borrow3 A = frames: voice 3 is the game's for that many frames; the player does not write it
;
; Zero page used: $02-$0F of the section .zp.music (the linker places it). Nothing else is kept between calls.

    .globl music_start, music_change, music_frame, music_stop, music_borrow3

; ---------------------------------------------------------------- layout of a record (one per voice, and one for the filter)
F_DEAD   = 0
F_GATE   = 1
F_GL     = 2
F_IP     = 3          ; 2: instrument (absolute)
F_CUR    = 5          ; 2: pitch, 1/256 of a half tone, 0 to 24319
F_TGT    = 7          ; 2
F_SLIDE  = 9
F_HASP   = 10
F_ARPI   = 11
F_WAVEI  = 12
F_VD     = 13         ; vibrato: frames to wait
F_VQ     = 14         ; quarter of the wave
F_VC     = 15         ; frames in this quarter
F_VS     = 16         ; frames in a quarter
F_VSTEP  = 17
F_VV     = 18         ; 2: the vibrato's value, signed
F_WVAL   = 20         ; 2: the pulse width (or the filter's cutoff)
F_WPH    = 22         ; 0 going to the top, 1 going back, 2 stopped
F_WFRM   = 23         ; 2
F_WTO    = 25         ; 2
F_WSTEP  = 27
F_WRND   = 28         ; 1: turns round at the ends
F_RFREQ  = 29         ; 2: what the chip gets, in the order of the registers from here on
F_RPW    = 31         ; 2
F_RCTRL  = 33
F_RAD    = 34
F_RSR    = 35
F_FMODE  = 36         ; filter record only
F_FRES   = 37
F_FROUTE = 38
REC      = 40

; the instrument's header (tools/music.py, inst_bytes)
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
I_FFROM = 17
I_FTO = 18
I_FSTEP = 19
I_FRES = 20
I_FROUND = 21
I_LISTS = 22

; the tune's header (tools/music.py, encode)
H_SPEED = 0
H_ROWS = 1
H_VOL = 2
H_FLAGS = 3
H_LOOP = 4
H_PLEN = 5
H_PTAB = 8
H_ITAB = 10
H_PLAY = 12
H_FREQ = 16           ; 97 words of pitch, then 96 bytes of steps
H_STEPS = 16 + 194

PITCH_TOP_HI = $5E    ; 94 * 256 + 255 = $5EFF: A#7

; ---------------------------------------------------------------- zero page
    .section .zp.music,"aw",@nobits
mtb:    .fill 2       ; the tune
mft:    .fill 2       ; pitch table of the tune
mdq:    .fill 2       ; steps of the pitch table
mitab:  .fill 2       ; instrument addresses (offsets)
mptab:  .fill 2       ; pattern addresses (offsets)
mplay:  .fill 2       ; play list
ip:     .fill 2       ; instrument (absolute), in use for one voice
cellp:     .fill 2       ; cells of the row that plays
vp:     .fill 2       ; record in use
wt:     .fill 2       ; target of a walk, or a temporary
tsw:    .fill 2       ; the tune asked for

; ---------------------------------------------------------------- data
    .section .data.music,"aw",@progbits
music_rec:  .fill 4 * REC, 1, 0      ; voices 0-2, then the filter
stopped:    .byte 0
ended:      .byte 0
b3:         .byte 0
skip3:      .byte 0
pendf:      .byte 0
pend:       .fill 2, 1, 0
t_speed:    .byte 0
t_rows:     .byte 0
t_vol:      .byte 0
t_once:     .byte 0
t_loop:     .byte 0
t_plen:     .byte 0
pidx:       .byte 0
row:        .byte 0
fr:         .byte 0
tv:         .byte 0
tsid:       .byte 0
; the record of each voice, the filter the fourth
rec_addr:   .word music_rec, music_rec + REC, music_rec + 2 * REC, music_rec + 3 * REC
; temporaries
t_nw:       .byte 0
t_wn:       .byte 0
t_na:       .byte 0
t_a:        .byte 0
t_wi:       .byte 0
t_form:     .byte 0
tvo:        .fill 2, 1, 0
pl:         .byte 0
ph:         .byte 0
fl:         .byte 0
fh:         .byte 0
al:         .byte 0
ah:         .byte 0
kk:         .byte 0
dql:        .byte 0
dqh:        .byte 0
tsl:        .byte 0
tn:         .byte 0
ti:         .byte 0
tg:         .byte 0
tlo:        .byte 0
thi:        .byte 0
nlo:        .byte 0
nhi:        .byte 0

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
    ldx #0
1:  lda #0
    sta music_rec,x
    inx
    cpx #4 * REC
    bne 1b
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
    ldx #0
    lda #0
    sta tv
1:  lda tv
    cmp #2
    bne 2f
    lda b3
    bne 3f
2:  lda $D404,x
    and #$FE
    sta $D404,x
3:  txa
    clc
    adc #7
    tax
    inc tv
    lda tv
    cmp #3
    bne 1b
    lda #0
    sta $D418
    rts

; One frame. Per voice: the timed gate runs out, the row's cell is read at the first frame of a row, the voice
; moves on, and its registers go out. Each voice touches only its own record, so this is the model's order.
; Then the filter moves on and its registers go out.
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
2:  lda #0
    sta tv
    sta tsid
3:  ldx tv
    jsr set_vp
    ldy #F_GL
    lda (vp),y
    beq 4f
    sec
    sbc #1
    sta (vp),y
    bne 4f
    lda #0
    ldy #F_GATE
    sta (vp),y
4:  lda fr
    bne 5f
    lda ended
    bne 5f
    jsr row_cell
5:  ldy #F_DEAD
    lda (vp),y
    bne 6f
    jsr upd_voice
6:  lda tv
    cmp #2
    bne 7f
    lda skip3
    bne 8f
7:  ldx tsid
    jsr wr_voice
8:  lda tsid
    clc
    adc #7
    sta tsid
    inc tv
    lda tv
    cmp #3
    bne 3b
    ; the filter: its value goes out, then it walks
    ldx #3
    jsr set_vp
    ldy #F_WVAL
    lda (vp),y
    ldy #F_RPW
    sta (vp),y
    ldy #F_WVAL+1
    lda (vp),y
    ldy #F_RPW+1
    sta (vp),y
    jsr walk
    lda #0
    sta $D415
    ldy #F_RPW
    lda (vp),y
    sta $D416
    ldy #F_FRES
    lda (vp),y
    asl
    asl
    asl
    asl
    ldy #F_FROUTE
    ora (vp),y
    sta $D417
    ldy #F_FMODE
    lda (vp),y
    ora t_vol
    sta $D418
    jmp advance

; X: record number 0-3 -> vp
set_vp:
    txa
    asl
    tay
    lda rec_addr,y
    sta vp
    lda rec_addr+1,y
    sta vp+1
    rts

; X = the SID's first register of the voice; vp = the record
wr_voice:
    ldy #F_RFREQ
    lda (vp),y
    sta $D400,x
    iny
    lda (vp),y
    sta $D401,x
    iny
    lda (vp),y
    sta $D402,x
    iny
    lda (vp),y
    and #$0F
    sta $D403,x
    iny
    lda (vp),y
    sta $D404,x
    iny
    lda (vp),y
    sta $D405,x
    iny
    lda (vp),y
    sta $D406,x
    rts

; ---------------------------------------------------------------- the tune
; tsw -> the tune: the tables and the first pattern. Silences the voices (their gates go off, their tails sound on).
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
    lda mtb
    clc
    adc #H_STEPS
    sta mdq
    lda mtb+1
    adc #0
    sta mdq+1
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
    ; the voices: silent until a note of this tune
    lda #0
    sta tv
1:  ldx tv
    jsr set_vp
    ldy #F_DEAD
    lda #1
    sta (vp),y
    ldy #F_GATE
    lda #0
    sta (vp),y
    ldy #F_GL
    sta (vp),y
    ldy #F_HASP
    sta (vp),y
    ldy #F_RCTRL
    lda (vp),y
    and #$FE
    sta (vp),y
    inc tv
    lda tv
    cmp #3
    bne 1b
    lda #0
    sta pidx
    sta row
    sta fr
    sta ended
    sta pendf
    jmp set_pattern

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

; the cell of voice tv in the row at cellp: a note starts, a '---' ends one. vp = the voice's record.
row_cell:
    lda tv
    asl
    clc
    adc tv
    tay
    lda (cellp),y
    beq 9f                    ; '...'
    cmp #1
    bne 2f
    lda #0                    ; '---'
    ldy #F_GATE
    sta (vp),y
    ldy #F_GL
    sta (vp),y
    rts
2:  sec
    sbc #2
    sta tn
    iny
    lda (cellp),y
    sta ti
    iny
    lda (cellp),y
    sta tg
    jmp start_note
9:  rts

; ---------------------------------------------------------------- a note: vp = record, tn note, ti instrument, tg frames, tv voice
start_note:
    ldy #F_DEAD
    lda #0
    sta (vp),y
    ldy #F_GATE
    lda #1
    sta (vp),y
    ldy #F_GL
    lda tg
    sta (vp),y
    ; ip = tune + instrument address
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
    ldy #F_IP
    lda ip
    sta (vp),y
    iny
    lda ip+1
    sta (vp),y
    ldy #I_AD
    lda (ip),y
    ldy #F_RAD
    sta (vp),y
    ldy #I_SR
    lda (ip),y
    ldy #F_RSR
    sta (vp),y
    ldy #I_SLIDE
    lda (ip),y
    sta tsl
    ldy #F_SLIDE
    sta (vp),y
    ; the target; the pitch starts there, unless it slides from the note before
    ldy #F_TGT
    lda #0
    sta (vp),y
    iny
    lda tn
    sta (vp),y
    lda tsl
    beq 1f
    ldy #F_HASP
    lda (vp),y
    bne 2f
1:  ldy #F_CUR
    lda #0
    sta (vp),y
    iny
    lda tn
    sta (vp),y
2:  ldy #F_HASP
    lda #1
    sta (vp),y
    lda #0
    ldy #F_ARPI
    sta (vp),y
    ldy #F_WAVEI
    sta (vp),y
    ldy #F_VQ
    sta (vp),y
    ldy #F_VC
    sta (vp),y
    ldy #F_VV
    sta (vp),y
    iny
    sta (vp),y
    ldy #I_VDELAY
    lda (ip),y
    ldy #F_VD
    sta (vp),y
    ldy #I_VS
    lda (ip),y
    ldy #F_VS
    sta (vp),y
    ldy #I_VSTEP
    lda (ip),y
    ldy #F_VSTEP
    sta (vp),y
    ; the pulse walk: from the start, to and from the ends, always round
    ldy #I_PSTART
    lda (ip),y
    ldy #F_WVAL
    sta (vp),y
    ldy #I_PSTART+1
    lda (ip),y
    ldy #F_WVAL+1
    sta (vp),y
    lda #0
    ldy #F_WPH
    sta (vp),y
    ldy #I_PSTEP
    lda (ip),y
    ldy #F_WSTEP
    sta (vp),y
    ldy #I_PFROM
    lda (ip),y
    ldy #F_WFRM
    sta (vp),y
    ldy #I_PFROM+1
    lda (ip),y
    ldy #F_WFRM+1
    sta (vp),y
    ldy #I_PTO
    lda (ip),y
    ldy #F_WTO
    sta (vp),y
    ldy #I_PTO+1
    lda (ip),y
    ldy #F_WTO+1
    sta (vp),y
    lda #1
    ldy #F_WRND
    sta (vp),y
    ; a filter instrument takes the filter for its voice
    ldy #I_FMODE
    lda (ip),y
    beq 9f
    pha
    ldx #3
    jsr set_vp
    pla
    ldy #F_FMODE
    sta (vp),y
    ldy #I_FRES
    lda (ip),y
    ldy #F_FRES
    sta (vp),y
    lda #1
    ldx tv
    beq 3f
4:  asl
    dex
    bne 4b
3:  ldy #F_FROUTE
    sta (vp),y
    ldy #I_FFROM
    lda (ip),y
    ldy #F_WVAL
    sta (vp),y
    lda #0
    ldy #F_WVAL+1
    sta (vp),y
    ldy #F_WPH
    sta (vp),y
    ldy #I_FFROM
    lda (ip),y
    ldy #F_WFRM
    sta (vp),y
    lda #0
    ldy #F_WFRM+1
    sta (vp),y
    ldy #I_FTO
    lda (ip),y
    ldy #F_WTO
    sta (vp),y
    lda #0
    ldy #F_WTO+1
    sta (vp),y
    ldy #I_FSTEP
    lda (ip),y
    ldy #F_WSTEP
    sta (vp),y
    ldy #I_FROUND
    lda (ip),y
    ldy #F_WRND
    sta (vp),y
    ; back to the voice
    ldx tv
    jsr set_vp
9:  rts

; ---------------------------------------------------------------- one voice in a frame: vp = record
upd_voice:
    ; the pitch slides to its target
    ldy #F_SLIDE
    lda (vp),y
    beq 1f
    sta tsl
    jsr slide
1:  ; instrument: waves, arps
    ldy #F_IP
    lda (vp),y
    sta ip
    iny
    lda (vp),y
    sta ip+1
    ldy #I_W
    lda (ip),y
    sta t_nw
    ldy #I_A
    lda (ip),y
    sta t_na
    lda #0
    sta t_a
    lda t_na
    beq 4f
    ; the arp: the half tone of its place, then on to the next place
    ldy #F_ARPI
    lda (vp),y
    clc
    adc t_nw
    clc
    adc #I_LISTS
    tay
    lda (ip),y
    sta t_a
    ldy #F_ARPI
    lda (vp),y
    clc
    adc #1
    sta tlo
    ldy #I_ARPFLAGS
    lda (ip),y
    and #1
    bne 2f
    ; round and round
    lda tlo
    cmp t_na
    bcc 3f
    lda #0
    sta tlo
    jmp 3f
2:  ; runs once and stays on the last
    lda tlo
    cmp t_na
    bcs 4f
3:  ldy #F_ARPI
    lda tlo
    sta (vp),y
4:  ; the vibrato: what it is now goes out, then it moves on
    ldy #F_VV
    lda (vp),y
    sta tvo
    iny
    lda (vp),y
    sta tvo+1
    ldy #F_VD
    lda (vp),y
    beq 5f
    sec
    sbc #1
    sta (vp),y
    jmp 8f
5:  ldy #F_VSTEP
    lda (vp),y
    beq 8f
    sta tsl
    ldy #F_VQ
    lda (vp),y
    and #3
    beq 6f
    cmp #3
    beq 6f
    ; quarters 1 and 2 fall
    lda (vp),y
    and #3
    lda #0
    sta tlo
    lda #0
    sta thi
    lda tsl
    eor #$FF
    clc
    adc #1
    sta tlo
    lda #$FF
    sta thi
    jmp 7f
6:  lda tsl
    sta tlo
    lda #0
    sta thi
7:  ; vv += tlo/thi (signed, 16 bits)
    ldy #F_VV
    lda (vp),y
    clc
    adc tlo
    sta (vp),y
    iny
    lda (vp),y
    adc thi
    sta (vp),y
    ldy #F_VC
    lda (vp),y
    clc
    adc #1
    sta (vp),y
    ldy #F_VS
    cmp (vp),y
    bne 8f
    lda #0
    ldy #F_VC
    sta (vp),y
    ldy #F_VQ
    lda (vp),y
    clc
    adc #1
    and #3
    sta (vp),y
8:  ; the pitch: slide + arp + vibrato, clamped to the top of the chip
    ldy #F_CUR
    lda (vp),y
    clc
    adc tvo
    sta pl
    ldy #F_CUR+1
    lda (vp),y
    adc tvo+1
    clc
    adc t_a
    sta ph
    bpl 9f
    lda #0
    sta pl
    sta ph
    jmp 10f
9:  lda ph
    cmp #PITCH_TOP_HI
    bcc 10f
    beq 10f
    lda #PITCH_TOP_HI
    sta ph
    lda #$FF
    sta pl
10: ; frequency: pitch table of the note, and the step of it times the sixteenth
    lda ph
    asl
    tay
    lda (mft),y
    sta fl
    iny
    lda (mft),y
    sta fh
    lda #0
    sta al
    sta ah
    lda pl
    lsr
    lsr
    lsr
    lsr
    sta kk
    beq 12f
    ldy ph
    lda (mdq),y
    sta dql
    lda #0
    sta dqh
11: lsr kk
    bcc 13f
    clc
    lda al
    adc dql
    sta al
    lda ah
    adc dqh
    sta ah
13: asl dql
    rol dqh
    lda kk
    bne 11b
12: clc
    lda fl
    adc al
    ldy #F_RFREQ
    sta (vp),y
    lda fh
    adc ah
    iny
    sta (vp),y
    ; pulse: what it is now goes out, then it walks
    ldy #F_WVAL
    lda (vp),y
    ldy #F_RPW
    sta (vp),y
    ldy #F_WVAL+1
    lda (vp),y
    ldy #F_RPW+1
    sta (vp),y
    jsr walk
    ; the wave of this frame (the last one stays), and on to the next
    ldy #I_W
    lda (ip),y
    sec
    sbc #1
    sta t_wn
    ldy #F_WAVEI
    lda (vp),y
    sta t_wi
    cmp t_wn
    bcc 14f
    lda t_wn
    jmp 15f
14: lda t_wi
    clc
    adc #1
    ldy #F_WAVEI
    sta (vp),y
    lda t_wi
15: clc
    adc #I_LISTS
    tay
    lda (ip),y
    ldy #F_GATE
    ora (vp),y
    ldy #F_RCTRL
    sta (vp),y
    rts

; the pitch moves to the target, by the slide (tsl): tlo/thi = cur, nlo/nhi = target
slide:
    ldy #F_CUR
    lda (vp),y
    sta tlo
    iny
    lda (vp),y
    sta thi
    ldy #F_TGT
    lda (vp),y
    sta nlo
    iny
    lda (vp),y
    sta nhi
    ; cur == target: nothing
    lda thi
    cmp nhi
    bne 1f
    lda tlo
    cmp nlo
    bne 90f
    jmp 9f
90:
1:  ; cur < target: cur + slide, at most the target
    lda thi
    cmp nhi
    bcc 2f
    bne 4f
    lda tlo
    cmp nlo
    bcc 2f
4:  ; cur > target: cur - slide, at least the target (a borrow means below zero)
    lda tlo
    sec
    sbc tsl
    sta pl
    lda thi
    sbc #0
    sta ph
    bcs 5f
    lda #0
    sta pl
    sta ph
5:  ; below the target: the target
    lda ph
    cmp nhi
    bcc 6f
    bne 7f
    lda pl
    cmp nlo
    bcs 7f
6:  lda nlo
    sta pl
    lda nhi
    sta ph
7:  jmp 8f
2:  lda tlo
    clc
    adc tsl
    sta pl
    lda thi
    adc #0
    sta ph
    ; above the target: the target
    lda nhi
    cmp ph
    bcc 3f
    bne 8f
    lda nlo
    cmp pl
    bcs 8f
3:  lda nlo
    sta pl
    lda nhi
    sta ph
8:  ldy #F_CUR
    lda pl
    sta (vp),y
    iny
    lda ph
    sta (vp),y
9:  rts

; the walk of a value between from and to (vp = record): wt = where it goes now
walk:
    ldy #F_WPH
    lda (vp),y
    cmp #2
    bne 1f
    rts
1:  ldy #F_WSTEP
    lda (vp),y
    bne 2f
    rts
2:  ldy #F_WPH
    lda (vp),y
    bne 3f
    ldy #F_WTO
    jmp 4f
3:  ldy #F_WFRM
4:  lda (vp),y
    sta wt
    iny
    lda (vp),y
    sta wt+1
    ldy #F_WVAL+1
    lda (vp),y
    cmp wt+1
    bcc 5f
    bne 7f
    dey
    lda (vp),y
    cmp wt
    bcc 5f
    beq 10f
    jmp 7f
5:  ; below the target: up by the step, at most to the target
    ldy #F_WSTEP
    lda (vp),y
    ldy #F_WVAL
    clc
    adc (vp),y
    sta nlo
    lda #0
    ldy #F_WVAL+1
    adc (vp),y
    sta nhi
    lda nhi
    cmp wt+1
    bcc 6f
    bne 8f
    lda nlo
    cmp wt
    bcs 8f
6:  ldy #F_WVAL
    lda nlo
    sta (vp),y
    iny
    lda nhi
    sta (vp),y
    jmp 10f
8:  ldy #F_WVAL
    lda wt
    sta (vp),y
    iny
    lda wt+1
    sta (vp),y
    jmp 10f
7:  ; above the target: down by the step, at least to the target
    ldy #F_WSTEP
    lda (vp),y
    sta tlo
    ldy #F_WVAL
    lda (vp),y
    sec
    sbc tlo
    sta nlo
    ldy #F_WVAL+1
    lda (vp),y
    sbc #0
    sta nhi
    bcc 8b
    lda nhi
    cmp wt+1
    bcc 8b
    bne 6b
    lda nlo
    cmp wt
    bcc 8b
    jmp 6b
10: ; arrived? then it turns, or stops
    ldy #F_WVAL
    lda (vp),y
    cmp wt
    bne 9f
    ldy #F_WVAL+1
    lda (vp),y
    cmp wt+1
    bne 9f
    ldy #F_WPH
    lda (vp),y
    bne 11f
    ldy #F_WRND
    lda (vp),y
    beq 12f
    lda #1
    ldy #F_WPH
    sta (vp),y
    rts
12: lda #2
    ldy #F_WPH
    sta (vp),y
    rts
11: lda #0
    ldy #F_WPH
    sta (vp),y
9:  rts

; ---------------------------------------------------------------- the tune moves on at the end of a row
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
