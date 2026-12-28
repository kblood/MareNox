| The test ROM starts with a 256 KB reset header accepted by the emulator.
| It uses chip RAM for its stack, globals, disk DMA and the disk's boot block.
        .section .test.reset,"ax"
        .globl  test_rom_reset
test_rom_reset:
        .long   0x11114EF9
        .long   reset
reset:  move.w  #0x2700,%sr
        bset    #0,0xBFE201             | CIA-A OVL is an output
        bclr    #0,0xBFE001             | low RAM no longer mirrors ROM
        lea     0x3F000,%sp
        lea     __data_rom,%a0
        lea     __data_start,%a1
        lea     __data_end,%a2
1:      cmpa.l  %a2,%a1
        bcc.s   2f
        move.l  (%a0)+,(%a1)+
        bra.s   1b
2:      lea     __bss_start,%a1
        lea     __bss_end,%a2
3:      cmpa.l  %a2,%a1
        bcc.s   4f
        clr.l   (%a1)+
        bra.s   3b
4:      jsr     test_rom_main
5:      bra.s   5b

        .text
        .globl  test_rom_enter
test_rom_enter:
        move.l  4(%sp),%a0
        move.l  8(%sp),%a1
        lea     exec,%a6
        jsr     12(%a0)                 | the boot code follows the DOS header
6:      bra.s   6b

| Exec offsets used by the 512 KB branch of the game boot block.
| The only allocation is the message buffer in the upper half of chip RAM.
        .section .test.exec,"ax"
vectors:
        moveq   #0,%d0                  | TypeOfMem -534: no slow expansion
        rts
        .org    vectors+78
        bra.w   do_io                   | DoIO -456
        .org    vectors+324
        rts                             | FreeMem -210
        .org    vectors+336
        cmpi.l  #0x40000,%d0            | AllocMem -198
        bhi.s   no_room
        move.l  #0x40000,%d0
        rts
no_room:
        moveq   #0,%d0
        rts
        .org    vectors+534
exec:
        nop
do_io:  move.l  %a1,-(%sp)
        jsr     test_rom_read
        addq.l  #4,%sp
        rts
