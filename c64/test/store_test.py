"""Tests of the records in the save sectors (c64/game/store.c) on the small C64 with its flash chips: python c64/test/store_test.py

The firmware (store_test.c, built by store_cart.py) runs what a mailbox asks. Power cuts: the flash bytes are kept, the
machine starts again from them (M64(flash=...)), as a power cycle does. Records in a sector that is full are written into
the flash bytes directly (the same bytes a save would leave), so that the erase tests need no 64 000 programmed bytes first."""
import random
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import store_cart  # noqa: E402
from m64 import M64, banks_of  # noqa: E402

CRT, SYM = store_cart.make()
BOX, DATA = 0x0300, SYM["data"]
SAVE_BANK0 = 48
LIMIT = 4_000_000_000                   # cycles: a sector erase takes 1 million


def checksum(head_and_payload):
    total = 0
    for b in head_and_payload:
        total = (((total << 1) | (total >> 15)) + b) & 0xFFFF
    return 0xFFFE if total == 0xFFFF else total


def record(kind, seq, payload):
    head = bytes([kind, seq & 0xFF, seq >> 8, len(payload) & 0xFF, len(payload) >> 8])
    cs = checksum(head + payload)
    return head + payload + bytes([cs & 0xFF, cs >> 8])


def sector_index(s, off):
    """The index in the flash bytes of byte `off` of save sector s (0 or 1)."""
    return (SAVE_BANK0 + 8 * s + (off >> 13)) * 16384 + (off & 0x1FFF)


def put_into(flash, s, off, data):
    flash[sector_index(s, off):sector_index(s, off) + len(data)] = data


class Box:
    """The firmware on a machine: from a cartridge (first) or from the flash bytes of an earlier machine (a power cycle)."""

    def __init__(self, flash=None):
        self.m = M64(CRT, symbols=SYM) if flash is None else M64(symbols=SYM, flash=flash)
        self.wait(lambda: self.m.ram[BOX + 9] == 1)

    def wait(self, done):
        """Runs until done() or a power cut (3): returns the code of run."""
        spent = 0
        while not done():
            r = self.m.run(50_000)
            if r == 3:
                return 3
            spent += 50_000
            if spent > LIMIT:
                raise AssertionError("the firmware did not answer")
        return 0

    def put(self, kind, payload):
        """Save; returns 1 or 0 as store_put does, or 3 when the power was cut."""
        ram = self.m.ram
        for i, b in enumerate(payload):
            ram[DATA + i] = b
        ram[BOX + 1] = kind
        ram[BOX + 2], ram[BOX + 3] = len(payload) & 0xFF, len(payload) >> 8
        ram[BOX] = 1
        r = self.wait(lambda: ram[BOX] == 0)
        return 3 if r == 3 else ram[BOX + 6]

    def get(self, kind=1, most=1024):
        """Load: the newest whole record of kind, or None."""
        ram = self.m.ram
        ram[BOX + 1] = kind
        ram[BOX + 4], ram[BOX + 5] = most & 0xFF, most >> 8
        ram[BOX] = 2
        self.wait(lambda: ram[BOX] == 0)
        n = ram[BOX + 7] | ram[BOX + 8] << 8
        if n == 0xFFFF:
            return None
        return bytes(ram[DATA + i] for i in range(n))

    def flash(self):
        return self.m.flash


def fresh():
    """The flash as the cartridge has it: the firmware's banks, the rest erased."""
    return bytes(banks_of(CRT.read_bytes()))


def payloads(seed, n, count):
    rnd = random.Random(seed)
    return [bytes(rnd.randrange(256) for _ in range(n)) for _ in range(count)]


class Store(unittest.TestCase):
    def test_empty_cartridge_has_no_record(self):
        self.assertIsNone(Box(fresh()).get())

    def test_round_trip_of_several_sizes(self):
        box = Box(fresh())
        for n in (0, 1, 13, 40, 255, 256, 300, 1000):
            data = bytes((i * 7 + n) & 0xFF for i in range(n))
            self.assertEqual(box.put(1, data), 1)
            self.assertEqual(box.get(1), data, f"{n} bytes")

    def test_newest_whole_record_of_a_kind_wins(self):
        box = Box(fresh())
        self.assertEqual(box.put(1, b"first"), 1)
        self.assertEqual(box.put(1, b"second"), 1)
        self.assertEqual(box.put(2, b"other kind"), 1)
        self.assertEqual(box.get(1), b"second")
        self.assertEqual(box.get(2), b"other kind")

    def test_most_is_respected(self):
        box = Box(fresh())
        box.put(1, b"0123456789")
        self.assertIsNone(box.get(1, most=5), "a record longer than the place it is copied to is not given")

    def test_200_saves_in_a_row_without_an_erase(self):
        box = Box(fresh())
        for i, data in enumerate(payloads(1, 13, 200)):
            self.assertEqual(box.put(1, data), 1, f"save {i}")
            self.assertEqual(box.get(1), data, f"load after save {i}")
        self.assertEqual(box.m.erases, 0, "a sector takes 3 276 saves of this size (20 bytes each): none was full")

    def test_erase_only_when_a_sector_is_full(self):
        """Sector 0 full of 65 records of 1000 bytes; the 200 saves after it erase sector 1 (1), sector 0 (2), sector 1 (3),
        sector 0 (4): a sector holds 65 of them, and each erase is of the sector that is not the newest."""
        flash = bytearray(fresh())
        size = 7 + 1000
        datas = payloads(2, 1000, 65 + 200)
        for k in range(65):
            put_into(flash, 0, k * size, record(1, k + 1, datas[k]))
        box = Box(bytes(flash))
        for i in range(200):
            data = datas[65 + i]
            self.assertEqual(box.put(1, data), 1, f"save {i}")
            self.assertEqual(box.get(1), data, f"load after save {i}")
        self.assertEqual(box.m.erases, 4)

    def test_damaged_record_is_skipped(self):
        box = Box(fresh())
        box.put(1, b"A" * 40)
        box.put(1, b"B" * 40)
        second = 7 + 40                          # the second record begins after the first
        box.m.rom[sector_index(0, second + 5)] = 0x00   # its first payload byte is damaged
        self.assertEqual(box.get(1), b"A" * 40)

    def test_power_cut_at_every_50th_byte_of_a_write(self):
        old, new = b"A" * 40, b"B" * 300
        box = Box(fresh())
        self.assertEqual(box.put(1, old), 1)
        flash = box.flash()
        probe = Box(flash)
        before = probe.m.programs
        self.assertEqual(probe.put(1, new), 1)
        total = probe.m.programs - before        # bytes programmed by a whole save
        cuts = list(range(1, total, 50)) + [total]
        for k in cuts:
            box = Box(flash)
            box.m.cut(0, k)
            self.assertEqual(box.put(1, new), 3, f"the power is cut at byte {k} of {total}")
            after = Box(box.flash())
            got = after.get(1)
            if k < total:
                self.assertEqual(got, old, f"cut at byte {k}: the record of the new save is not whole")
            else:
                self.assertIn(got, (old, new))
            self.assertEqual(after.put(1, b"C" * 20), 1, f"cut at byte {k}: saving goes on")
            self.assertEqual(after.get(1), b"C" * 20)

    def test_power_cut_during_an_erase(self):
        flash = bytearray(fresh())
        size = 7 + 1000
        datas = payloads(3, 1000, 65)
        for k in range(65):
            put_into(flash, 0, k * size, record(1, k + 1, datas[k]))
        flash = bytes(flash)
        box = Box(flash)
        box.m.cut(1, 1)                          # the first sector erase is cut in half
        self.assertEqual(box.put(1, b"D" * 1000), 3)
        after = Box(box.flash())
        self.assertEqual(after.get(1), datas[64], "the newest record is in the sector that was not erased")
        self.assertEqual(after.put(1, b"E" * 50), 1)
        self.assertEqual(after.get(1), b"E" * 50)


if __name__ == "__main__":
    unittest.main(verbosity=2)
