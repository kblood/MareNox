; The end of the low code of the test firmware (link.ld checks that it lies below $8000), as low.s ends the game's.
.section .lowcode,"ax",@progbits
.globl store_nmi
store_nmi:
	rti
.globl lowcode_end
lowcode_end:
