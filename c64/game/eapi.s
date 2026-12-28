; EasyAPI calling convention from the EasyFlash Programmer's Guide, chapter 5.
; Overlay-local wrappers; IRQs are off on entry. The result is a C bool in A.
.section .text.eapi,"ax",@progbits
.globl eapi_init, eapi_run

eapi_init:
	lda #$37
	sta $01
	jsr $1014
	jmp result

eapi_run:
	lda #$37
	sta $01
	lda $02f2
	ldx $02f0
	cpx #2
	beq erase
	jsr $df86
	lda $02f4
	ora #$80
	tay
	ldx $02f3
	lda $02f5
	jsr $df80
	jmp result
erase:	ldy #$80
	jsr $df83
result:	lda #$35
	sta $01
	lda #0
	rol
	eor #1
	rts
