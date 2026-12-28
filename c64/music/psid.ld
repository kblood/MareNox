/* Link script for a PSID file: the payload loads at $1000 and starts with __psid_load (psid.s).
 * Zero page and the C64 sections are placed as in the other C64 builds; only the loaded bytes go into the PSID. */
__rc0 = 0x00;
INCLUDE imag-regs.ld
ASSERT(__rc31 == 0x001f, "Inconsistent zero page map.")

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram (rw) : ORIGIN = 0x1000, LENGTH = 0x8000
}

REGION_ALIAS("c_readonly", ram)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .psid.load : { KEEP(*(.psid.load)) } >c_readonly
    INCLUDE c.ld
}

__stack = 0x9F00;
