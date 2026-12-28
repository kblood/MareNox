SECTIONS {
    .boot 0xE000 : { KEEP(*(.boot)) }
    .eapi 0xF800 : { KEEP(*(.eapi)) }
    .vectors 0xFFFA : { KEEP(*(.vectors)) }
}
ASSERT(copier_end - copier <= 256, "the copier is too long")
ASSERT(ADDR(.boot) + SIZEOF(.boot) <= ADDR(.eapi), "boot crosses the EasyAPI slot")
