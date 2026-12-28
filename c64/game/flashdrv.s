; The flash driver of the cartridge: it writes one byte (A) or erases a sector of the chip at $8000 (flash.c, flash.h). It is
; linked at $0200 (flashdrv.ld) and kept in bank 47 of the cartridge; flash.c copies it there, with the 256 bytes of that
; place kept aside. It is called with JSR and the interrupts off.
;
; The first byte at $0200 is an rti (flashdrv.ld), and the driver is entered at $0201. The NMI of the RESTORE key goes through
; the cartridge's upper vector while the chip is written (Ultimax): that vector is $0200 in the save banks (build.py: save_bank),
; so the interrupt returns to the driver at once.
;
; The chip is written in Ultimax ($DE02 = $05): the chip at $8000 answers and there is no RAM under it. So this code and its
; mailbox lie in RAM below $1000, and it is back in 16 KB mode ($87) when it returns. The chip is written with the sequence of
; its data sheet (AA to 555, 55 to 2AA, then A0 for a byte, or 80, AA, 55 and 30 for a sector) and waited for with DQ7.
;
; The mailbox at $02F0, written by flash.c:
;   $02F0 op: 1 a byte, 2 a sector          $02F1 the chip's page: $80
;   $02F2 the bank                          $02F3, $02F4 the address in the bank, low and high (below $2000)
;   $02F5 the byte, or $FF for a sector     $02F6 the result: 0 done, 1 no response or timeout
;   $02F7, $02F8 the zero page pointer $FD/$FE, kept and given back; $02F9, $02FA the counters of the wait
; The address written is the pointer $FD/$FE with Y = 0.

	.text
	.globl flashdrv

flashdrv:
	lda $fd
	sta $02f7
	lda $fe
	sta $02f8
	lda $02f2
	sta $de00
	lda #$05
	sta $de02               ; Ultimax, with this save bank's NMI vector already selected
	ldy #0
	jsr unlock
	lda $02f0
	cmp #2
	beq sector
	lda #$a0
	jsr cmd555
	lda $02f4
	ldx $02f3
	jsr setp
	lda $02f5
	jsr wr
	jmp poll
sector:
	lda #$80
	jsr cmd555
	jsr unlock
	lda #0
	ldx #0
	jsr setp
	lda #$30
	jsr wr
	jmp poll

; AA to 555 and 55 to 2AA
unlock:
	lda #$05
	ldx #$55
	jsr setp
	lda #$aa
	jsr wr
	lda #$02
	ldx #$aa
	jsr setp
	lda #$55
	jsr wr
	rts

; A to 555
cmd555:
	pha
	lda #$05
	ldx #$55
	jsr setp
	pla
	jsr wr
	rts

; the pointer: page + A (high), X (low)
setp:
	clc
	adc $02f1
	sta $fe
	stx $fd
	rts

wr:
	sta ($fd),y
	rts

; DQ7 matches the requested value when done. A stable DQ6 with a mismatched DQ7
; means nothing is happening (including on a cartridge that ignores commands).
poll:
	lda $02f0
	cmp #2
	beq erase_wait
	lda #1
	sta $02f9
	lda #4                   ; four 256-iteration blocks for a byte (about 35 ms at most)
	bne blocks
erase_wait:
	lda #5                   ; the sector's published worst case is 8 s
	sta $02f9
round:
	lda #0
blocks:
	sta $02fa
outer:
	ldx #0
inner:
	lda ($fd),y
	eor $02f5
	and #$80
	beq done
	lda ($fd),y
	eor ($fd),y
	and #$40
	bne busy
	lda ($fd),y              ; a real operation may have finished between the reads
	eor $02f5
	and #$80
	beq done
	bne failed
busy:
	dex
	bne inner
	dec $02fa
	bne outer
	dec $02f9
	bne round
failed:	lda #$f0                ; reset the chip to array reads after a failed command
	jsr wr
	lda #1
	jmp result
done:
	lda #0
result:
	sta $02f6
	lda #$87
	sta $de02
	lda $02f7
	sta $fd
	lda $02f8
	sta $fe
	rts
