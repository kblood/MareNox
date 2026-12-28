#!/usr/bin/env python3
"""The packages for players, in pc/built/:
  mare-nox-windows.zip   mare-nox/: marenox.exe (icon inside), SDL2.dll, MARENOX.DAT, music/full/ (the recorded tunes),
                         README.txt, licences/
  mare-nox-linux.tar.gz  mare-nox/: marenox (looks for libSDL2 beside itself), libSDL2-2.0.so.0 when this system has it,
                         MARENOX.DAT, music/full/, marenox.desktop, marenox.png, README.txt, licences/
The tunes are music/full from the repository (the MP3s and music.json); their licence is ours. dr_mp3 (the MP3 decoder,
public domain or MIT-0) has its licence text in licences/.
Usage: python pc/package.py [windows] [linux]     (both by default; the sizes are printed)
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
            (HERE / "music" / "LICENSE-dr_mp3.txt", "dr_mp3-LICENSE.txt")]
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
README = """MARE NOX - krig om Månen / a war for the Moon
Dansk
1. Start marenox.exe (Windows) eller ./marenox (Linux) fra denne mappe.
2. Kampagne: vælg en side og en mission. Den næste åbnes, når den før er vundet.
3. Fri krig: vælg din side, fjenden, et af otte kort og computerens niveau.
4. Venstre museknap vælger enheder og bygninger (træk en boks for flere). Klik på jorden flytter, klik på fjenden angriber.
5. Højre museknap sender de valgte enheder hen og fravælger.
6. Byg fra panelet til højre: vælg bygningen, og klik så på jorden hvor den skal stå.
7. Piltaster eller WASD flytter kortet. Minikortet øverst til højre springer til et sted.
8. P pauser, + og - skifter fart, 1-9 vælger grupper (Ctrl+tal gemmer en gruppe).
9. Esc åbner krigsmenuen: fortsæt, gem, hent eller giv op. Er noget valgt, slipper Esc det først.
10. Gemmer (NOX1.SAV, NOX2.SAV, NOX3.SAV, NOXAUTO.SAV) ligger i indstillingsmappen: Windows %APPDATA%\\MareNox\\MareNox\\, Linux ~/.local/share/MareNox/MareNox/.
11. Spillet gemmer selv hvert 2. minut i en krig og når vinduet lukkes. En ødelagt gemmefil afvises med en besked.
12. Musikken er lavet med OpenAIs lydværktøj ud fra vores egne beskrivelser. Licenser ligger i licences/.

English
1. Start marenox.exe (Windows) or ./marenox (Linux) from this folder.
2. Campaign: choose a side, then its missions in order. The next one opens when the one before is won.
3. Free war: choose your side, the enemy, one of eight maps and the computer's level.
4. Left mouse button selects units and buildings (drag a box for several). A click on the ground moves, on an enemy attacks.
5. Right mouse button sends the chosen units to the place clicked, and lets go of a choice.
6. Build from the panel on the right: pick the building, then click the ground where it goes.
7. Arrow keys or WASD scroll the map. The minimap in the top right jumps the view.
8. P pauses, + and - change the speed, 1-9 pick control groups (Ctrl+number sets one).
9. Esc opens the war menu: go on, save, load or give up. If something is chosen, Esc lets go of that first.
10. Saved games (NOX1.SAV, NOX2.SAV, NOX3.SAV, NOXAUTO.SAV) lie in the settings folder: Windows %APPDATA%\\MareNox\\MareNox\\, Linux ~/.local/share/MareNox/MareNox/.
11. The game saves itself every 2 minutes in a war and when the window closes. A damaged save is refused with a message.
12. The music is made with OpenAI's sound tool from our own descriptions. Licences are in licences/.

--------------------------------------------------------------------------------
Keep MARENOX.DAT and the music folder beside the program: MARENOX.DAT holds the pictures, the letters and the notes of
the tunes; music/full holds the recorded tunes (MP3). Without music/full the game plays the notes.
Windows: run marenox.exe. Linux: run ./marenox from this folder. The SDL2 library is in this folder when the package had it;
otherwise install SDL2 on the system.
Full screen: F11 or Alt+Enter. Quit: close the window. --mute: no sound.
Licences are in licences/: Mare Nox is MIT or Apache-2.0, as you like; SDL2 is under the zlib licence; dr_mp3 (the MP3
decoder) is public domain or MIT-0.
"""


def need(path, how):
    if not path.exists():
        sys.exit(f"{path.relative_to(ROOT).as_posix()} is missing: {how}")
    return path


def licence_files():
    yield from LICENCES
    yield build.sdl_files("VC") / "LICENSE.txt", "SDL2-LICENSE.txt"


def tunes():
    """the recorded tunes as (file, name in the package): music/full/ with the MP3s and music.json"""
    for f in sorted(TUNES.glob("*.mp3")) + [TUNES / "music.json"]:
        yield f, "music/full/" + f.name


def windows():
    exe = need(OUT / "win64" / "marenox.exe", "python pc/build.py win64")
    dll = need(OUT / "win64" / "SDL2.dll", "python pc/build.py win64")
    dat = need(OUT / "MARENOX.DAT", "python pc/pack.py")
    path = OUT / "mare-nox-windows.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for src, name in [(exe, "marenox.exe"), (dll, "SDL2.dll"), (dat, "MARENOX.DAT")]:
            z.write(src, "mare-nox/" + name)
        for src, name in tunes():
            z.write(src, "mare-nox/" + name)
        z.writestr("mare-nox/README.txt", README.encode("utf-8"))
        for src, name in licence_files():
            z.write(src, "mare-nox/licences/" + name)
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
    icon = build.icons(OUT)
    path = OUT / "mare-nox-linux.tar.gz"
    with tarfile.open(path, "w:gz") as t:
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
        add(t, "README.txt", README.encode("utf-8"))
        for src, name in licence_files():
            add(t, "licences/" + name, src.read_bytes())
    print(path.relative_to(ROOT).as_posix(), f"{path.stat().st_size / 1048576:.2f} MB")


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
