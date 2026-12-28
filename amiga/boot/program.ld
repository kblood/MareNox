/* The program of a Mare Nox disk: linked to run at 0x40000 (the boot block loads it there). Its image is text, read-only
   data and initialised data; the bss and a stack of 16 KB follow in memory. make.py reads _stack_top and __bss_start. */
OUTPUT_ARCH(m68k)
ENTRY(_start)
PROGBASE = 0x40000;
SECTIONS
{
  . = PROGBASE;
  .text : {
    KEEP(*(.text.start))
    *(.text .text.*)
    *(.rodata .rodata.*)
  }
  .chip.sound : { *(.chip.sound) }
  .data : { *(.data .data.*) }
  . = ALIGN(4);
  __bss_start = .;
  .bss : { *(.bss .bss.* COMMON) }
  . = ALIGN(4);
  __bss_end = .;
  . = . + 16K;
  . = ALIGN(4);
  _stack_top = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
