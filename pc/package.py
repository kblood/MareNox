#!/usr/bin/env python3
"""The packages for players, in pc/built/:
  mare-nox-windows.zip   mare-nox/: marenox.exe (icon inside), SDL2.dll, MARENOX.DAT, music/full/ (the recorded tunes),
                         README.txt, licences/
  mare-nox-linux.tar.gz  mare-nox/: marenox (looks for libSDL2 beside itself), libSDL2-2.0.so.0 when this system has it,
                         MARENOX.DAT, music/full/, marenox.desktop, marenox.png, README.txt, licences/
The tunes are music/full from the repository (the MP3s and music.json); their licence is ours. dr_mp3 (the MP3 decoder,
public domain or MIT-0) has its licence text in licences/.
Usage: python pc/package.py [windows] [linux]     (the host's package by default: windows on Windows, linux elsewhere; give
both names for both; the sizes are printed. An archive is written under a .part name and renamed only when it is whole.)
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

LICENCES = [(ROOT / "LICENSE-MIT", "LICENSE-MIT"), (ROOT / "LICENSE-APACHE", "LICENSE-APACHE"),
            (HERE / "music" / "LICENSE-dr_mp3.txt", "dr_mp3-LICENSE.txt"),
            (HERE / "SDL2-LICENSE.txt", "SDL2-LICENSE.txt")]      # a copy of SDL 2.32.10's LICENSE.txt: no SDK download for a licence text
TUNES = ROOT / "music" / "full"           # the recorded tunes: the MP3s and music.json (their folder is music/full beside the program)
DESKTOP = """[Desktop Entry]
Type=Application
Name=Mare Nox
Comment=A war for the Moon
Exec=marenox
Icon=marenox
Terminal=false
Categories=Game;StrategyGame;
"""
# the text of both packages (English, then Danish): packages/windows-linux.txt, checked by tools/check_release_texts.py
README = ROOT / "packages" / "windows-linux.txt"


def need(path, how):
    if not path.exists():
        sys.exit(f"{path.relative_to(ROOT).as_posix()} is missing: {how}")
    return path


def licence_files():
    yield from LICENCES


def tunes():
    """the recorded tunes as (file, name in the package): music/full/ with the MP3s and music.json"""
    for f in sorted(TUNES.glob("*.mp3")) + [TUNES / "music.json"]:
        yield f, "music/full/" + f.name


def part_path(path):
    return path.with_name(path.name + ".part")


def windows():
    exe = need(OUT / "win64" / "marenox.exe", "python pc/build.py win64")
    dll = need(OUT / "win64" / "SDL2.dll", "python pc/build.py win64")
    dat = need(OUT / "MARENOX.DAT", "python pc/pack.py")
    licences = [(src.read_bytes(), name) for src, name in licence_files()]    # every input is read before the archive is opened
    path = OUT / "mare-nox-windows.zip"
    tmp = part_path(path)
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
        for src, name in [(exe, "marenox.exe"), (dll, "SDL2.dll"), (dat, "MARENOX.DAT")]:
            z.write(src, "mare-nox/" + name)
        for src, name in tunes():
            z.write(src, "mare-nox/" + name)
        z.write(README, "mare-nox/README.txt")
        for data, name in licences:
            z.writestr("mare-nox/licences/" + name, data)
    os.replace(tmp, path)
    print(path.relative_to(ROOT).as_posix(), f"{path.stat().st_size / 1048576:.2f} MB")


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
    licences = [(src.read_bytes(), name) for src, name in licence_files()]    # every input is read before the archive is opened
    icon = build.icons(OUT)
    path = OUT / "mare-nox-linux.tar.gz"
    tmp = part_path(path)
    with tarfile.open(tmp, "w:gz") as t:
        add(t, "marenox", exe.read_bytes(), 0o755)
        add(t, "MARENOX.DAT", dat.read_bytes())
        for src, name in tunes():
            add(t, name, src.read_bytes())
        lib = system_sdl()
        if lib:
            add(t, "libSDL2-2.0.so.0", lib.read_bytes(), 0o755)
        else:
            print("libSDL2-2.0.so.0 not found on this system: the package needs SDL2 installed")
        add(t, "marenox.desktop", DESKTOP.encode("ascii"))
        add(t, "marenox.png", icon.read_bytes())
        add(t, "README.txt", README.read_bytes())
        for data, name in licences:
            add(t, "licences/" + name, data)
    os.replace(tmp, path)
    print(path.relative_to(ROOT).as_posix(), f"{path.stat().st_size / 1048576:.2f} MB")


def main(argv):
    want = argv or ["windows" if os.name == "nt" else "linux"]
    if any(w not in ("windows", "linux") for w in want):
        sys.exit(__doc__)
    if "windows" in want:
        windows()
    if "linux" in want:
        linux()


if __name__ == "__main__":
    main(sys.argv[1:])
