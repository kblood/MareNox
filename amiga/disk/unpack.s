| The unpacker for the 68000: nox_unpack_src_asm, the same stream and the same results as unpack.c (nox_unpack_src), with the
| same refusals: it returns -1 before it writes outside dst (a copy from before the start, or past size) and before it reads
| outside the source (refill gives no more bytes). unpack.h has struct nox_src: p (4 bytes), left (4), refill (4).
|
| int nox_unpack_src_asm(struct nox_src *s, unsigned char *dst, unsigned long size)
|
| Registers while it runs: a2 = s, a4 = the next byte of dst, d2 = done, d3 = size, d4 = bytes left in this token,
| d5 = the distance. getb (below) is the only call: it keeps d2 to d5 and a2 to a4 (the C refill does too). Plain
| GNU as, m68000, as boot.s.

        .text
        .globl  nox_unpack_src_asm

nox_unpack_src_asm:
        movem.l %d2-%d5/%a2-%a4,-(%sp)  | 28 bytes: the arguments are then at 32, 36 and 40 (s, dst, size)
        move.l  32(%sp),%a2             | s
        move.l  36(%sp),%a4             | dst, the write pointer
        move.l  40(%sp),%d3             | size
        moveq   #0,%d2                  | done

loop:   cmp.l   %d3,%d2                 | done >= size: the stream is over (as in unpack.c)
        bcc     ok
        bsr     getb                    | the control byte
        tst.l   %d0
        bmi     fail
        move.l  %d0,%d4
        cmpi.l  #128,%d4
        bcc     copy

| a literal run: c + 1 bytes
        addq.l  #1,%d4
lit:    cmp.l   %d3,%d2                 | done >= size before a byte is written: refuse
        bcc     fail
        bsr     getb
        tst.l   %d0
        bmi     fail
        move.b  %d0,(%a4)+
        addq.l  #1,%d2
        subq.l  #1,%d4
        bne     lit
        bra     loop

| a copy: c - 125 bytes (3 to 130) from dist back; dist is two bytes, big endian, plus one
copy:   subi.l  #125,%d4
        bsr     getb
        tst.l   %d0
        bmi     fail
        move.l  %d0,%d5
        lsl.l   #8,%d5
        bsr     getb
        tst.l   %d0
        bmi     fail
        or.l    %d0,%d5
        addq.l  #1,%d5                  | d5 = dist, 1 to 65536
        cmp.l   %d2,%d5                 | dist > done: a copy from before the start
        bhi     fail
        move.l  %d2,%d0
        add.l   %d4,%d0                 | done + n > size: refuse
        cmp.l   %d3,%d0
        bhi     fail
        move.l  %a4,%a0
        suba.l  %d5,%a0                 | the source: dist bytes back (a byte at a time, as the C loop: it may overlap)
cpy:    move.b  (%a0)+,(%a4)+
        addq.l  #1,%d2
        subq.l  #1,%d4
        bne     cpy
        bra     loop

ok:     moveq   #0,%d0
        bra     out
fail:   moveq   #-1,%d0
out:    movem.l (%sp)+,%d2-%d5/%a2-%a4
        rts

| The next byte of the source into d0 (0 to 255), or -1 (in d0) when there is none. Uses d0, a1 and the C refill.
| struct nox_src: p at 0, left at 4, refill at 8.
getb:   tst.l   4(%a2)
        bne     fetch
        tst.l   8(%a2)                  | no refill set: as the C one, the stream is short (never a jump to 0)
        beq     nomore
        move.l  8(%a2),%a1              | refill(s): a C function, so it keeps d2 to d5 and a2 to a4 (movea: no flags)
        move.l  %a2,-(%sp)
        jsr     (%a1)
        addq.l  #4,%sp
        tst.l   %d0
        bne     nomore
        tst.l   4(%a2)                  | it must have given bytes
        beq     nomore
fetch:  move.l  (%a2),%a1
        moveq   #0,%d0
        move.b  (%a1)+,%d0
        move.l  %a1,(%a2)
        subq.l  #1,4(%a2)
        rts
nomore: moveq   #-1,%d0
        rts
