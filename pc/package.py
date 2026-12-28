#!/usr/bin/env python3
"""The packages for players, in pc/built/:
  mare-nox-windows.zip   mare-nox/: marenox.exe (icon inside), SDL2.dll, MARENOX.DAT, README.txt, licences/
  mare-nox-linux.tar.gz  mare-nox/: marenox (looks for libSDL2 beside itself), libSDL2-2.0.so.0 when this system has it,
                         MARENOX.DAT, marenox.desktop, marenox.png, README.txt, licences/
Usage: python pc/package.py [windows] [linux]     (both by default)
Needs MARENOX.DAT (python pc/pack.py), the Windows program from python pc/build.py win64, the Linux one from python pc/build.py sdl."""
import os
import shutil
import subprocess
import sys
import tarfile
import zipfile
from io import BytesIO
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / "built"
sys.path.insert(0, str(HERE))
import build                              # the SDL2 package and the icon, as build.py makes them

LICENCES = [(ROOT / "LICENSE-MIT", "LICENSE-MIT"), (ROOT / "LICENSE-APACHE", "LICENSE-APACHE")]
DESKTOP = """[Desktop Entry]
Type=Application
Name=Mare Nox
Comment=A war for the Moon
Exec=marenox
Icon=marenox
Terminal=false
Categories=Game;StrategyGame;
"""
README = """MARE NOX
A war for the Moon: three sides, one map, one shadow that moves.

Keep MARENOX.DAT beside the program: it holds the pictures, the letters and the music.
Windows: run marenox.exe.
Linux: run ./marenox from this folder. The SDL2 library is in this folder when the package had it;
otherwise install SDL2 on the system.
Full screen: F11 or Alt+Enter. Quit: close the window. --mute: no sound.

Licences are in licences/: Mare Nox is MIT or Apache-2.0, as you like; SDL2 is under the zlib licence.
"""


def need(path, how):
    if not path.exists():
        sys.exit(f"{path.relative_to(ROOT).as_posix()} is missing: {how}")
    return path


def licence_files():
    yield from LICENCES
    yield build.sdl_files("VC") / "LICENSE.txt", "SDL2-LICENSE.txt"


def windows():
    exe = need(OUT / "win64" / "marenox.exe", "python pc/build.py win64")
    dll = need(OUT / "win64" / "SDL2.dll", "python pc/build.py win64")
    dat = need(OUT / "MARENOX.DAT", "python pc/pack.py")
    path = OUT / "mare-nox-windows.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for src, name in [(exe, "marenox.exe"), (dll, "SDL2.dll"), (dat, "MARENOX.DAT")]:
            z.write(src, "mare-nox/" + name)
        z.writestr("mare-nox/README.txt", README)
        for src, name in licence_files():
            z.write(src, "mare-nox/licences/" + name)
    print(path.relative_to(ROOT).as_posix())


def system_sdl():
    """the path of libSDL2-2.0.so.0 as this system has it (its real file), or None"""
    ldconfig = shutil.which("ldconfig") or "/sbin/ldconfig"
    try:
        got = subprocess.run([ldconfig, "-p"], capture_output=True, text=True).stdout
    except OSError:
        return None                       # not a Linux system
    for line in got.splitlines():
        if line.strip().startswith("libSDL2-2.0.so.0 ") and "=>" in line:
            return Path(os.path.realpath(line.split("=>")[-1].strip()))
    return None


def add(tar, name, data, mode=0o644):
    info = tarfile.TarInfo("mare-nox/" + name)
    info.size, info.mode = len(data), mode
    tar.addfile(info, BytesIO(data))


def linux():
    exe = need(OUT / "marenox", "python pc/build.py sdl (on Linux)")
    dat = need(OUT / "MARENOX.DAT", "python pc/pack.py")
    icon = build.icons(OUT)
    path = OUT / "mare-nox-linux.tar.gz"
    with tarfile.open(path, "w:gz") as t:
        add(t, "marenox", exe.read_bytes(), 0o755)
        add(t, "MARENOX.DAT", dat.read_bytes())
        lib = system_sdl()
        if lib:
            add(t, "libSDL2-2.0.so.0", lib.read_bytes(), 0o755)
        else:
            print("libSDL2-2.0.so.0 not found on this system: the package needs SDL2 installed")
        add(t, "marenox.desktop", DESKTOP.encode("ascii"))
        add(t, "marenox.png", icon.read_bytes())
        add(t, "README.txt", README.encode("ascii"))
        for src, name in licence_files():
            add(t, "licences/" + name, src.read_bytes())
    print(path.relative_to(ROOT).as_posix())


def main(argv):
    want = argv or ["windows", "linux"]
    if any(w not in ("windows", "linux") for w in want):
        sys.exit(__doc__)
    if "windows" in want:
        windows()
    if "linux" in want:
        linux()


if __name__ == "__main__":
    main(sys.argv[1:])
