| The 512 KB screen. trackdisk loads the first 2048 bytes of the chip image into an
| arbitrary chip buffer. The plane and the told words follow those bytes in RAM.
        .section .chip.text.nomem,"ax"
        .globl  nomem_start
nomem_start:
        lea     0xDFF000,%a6
        move.w  #0x7FFF,%d0
        move.w  %d0,0x9A(%a6)
        move.w  %d0,0x96(%a6)
        clr.w   0x180(%a6)
        move.w  #0x0FFF,0x182(%a6)
        move.w  #0x1200,0x100(%a6)
        clr.w   0x102(%a6)
        clr.w   0x104(%a6)
        move.w  #0x2C81,0x8E(%a6)
        move.w  #0x2CC1,0x90(%a6)
        move.w  #0x0038,0x92(%a6)
        move.w  #0x00D0,0x94(%a6)
        clr.w   0x108(%a6)
        clr.w   0x10A(%a6)
        lea     nomem_start(%pc),%a4
        lea     2048(%a4),%a4           | plane
        move.l  %a4,%a0
        move.w  #10240/4-1,%d0
        moveq   #0,%d1
1:      move.l  %d1,(%a0)+
        dbra    %d0,1b
        lea     nomem_text(%pc),%a1
2:      move.w  (%a1)+,%d0              | row, byte column, glyph count
        bmi.s   4f
        move.w  (%a1)+,%d1
        move.w  (%a1)+,%d2
        mulu    #40,%d0
        move.l  %a4,%a2
        adda.w  %d0,%a2
        adda.w  %d1,%a2
        subq.w  #1,%d2
3:      move.l  %a2,%a3
        moveq   #7,%d3
5:      move.b  (%a1)+,(%a3)
        lea     40(%a3),%a3
        dbra    %d3,5b
        addq.l  #1,%a2
        dbra    %d2,3b
        bra.s   2b
4:      lea     copper(%pc),%a1
        move.l  %a4,%d0
        move.w  %d0,6(%a1)
        swap    %d0
        move.w  %d0,2(%a1)
        move.l  %a1,%d0
        move.w  %d0,0x82(%a6)
        swap    %d0
        move.w  %d0,0x80(%a6)
        move.w  #0x8380,0x96(%a6)
        move.w  #13,120(%a0)            | TELL_STATE: the message is ready
        moveq   #0,%d0                  | the eight TELL_MARK words, written at run time
6:      move.w  %d0,%d1
        mulu    #0x1B35,%d1
        eori.w  #0x4A7D,%d1
        move.w  %d1,(%a0)+
        addq.w  #1,%d0
        cmpi.w  #8,%d0
        bne.s   6b
7:      bra.s   7b

copper:
        .word   0x00E0, 0, 0x00E2, 0, 0xFFFF, 0xFFFE
