/* The test ROM occupies the 256 KB at the top of the A500 address space. */
OUTPUT_ARCH(m68k)
ENTRY(test_rom_reset)
MEMORY
{
  rom (rx) : ORIGIN = 0xFC0000, LENGTH = 256K
  ram (rw) : ORIGIN = 0x001000, LENGTH = 128K
}
SECTIONS
{
  .text : {
    KEEP(*(.test.reset))
    *(.text .text.* .test.exec)
    *(.rodata .rodata.*)
    . = ALIGN(4);
  } > rom
  .data : {
    __data_start = .;
    *(.data .data.*)
    . = ALIGN(4);
    __data_end = .;
  } > ram AT> rom
  __data_rom = LOADADDR(.data);
  .bss (NOLOAD) : {
    . = ALIGN(4);
    __bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    __bss_end = .;
  } > ram
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
