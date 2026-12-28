"""Tests of the flash chips in m64.c on their own: python c64/test/flash_test.py

The two AM29F040 chips of an EasyFlash cartridge (8 sectors of 64 KB each): commands by the data sheet, bits that only go from 1
to 0, busy times read as DQ7 and DQ6, autoselect, the chip that answers in Ultimax, and power cuts in a byte or in an erase.
Nothing here starts a program: the bus is driven from Python (m64_write, m64_read) and time goes on by m64_wait."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from m64 import FLASH, M64  # noqa: E402

PROG_CYCLES = 20
SECTOR_CYCLES = 1_000_000
ROML, ROMH_16K, ROMH_ULTIMAX = 0x8000, 0xA000, 0xE000
MODE_16K, MODE_ULTIMAX = 7, 5                  # $DE02 & 7 as m64.c reads it


def blank():
    return bytes([0xFF]) * FLASH


def chip_offset(bank, off, high=False):
    """The index in rom[] of a byte of a chip: the bank's lower or upper 8 KB."""
    return bank * 16384 + (8192 if high else 0) + off


class Chips(unittest.TestCase):
    def setUp(self):
        self.m = M64(flash=blank())
        self.m.write(0xDE02, MODE_16K)

    def bank(self, b):
        self.m.write(0xDE00, b)

    def command(self, base, seq):
        for addr, value in seq:
            self.m.write(base + addr, value)

    def program(self, base, off, value):
        """Programs one byte; the caller waits for it (wait PROG_CYCLES) before the next command."""
        self.command(base, [(0x555, 0xAA), (0x2AA, 0x55), (0x555, 0xA0)])
        self.m.write(base + off, value)

    def erase_sector(self, base):
        self.command(base, [(0x555, 0xAA), (0x2AA, 0x55), (0x555, 0x80), (0x555, 0xAA), (0x2AA, 0x55)])
        self.m.write(base, 0x30)                # any address of the sector: its bank picks it

    def test_blank_chips_read_ff(self):
        self.bank(0)
        self.assertEqual(self.m.read(ROML), 0xFF)
        self.assertEqual(self.m.read(ROMH_16K + 0x1FFF), 0xFF)
        self.bank(63)
        self.assertEqual(self.m.read(ROML + 0x1234), 0xFF)

    def test_program_writes_bits_from_one_to_zero_only(self):
        self.bank(3)
        self.program(ROML, 0x100, 0xF0)
        self.m.wait(PROG_CYCLES)
        self.assertEqual(self.m.read(ROML + 0x100), 0xF0)
        self.program(ROML, 0x100, 0x0F)         # a second program cannot set the bits back to 1
        self.m.wait(PROG_CYCLES)
        self.assertEqual(self.m.read(ROML + 0x100), 0x00)
        self.assertEqual(self.m.programs, 2)

    def test_busy_reads_dq7_and_toggles_dq6(self):
        self.bank(0)
        self.program(ROML, 0x200, 0x5A)         # bit 7 is 0: DQ7 reads 1 while busy
        first, second = self.m.read(ROML + 0x200), self.m.read(ROML + 0x200)
        self.assertEqual(first & 0x80, 0x80)
        self.assertNotEqual(first & 0x40, second & 0x40, "DQ6 toggles on every read while busy")
        self.m.wait(PROG_CYCLES)
        self.assertEqual(self.m.read(ROML + 0x200), 0x5A)

    def test_sector_erase_frees_one_sector_only(self):
        for b, off, v in ((8, 0x100, 0x12), (15, 0x1FFF, 0x34), (16, 0x0, 0x56)):   # sector 1 (banks 8 to 15), sector 2
            self.bank(b)
            self.program(ROML, off, v)
            self.m.wait(PROG_CYCLES)            # a command sent while a byte is busy is ignored, as on the chip
        self.bank(8)
        self.erase_sector(ROML)
        self.assertEqual(self.m.read(ROML + 0x100) & 0x80, 0, "DQ7 is 0 while the sector is erased")
        self.m.wait(SECTOR_CYCLES)
        self.assertEqual(self.m.read(ROML + 0x100), 0xFF)
        self.bank(15)
        self.assertEqual(self.m.read(ROML + 0x1FFF), 0xFF)
        self.bank(16)
        self.assertEqual(self.m.read(ROML), 0x56, "the next sector is kept")
        self.assertEqual(self.m.erases, 1)

    def test_autoselect_and_reset(self):
        self.bank(0)
        self.program(ROML, 0x300, 0x99)
        self.m.wait(PROG_CYCLES)
        self.command(ROML, [(0x555, 0xAA), (0x2AA, 0x55), (0x555, 0x90)])
        self.assertEqual(self.m.read(ROML), 0x01, "manufacturer AMD")
        self.assertEqual(self.m.read(ROML + 1), 0xA4, "device AM29F040")
        self.m.write(ROML, 0xF0)
        self.assertEqual(self.m.read(ROML + 0x300), 0x99, "back to reading the array")

    def test_ultimax_chip_at_e000_is_the_upper_half(self):
        self.bank(5)
        self.m.write(0xDE02, MODE_ULTIMAX)
        self.program(ROMH_ULTIMAX, 0x100, 0x77)
        self.m.wait(PROG_CYCLES)
        self.assertEqual(self.m.read(ROMH_ULTIMAX + 0x100), 0x77)
        self.assertEqual(self.m.flash[chip_offset(5, 0x100, high=True)], 0x77)
        self.assertEqual(self.m.flash[chip_offset(5, 0x100)], 0xFF, "the lower chip is not touched")
        self.m.write(0xDE02, MODE_16K)
        self.assertEqual(self.m.read(ROML + 0x100), 0xFF)

    def test_power_cut_in_a_byte_garbles_that_byte(self):
        self.bank(2)
        self.m.cut(0, 2)                        # the second byte programmed is cut
        self.program(ROML, 0x10, 0xA5)
        self.m.wait(PROG_CYCLES)
        self.program(ROML, 0x11, 0x3C)
        flash = self.m.flash
        self.assertEqual(flash[chip_offset(2, 0x10)], 0xA5)
        self.assertEqual(flash[chip_offset(2, 0x11)], 0xFF & (0x3C | 0x0F), "the byte is only part programmed")
        self.assertEqual(self.m.programs, 2)

    def test_power_cut_in_an_erase_keeps_the_second_half(self):
        self.bank(23)
        self.program(ROML, 0x1000, 0x3C)        # second half of sector 2 (banks 16 to 23)
        self.m.wait(PROG_CYCLES)
        self.bank(9)
        self.program(ROML, 0x10, 0x81)          # the first half of sector 1
        self.m.wait(PROG_CYCLES)
        self.bank(16)
        self.m.cut(1, 1)
        self.erase_sector(ROML)
        flash = self.m.flash
        self.assertEqual(flash[chip_offset(16, 0x10)], 0xFF, "first half erased")
        self.assertEqual(flash[chip_offset(23, 0x1000)], 0x3C, "second half kept: the erase was cut")
        self.assertEqual(flash[chip_offset(9, 0x10)], 0x81, "another sector is not touched")


if __name__ == "__main__":
    unittest.main(verbosity=2)
