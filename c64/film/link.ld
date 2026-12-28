/* The film player's memory. The cartridge is in sight at $8000-$BFFF all the time: program and data end below $4000,
   and the picture lies from there on (VIC bank 1). */
__rc0 = 0x02;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = 0x22, LENGTH = 0xDF - 0x22      /* $E0-$FC: the music (../game/music.ld) */
    low (rw) : ORIGIN = 0x0600, LENGTH = 0x0200   /* $0400-$05FF: the music */
    ram (rw) : ORIGIN = 0x0800, LENGTH = 0x3600
}
REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .low (NOLOAD) : { *(.low) } > low
    .lowcode : { *(.lowcode) } > ram              /* `leave` must lie below $1000 */
    INCLUDE c.ld
}
ASSERT(lowcode_end <= 0x1000, "leave must be below $1000")
__stack = 0x4000;
OUTPUT_FORMAT { TRIM(ram) }
