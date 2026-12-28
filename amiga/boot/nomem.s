| The screen for an Amiga with no slow memory (512 KB of chip memory and nothing else): the boot block runs this from the
| chip part (its first bytes, nomem_start) when the slow part cannot be had. It shows the message of nomem_text (made by
| make.py from the story's font, in English and Danish) on one plane of 320 x 256, then it stops. No operating system:
| the custom chips are written directly, as the program does; the interrupts and the DMA are off first.
| A line of nomem_text: a word the row, a word the byte column, a word the number of glyphs (-1 ends the text), then each
| glyph: 8 bytes, a byte a row, bit 7 the left dot of the 8-dot cell.
        .section .chip.text.nomem,"ax"
        .globl  nomem_start
nomem_start:
        lea     0xDFF000,%a6            | the custom chips
        move.w  #0x7FFF,%d0
        move.w  %d0,0x9A(%a6)           | INTENA: all off
        move.w  %d0,0x96(%a6)           | DMACON: all off
        move.w  #0x0000,0x180(%a6)      | COLOR00: black
        move.w  #0x0FFF,0x182(%a6)      | COLOR01: white
        move.w  #0x1200,0x100(%a6)      | BPLCON0: one plane, colour
        clr.w   0x102(%a6)              | BPLCON1
        clr.w   0x104(%a6)              | BPLCON2
        move.w  #0x2C81,0x8E(%a6)       | DIWSTRT: as the program's screen
        move.w  #0x2CC1,0x90(%a6)       | DIWSTOP
        move.w  #0x0038,0x92(%a6)       | DDFSTRT
        move.w  #0x00D0,0x94(%a6)       | DDFSTOP
        clr.w   0x108(%a6)              | BPL1MOD
        clr.w   0x10A(%a6)              | BPL2MOD
        lea     nomem_plane,%a0
        move.l  %a0,%d0
        swap    %d0
        move.w  %d0,0xE0(%a6)           | BPL1PTH
        swap    %d0
        move.w  %d0,0xE2(%a6)           | BPL1PTL
        move.w  #0x8300,0x96(%a6)       | DMACON: set DMA on and the bitplanes
        | clear the plane: 10240 bytes
        move.w  #10240/4-1,%d0
        moveq   #0,%d1
1:      move.l  %d1,(%a0)+
        dbra    %d0,1b
        lea     nomem_plane,%a0
        lea     nomem_text,%a1
2:      move.w  (%a1)+,%d0              | the row
        bmi.s   4f                      | -1: the end
        move.w  (%a1)+,%d1              | the byte column
        move.w  (%a1)+,%d2              | the glyphs
        mulu    #40,%d0                 | a row of the plane is 40 bytes
        move.l  %a0,%a2
        adda.w  %d0,%a2
        adda.w  %d1,%a2
        subq.w  #1,%d2
3:      move.l  %a2,%a3
        moveq   #7,%d3
5:      move.b  (%a1)+,(%a3)
        lea     40(%a3),%a3
        dbra    %d3,5b
        addq.l  #1,%a2                  | the next cell, one byte to the right
        dbra    %d2,3b
        bra.s   2b
4:      bra.s   4b                      | the message stays on the screen
        .section .chip.bss,"aw",@nobits
        .align  2
nomem_plane:
        .skip   10240
