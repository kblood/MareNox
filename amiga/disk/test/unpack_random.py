"""The unpackers on the PC, against 2602 streams: 2600 valid and broken ones from unpack_cases.py (seed 2, sizes to 4000), and two
long ones (a copy 65536 bytes back, the largest distance, and the same asked for one byte more). The C unpackers (unpack.c)
run with sanitizers on unpack_random_test.c; the expected results come from unpack_cases.reference.

Run it from any folder: python unpack_random.py. The compiler is CC (default gcc; on Windows, e.g. CC="C:/Program Files/LLVM/bin/clang.exe").
The sanitizers: SANITIZE (default address,undefined; set it empty to build without them). Exits 1 on any wrong result.
"""
import os
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
DISK = HERE.parent
sys.path.insert(0, str(DISK))
import unpack_cases  # noqa: E402

WORK = HERE / "work"
SEED = 2
COUNT = 2600
MAX_SIZE = 4000
WARNINGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror"]


def write_cases(path, items):
    """The cases file: 'NXC1', the count, then per case size, the result (0, or 0xFFFFFFFF for -1), the stream's length and the
    bytes' length (all big endian 32-bit), the stream, and the bytes (for a 0 result)."""
    with open(path, "wb") as f:
        f.write(b"NXC1" + struct.pack(">I", len(items)))
        for stream, size, rc, out in items:
            f.write(struct.pack(">IIII", size, 0 if rc == 0 else 0xFFFFFFFF, len(stream), 0 if out is None else len(out)))
            f.write(stream)
            if out is not None:
                f.write(out)


def main():
    WORK.mkdir(exist_ok=True)
    items = unpack_cases.cases(seed=SEED, count=COUNT, max_size=MAX_SIZE) + unpack_cases.far_cases()
    cases_file = WORK / "unpack_random.bin"
    write_cases(cases_file, items)
    cc = os.environ.get("CC", "gcc")
    sanitize = os.environ.get("SANITIZE", "address,undefined")
    exe = WORK / ("unpack_random.exe" if os.name == "nt" else "unpack_random")
    cmd = [cc, *WARNINGS, "-O1", "-g", "-D_CRT_SECURE_NO_WARNINGS"]     # the last: the Windows C runtime's fopen (no-op elsewhere)
    if sanitize:
        cmd += ["-fsanitize=" + sanitize, "-fno-sanitize-recover=all"]
    cmd += ["-o", str(exe), str(DISK / "unpack.c"), str(HERE / "unpack_random_test.c")]
    subprocess.run(cmd, check=True)
    result = subprocess.run([str(exe), str(cases_file)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(result.stdout, end="")
    if result.returncode != 0:
        sys.exit("unpack random: the C unpackers differ from the expected results (exit %d)" % result.returncode)
    print("unpack random: %d streams checked by the C unpackers, all as expected" % len(items))


if __name__ == "__main__":
    main()
