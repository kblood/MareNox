#!/usr/bin/env python3
"""Runs the DOS bench programs in DOSBox-X (no window, no sound) and compares them with the host's.

Usage: python dos/run.py [bench]     needs dos/built/ from dos/build.py, and dosbox-x on the path
       (CI installs it with apt; xvfb-run gives it a display that nobody looks at).

For each part: the DOS program's text, every line but its last ("dos ms ..."), must equal the text
of the same bench built for this host (checksums and units line). The last line is the time in DOSBox-X.
The time is NOT a 486 time: DOSBox-X runs fixed cycles, see docs/DOS.md. It is only a sanity number.

Exit code 0 when all parts agree.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "built")
PARTS = (0, 1, 2)
TIMEOUT = 300  # seconds for one DOSBox-X run
CPU_CYCLES = "fixed 3000"  # DOSBox-X cycles; a rough guess at a 486, not calibrated


def conf_text(part):
    # mount the build folder as C:, run the part, redirect its text to a file, exit
    folder = OUT.replace("\\", "/")
    return "\n".join([
        "[sdl]", "fullscreen=false",
        "[dosbox]", "memsize=16",
        "[cpu]", "cputype=486", "core=normal", "cycles=" + CPU_CYCLES,
        "[mixer]", "nosound=true",
        "[autoexec]",
        'mount c "%s"' % folder,
        "c:",
        "bench%d.exe > b%d.txt" % (part, part),
        "exit",
        "",
    ])


def run_dos(part):
    conf = os.path.join(OUT, "bench%d.conf" % part)
    with open(conf, "w", newline="\n") as f:
        f.write(conf_text(part))
    names = [os.path.join(OUT, n % part) for n in ("B%d.TXT", "b%d.txt")]      # DOS writes its names in capitals
    for n in names:
        if os.path.exists(n):
            os.remove(n)
    cmd = ["xvfb-run", "-a", "dosbox-x", "-conf", conf, "-exit"]
    try:
        r = subprocess.run(cmd, timeout=TIMEOUT, capture_output=True, text=True)
    except subprocess.TimeoutExpired:
        return None, "DOSBox-X did not exit in %d s" % TIMEOUT
    txt = next((n for n in names if os.path.exists(n)), None)
    if not txt:
        tail = (r.stdout + r.stderr).splitlines()[-40:]
        listing = sorted(os.listdir(OUT))
        return None, "no output file from bench%d.exe (dosbox-x exit %d)\n  dosbox-x output tail:\n    %s\n  built/: %s" % (
            part, r.returncode, "\n    ".join(tail), ", ".join(listing))
    with open(txt, "r", errors="replace") as f:
        return f.read().splitlines(), None


def run_host(part):
    exe = os.path.join(OUT, "host%d" % part + (".exe" if sys.platform == "win32" else ""))
    r = subprocess.run([exe], capture_output=True, text=True, timeout=120)
    if r.returncode not in (0, 1):
        raise SystemExit("host %d exited with %d" % (part, r.returncode))
    return r.stdout.splitlines()


def main(argv):
    ok_all = True
    for part in PARTS:
        dos, err = run_dos(part)
        if err:
            print("FAIL part %d: %s" % (part, err))
            ok_all = False
            continue
        host = run_host(part)
        if not dos or not dos[-1].startswith("dos ms "):
            print("FAIL part %d: last line is not the time; the file holds:\n    %s"
                  % (part, "\n    ".join((dos or ["(empty)"])[-20:])))
            ok_all = False
            continue
        same = dos[:-1] == host
        ok_all = ok_all and same
        last = dos[-1].split()
        print("%s part %d: %d lines %s the host's; DOSBox-X %s ms for %s ticks, mean %s ms a tick"
              % ("ok  " if same else "FAIL", part, len(host), "equal" if same else "DIFFER from",
                 last[2], last[4], last[6]))
        if not same:
            print("   dos lines %d, host lines %d" % (len(dos) - 1, len(host)))
            for i, (a, b) in enumerate(zip(dos[:-1], host)):
                if a != b:
                    print("   first difference at line %d: dos %r host %r" % (i + 1, a, b))
                    break
    return 0 if ok_all else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
