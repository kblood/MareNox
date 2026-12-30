; What must lie in memory that is always in sight (below $8000): looking into the cartridge, and the raster interrupt.
;
; $01: $35 is the game's own (memory everywhere, the chips at $D000). $37 shows the cartridge at $8000-$BFFF and the
; KERNAL above it: an interrupt that comes then goes through $FFFE of the KERNAL to $0314, with the registers saved as
; irq_hard saves them. $34 is memory everywhere: for writing under the chips.
;
; The picture: line 251 the frame (the map's letters and colours again, joystick, music), then the edge of the
; night if it crosses the map, then line 208 on the panel (its letters, black paper, its two shared colours).

.globl cart_get, under_put, irq_start, shift, leave, save_swap, save_swap_done
.globl frames, panel_seen, hand_x, hand_y, hand_want, hand_ev, down_x, down_y, up_x, up_y, hand_fire, hand_still
.globl hold, step, joy, hand_mode, bank_now
.globl new_ready, new_line, new_top_bg, new_top_mc, new_low_bg, new_low_mc, tune_bank, tune_start, sfx, spr_hi

MAP_D018 = $12                  ; screen $C400, letters $C800
PANEL_D018 = $14                ; screen $C400, letters $D000
FRAME_LINE = 251
PANEL_LINE = 208                ; two lines before the map ends
PANEL_GREY = 11
PANEL_RED = 10

.section .zp.bss.low,"aw",@nobits
from:	.fill 2
bank_now:	.fill 1
ev:	.fill 1
t:	.fill 1

.section .low,"aw",@nobits
frames:	.fill 1
panel_seen:	.fill 1
hand_x:	.fill 1
hand_y:	.fill 1
hand_want:	.fill 1
hand_ev:	.fill 1
down_x:	.fill 1
down_y:	.fill 1
up_x:	.fill 1
up_y:	.fill 1
hand_fire:	.fill 1
hand_still:	.fill 1
hold:	.fill 1
step:	.fill 1
joy:	.fill 1
hand_mode:	.fill 1
new_ready:	.fill 1
new_line:	.fill 1
new_top_bg:	.fill 1
new_top_mc:	.fill 1
new_low_bg:	.fill 1
new_low_mc:	.fill 1
n_line:	.fill 1
n_top_bg:	.fill 1
n_top_mc:	.fill 1
n_low_bg:	.fill 1
n_low_mc:	.fill 1
tune_bank:	.fill 1
tune_start:	.fill 1
sfx:	.fill 1
spr_hi:	.fill 1

.section .lowcode,"ax",@progbits

; void cart_get(void *to, u8 bank, u16 at, u8 n): __rc2/3, A, X/__rc4, __rc5. n is 1 to 128.
cart_get:
	stx from
	ldx __rc4
	stx from+1
	sta bank_now
	sta $de00
	lda #$37
	sta $01
	ldy __rc5
	dey
	tya
	lsr                     ; two bytes a turn: an even number of them, or one first
	bcs 1f
	lda (from),y
	sta (__rc2),y
	dey
	bmi 2f
1:	lda (from),y
	sta (__rc2),y
	dey
	lda (from),y
	sta (__rc2),y
	dey
	bpl 1b
2:	lda #$35
	sta $01
	rts

; void under_put(void *to, const void *from, u8 n): __rc2/3, __rc4/5, A. n is 1 to 128.
under_put:
	tay
	dey
	lda #$34
	sta $01
1:	lda (__rc4),y
	sta (__rc2),y
	dey
	bpl 1b
	lda #$35
	sta $01
	rts

; u8 save_swap(u8 command): overlay from bank 47 ROMH, then restore from bank 1 ROML.
save_swap:
	tax
	lda tune_bank
	pha
	txa
	pha
	lda #0
	sta tune_bank
	sta $d418
	ldx #47
	lda #$a0
	jsr save_copy
	pla
	jsr $2800
	pha
	ldx #1
	lda #$80
	jsr save_copy
	pla
	tay
	pla
	sta tune_bank
	lda #1
	sta tune_start
	tya
save_swap_done:
	rts

save_copy:
	stx bank_now
	stx $de00
	sta from+1
	lda #$28
	sta __rc3
	ldy #0
	sty from
	sty __rc2
	lda #$37
	sta $01
1:	lda (from),y
	sta (__rc2),y
	iny
	bne 1b
	inc from+1
	inc __rc3
	lda __rc3
	cmp #$48
	bne 1b
	lda #$35
	sta $01
	rts

; void shift(u8 where): the map a letter on; the routines lie in a bank of their own (build.py, scroll), which begins
; with a jump to each. where: 0 the cells go left, 3 right, 6 up, 9 down.
shift:
	sta 1f+1
	lda #BANK_SHIFT
	sta bank_now
	sta $de00
	lda #$37
	sta $01
1:	jsr $8000
	lda #$35
	sta $01
	rts

; The AI runs in ROMH; $36 leaves $8000-$9FFF in RAM. The IRQ sees the KERNAL vector as with $37
; and restores both the CPU port and bank_now. Calls back into the rules need the ordinary RAM map.
.globl ai_tick
ai_tick:
	tax                     ; the slot is in A; X keeps it while the caller's CPU port and bank are saved
	lda $01
	pha
	lda bank_now
	pha
	txa                     ; only A carries an argument
	ldx #BANK_SHIFT
	stx bank_now
	stx $de00
	ldx #$36
	stx $01
	jsr ai_tick_rom
	pla                     ; the cartridge bank the caller had
	sta bank_now
	sta $de00
	pla                     ; the CPU port the caller had, not a fixed $35
	sta $01
	rts

.macro ai_ram name
	.globl ai_ram_\name
ai_ram_\name:
	pha
	lda #$35
	sta $01
	pla
	jsr \name
	pha
	lda #$36
	sta $01
	pla
	rts
.endm

ai_ram nox_make
ai_ram nox_fire
ai_ram random8
ai_ram see_ever
ai_ram shaft_near
ai_ram clear_boulder
ai_ram unit_goto
ai_ram unit_send
ai_ram try_place
ai_ram airlift
ai_ram send_whisper

; the machine starts again, with what lies at $0334 (boot.s); below $1000, for only that memory stays in sight
leave:
	sei
	ldx #0
	stx $d01a
	stx $d418
	stx $d011
	stx $de00
	lda #$37
	sta $01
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
	lda #<irq_hard
	sta $fffe
	lda #>irq_hard
	sta $ffff
	lda #<irq_kernal
	sta $0314
	lda #>irq_kernal
	sta $0315
	lda #<nmi
	sta $fffa
	sta $0318
	lda #>nmi
	sta $fffb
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

irq_hard:
	pha
	txa
	pha
	tya
	pha
irq_kernal:
	lda $01
	pha
	lda #$35
	sta $01
	lda #1
	sta $d019
	ldx ev
	beq frame
	dex
	beq night

; ---- the panel: at the end of the map's last line
	dex                     ; 0, for the way that does not count it down
	lda #209
	cmp $d012
	bcc 3f                  ; late (a save's write holds the interrupts back): at once, not a picture from now
	lda #210
1:	cmp $d012
	bne 1b
	ldx #9                  ; to the right border of line 210; the next line is one where the VIC stops the program
2:	dex
	bne 2b
3:	ldy #PANEL_GREY
	lda #PANEL_D018
	stx $d021
	sta $d018
	sty $d022
	lda #PANEL_RED
	sta $d023
	lda #1
	sta panel_seen
	lda #0
	sta ev
	lda #FRAME_LINE
	sta $d012
	jmp out

; ---- the edge of the night: in the right border of the line before, for the sprites' memory is read there and after
night:
	ldx n_line
	dex
	dex
	cpx $d012
	bcc 3f                  ; late, as at the panel
	inx
	txa
1:	cmp $d012
	bne 1b
	ldx #8
2:	dex
	bne 2b
3:	ldx n_low_bg
	ldy n_low_mc
	stx $d021
	sty $d023
	lda #2
	sta ev
	lda #PANEL_LINE
	sta $d012
	jmp out

; ---- below the panel
frame:
	lda #MAP_D018
	sta $d018
	lda #0
	sta $d022
	lda new_ready
	beq 2f
	ldx #4
1:	lda new_line,x
	sta n_line,x
	dex
	bpl 1b
	lda #0
	sta new_ready
2:	lda n_top_bg
	sta $d021
	lda n_top_mc
	sta $d023
	ldx n_line
	beq 3f
	dex
	dex
	dex
	stx $d012
	lda #1
	bne 4f
3:	lda #PANEL_LINE
	sta $d012
	lda #2
4:	sta ev
	inc frames
	jsr hand
	jsr sound
out:
	pla
	sta $01
	pla
	tay
	pla
	tax
	pla
	rti

; ---------------------------------------------------------------- joystick, mouse, keys and the pointer
; The code lies in the cartridge (hand.s). While the chip is written the interrupts are off (flash.c), so it is there.
hand:	lda #BANK_SHIFT
	sta $de00
	lda #$37
	sta $01
	jsr hand_rom
	lda #$35
	sta $01
	lda bank_now
	sta $de00
	rts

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
	lda #$37
	sta $01
	lda #<tune
	ldx #>tune
	jsr music_start
1:	lda tune_bank
	beq 9f
	sta $de00
	lda #$37
	sta $01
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

; shot, boom, click, ready, no
s_time:	.byte 0, 6, 26, 3, 14, 10
s_high:	.byte 0, $30, $07, $50, $22, $05
s_ad:	.byte 0, $04, $0a, $01, $09, $07
s_form:	.byte 0, $81, $81, $11, $11, $41
lowcode_end:
.globl lowcode_end
