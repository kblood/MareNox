/* The game's memory. The cartridge copies the image to $0800-$BFFF at the start and is looked into after that
   only for pictures, words and tunes: then it hides $8000-$BFFF for a moment, so low.s and
   what it keeps must lie below $8000. */
__rc0 = 0x02;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = 0x22, LENGTH = 0xDF - 0x22      /* $E0-$FC: the music (music.ld) */
    low (rw) : ORIGIN = 0x0600, LENGTH = 0x0200   /* $0400-$05FF: the music */
    ram (rw) : ORIGIN = 0x0800, LENGTH = 0xB800
    high (rw) : ORIGIN = 0xE000, LENGTH = 0x1FF0
}
REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .high (NOLOAD) : { *(.bss.f_dir .bss.m_amt .bss.s_fog .bss.s_sig) } > high
    .low (NOLOAD) : { *(.low) } > low         /* what the interrupt uses: it may come while the cartridge is in sight */
    .lowcode : { *(.lowcode) } > ram
    INCLUDE c.ld
}
ASSERT(lowcode_end <= 0x8000, "low.s must be below the cartridge's window")
__stack = 0xC400;
OUTPUT_FORMAT { TRIM(ram) }
