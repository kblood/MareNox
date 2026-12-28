; Reads of the cartridge and the interrupt flag, for flash.c. What runs here lies below $8000, as the cartridge is seen from
; $8000 to $BFFF while it copies ($01 = $37; $35 after, as low.s has it). $DE02 is 16 KB ($87) while the game runs.

.section .zp.flash,"aw",@nobits
from:	.fill 2

.section .bss.flash,"aw",@nobits
irq_was:	.fill 1         ; 4 when the interrupts were off before flash_irq_off

.section .text.flash_read,"ax",@progbits

; void flash_read(void *to, u8 bank, u16 at, u8 n): n bytes from the bank at $8000 or above, 1 to 255 of them.
; __rc2/3 to, A bank, X and __rc4 at, __rc5 n. The bank register is left at the bank read: who calls sets its own again.
.globl flash_read
flash_read:
	stx from
	ldx __rc4
	stx from+1
	sta $de00
	lda #$37
	sta $01
	ldy #0
	ldx __rc5
1:	lda (from),y
	sta (__rc2),y
	iny
	dex
	bne 1b
	lda #$35
	sta $01
	rts

; void flash_irq_off(void): the interrupts off; flash_irq_back gives them back as they were.
.section .lowcode,"ax",@progbits
.globl flash_irq_off, flash_irq_back
flash_irq_off:
	php
	pla
	and #4
	sta irq_was
	sei
	rts

flash_irq_back:
	lda irq_was
	bne 1f
	cli
1:	rts
