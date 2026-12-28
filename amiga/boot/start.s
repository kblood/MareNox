| The start of a program that the boot block has loaded: stack, bss cleared (the slow part's and the chip part's), then main.
| main is not expected to return; if it does, the program stops here.
        .section .text.start,"ax"
        .globl  _start
_start:
        lea     _stack_top,%sp
        lea     __bss_start,%a0
        lea     __bss_end,%a1
        moveq   #0,%d0
1:      cmpa.l  %a1,%a0
        bcc.s   2f
        move.l  %d0,(%a0)+
        bra.s   1b
2:      lea     __chip_bss_start,%a0
        lea     __chip_bss_end,%a1
3:      cmpa.l  %a1,%a0
        bcc.s   4f
        move.l  %d0,(%a0)+
        bra.s   3b
4:      jsr     main
5:      bra.s   5b
