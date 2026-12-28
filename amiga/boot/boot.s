| The boot block of the Mare Nox disk: 1024 bytes, made into a bootable block by make.py (checksum, the table).
| Kickstart runs it with A1 = the IORequest of trackdisk.device (its io_Data holds these bytes) and A6 = exec.
| One disk for both machines: the block looks at the chip set (DENISEID: $F8 in the low byte on AGA, the A1200's Lisa),
| takes that machine's entries of the table at the end of the block, reserves the memory, reads the parts from the disk
| with trackdisk (CMD_READ), and jumps to the program.
|
| A program has a chip part (the chip memory: planes, copper, the disk's raw track, the blitter's tiles and units) and an
| optional slow part (code, constants, bss; the A500's slow memory, or a place in chip memory on the A1200). A program
| with no slow part (the bench, the view, the loader) is the chip part alone, and it runs from its base.
| If the slow part cannot be had (an A500 with 512 KB only), the chip part is read alone and runs from its base: it is
| the message nomem_start (boot/nomem.s), which says that the machine needs one megabyte.
|
| Table entry (16 bytes): disk offset of the part, its size on the disk (0: no part), the memory it takes (image and bss),
| and its base address. Four entries: the A500's chip part, the A500's slow part, the A1200's chip part, the A1200's slow part.
| make.py fills the table and the checksum.
        .text
        .globl  bootblock
bootblock:
        .ascii  "DOS"
        .byte   0
        .long   0                       | checksum: make.py
        .long   880                     | root block: not used
        move.l  %a1,%a5                 | the IORequest
        lea     table(%pc),%a2          | the A500's chip part
        move.w  0xdff07c,%d1            | DENISEID: $FFFF on OCS, $FFFC on ECS, $00F8 on AGA
        andi.w  #0xFF,%d1
        cmpi.w  #0xF8,%d1
        bne.s   1f
        lea     32(%a2),%a2             | the A1200's chip part
1:      move.l  8(%a2),%d0              | the chip part: the memory it takes
        move.l  12(%a2),%a3             | its base (kept: the jump goes there, exec keeps A2 to A6 for us)
        move.l  %a3,%a1
        jsr     -204(%a6)               | AllocAbs(d0, a1)
        tst.l   %d0
        beq.s   fail
        moveq   #0,%d4                  | d4: 1 when the slow part is read and run
        tst.l   20(%a2)                 | the slow part's size on the disk (0: none)
        beq.s   2f
        move.l  24(%a2),%d0             | the slow part: the memory it takes
        move.l  28(%a2),%a1             | its base
        jsr     -204(%a6)               | AllocAbs(d0, a1)
        tst.l   %d0
        beq.s   2f                      | no slow memory: the chip part alone (the message)
        moveq   #1,%d4
2:      bsr.s   read                    | the chip part
        bne.s   fail
        tst.l   %d4
        beq.s   go
        lea     16(%a2),%a2             | the slow part
        bsr.s   read
        bne.s   fail
        move.l  12(%a2),%a0
        jmp     (%a0)
go:     jmp     (%a3)
fail:   moveq   #0,%d0
        rts
| read: the part at a2 (disk offset 0, size 4, base 12), by trackdisk; the flags are those of the tst.b: 0 when all is well
read:   move.w  #2,28(%a5)              | io_Command = CMD_READ
        move.l  12(%a2),40(%a5)         | io_Data = the base
        move.l  4(%a2),36(%a5)          | io_Length: the part's bytes on the disk
        move.l  0(%a2),44(%a5)          | io_Offset: where the part starts on the disk
        move.l  %a5,%a1
        jsr     -456(%a6)               | DoIO(a1)
        tst.b   31(%a5)                 | io_Error
        rts
        .org    960
table:
        .long   0, 0, 0, 0              | the A500's chip part: make.py
        .long   0, 0, 0, 0              | the A500's slow part: make.py
        .long   0, 0, 0, 0              | the A1200's chip part: make.py
        .long   0, 0, 0, 0              | the A1200's slow part: make.py
