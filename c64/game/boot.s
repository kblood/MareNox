; The first that the machine does: EasyFlash starts with bank 0, its lower half at $8000 and its upper half at $E000, and nothing of the
; C64's own ROMs. Copies one of the two programs
; into memory, the film player or the game (wish.h: by what lies at $0334), and goes to its beginning, with memory everywhere but for the chips at $D000, and with
; whatever the page zero has.

.section .boot,"ax",@progbits
reset:
	sei
	cld
	ldx #$ff
	txs
	lda #$27                ; as the C64 itself does it: which banks are ROM is an output
	sta $01
	lda #$2f
	sta $00
	inx
	stx $d020
	stx $d011
	stx $d418
1:	lda copier,x            ; the rest from memory: the ROM under it goes away
	sta $0400,x
	inx
	bne 1b
	jmp $0400
copier:
	lda #$37
	sta $01
	lda #$87                ; 16 KB at $8000, its light on
	sta $de02
	ldx #3                  ; the wish of the program before this one
1:	lda WISH,x
	cmp magic,x
	bne cold
	dex
	bpl 1b
	ldx #11
1:	lda WISH,x
	sta kept,x
	dex
	bpl 1b
	bmi wished
cold:
	ldx #11
1:	lda magic,x
	sta kept,x
	dex
	bpl 1b
wished:
	ldy #0
	sty $22                 ; from: $8000 on; $24: to
	sty $24
	lda #$08
	sta $25
	lda kept+4
	lsr
	ldx #BANK_FILM          ; the film player: one bank, to $4000
	lda #$40
	ldy #$40
	bcc 1f
	ldx #0                  ; the game: bank 0 has only its lower half for the program
	lda #$20
	ldy #$c0
1:	stx $26
	stx $de00
	sta $27
	sty $28
	lda #$80
	sta $23
	ldy #0
copy:
	lda ($22),y
	sta ($24),y
	iny
	bne copy
	inc $23
	inc $25
	lda $25
	cmp $28
	beq done
	dec $27
	bne copy
	inc $26
	lda $26
	sta $de00
	lda #$80
	sta $23
	lda #$40
	sta $27
	bne copy
done:
	lda #$35                ; memory everywhere but for the chips at $D000
	sta $01
	tya                     ; what is no part of the program begins as 0
clear:
	sta $0200,y
	sta $0300,y
	sta $0500,y
	sta $0600,y
	sta $0700,y
	sta $c600,y
	sta $c700,y
	sta $c800,y
	sta $c900,y
	sta $ca00,y
	sta $cb00,y
	iny
	bne clear
	ldx #11
1:	lda kept,x
	sta WISH,x
	dex
	bpl 1b
	lda kept+4
	lsr
	bcc 1f
	jmp begin
1:	jmp begin_film
magic = copier_magic - copier + $0400
copier_magic:
	.byte $4e, $4f, $58, $a7, 0, $ff, $ff, $ff, $ff, $ff, $ff, $ff
WISH = $0334
kept = $30
copier_end:
.globl copier, copier_end

; EasyAPI patch slot (bank 0 ROMH offset $1800). Our native driver lives in bank 47.
; EasyProg or the Ultimate can replace this slot with an implementation of EasyAPI.
.section .eapi,"a",@progbits
	.ascii "eapiMNOX native"
	.fill 5, 1, 0
	sec
	rts
	.fill $300 - 22, 1, $ff

.section .vectors,"a",@progbits
	.short reset
	.short reset
	.short reset
