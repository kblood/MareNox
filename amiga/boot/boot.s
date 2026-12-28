| The boot block of a Mare Nox disk: 1024 bytes, made into a bootable block by make.py (checksum, sizes).
| Kickstart runs it with A1 = the IORequest of trackdisk.device (its io_Data holds these bytes) and A6 = exec.
| It takes the program that follows the boot block from the disk into memory at 0x40000 (AllocAbs there,
| so the operating system must not have used that place), and jumps to it. The program never gives the
| machine back. Nothing here depends on the machine: it works from a 512 KB A500 with Kickstart 1.3 and on an A1200.
        .text
        .globl  bootblock
bootblock:
        .ascii  "DOS"
        .byte   0
        .long   0                       | checksum: make.py
        .long   880                     | root block: not used
        move.l  %a1,%a5                 | the IORequest
        move.l  bootmem(%pc),%d0        | the bytes of memory the program takes
        move.l  #0x40000,%a1
        jsr     -204(%a6)               | AllocAbs(d0, a1)
        tst.l   %d0
        beq.s   fail
        move.w  #2,28(%a5)              | io_Command = CMD_READ
        move.l  #0x40000,40(%a5)        | io_Data
        move.l  bootfile(%pc),36(%a5)   | io_Length: the program's bytes on the disk
        move.l  #1024,44(%a5)           | io_Offset: right after the boot block
        move.l  %a5,%a1
        jsr     -456(%a6)               | DoIO(a1)
        tst.b   31(%a5)                 | io_Error
        bne.s   fail
        jmp     0x40000
fail:
        moveq   #0,%d0
        rts
        .org    1016
bootfile:
        .long   0                       | make.py: bytes of the program on the disk, a multiple of 512
bootmem:
        .long   0                       | make.py: bytes the program takes: image, bss and stack
