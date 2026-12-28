SECTIONS {
    .boot 0xE000 : { KEEP(*(.boot)) }
    .vectors 0xFFFA : { KEEP(*(.vectors)) }
}
ASSERT(copier_end - copier <= 256, "the copier is too long")
