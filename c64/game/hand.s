; The player's hand, once a picture: the joystick, a 1351 mouse in port 1, the keyboard. The code lies in the cartridge, in the
; bank of the scrolling at $A000, for the memory is full; the raster interrupt shows that bank and calls it (low.s, hand).
; It uses A, X, Y and the bytes below, nothing of the C code's zero page.
;
; $DC00 stands at $7F from one picture to the next: bit 6 joins the mouse of port 1 to the SID's two converters, which measure
; every 512 cycles, so the mouse is read first, before the columns of the keyboard are touched.
; A mouse counts as one when it has moved once. Until then port 1 is a second joystick: its lines are the same ones
; (left button = fire, right button = up).
; Keys do what a press on a place of the panel does: they are written as one, down and up, for hand.c.
; The joystick of port 2 lies on the keyboard's columns: a push joins one of them to ground, and its keys look like port 1. So
; while port 2 is in use and port 1 shows anything, port 1 and the keys are left alone for that picture.

.globl hand_rom

; $0300 to $0313 and $031a to $0333: the KERNAL's vectors, which nobody uses here (link.ld keeps .two below)
h_mx = $0300                    ; the mouse's last counts
h_my = $0301
h_dwell = $0302                 ; pictures the mouse's pointer has stood at an edge
h_key = $0303                   ; the act that waits to be done, 0: none
h_fx = $0304                    ; the odd dot of the mouse's x
h_p1 = $0305                    ; the lines of port 1
h_t = $0306
h_want = $0307                  ; the map's keys
h_moved = $0308                 ; 1: somebody did something in this picture
h_rows = $0309                  ; the keyboard's 8 columns, a bit a key that is down
h_none = $0311                  ; not 0: no mouse, or its counts are not known yet
h_right = $0312                 ; the mouse's right button, as it was
h_was = $0320                   ; the 8 columns as they were

; hand_mode
SET_UP = $80
IS_MOUSE = 1                    ; there is a mouse
AT_MOUSE = 2                    ; it moved the pointer last, not the joystick

EDGE_WAIT = 8                   ; pictures at an edge until the map moves; at the lower one the menu's last row lies
EDGE_WAIT_LOW = 30

.section .text,"ax",@progbits
hand_rom:
	ldx $d419
	ldy $d41a
	lda #$ff
	sta $dc02
	sta $dc00
	lda $dc00               ; the joystick in port 2
	eor #$ff
	and #$1f
	sta joy
	lda $dc01               ; port 1: no column is chosen, so no key is in it, but for the columns of port 2's lines
	eor #$ff
	sta h_p1
	lda #0
	sta h_moved
	sta h_want
	bit hand_mode
	bmi 1f
	sta h_key
	sta h_fx
	sta h_dwell
	sta h_right
	stx h_t
	jsr no_keys
	ldx h_t
	lda #SET_UP
	sta hand_mode
	sta h_none
1:
; ---- the mouse
	cpx #$ff                ; nothing there: both converters run to their end, which a mouse never does
	bne 1f
	cpy #$ff
	bne 1f
	sty h_none
	lda #SET_UP
	sta hand_mode
	bne to_mouse_done
1:	lda h_none
	beq 1f
	stx h_mx
	sty h_my
	lda #0
	sta h_none
to_mouse_done:
	jmp mouse_done
1:	tya
	pha
	txa
	ldx #0
	jsr counts
	beq mouse_y
	ldx #0                  ; x in single dots: hand_x * 2 + h_fx, plus the counts
	sta h_t
	cmp #0
	bpl 1f
	dex
1:	lda hand_x
	asl
	ora h_fx                ; carry: the ninth bit
	bcc 1f
	inx
1:	clc
	adc h_t
	bcc 1f
	inx
1:	cpx #0
	bmi 2f                  ; below 0
	beq 3f
	cmp #<320
	bcc 3f
	lda #<319
	jmp 3f
2:	lda #0
	tax
3:	pha
	and #1
	sta h_fx
	txa
	lsr
	pla
	ror
	sta hand_x
	jsr moved
mouse_y:
	pla
	ldx #h_my-h_mx
	jsr counts
	beq mouse_done
	sta h_t                 ; the counts go up when the mouse goes away from the hand
	cmp #0
	bmi 1f
	lda hand_y
	sec
	sbc h_t
	bcs 3f
	lda #0
	beq 3f
1:	lda hand_y
	sec
	sbc h_t
	cmp #200
	bcc 3f
	lda #199
3:	sta hand_y
	jsr moved
mouse_done:

; ---- port 1: a mouse's buttons, or a joystick; then the keys, when nothing pulls port 1's lines
	lda h_p1
	beq 1f
	lda joy
	bne keys_done
1:	lda h_p1
	and #$1f
	sta h_p1
	lda hand_mode
	and #IS_MOUSE
	beq 1f
	lda h_p1
	and #$10
	ora joy
	sta joy
	lda h_p1
	and #1
	tay
	eor h_right
	beq 2f
	sty h_right
	tya
	beq 2f
	lda #ACT_LET_GO
	sta h_key
	bne keys_done
1:	lda h_p1
	ora joy
	sta joy
2:	lda h_p1
	bne keys_done
	sta $dc00               ; all columns at once: is a key down?
	lda $dc01
	cmp #$ff
	beq no_key
	jsr keys
	jmp keys_done
no_key:
	jsr no_keys
keys_done:
	lda #$7f
	sta $dc00
	jsr act

; ---- the joystick's way: slow at first
	lda #0
	sta hand_want
	lda joy
	and #$0f
	bne 1f
	sta hold
	jmp edge
1:	lda hand_mode
	and #$ff-AT_MOUSE
	sta hand_mode
	lda #1
	sta h_moved
	ldx #1
	lda hold
	cmp #9
	bcs 1f
	inc hold
	dex
1:	inx
	stx step
	lda joy
	lsr
	bcc 1f
	pha                     ; up
	lda hand_y
	sec
	sbc step
	bcc 5f
	sbc step
	bcs 6f
5:	lda #1
	sta hand_want
	lda #0
6:	sta hand_y
	pla
1:	lsr
	bcc 1f
	pha                     ; down
	lda hand_y
	clc
	adc step
	adc step
	cmp #200
	bcc 6f
	lda #2
	sta hand_want
	lda #199
6:	sta hand_y
	pla
1:	lsr
	bcc 1f
	pha                     ; left
	lda hand_x
	sec
	sbc step
	bcs 6f
	lda hand_want
	ora #4
	sta hand_want
	lda #0
6:	sta hand_x
	pla
1:	lsr
	bcc edge
	lda hand_x              ; right
	clc
	adc step
	cmp #160
	bcc 6f
	lda hand_want
	ora #8
	sta hand_want
	lda #159
6:	sta hand_x

; ---- the mouse's pointer at an edge: the map moves after a while. Beside the panel the left and right edges do nothing.
edge:
	lda hand_mode
	and #AT_MOUSE
	beq edge_done
	ldx #0
	ldy hand_y
	bne 1f
	ldx #1
1:	cpy #199
	bne 1f
	ldx #2
1:	txa
	cpy #160
	bcs 2f
	ldy hand_x
	bne 1f
	ora #4
1:	cpy #159
	bne 2f
	ora #8
2:	tax
	bne 1f
	sta h_dwell
	beq edge_done
1:	ldy h_dwell
	cpy #EDGE_WAIT_LOW
	bcs 3f
	iny
	sty h_dwell
	and #2
	bne edge_done
	cpy #EDGE_WAIT
	bcc edge_done
3:	stx hand_want
	lda #1
	sta h_moved
edge_done:
	lda h_want              ; W, A, S, D
	beq 1f
	sta hand_want

; ---- how long nobody has touched anything
1:	lda joy
	ora h_moved
	ora h_want
	beq 1f
	lda #0
	beq 2f
1:	ldx hand_still
	inx
	beq fire
	txa
2:	sta hand_still

fire:	lda joy
	and #$10
	beq 1f
	lda hand_fire
	bne 2f
	inc hand_fire
	lda hand_x
	sta down_x
	lda hand_y
	sta down_y
	lda hand_ev
	ora #1
	sta hand_ev
	jmp 2f
1:	lda hand_fire
	beq 2f
	dec hand_fire
	lda hand_x
	sta up_x
	lda hand_y
	sta up_y
	lda hand_ev
	ora #2
	sta hand_ev

; ---- the pointer: 8 dots left of and above its middle
2:	ldx #0
	lda hand_x
	asl
	bcc 1f
	inx
	clc
1:	adc #16
	bcc 1f
	inx
	clc
1:	pha                     ; the odd dot only while the mouse has the pointer
	lda hand_mode
	and #AT_MOUSE
	lsr
	and h_fx
	sta h_t
	pla
	adc h_t                 ; an even number and 0 or 1: no carry
	sta $d000
	txa
	ora spr_hi
	sta $d010
	lda hand_y
	clc
	adc #42
	sta $d001
	rts

; The mouse moved the pointer.
moved:
	lda hand_mode
	ora #IS_MOUSE+AT_MOUSE
	sta hand_mode
	lda #1
	sta h_moved
	rts

; A: a reading, X: 0 for x, 1 for y. 6 bits count, the lowest is noise. Back: A, the counts since the last one, -32 to 31, and
; its flags. What is kept moves by whole counts, not to the reading: else the noise would be rounded the same way each time, and
; the pointer would drift.
counts:
	jsr 3f
	pha
	asl
	clc
	adc h_mx,x
	sta h_mx,x
	pla
	rts
3:	sec
	sbc h_mx,x
	and #$7f
	cmp #$40
	bcs 1f
	lsr
	rts
1:	ora #$c0
	cmp #$ff
	beq 2f
	sec
	ror
	rts
2:	lda #0
	rts

; ---- the keyboard
no_keys:
	lda #0
	ldx #7
1:	sta h_was,x
	dex
	bpl 1b
	rts

keys:
	ldx #7
	stx h_moved
	lda #$7f
	sec
1:	sta $dc00
	pha
	lda $dc01
	eor #$ff
	sta h_rows,x
	pla
	ror                     ; carry is 1 each time: the ones come in from the left
	dex
	bpl 1b
	ldy #HOLDS              ; keys that are held: as the joystick, or as a push at the edge
1:	ldx hold_col-1,y
	lda h_rows,x
	and hold_row-1,y
	beq 2f
	lda hold_joy-1,y
	ora joy
	sta joy
	lda hold_want-1,y
	ora h_want
	sta h_want
2:	dey
	bne 1b
	lda h_rows+1            ; the two cursor keys go the other way with a shift
	and #$80
	sta h_t
	lda h_rows+6
	and #$10
	ora h_t
	tax
	lda h_rows
	bpl 1f                  ; down, up
	lda #2
	cpx #0
	beq 2f
	lsr
2:	ora joy
	sta joy
	lda h_rows
1:	and #4                  ; right, left
	beq 1f
	lda #8
	cpx #0
	beq 2f
	lsr
2:	ora joy
	sta joy
1:	ldy #ACTS               ; keys that are pressed now and were not in the last picture
1:	ldx act_col-1,y
	lda h_was,x
	eor #$ff
	and h_rows,x
	and act_row-1,y
	beq 2f
	lda act_nr-1,y
	sta h_key
2:	dey
	bne 1b
	ldx #7
1:	lda h_rows,x
	sta h_was,x
	dex
	bpl 1b
	rts

; The act that waits: it is done when the button is up and hand.c has read the last one.
act:
	ldx h_key
	beq 9f
	lda joy
	and #$10
	ora hand_fire
	ora hand_ev
	bne 9f
	sta h_key
	cpx #ACT_LET_GO
	bne 1f
	lda #4
	sta hand_ev
	rts
1:	lda act_x-1,x
	sta down_x
	sta up_x
	lda act_y-1,x
	sta down_y
	sta up_y
	lda #3
	sta hand_ev
9:	rts

; Space and Return: the button. W, A, S, D: the map.
HOLDS = 6
hold_col:	.byte 7, 0, 1, 1, 1, 2
hold_row:	.byte $10, $02, $02, $04, $20, $04
hold_joy:	.byte $10, $10, 0, 0, 0, 0
hold_want:	.byte 0, 0, 1, 4, 2, 8

; 1 to 9: the menu's places. F1: the task. F7: save. X and RUN/STOP: let go.
ACTS = 13
ACT_LET_GO = 12
act_col:	.byte 7, 7, 1, 1, 2, 2, 3, 3, 4, 0, 0, 2, 7
act_row:	.byte $01, $08, $01, $08, $01, $08, $01, $08, $01, $10, $08, $80, $80
act_nr:	.byte 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12
act_x:	.byte 56, 96, 136, 56, 96, 136, 56, 96, 136, 12, 150
act_y:	.byte 180, 180, 180, 188, 188, 188, 196, 196, 196, 196, 172
