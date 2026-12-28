/* One bank of the cartridge for each tune: the player at $8000, the tune at $A000. What the player keeps lies at
   the same place for all of them. */
MEMORY {
    zp : ORIGIN = 0xE0, LENGTH = 0x1D
    vars (rw) : ORIGIN = 0x0400, LENGTH = 0x200
    rom : ORIGIN = 0x8000, LENGTH = 0x2000
}
SECTIONS {
    .zp (NOLOAD) : { *(.zp .zp.*) } > zp
    .vars (NOLOAD) : { *(.data .data.* .bss .bss.*) } > vars
    .text : { *(.text .text.* .rodata .rodata.*) } > rom
}
OUTPUT_FORMAT { TRIM(rom) }
