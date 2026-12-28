/* The flash driver (flashdrv.s) runs at $0200, where the program keeps its picture tables: flash.c keeps them aside. */
ENTRY(flashdrv)
SECTIONS {
    . = 0x0200;
    .text : { *(.text .text.*) }
}
