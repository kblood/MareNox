| The boot block reads the program through trackdisk before taking over the machine.
| The table has two entries per memory layout, each six longs: disk offset, disk size, RAM size, final address, the address the
| packed bytes are read to, and the address where the unpacked bytes end (0: the part is not packed). The second entry is
| empty on test disks that have only one part. After the entries: the disk offset of the memory message (nomem.s, not packed).
        .text
        .globl  bootblock
bootblock:
        .ascii  "DOS"
        .byte   0
        .long   0                       | checksum: make.py
        .long   880                     | root block: not used
        movem.l %d2-%d7/%a2-%a5,-(%sp)
        move.l  %a1,%a5                 | trackdisk IORequest
        lea     table(%pc),%a2
        move.w  0xdff07c,%d1
        andi.w  #0xFF,%d1
        cmpi.w  #0xF8,%d1               | DENISEID on AGA
        bne.s   ocs
        lea     48(%a2),%a2
        bra.s   allocate
ocs:    tst.l   28(%a2)
        beq.s   allocate                | a test disk with no second part
        move.l  #0xC10000,%a1
        jsr     -534(%a6)               | TypeOfMem(a1)
        tst.l   %d0
        beq     nomem
        move.l  #0xC70000,%a1           | not the last 6 KB: Kickstart 1.3 keeps its own stack there, outside the list
        jsr     -534(%a6)
        tst.l   %d0
        beq     nomem
allocate:
        move.l  8(%a2),%d5              | allocation for chip image, BSS and slow staging
        move.l  12(%a2),%a3
        move.l  %a3,%a1
        move.l  %d5,%d0
        jsr     -204(%a6)               | AllocAbs(d0, a1)
        tst.l   %d0
        bne.s   allocated
        cmpa.l  #0x100000,%a3            | the regular AGA region is unavailable
        bne     fail
        lea     48(%a2),%a2             | try the 1 MB AGA layout if this disk has one
        tst.l   (%a2)
        bne.s   allocate
        bra     fail
allocated:
        move.l  16(%a2),%a0
        move.l  4(%a2),%d0
        move.l  (%a2),%d1
        bsr     read
        bne     release
        tst.l   28(%a2)
        beq.s   go                      | the one-part test programs start in chip RAM
        movem.l 12(%a2),%a0-%a1/%a4     | final address, packed bytes, end
        move.l  %a6,%d6
        lea     1f(%pc),%a6
        bra.s   unpack
1:      move.l  %d6,%a6
        move.l  40(%a2),%a0             | behind the chip part (over its future BSS), or behind the CPU part's own end
        move.l  28(%a2),%d0
        move.l  24(%a2),%d1
        bsr     read
        bne   release
        cmpa.l  #0x100000,%a3
        beq.s   caches
        cmpa.l  #0x50000,%a3             | the same caches on the 1 MB AGA layout
        beq.s   caches
        cmpi.w  #37,20(%a6)              | the OCS layout: a 68020 or 68030 accelerator may have caches. CacheControl is in
        blt.s   takeover                 | exec 37 and later (lib_Version at 20); Kickstart 1.3 (exec 34) has no such call
caches: moveq   #0,%d0
        moveq   #-1,%d1
        jsr     -648(%a6)               | CacheControl: turn off the caches (the floppy's DMA reads what the CPU wrote)
takeover:
        jsr     -120(%a6)               | Disable: there are no more ROM calls
        jsr     -150(%a6)               | SuperState: the game installs its own interrupt vector
        move.w  #0x7FFF,0xdff09a
        move.w  #0x7FFF,0xdff096
        move.l  36(%a2),%a3
        movem.l 36(%a2),%a0-%a1/%a4
        lea     go(%pc),%a6             | no stack from here: Kickstart 1.3 has it in the memory the program is unpacked to
        bra.s   unpack
go:     jmp     (%a3)

| Unpack a1 to a0 until a0 reaches a4 (the stream of disk/lz.py; make.py checks that it is whole, and that a stream read
| to the end of its own target is never overtaken). Uses d0, d1, d3, a0, a1 and a4,
| and no stack; it goes back to a6.
unpack: move.l  %a4,%d3
1:      cmp.l   %a0,%d3
        beq.s   4f
        moveq   #0,%d0
        move.b  (%a1)+,%d0
        bmi.s   3f
2:      move.b  (%a1)+,(%a0)+           | d0 + 1 bytes as they are
        dbra    %d0,2b
        bra.s   1b
3:      subi.w  #126,%d0                | a copy of c - 125 bytes from d1 + 1 bytes back
        moveq   #0,%d1
        move.b  (%a1)+,%d1
        lsl.w   #8,%d1
        move.b  (%a1)+,%d1
        move.l  %a0,%a4
        suba.l  %d1,%a4
        subq.l  #1,%a4
5:      move.b  (%a4)+,(%a0)+
        dbra    %d0,5b
        bra.s   1b
4:      jmp     (%a6)

| The 512 KB machine only needs the message code and its screen.
nomem:  move.l  #13312,%d5
        move.l  %d5,%d0
        moveq   #2,%d1                  | MEMF_CHIP
        jsr     -198(%a6)               | AllocMem(d0, d1)
        tst.l   %d0
        beq.s   fail
        move.l  %d0,%a3
        move.l  %a3,%a0
        move.l  #2048,%d0
        move.l  message(%pc),%d1
        bsr.s   read
        beq.s   go
release:
        move.l  %a3,%a1
        move.l  %d5,%d0
        jsr     -210(%a6)               | FreeMem(d0, a1)
fail:   movem.l (%sp)+,%d2-%d7/%a2-%a5
        moveq   #0,%d0
        rts

| Read d0 bytes at disk offset d1 into a0. The flags report io_Error.
read:   move.w  #2,28(%a5)              | CMD_READ
        move.l  %a0,40(%a5)
        move.l  %d0,36(%a5)
        move.l  %d1,44(%a5)
        move.l  %a5,%a1
        jsr     -456(%a6)               | DoIO(a1)
        tst.b   31(%a5)
        rts
        .org    856
table:
        .long   0, 0, 0, 0, 0, 0        | A500 chip
        .long   0, 0, 0, 0, 0, 0        | A500 slow
        .long   0, 0, 0, 0, 0, 0        | A1200 chip
        .long   0, 0, 0, 0, 0, 0        | A1200 CPU-only
        .long   0, 0, 0, 0, 0, 0        | 1 MB AGA chip
        .long   0, 0, 0, 0, 0, 0        | 1 MB AGA CPU-only
message:
        .long   0                       | the memory message
        .org    1024
