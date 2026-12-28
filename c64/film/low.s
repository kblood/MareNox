; The film player's fast parts, and its raster interrupt. $01 stays $37: the cartridge at $8000, the KERNAL above, whose way of
; the interrupt goes to $0314.
;
; The picture: line 251 the frame (what the picture's registers shall be, music), line 47 when lines wobble, up to two lines where
; the paper changes, line 197 the end of the picture: the scroll as the text wants it, then letters instead of dots at line 203.

.globl copy, copy_pages, paint_row, irq_start, leave
.globl frames, bank_now, tune_bank, tune_start, sfx
.globl v_d011, v_d016, v_paper, v_line, v_line_paper, v_one, wobble, v_wobble

FRAME_LINE = 251
END_LINE = 197

.section .zp.bss.low,"aw",@nobits
p0:	.fill 2
p1:	.fill 2
p2:	.fill 2
p3:	.fill 2
ev:	.fill 1

.section .low,"aw",@nobits
frames:	.fill 1
bank_now:	.fill 1
tune_bank:	.fill 1                 ; 0: silence
tune_start:	.fill 1
sfx:	.fill 1
v_d011:	.fill 1                         ; for the picture's lines
v_d016:	.fill 1
v_paper:	.fill 1                 ; $d021 from the top
v_line_paper:	.fill 2                 ; and from these lines on
v_line:	.fill 2                         ; 0: not. No line that follows one where the VIC reads letters: (line & 7) is not 4
v_one:	.fill 1                         ; 1: for one line only
n_d011:	.fill 1                         ; the same, for this picture
n_d016:	.fill 1
n_paper:	.fill 3
n_line:	.fill 2
n_one:	.fill 1
v_wobble:	.fill 1                 ; 1: wobble has $d016 of every line
wobble:	.fill 152

.section .lowcode,"ax",@progbits

; void copy(void *to, const void *from, u8 n): __rc2/3, __rc4/5, A. n is 1 to 128, 0: 256
copy:
	tay
1:	dey
	lda (__rc4),y
	sta (__rc2),y
	tya
	bne 1b
	rts

; void copy_pages(void *to, const void *from, u8 pages)
copy_pages:
	tax
	ldy #0
1:	.rept 4
	lda (__rc4),y
	sta (__rc2),y
	iny
	.endr
	bne 1b
	inc __rc3
	inc __rc5
	dex
	bne 1b
	rts

; void paint_row(u8 row, u8 tone): the colours kept for a row ($5400, $5800), through table 0 or 1 ($5c00, $5d00: two in a
; byte; $5e00, $5f00: one), to the screen
paint_row:
	tay
	txa
	clc
	adc #$5c
	sta 1f+2
	adc #2
	sta 2f+2
	lda row_lo,y
	sta p0
	sta p1
	sta p2
	sta p3
	lda row_hi,y
	sta p1+1                 ; $4400
	adc #$10
	sta p0+1
	adc #4
	sta p2+1                 ; $5800
	adc #$80
	sta p3+1                 ; $d800
	ldy #39
3:	lda (p0),y
	tax
1:	lda $5c00,x
	sta (p1),y
	lda (p2),y
	tax
2:	lda $5e00,x
	sta (p3),y
	dey
	bpl 3b
	rts
row_lo:
	.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18
	.byte (40*\n)&255
	.endr
row_hi:
	.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18
	.byte $44+((40*\n)>>8)
	.endr

; the machine starts again, with what lies at $0334 (../game/boot.s)
leave:
	sei
	lda #0
	sta $d01a
	sta $d418
	sta $d011
	sta $de00
	lda #$05                ; the cartridge as at the start: the upper half of bank 0 at $e000
	sta $de02
	jmp ($fffc)

irq_start:
	sei
	lda #$7f
	sta $dc0d
	sta $dd0d
	lda $dc0d
	lda $dd0d
	lda #<irq
	sta $0314
	lda #>irq
	sta $0315
	lda #<nmi
	sta $0318
	lda #>nmi
	sta $0319
	lda #0
	sta ev
	lda #FRAME_LINE
	sta $d012
	lda #$ff
	sta $d019
	lda #1
	sta $d01a
	cli
	rts

nmi:
	rti

irq:
	lda #1
	sta $d019
	ldx ev
	beq frame
	dex
	beq end
	dex
	beq waves
	dex

; ---- the paper changes (X: which of the two): in the right border of the line before
	ldy n_line,x
	lda n_paper+1,x
	pha
	dey
1:	cpy $d012
	bne 1b
	ldx #9
2:	dex
	bne 2b
	pla
	sta $d021
	lda n_one
	beq 3f
	ldx #10                 ; and back a line later
2:	dex
	bne 2b
	lda n_paper
	sta $d021
3:	lda ev
	cmp #3
	bne 4f
	lda n_line+1
	beq 4f
	ldy #4
	jmp at_line
4:	jmp to_end

; ---- every line has its own place
waves:
	ldx #51
1:	lda wobble-51,x
2:	cpx $d012
	bne 2b
	sta $d016
	inx
	cpx #END_LINE
	bne 1b

; ---- the picture's end
end:
	lda #$3b                ; the last row has begun: the next one is at line 203, whatever the scroll was
	sta $d011
	lda #202
1:	cmp $d012
	bne 1b
	ldx #9
2:	dex
	bne 2b
	lda #$1b
	ldy #$14
	stx $d021
	sta $d011
	sty $d018
	lda #$08
	sta $d016
	ldy #0
	lda #FRAME_LINE
	bne go_on

; ---- below the text
frame:
	ldx #7
1:	lda v_d011,x
	sta n_d011,x
	dex
	bpl 1b
	lda n_d011
	sta $d011
	lda n_d016
	sta $d016
	lda #$18
	sta $d018
	lda n_paper
	sta $d021
	inc frames
	jsr sound
	ldy #2
	lda v_wobble
	beq 1f
	lda #48
	bne go_on
1:	iny
	lda n_line
	bne at_line
	iny
	lda n_line+1
	beq to_end
at_line:                        ; A the line, Y the event
	sec
	sbc #3
	bne go_on
to_end:
	ldy #1
	lda #END_LINE
go_on:
	sty ev
	sta $d012
	pla
	tay
	pla
	tax
	pla
	rti

; ---------------------------------------------------------------- music and sounds
sound:
	lda tune_start
	beq 1f
	lda #0
	sta tune_start
	sta $d418
	lda tune_bank
	beq 9f
	sta $de00
	lda #<tune
	ldx #>tune
	jsr music_start
1:	lda tune_bank
	beq 9f
	sta $de00
	ldx sfx
	beq 2f
	lda #0
	sta sfx
	lda s_time,x
	jsr music_borrow3       ; changes A only
	lda #8
	sta $d412
	lda #0
	sta $d40e
	sta $d410
	sta $d414
	lda #8
	sta $d411
	lda s_high,x
	sta $d40f
	lda s_ad,x
	sta $d413
	lda s_form,x
	sta $d412
2:	jsr music_frame
	lda bank_now
	sta $de00
9:	rts

tune = $a000

; blip, beep, hum, rumble, door, radio
s_time:	.byte 0, 5, 12, 150, 110, 40, 18
s_high:	.byte 0, $38, $2a, $02, $03, $09, $60
s_ad:	.byte 0, $04, $07, $bb, $8b, $4a, $18
s_form:	.byte 0, $11, $41, $21, $81, $81, $81
lowcode_end:
.globl lowcode_end
