| The boot block of the Mare Nox disk: 1024 bytes, made into a bootable block by make.py (checksum, the table).
| Kickstart runs it with A1 = the IORequest of trackdisk.device (its io_Data holds these bytes) and A6 = exec.
| One disk for both machines: the block looks at the chip set (DENISEID: $F8 in the low byte on AGA, the A1200's Lisa),
| takes that machine's entry of the table at the end of the block, reserves the memory at the entry's base, reads the
| program from the disk with trackdisk (CMD_READ), and jumps to the base. The program never gives the machine back.
| Table entry (16 bytes, A500 first, A1200 second): disk offset of the program, its size on the disk, the memory it takes
| (image, bss and stack), and its base address. make.py fills the table and the checksum.
        .text
        .globl  bootblock
bootblock:
        .ascii  "DOS"
        .byte   0
        .long   0                       | checksum: make.py
        .long   880                     | root block: not used
        move.l  %a1,%a5                 | the IORequest
        lea     table(%pc),%a2          | the A500's entry
        move.w  0xdff07c,%d1            | DENISEID: $FFFF on OCS, $FFFC on ECS, $00F8 on AGA
        andi.w  #0xFF,%d1
        cmpi.w  #0xF8,%d1
        bne.s   1f
        lea     16(%a2),%a2             | the A1200's entry
1:      move.l  8(%a2),%d0              | the bytes of memory the program takes
        move.l  12(%a2),%a3             | the base (kept: exec keeps A2 to A6 for us)
        move.l  %a3,%a1
        jsr     -204(%a6)               | AllocAbs(d0, a1)
        tst.l   %d0
        beq.s   fail
        move.w  #2,28(%a5)              | io_Command = CMD_READ
        move.l  %a3,40(%a5)             | io_Data = the base
        move.l  4(%a2),36(%a5)          | io_Length: the program's bytes on the disk
        move.l  0(%a2),44(%a5)          | io_Offset: where the program starts on the disk
        move.l  %a5,%a1
        jsr     -456(%a6)               | DoIO(a1)
        tst.b   31(%a5)                 | io_Error
        bne.s   fail
        jmp     (%a3)
fail:
        moveq   #0,%d0
        rts
        .org    992
table:
        .long   0, 0, 0, 0              | the A500's entry: make.py
        .long   0, 0, 0, 0              | the A1200's entry: make.py
