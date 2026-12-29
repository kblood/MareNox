/* The cartridge copies the game image to $0800-$BFFF at startup. The usual cartridge
   mapping hides $8000-$BFFF, so the low.s gates and interrupt must stay below $8000. */
__rc0 = 0x02;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = 0x22, LENGTH = 0xDF - 0x22      /* $E0-$FC: the music (music.ld) */
    two (rw) : ORIGIN = 0x0200, LENGTH = 0x0114   /* between the stack and the ways of the interrupt */
    three (rw) : ORIGIN = 0x0344, LENGTH = 0x00BC
    low (rw) : ORIGIN = 0x0600, LENGTH = 0x0200   /* $0400-$05FF: the music */
    ram (rw) : ORIGIN = 0x0800, LENGTH = 0xB800   /* main image and state, below $C000 */
    ai_state (rw) : ORIGIN = 0xC000, LENGTH = 0x0330 /* between ROMH and the C stack guard */
    high (rw) : ORIGIN = 0xE000, LENGTH = 0x1FF0
    cold (rwx) : ORIGIN = 0xE000, LENGTH = 0x1800  /* the start of a war (game.h, COLD), in the place of the ways, f_dir */
    late (rwx) : ORIGIN = 0xEC00, LENGTH = 0x0C00  /* behind the ways: what never runs at the start (LATE), copied there after it */
    musicx (rw) : ORIGIN = 0x04C0, LENGTH = 0x0040  /* $0400-$04BF is the player's (music.ld: 178 bytes, build.py checks): 64 more */
    lowx (rw) : ORIGIN = 0x0500, LENGTH = 0x0100    /* $0500-$05FF: the player keeps none of it; view.c's colour of each letter */
    threex (rw) : ORIGIN = 0x03E4, LENGTH = 0x001C  /* after .three (v_foot, v_mid), before the player: say_text's 24 letters */
    fields (r) : ORIGIN = 0x10000, LENGTH = 0x0200  /* host extraction only, outside TRIM(ram) */
    ai (rx) : ORIGIN = 0xA500, LENGTH = 0x1B00      /* ROMH in the scrolling bank, after the hand */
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
    .ai : AT(0x11000) { *(.ai .ai.*) } > ai
    .ai_state (NOLOAD) : {
        /* nox_start initializes each of these, including on a new war after loading the game. */
        *(.bss.u_kind .bss.u_tgt .bss.u_mode .bss.u_x .bss.u_y .bss.u_load .bss.u_job)
        *(.bss.b_kind .bss.b_left .bss.b_qn .bss.b_x .bss.b_y)
        __ai_state_end = .;
    } > ai_state
    .two (NOLOAD) : { *(.bss.v_rec .bss.v_base .bss.v_fire) } > two        /* the start clears these two */
    .three (NOLOAD) : { *(.bss.v_foot .bss.v_mid) } > three
    .low (NOLOAD) : { *(.low) *(.bss.g_ev .bss.v_on .bss.v_x .bss.v_y .bss.b_hp) } > low
    .musicx (NOLOAD) : { *(.bss.panel_start.buf) } > musicx    /* the start's buffer: cleared by nobody, filled before it is read */
    .lowx (NOLOAD) : { *(.bss.slot_col) } > lowx              /* view.c fills it with each picture it loads */
    .threex (NOLOAD) : { *(.bss.say_text.w .bss.dot_on .bss.dot_x .bss.dot_y .bss.line_price) } > threex  /* filled before each use; dot_* and line_price are set before they are read */
    .lowcode : { *(.lowcode) } > ram
    INCLUDE zp.ld
    INCLUDE text.ld
    INCLUDE rodata.ld
    INCLUDE data.ld
    /* State read directly by the AI must precede the ROMH window. It lies in the middle of the image, so the image holds its
       zeros (build.py checks), as the start clears only .bss. */
    .ai_ram (NOLOAD) : {
        __ai_ram_start = .;
        *(.bss.a_* .bss.plan_next.have .bss.g_tick .bss.g_side .bss.g_ai .bss.g_alarm .bss.g_alx .bss.g_aly)
        *(.bss.g_btop .bss.g_utop .bss.g_nb .bss.g_sand .bss.g_he4 .bss.c_unit .bss.c_bld)
        *(.bss.g_help .bss.g_hx .bss.g_hy .bss.g_used)
        *(.bss.b_chg)
        __ai_ram_end = .;
    } > ram
    .high_code : { *(.high_code) } > ram       /* NOX_HIGH: rules the AI never calls directly, in the RAM under the window */
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss .bss.* BSS COMMON)
        __bss_end = .;
    } > ram
    INCLUDE bss-symbols.ld
    INCLUDE noinit.ld
    .savefields : { __savefields_start = .; KEEP(*(.savefields.*)) } > fields
}
ASSERT(SIZEOF(.two) <= 0x100, "$0300 to $0313 is the hand's (hand.s)")
ASSERT(lowcode_end <= 0x8000, "low.s must be below the cartridge's window")
ASSERT(__ai_ram_end <= 0xA000, "AI data must be visible while ROMH is mapped")
ASSERT(ADDR(.cold) + SIZEOF(.cold) <= ADDR(.resume) || SIZEOF(.resume) == 0,
       "the start code must leave room for the resume code")
ASSERT(SIZEOF(.savefields) == 0 || (ADDR(.text) <= 0x1000 && ADDR(.text) + SIZEOF(.text) >= 0x4800),
       "the EasyAPI and save overlay windows must be game text")
ASSERT(SIZEOF(.savefields) == 0 || ADDR(.lowcode) + SIZEOF(.lowcode) <= 0x1000,
       "the interrupt and save overlay loader must be below the overlay")
__stack = 0xC400;
OUTPUT_FORMAT { TRIM(ram) }
