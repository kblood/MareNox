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


class M64:
    def __init__(self, crt, symbols=None):
        self.lib = library()
        self.sym = symbols or {}
        self.ram = (ctypes.c_uint8 * 65536).in_dll(self.lib, "ram")
        self.vic = (ctypes.c_uint8 * 64).in_dll(self.lib, "vic")
        self.prof = (ctypes.c_uint32 * 65536).in_dll(self.lib, "prof")
        self.dots = (ctypes.c_uint8 * 64000).in_dll(self.lib, "picture")
        self._joy = ctypes.c_uint8.in_dll(self.lib, "joystick")
        self._cycles = ctypes.c_uint64.in_dll(self.lib, "cycles")
        self._late = ctypes.c_uint32.in_dll(self.lib, "late")
        self.lib.m64_reset(banks_of(Path(crt).read_bytes()))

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
