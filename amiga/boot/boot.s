| The boot block reads the program through trackdisk before taking over the machine.
| The table has two entries per machine: disk offset, disk size, RAM size, final address.
| The second entry is empty on test disks that have only one part.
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
        lea     32(%a2),%a2
        bra.s   allocate
ocs:    tst.l   20(%a2)
        beq.s   allocate                | a test disk with no second part
        move.l  #0xC10000,%a1
        jsr     -534(%a6)               | TypeOfMem(a1)
        tst.l   %d0
        beq     nomem
        move.l  #0xC7F000,%a1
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
        beq     fail
        move.l  %a3,%a0
        move.l  4(%a2),%d0
        move.l  (%a2),%d1
        bsr     read
        bne     release
        move.l  20(%a2),%d4
        beq.s   go                      | the one-part test programs start in chip RAM
        move.l  %a3,%a4
        adda.l  4(%a2),%a4              | stage after the chip image, over its future BSS
        move.l  %a4,%a0
        move.l  %d4,%d0
        move.l  16(%a2),%d1
        bsr     read
        bne.s   release
        cmpa.l  #0x100000,%a3
        bne.s   takeover
        moveq   #0,%d0
        moveq   #-1,%d1
        jsr     -648(%a6)               | CacheControl: turn off caches on the A1200
takeover:
        jsr     -120(%a6)               | Disable: there are no more ROM calls
        jsr     -150(%a6)               | SuperState: the game installs its own interrupt vector
        move.w  #0x7FFF,0xdff09a
        move.w  #0x7FFF,0xdff096
        move.l  28(%a2),%a3
        move.l  %a3,%a0
        adda.l  %d4,%a4
        adda.l  %d4,%a0
        lsr.l   #2,%d4
copy:   move.l  -(%a4),-(%a0)           | the A1200 staging area may overlap its higher destination
        subq.l  #1,%d4
        bne.s   copy
go:     jmp     (%a3)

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
        move.l  (%a2),%d1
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
        .org    960
table:
        .long   0, 0, 0, 0              | A500 chip
        .long   0, 0, 0, 0              | A500 slow
        .long   0, 0, 0, 0              | A1200 chip
        .long   0, 0, 0, 0              | A1200 CPU-only
