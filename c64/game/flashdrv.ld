/* The flash driver (flashdrv.s) runs at $0200, where the program keeps its picture tables: flash.c keeps them aside. */
ENTRY(flashdrv)
SECTIONS {
    . = 0x0200;
    .rti : { BYTE(0x40) }   /* an rti: the NMI and IRQ vectors of the save banks point here (build.py: save_bank) */
    .text : { *(.text .text.*) }
}
