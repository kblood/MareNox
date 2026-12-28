/* The game's memory. The cartridge copies the image to $0800-$BFFF at the start and is looked into after that
   only for pictures, words and tunes: then it hides $8000-$BFFF for a moment, so low.s and
   what it keeps must lie below $8000. */
__rc0 = 0x02;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = 0x22, LENGTH = 0xDF - 0x22      /* $E0-$FC: the music (music.ld) */
    two (rw) : ORIGIN = 0x0200, LENGTH = 0x0114   /* between the stack and the ways of the interrupt */
    three (rw) : ORIGIN = 0x0344, LENGTH = 0x00BC
    low (rw) : ORIGIN = 0x0600, LENGTH = 0x0200   /* $0400-$05FF: the music */
    ram (rw) : ORIGIN = 0x0800, LENGTH = 0xBB40   /* to $C33F: the C stack has $C340-$C3FF (build.py STACK_BYTES) */
    high (rw) : ORIGIN = 0xE000, LENGTH = 0x1FF0
    cold (rwx) : ORIGIN = 0xE000, LENGTH = 0x1800  /* the start of a war (game.h, COLD), in the place of the ways, f_dir */
    late (rwx) : ORIGIN = 0xEC00, LENGTH = 0x0C00  /* behind the ways: what never runs at the start (LATE), copied there after it */
    fields (r) : ORIGIN = 0x10000, LENGTH = 0x0200  /* host extraction only, outside TRIM(ram) */
}
REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .high (NOLOAD) : {
        *(.bss.f_dir) . = 0xF800;
        *(.bss.m_amt .bss.s_fog .bss.s_sig)
        *(.bss.v_lift .bss.mids .bss.vb_stage)
    } > high
    .cold : { *(.cold .colddata) } > cold
    .resume 0xF000 : { *(.resume) } > cold
    .late : { *(.late .late.*) } > late
    .two (NOLOAD) : { *(.bss.v_rec .bss.v_base .bss.v_fire) } > two        /* the start clears these two */
    .three (NOLOAD) : { *(.bss.v_foot .bss.v_mid) } > three
    .low (NOLOAD) : { *(.low) *(.bss.g_ev .bss.v_on .bss.v_x .bss.v_y .bss.b_hp) } > low
    .lowcode : { *(.lowcode) } > ram
    INCLUDE c.ld
    .savefields : { __savefields_start = .; KEEP(*(.savefields.*)) } > fields
}
ASSERT(lowcode_end <= 0x8000, "low.s must be below the cartridge's window")
ASSERT(ADDR(.cold) + SIZEOF(.cold) <= ADDR(.resume) || SIZEOF(.resume) == 0,
       "the start code must leave room for the resume code")
ASSERT(SIZEOF(.savefields) == 0 || (ADDR(.text) <= 0x1000 && ADDR(.text) + SIZEOF(.text) >= 0x4800),
       "the EasyAPI and save overlay windows must be game text")
ASSERT(SIZEOF(.savefields) == 0 || ADDR(.lowcode) + SIZEOF(.lowcode) <= 0x1000,
       "the interrupt and save overlay loader must be below the overlay")
__stack = 0xC400;
OUTPUT_FORMAT { TRIM(ram) }
