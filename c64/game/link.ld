/* The game's memory. The cartridge copies the image to $0800-$BFFF at the start and is looked into after that
   only for pictures, words and tunes: then it hides $8000-$BFFF for a moment, so low.s and
   what it keeps must lie below $8000. */
__rc0 = 0x02;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = 0x22, LENGTH = 0xDF - 0x22      /* $E0-$FC: the music (music.ld) */
    two (rw) : ORIGIN = 0x0200, LENGTH = 0x0114   /* between the stack and the ways of the interrupt */
    three (rw) : ORIGIN = 0x0344, LENGTH = 0x00BC
    low (rw) : ORIGIN = 0x0600, LENGTH = 0x0200   /* $0400-$05FF: the music */
    ram (rw) : ORIGIN = 0x0800, LENGTH = 0xBB40   /* to $C33F: the C stack has $C340-$C3FF (build.py STACK_BYTES) */
    high (rw) : ORIGIN = 0xE000, LENGTH = 0x1FF0
    cold (rwx) : ORIGIN = 0xE000, LENGTH = 0x1800  /* the start of a war (game.h, COLD), in the place of the ways, f_dir */
    late (rwx) : ORIGIN = 0xEC00, LENGTH = 0x0C00  /* behind the ways: what never runs at the start (LATE), copied there after it */
}
REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .high (NOLOAD) : { *(.bss.f_dir) . = 0xF800; *(.bss.m_amt .bss.s_fog .bss.s_sig) } > high
    .cold : { *(.cold .colddata) } > cold
    .late : { *(.late .late.*) } > late
    .two (NOLOAD) : { *(.bss.v_rec .bss.v_base .bss.v_fire) } > two        /* the start clears these two */
    .three (NOLOAD) : { *(.bss.v_foot .bss.v_mid) } > three
    .low (NOLOAD) : { *(.low) } > low         /* what the interrupt uses: it may come while the cartridge is in sight */
    .lowcode : { *(.lowcode) } > ram
    INCLUDE c.ld
}
ASSERT(lowcode_end <= 0x8000, "low.s must be below the cartridge's window")
__stack = 0xC400;
OUTPUT_FORMAT { TRIM(ram) }
