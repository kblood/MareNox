__rc0 = 0x02;
INCLUDE imag-regs.ld
MEMORY {
    zp : ORIGIN = 0xFD, LENGTH = 2
    overlay (rwx) : ORIGIN = 0x2800, LENGTH = 0x1E00
}
REGION_ALIAS("c_readonly", overlay)
REGION_ALIAS("c_writeable", overlay)
SECTIONS {
    .saveentry : { KEEP(*(.saveentry)) } > overlay
    .lowcode : { *(.lowcode) } > overlay
    INCLUDE c.ld
}
ASSERT(save_entry == 0x2800, "save overlay entry")
ASSERT(SIZEOF(.zp.data) + SIZEOF(.zp.bss) + SIZEOF(.zp) == 0, "save overlay must not allocate zero page")
OUTPUT_FORMAT { TRIM(overlay) }
