#!/usr/bin/env python3
"""Runs the DOS programs in DOSBox-X (no window, no sound) and checks them.

Usage: python dos/run.py [bench | game]     needs dos/built/ from dos/build.py, and dosbox-x on the path
       (CI installs it with apt; xvfb-run gives it a display that nobody looks at).

bench: for each bench part the DOS program's text, every line but its last ("dos ms ..."), must equal the text
       of the same bench built for this host (checksums and units line). The last line is the time in DOSBox-X.
       The time is NOT a 486 time: DOSBox-X runs fixed cycles, see docs/DOS.md. It is only a sanity number.
game:  MARENOX.EXE -mute -script dos/picture.txt is played in DOSBox-X: its pictures (the PNG files it writes
       from video memory) must equal the pictures of the same script played by the host's pc/head.c build
       (pc/built/head-alone, the whole game, or NOX_REF=path), dot for dot and palette for palette. Both get the same
       save file (English, intro seen). Then MARENOX.EXE -bench 20 (with sound, when DOSBox-X offers a Sound
       Blaster) gives the time of a picture in DOSBox-X: see docs/DOS.md.

Exit code 0 when all checks agree.
"""
import os
import shutil
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, "built")
PARTS = (0, 1, 2)
TIMEOUT = 1500  # seconds for one DOSBox-X run: the picture script took 15 minutes in CI (run 52228284581); a picture of the game is seconds there
CPU_CYCLES = "fixed 3000"  # DOSBox-X cycles; a rough guess at a 486, not calibrated
BENCH_PICTURES = 20      # -bench N in DOSBox-X: a few pictures only, the emulator is slow on them (the time is a regression signal)
PICTURE_CYCLES = "max"     # the picture script runs on a fake clock: its pictures do not depend on the speed, so it runs fast
SCRIPT = os.path.join(HERE, "picture.txt")
SHOTS = ("P1.PNG", "P2.PNG", "P3.PNG", "P4.PNG", "P5.PNG")   # the names in picture.txt: 8.3, DOS writes them in capitals
# the save file both runs start from: English, the intro seen (no story before the first mission), volume 0
SAVE = "lang 0\nvol 0\nintro 1\n"
EXE = ".exe" if sys.platform == "win32" else ""


def conf_text(folder, command, cycles=CPU_CYCLES):
    # mount the build folder as C:, run one command, exit
    return "\n".join([
        "[sdl]", "fullscreen=false",
        "[dosbox]", "memsize=16",
        "[cpu]", "cputype=486", "core=normal", "cycles=" + cycles,
        "[mixer]", "nosound=true",
        "[autoexec]",
        'mount c "%s"' % folder.replace("\\", "/"),
        "c:",
        command,
        "exit",
        "",
    ])


def dosbox(name, command, cycles=CPU_CYCLES):
    """One DOSBox-X run of a command in dos/built; returns None when it went well, else the reason."""
    conf = os.path.join(OUT, name + ".conf")
    with open(conf, "w", newline="\n") as f:
        f.write(conf_text(OUT, command, cycles))
    try:
        r = subprocess.run(["xvfb-run", "-a", "dosbox-x", "-conf", conf, "-exit"], timeout=TIMEOUT,
                           capture_output=True, text=True)
    except subprocess.TimeoutExpired:
        return "DOSBox-X did not exit in %d s" % TIMEOUT
    if r.returncode:
        return "dosbox-x exit %d:\n    %s" % (r.returncode, "\n    ".join((r.stdout + r.stderr).splitlines()[-30:]))
    return None


def conf_names(part):
    return [os.path.join(OUT, n % part) for n in ("B%d.TXT", "b%d.txt")]


def run_dos(part):
    names = conf_names(part)
    for n in names:
        if os.path.exists(n):
            os.remove(n)
    err = dosbox("bench%d" % part, "bench%d.exe > b%d.txt" % (part, part))
    if err:
        return None, err
    txt = next((n for n in names if os.path.exists(n)), None)
    if not txt:
        listing = sorted(os.listdir(OUT))
        return None, "no output file from bench%d.exe\n  built/: %s" % (part, ", ".join(listing))
    with open(txt, "r", errors="replace") as f:
        return f.read().splitlines(), None


def run_host(part):
    exe = os.path.join(OUT, "host%d" % part + EXE)
    r = subprocess.run([exe], capture_output=True, text=True, timeout=120)
    if r.returncode not in (0, 1):
        raise SystemExit("host %d exited with %d" % (part, r.returncode))
    return r.stdout.splitlines()


def bench_main():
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


def png_picture(path):
    """(width, height, palette, dots) of a PNG as pc/head.c and dos.c write it: 8 bit, filter 0 a row."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos, idat, plte, w, h = 8, b"", b"", 0, 0
    while pos + 8 <= len(data):
        n, kind = struct.unpack(">I", data[pos:pos + 4])[0], data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h = struct.unpack(">II", body[:8])
            if body[8:10] != b"\x08\x03":
                raise ValueError("not 8 bit palette")
        elif kind == b"IDAT":
            idat += body
        elif kind == b"PLTE":
            plte = body
    raw = zlib.decompress(idat)
    rows = []
    for y in range(h):
        if raw[y * (w + 1)] != 0:
            raise ValueError("row %d has a filter" % y)
        rows.append(raw[y * (w + 1) + 1:(y + 1) * (w + 1)])
    return w, h, plte, b"".join(rows)


def run_host_picture(ref, script):
    """The host's pc/head.c build plays the same script in its own folder (the data and the save file copied there);
    its pictures are written there and the folder is returned."""
    ref_dir = os.path.join(OUT, "ref")
    os.makedirs(ref_dir, exist_ok=True)
    for n in os.listdir(ref_dir):
        if n.upper().endswith(".PNG"):
            os.remove(os.path.join(ref_dir, n))
    shutil.copyfile(script, os.path.join(ref_dir, "SCRIPT.TXT"))
    shutil.copyfile(os.path.join(OUT, "MARENOX.DAT"), os.path.join(ref_dir, "MARENOX.DAT"))
    with open(os.path.join(ref_dir, "MARENOX.SAV"), "w", newline="\n") as f:
        f.write(SAVE)
    env = dict(os.environ, NOX_DATA=ref_dir)
    r = subprocess.run([os.path.abspath(ref), "SCRIPT.TXT"], cwd=ref_dir, env=env, capture_output=True, text=True,
                       timeout=300)
    if r.returncode:
        raise SystemExit("host reference exited with %d:\n%s" % (r.returncode, r.stdout + r.stderr))
    return ref_dir


def game_main():
    ok_all = True
    ref = os.environ.get("NOX_REF") or os.path.join(ROOT, "pc", "built", "head-alone" + EXE)
    if not os.path.exists(ref):
        raise SystemExit("no host reference %s: python pc/build.py alone" % ref)
    for n in os.listdir(OUT):
        if n.endswith(".PNG") or n.endswith(".png") or n == "LOG.TXT" or n == "BENCH.TXT":
            os.remove(os.path.join(OUT, n))
    shutil.copyfile(SCRIPT, os.path.join(OUT, "SCRIPT.TXT"))
    with open(os.path.join(OUT, "MARENOX.SAV"), "w", newline="\n") as f:     # the program's save, as the host's run has it
        f.write(SAVE)
    ref_dir = run_host_picture(ref, SCRIPT)
    err = dosbox("game_script", "MARENOX.EXE -mute -script SCRIPT.TXT > LOG.TXT", PICTURE_CYCLES)
    if err:
        print("FAIL script run: " + err)
        return 1
    for shot in SHOTS:
        dos_path, host_path = os.path.join(OUT, shot), os.path.join(ref_dir, shot)
        if not os.path.exists(dos_path) or not os.path.exists(host_path):
            print("FAIL %s: missing (dos %s, host %s)" % (shot, os.path.exists(dos_path), os.path.exists(host_path)))
            ok_all = False
            continue
        a, b = png_picture(dos_path), png_picture(host_path)
        same = a == b
        ok_all = ok_all and same
        print("%s %s: %dx%d dots, palette %s, dots %s" % ("ok  " if same else "FAIL", shot, a[0], a[1],
              "equal" if a[2] == b[2] else "DIFFER", "equal" if a[3] == b[3] else "DIFFER"))
    log = os.path.join(OUT, "LOG.TXT")
    if os.path.exists(log):
        with open(log, "r", errors="replace") as f:
            print("dos log:\n    " + "\n    ".join(f.read().splitlines()[:8]))
    else:
        print("FAIL no LOG.TXT from the script run")
        ok_all = False
    err = dosbox("game_bench", "MARENOX.EXE -bench %d > BENCH.TXT" % BENCH_PICTURES)
    if err:
        print("FAIL bench run: " + err)
        ok_all = False
    else:
        bench = os.path.join(OUT, "BENCH.TXT")
        text = open(bench, "r", errors="replace").read().splitlines() if os.path.exists(bench) else []
        lines = [t for t in text if t.startswith("dos bench")]
        print("bench (DOSBox-X, fixed cycles, not a 486 time): " + (lines[-1] if lines else "no line: %r" % text[-5:]))
        ok_all = ok_all and bool(lines)
        for t in text:
            if t.startswith("sound") or t.startswith("marenox"):
                print("   " + t)
    return 0 if ok_all else 1


def wars_main():
    """WARPLAY.EXE (dos/build.py wars) plays every recorded war of core/test/wars/*.war in DOSBox-X, one batch file, and its checksums
    must be the recorder's own (the .sums file), line for line. The journals are copied under 8.3 names (W01.WAR ...)."""
    import glob
    wars = sorted(glob.glob(os.path.join(ROOT, "core", "test", "wars", "*.war")))
    if not wars:
        print("FAIL no recorded wars in core/test/wars")
        return 1
    if not os.path.exists(os.path.join(OUT, "WARPLAY.EXE")):
        print("FAIL no WARPLAY.EXE: run dos/build.py wars first")
        return 1
    lines = []
    for i, war in enumerate(wars, 1):
        shutil.copyfile(war, os.path.join(OUT, "W%02d.WAR" % i))
        for old in ("W%02d.TXT" % i,):
            if os.path.exists(os.path.join(OUT, old)):
                os.remove(os.path.join(OUT, old))
        lines.append("warplay W%02d.WAR > W%02d.TXT" % (i, i))
    with open(os.path.join(OUT, "wars.bat"), "w", newline="\r\n") as f:
        f.write("\r\n".join(lines) + "\r\n")
    err = dosbox("wars", "wars.bat")
    if err:
        print("FAIL the batch of the wars: " + err)
        return 1
    ok_all = True
    for i, war in enumerate(wars, 1):
        name = os.path.splitext(os.path.basename(war))[0]
        txt = os.path.join(OUT, "W%02d.TXT" % i)
        got = open(txt, errors="replace").read().splitlines() if os.path.exists(txt) else []
        want = open(os.path.splitext(war)[0] + ".sums", errors="replace").read().splitlines()
        same = bool(got) and got == want
        ok_all = ok_all and same
        print("%s %-16s DOS: %d checksums, %s the recorder's" % ("ok  " if same else "FAIL", name, len(got),
                                                             "equal to" if same else "DIFFER from"))
    return 0 if ok_all else 1


def main(argv):
    what = argv[0] if argv else "bench"
    if what == "bench":
        return bench_main()
    if what == "game":
        return game_main()
    if what == "wars":
        return wars_main()
    raise SystemExit("unknown check %r: bench, game or wars" % what)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
