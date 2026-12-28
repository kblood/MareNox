| The start of a program that the boot block has loaded at 0x40000: stack, bss cleared, then main.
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
2:      jsr     main
3:      bra.s   3b
