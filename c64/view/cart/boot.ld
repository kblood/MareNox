SECTIONS {
    .boot 0xE000 : { KEEP(*(.boot)) }
    .vectors 0xFFFA : { KEEP(*(.vectors)) }
}
