"""The small C64 of m64.c, from Python: M64(cartridge). For tests on any machine; VICE (c64/lib/vice.py) is for the CI."""
import ctypes
import os
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "built"
LINE, PICTURE = 63, 63 * 312
PALETTE = [(0, 0, 0), (255, 255, 255), (0x84, 0x2F, 0x2A), (0x78, 0xCB, 0xC6), (0x99, 0x4D, 0xA6), (0x5A, 0xA3, 0x4C),
           (0x3E, 0x31, 0xA2), (0xEA, 0xDA, 0x70), (0x8E, 0x50, 0x29), (0x55, 0x38, 0x00), (0xC4, 0x6C, 0x71),
           (0x4A, 0x4A, 0x4A), (0x7B, 0x7B, 0x7B), (0xA9, 0xFF, 0x9F), (0x70, 0x6D, 0xEB), (0xB2, 0xB2, 0xB2)]


def library():
    OUT.mkdir(exist_ok=True)
    lib = OUT / ("m64.dll" if os.name == "nt" else "m64.so")
    src = HERE / "m64.c"
    if not lib.exists() or lib.stat().st_mtime < src.stat().st_mtime:
        cc = os.environ.get("CC") or shutil.which("clang") or shutil.which("cc") or "C:/Program Files/LLVM/bin/clang.exe"
        subprocess.run([cc, "-O2", "-shared", *([] if os.name == "nt" else ["-fPIC"]), str(src), "-o", str(lib)], check=True)
    return ctypes.CDLL(str(lib))


def banks_of(crt):
    """The 64 banks of an EasyFlash .crt."""
    rom, at = bytearray(b"\xff" * (64 * 16384)), int.from_bytes(crt[16:20], "big")
    while at < len(crt):
        size = int.from_bytes(crt[at + 4:at + 8], "big")
        nr, load, n = (int.from_bytes(crt[at + i:at + i + 2], "big") for i in (10, 12, 14))
        to = nr * 16384 + (load & 0x3FFF)
        rom[to:to + n] = crt[at + 16:at + 16 + n]
        at += size
    return bytes(rom)


FLASH = 64 * 16384                      # both chips: the 64 banks of 16 KB, as rom[] holds them


class M64:
    """A small C64 with an EasyFlash cartridge. `crt` is a .crt file, or None with `flash`: the bytes of both chips as an earlier
    machine left them (a power cycle: the RAM is cleared, the flash keeps what it had)."""

    def __init__(self, crt=None, symbols=None, flash=None):
        self.lib = library()
        self.sym = symbols or {}
        self.ram = (ctypes.c_uint8 * 65536).in_dll(self.lib, "ram")
        self.vic = (ctypes.c_uint8 * 64).in_dll(self.lib, "vic")
        self.prof = (ctypes.c_uint32 * 65536).in_dll(self.lib, "prof")
        self.dots = (ctypes.c_uint8 * 64000).in_dll(self.lib, "picture")
        self.rom = (ctypes.c_uint8 * FLASH).in_dll(self.lib, "rom")
        self._joy = ctypes.c_uint8.in_dll(self.lib, "joystick")
        self._port1 = ctypes.c_uint8.in_dll(self.lib, "port1")
        self._keys = (ctypes.c_uint8 * 8).in_dll(self.lib, "keys")
        self._pot = [ctypes.c_uint8.in_dll(self.lib, n) for n in ("pot_x", "pot_y")]
        self._counts = None
        self._cycles = ctypes.c_uint64.in_dll(self.lib, "cycles")
        self._late = ctypes.c_uint32.in_dll(self.lib, "late")
        self._prog = ctypes.c_uint32.in_dll(self.lib, "prog_ops")
        self._erase = ctypes.c_uint32.in_dll(self.lib, "erase_ops")
        self.lib.m64_reset(flash if flash is not None else banks_of(Path(crt).read_bytes()))

    @property
    def flash(self):
        """Both chips as bytes: give it to M64(flash=...) after a power cut."""
        return bytes(self.rom)

    @property
    def programs(self):
        """Bytes programmed since the power came."""
        return self._prog.value

    @property
    def erases(self):
        """Sectors (and chips) erased since the power came."""
        return self._erase.value

    def write(self, addr, value):
        """A write as the CPU makes it (banks, chips, RAM)."""
        self.lib.m64_write(addr, value)

    def read(self, addr):
        return self.lib.m64_read(addr)

    def wait(self, cycles):
        """Time goes on without the CPU: for the chips' busy times."""
        self.lib.m64_wait(cycles)

    def nmi(self):
        """A non-maskable interrupt now, as the RESTORE key makes it."""
        self.lib.m64_nmi()

    def no_write(self, on):
        """The chips ignore writes, as a cartridge that cannot write does."""
        self.lib.m64_nowrite(1 if on else 0)

    def cut(self, kind, n):
        """A power cut with the n-th op from now on: kind 0 a byte programmed, kind 1 a sector erased. `run` then returns 3."""
        self.lib.m64_cut(kind, n)

    @property
    def cycles(self):
        return self._cycles.value

    @property
    def pc(self):
        return ctypes.c_uint16.in_dll(self.lib, "pc_").value

    @property
    def late(self):
        return self._late.value

    def run(self, cycles, stop=-1):
        """0: the cycles are done; 2: stop was reached; 3: the power was cut (see cut)."""
        r = self.lib.m64_run(ctypes.c_uint32(cycles), stop)
        if r == 1:
            raise RuntimeError(f"no instruction at ${ctypes.c_uint16.in_dll(self.lib, 'pc_').value:04x}")
        return r

    def frames(self, n):
        self.run(n * PICTURE)

    def joy(self, bits, frames=0):
        self._joy.value = bits
        if frames:
            self.frames(frames)

    def port1(self, bits, frames=0):
        """Port 1's lines: a joystick's, or a mouse's buttons (left 16, right 1)."""
        self._port1.value = bits
        if frames:
            self.frames(frames)

    def mouse(self, dx=0, dy=0):
        """A 1351 mouse in port 1 moves by so many counts, dy down; at most 30 between two pictures (noise takes the last). The first call plugs it in."""
        x, y = self._counts or (20, 40)
        self._counts = x, y = (x + dx) & 63, (y - dy) & 63
        noise = self.cycles >> 9 & 1        # the lowest bit is noise, the highest is not the mouse's
        self._pot[0].value, self._pot[1].value = 0x80 | x << 1 | noise, y << 1 | (noise ^ 1)

    KEYS = {k: (c, r) for c, row in enumerate((
        "del return right f7 f1 f3 f5 down", "3 w a 4 z s e lshift", "5 r d 6 c f t x", "7 y g 8 b h u v", "9 i j 0 m k o n",
        "+ p l - . : @ ,", "pound * ; home rshift = up /", "1 back ctrl 2 space cbm q stop")) for r, k in enumerate(row.split())}

    def key(self, names="", frames=0):
        """These keys are down, all others up: key("space"), key("lshift down")."""
        for c in range(8):
            self._keys[c] = 0
        for n in names.split():
            c, r = self.KEYS[n]
            self._keys[c] |= 1 << r
        if frames:
            self.frames(frames)

    def at(self, name, i=0):
        return self.ram[self.sym[name] + i]

    def word(self, name):
        return self.at(name) | self.at(name, 1) << 8

    def shot(self, path, scale=2):
        from PIL import Image
        im = Image.new("P", (320, 200))
        im.putpalette([v for c in PALETTE for v in c])
        im.putdata(list(self.dots))
        im.convert("RGB").resize((320 * scale, 200 * scale), 0).save(path)

    def profile(self, top=25):
        """Cycles by function since the last call: [(name, cycles)]."""
        names = sorted((a, n) for n, a in self.sym.items() if a >= 0x800 and not n.startswith("__"))
        total, i = {}, 0
        for pc in range(65536):
            c = self.prof[pc]
            if not c:
                continue
            while i + 1 < len(names) and names[i + 1][0] <= pc:
                i += 1
            total[names[i][1]] = total.get(names[i][1], 0) + c
        ctypes.memset(self.prof, 0, ctypes.sizeof(self.prof))
        return sorted(total.items(), key=lambda kv: -kv[1])[:top]


if __name__ == "__main__":
    sys.exit(__doc__)
