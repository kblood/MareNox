| The boot block has entered supervisor state and masked the custom interrupts.
        .text
        .globl  sfx_enable_irq
sfx_enable_irq:
        moveq   #0,%d0
        move.w  0xdff07c,%d1
        andi.w  #0xff,%d1
        cmpi.w  #0xf8,%d1
        bne.s   1f                     | the stock A500 has a fixed vector table
        .word   0x4e7a,0x0801          | movec VBR,d0 (A1200)
1:      move.l  %d0,%a0
        lea     sfx_irq,%a1
        move.l  %a1,0x6c(%a0)          | level 3 autovector
        move.w  #0x7fff,0xdff09c       | discard pending interrupts
        move.w  #0xc020,0xdff09a       | master and vertical blank only
        move.w  #0x2000,%sr
        rts

sfx_irq:
        move.w  #0x0020,0xdff09c
        move.w  #0x0020,0xdff09c
        movem.l %d0-%d1/%a0-%a1,-(%sp)
        jsr     sfx_vblank
        movem.l (%sp)+,%d0-%d1/%a0-%a1
        rte
