"""Run independent vAmiga checks on GitHub Actions and collect their pictures."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HOME = Path.home()
sys.path.insert(0, str(HOME / "rust-amiga" / "bare" / "test"))
import emulate

BUILT = Path("amiga/built")
OUT = Path("test-results/amiga")
LOOK = HOME / "tools" / "look"
ROMS = HOME / "tools" / "roms"

DEFAULT = ("a500", "aga")
CONFIGS = {
    "a500": ("a500", emulate.AROS, 2048, 512),
    "a500-1mb": ("a500", emulate.SMALL, 0, 512),
    "a500-512kb-new-rom": ("a500", emulate.AROS, 0, 0),
    "a500-512kb-aros": ("a500", emulate.SMALL, 0, 0),
    "a500-512kb": ("a500", "test-512kb", 0, 0),
    "aga": ("aga", emulate.AROS, 0, 0),
}


def run(roms, config, name, disk, orders, check):
    machine, rom, fast, slow = CONFIGS[config]
    prefix = f"{name}-{config}"
    out = OUT / prefix
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, SLOW_KB=str(slow))
    rom_file = BUILT / "test-512kb.rom" if rom == "test-512kb" else roms / f"{rom}-rom.bin"
    ext_file = roms / f"{emulate.SMALL if rom == 'test-512kb' else rom}-ext.bin"
    cmd = [LOOK, machine, rom_file, ext_file,
           str(fast), BUILT / f"{disk}.adf", BUILT / f"{orders}.orders", out]
    try:
        # The harness returns a nonzero code for the register capture.
        result = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding="utf-8", errors="replace", timeout=900)
        report = result.stdout
    except subprocess.TimeoutExpired as e:
        report = (e.stdout or b"").decode(errors="replace") + "\nfault: harness timed out\n"
    report_file = OUT / f"{prefix}.txt"
    report_file.write_text(report)
    for ppm in out.glob("*.ppm"):
        emulate.png(ppm)
    if not check:
        return prefix, True, report
    result = subprocess.run([sys.executable, "amiga/make.py", "check", *check, report_file],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if check == ["nomem"] and result.returncode:
        _, _, probe = run(roms, config, "nomem-probe", disk, "nomem-probe", [])
        return prefix, False, result.stdout + probe
    return prefix, result.returncode == 0, result.stdout


def main():
    cases = []
    cases += [(config, "war", "war-check", "war", ["game"]) for config in (*DEFAULT, "a500-1mb")]
    cases += [(config, "input", "war-check", "war-input", ["input"]) for config in DEFAULT]
    cases += [(config, "campaign", "campaign-test", "campaign", ["campaign"]) for config in ("a500-1mb", "aga")]
    cases += [
        ("a500", "war-long", "war-long", "war-long", ["war-long"]),
        ("a500-512kb", "nomem", "mare-nox-amiga", "nomem", ["nomem"]),
        ("a500-512kb-aros", "nomem-probe", "mare-nox-amiga", "nomem-probe", []),
        ("a500-512kb-new-rom", "nomem-probe", "mare-nox-amiga", "nomem-probe", []),
        ("a500", "probe-fight", "bench-fight", "probe-fight", []),
    ]
    for config in DEFAULT:
        cases += [(config, "loader", "loadtest", "loadtest", ["loader"]),
                  (config, "view", "view", "view", ["view"])]
        for part in ("fight", "walk", "game"):
            cases.append((config, part, f"bench-{part}", f"bench-{part}", ["bench", part]))
    ok = True
    with tempfile.TemporaryDirectory() as copies:
        roms = Path(copies)
        for rom in ROMS.glob("*.bin"):
            emulate.mended(rom, roms)
        with ThreadPoolExecutor(max_workers=4) as pool:
            jobs = [pool.submit(run, roms, *case) for case in cases]
            for job in as_completed(jobs):
                name, passed, report = job.result()
                print(f"== {name}\n{report}", flush=True)
                ok = passed and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
