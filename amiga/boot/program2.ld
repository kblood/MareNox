/* The program of a Mare Nox disk with two parts (make.py replaces CHIPB, CHIPLEN, SLOWB and SLOWLEN).
   chip: the chip memory's part, read from the disk and run from its base: the stub that says the machine needs one megabyte
   (nomem.s), then the data the custom chips read (the blitter's pictures and masks), then the chip bss (the screen, the copper,
   the sprite, the disk's raw track, the stub's plane, and the loader's directory, which only the CPU reads: it is here so the
   slow part keeps make.py's 12 KB floor). It is not in the image past the pictures.
   slow: the code, the constants and the data of the program, its bss and a stack of 8 KB; not read by the custom chips.
   The linker keeps each input section in the first statement that names it, so the chip statements come first. */
OUTPUT_ARCH(m68k)
ENTRY(_start)
MEMORY
{
  chip (rwx) : ORIGIN = CHIPB, LENGTH = CHIPLEN
  slow (rwx) : ORIGIN = SLOWB, LENGTH = SLOWLEN
}
SECTIONS
{
  .chip.text : { KEEP(*(.chip.text.nomem)) } > chip
  ASSERT(SIZEOF(.chip.text) <= 2048, "memory message must fit in four sectors")
  .chip.rodata : {
    *(.rodata.bld_planes) *(.rodata.unit_planes) *(.rodata.bld_masks) *(.rodata.unit_masks)
    *(.rodata.ground_planes) *(.rodata.ground_dim) *(.rodata.ground_mask)
    *(.rodata.zero16) *(.rodata.sel_mask) *(.rodata.frame_mask)
    *(.rodata.dot_mask) *(.rodata.fx_mask) *(.rodata.dither_mask) *(.rodata.wreck_mask)
    /* The war save codec and its workspace fit in chip RAM on both machines. */
    *war_save.o(.text .text.* .rodata .rodata.*)
    *core_save.o(.text .text.* .rodata .rodata.*)
    __sound_chip_start = .;
    *(.chip.sound)
    __sound_chip_end = .;
  } > chip
  __chip_image_end = .;
  .chip.bss (NOLOAD) : {
    . = ALIGN(4);
    __chip_bss_start = .;
    *(.bss.bld_planes) *(.bss.unit_planes) *(.bss.bld_masks) *(.bss.unit_masks)
    *(.bss.scr_bits) *(.bss.copper) *(.bss.pointer_data) *(.bss.raw_words) *(.bss.frame_dots) *(.bss.fr_mask) *(.bss.blank_sprite)
    *(.bss.dir_data) *(.chip.bss)
    . = ALIGN(4);
    __chip_bss_end = .;
  } > chip
  __chip_end = .;
  .text : {
    KEEP(*(.text.start))
    *(.text .text.*)
    __sound_cpu_start = .;
    *(.rodata.snd_phrases) *(.rodata.snd_songs) *(.rodata.snd_song_at)
    __sound_cpu_end = .;
    *(.rodata .rodata.*)
  } > slow
  .data : { *(.data .data.*) } > slow
  __slow_image_end = .;
  .bss (NOLOAD) : {
    . = ALIGN(4);
    __bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    __bss_end = .;
  } > slow
  . = ALIGN(4);
  . = . + 8K;
  . = ALIGN(4);
  _stack_top = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
