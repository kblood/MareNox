#!/usr/bin/env python3
"""Measure cycles of the view's hot parts in mos-sim. Usage: python c64/view/bench/run.py

Builds bench.c with the view's sources for mos-sim, runs it, and prints what the simulator says."""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
VIEW = HERE.parent
OUT = VIEW / "built" / "bench"
DEFAULT_BIN = Path("E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")


def main() -> int:
    bin_dir = Path(os.environ.get("MOS_BIN", DEFAULT_BIN))
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, str(VIEW / "pack.py")], check=True, stdout=subprocess.DEVNULL)
    pack = VIEW / "built" / "pack"
    clang = bin_dir / ("mos-clang.exe" if (bin_dir / "mos-clang.exe").exists() else "mos-clang")
    srcs = [str(HERE / "bench.c"), str(VIEW / "draw.c"), str(VIEW / "panel.c"), str(VIEW / "stand.c"),
            str(pack / "gen.c"), str(pack / "rec_prg.c"), str(pack / "pics_prg.c")]
    elf = OUT / "bench.elf"
    cmd = [str(clang), "--config", str(bin_dir / "mos-sim.cfg"), "-Oz", "-flto", "-Wall", "-Wextra",
           "-I", str(VIEW), "-I", str(pack), "-o", str(elf)] + srcs
    subprocess.run(cmd, check=True)
    sim = bin_dir / ("mos-sim.exe" if (bin_dir / "mos-sim.exe").exists() else "mos-sim")
    res = subprocess.run([str(sim), str(elf)], capture_output=True, text=True, timeout=120)
    sys.stdout.write(res.stdout)
    sys.stderr.write(res.stderr)
    return res.returncode


if __name__ == "__main__":
    sys.exit(main())
