#!/usr/bin/env python3
"""Builds the PC version.
  python pc/build.py head            pc/built/head(.exe): the whole game without a window; plays a script (pc/head.c). It has the
                                     war for two (pc/meet.c, the line of this system: make and join, pc/head.c) with PC_MEET
  python pc/build.py alone           pc/built/head-alone(.exe): the same without the war for two, as DOS has it (dos/run.py compares pictures)
  python pc/build.py test NAME       pc/built/test-NAME(.exe): pc/test/NAME.c with base.c, head.c, the core and the files its first line names:
                                     /* with: view.c quiet */     quiet: pc/test/quiet.c, a sound that makes none
  python pc/build.py sdl             pc/built/marenox(.exe): the program with a window (pc/sdl.c, SDL2), for this machine.
                                     Linux: SDL2 from pkg-config (libsdl2-dev), the program looks for libSDL2 beside itself first.
                                     Windows: clang with the SDL2 VC package; with gcc, the mingw package.
  python pc/build.py win64           pc/built/win64/marenox.exe: the same program for Windows, cross-built with mingw-w64
                                     (x86_64-w64-mingw32-gcc, or CC_WIN64), no console window, with the icon.
  python pc/build.py wire            pc/built/wire/: wire_test, wire_fuzz and wire_war (the line's tests, docs/PC.md "The wire"); this
                                     machine's line: wire_win.c on Windows, wire_linux.c elsewhere. Run them with
                                     node pc/test/wire/run.mjs pc/built/wire [--tls]. Not part of the game; DOS never builds them.
Game parts: pc/game.c and the others when they exist (view, hand, snd, story), else pc/test/ground.c as the program
(and pc/test/quiet.c for the sound when snd.c is not there yet).
SDL2 2.32.10: the official development package, downloaded into SDL2_DIR (or the cache: MARENOX_CACHE, else
%LOCALAPPDATA%/marenox-build, else ~/.cache/marenox-build; never inside the repository), checked by sha256 before it is used.
CC names the compiler (default: clang, then gcc). MARENOX.DAT is made by pc/pack.py."""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / "built"
CORE = [ROOT / "core" / f"{n}.c" for n in ("nox", "see", "way", "move", "fight", "work", "ai", "tables", "mission", "save", "link")]
# the engine of a war (docs/MULTIPLAYER.md): alone it runs one seat with lead 0; the same code as on the wire
NET = [ROOT / "net" / "net.c"]
GAME = [HERE / f"{n}.c" for n in ("base", "view", "hand", "snd", "story", "game", "saves")]
FLAGS = ["-std=c89", "-O2", "-Wall", "-Wextra", "-pedantic", "-Werror", "-DNOX_MISSIONS", "-DNOX_SAVE", "-DNOX_LINK"]
# third-party code (pc/music/mp3.c holds dr_mp3, which is not C89): its own translation unit, its own flags, no warnings
THIRD = ["-std=gnu99", "-O2", "-w"]
TUNES = ROOT / "music" / "full"           # the recorded tunes (music.json and the MP3s): copied beside a program for local runs
# MARENOX_SANITIZE=1: AddressSanitizer and UBSan (CI runs the scripts with them on Linux; any report stops the run)
SAN = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-g"] if os.environ.get("MARENOX_SANITIZE") else []
SDL_VERSION = "2.32.10"
SDL_URL = f"https://github.com/libsdl-org/SDL/releases/download/release-{SDL_VERSION}/"
SDL_PACKS = {                             # the official packages of SDL2 (libsdl.org, GitHub releases), pinned by sha256
    "VC": (f"SDL2-devel-{SDL_VERSION}-VC.zip", "af347939395a58b365846aaea27391e69f9ec9d4dd650d6ac40802159b418a6e"),
    "mingw": (f"SDL2-devel-{SDL_VERSION}-mingw.tar.gz", "83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2"),
}
ICON_SRC = ROOT / "art" / "quorum" / "fine" / "units" / "lance.png"     # its first 32 x 32 picture: the N unit, move a


def compiler():
    for c in (os.environ.get("CC"), "clang", "gcc", "C:/Program Files/LLVM/bin/clang.exe"):
        if c and shutil.which(c):
            return c
    sys.exit("no C compiler: set CC")


def tool(names, *fallbacks):
    """the first of these tools that exists, or None"""
    for c in list(names) + list(fallbacks):
        found = shutil.which(c) or (c if Path(c).is_file() else None)
        if found:
            return found
    return None


def build(name, sources, flags=(), links=(), exe=None, cc=None):
    cc = cc or compiler()
    obj = OUT / "obj" / name
    obj.mkdir(parents=True, exist_ok=True)

    def one(src):
        o = obj / ("_".join(src.resolve().relative_to(ROOT).parts)[:-2] + ".o")     # pc_test_hand.c and pc_hand.c stay apart
        more = ["-D_CRT_SECURE_NO_WARNINGS"] if os.name == "nt" else []
        fl = THIRD if src.parent.name == "music" and src.name == "mp3.c" else FLAGS
        r = subprocess.run([cc, *fl, *SAN, *more, *flags, "-I", str(HERE), "-c", str(src), "-o", str(o)], capture_output=True, text=True)
        return str(o), r.returncode, r.stdout + r.stderr

    with ThreadPoolExecutor(8) as pool:
        done = list(pool.map(one, sources))
    if any(code for _, code, _ in done):
        sys.exit("".join(text for _, _, text in done))
    exe = exe or OUT / (name + (".exe" if os.name == "nt" else ""))
    exe.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([cc, *(o for o, _, _ in done), *SAN, *links, "-o", str(exe)], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    print(exe.relative_to(ROOT).as_posix())
    return exe


# ---- SDL2 ----
def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def cache_folder():
    if os.environ.get("MARENOX_CACHE"):
        return Path(os.environ["MARENOX_CACHE"])
    if os.name == "nt" and os.environ.get("LOCALAPPDATA"):
        return Path(os.environ["LOCALAPPDATA"]) / "marenox-build"
    return Path.home() / ".cache" / "marenox-build"


def sdl_files(kind):
    """The unpacked package ("VC" or "mingw") in SDL2_DIR or the cache: downloaded and checked when it is not there yet."""
    name, want = SDL_PACKS[kind]
    base = Path(os.environ["SDL2_DIR"]) if os.environ.get("SDL2_DIR") else cache_folder()
    base = base.resolve()
    if base == ROOT or ROOT in base.parents:
        sys.exit("SDL2_DIR must lie outside the repository")
    base.mkdir(parents=True, exist_ok=True)
    dest = base / f"SDL2-{kind}"
    if dest.exists():
        return dest
    archive = base / name
    if not (archive.exists() and sha256(archive) == want):
        print(f"downloading {SDL_URL}{name}")
        part = base / (name + ".part")
        with urllib.request.urlopen(SDL_URL + name, timeout=300) as r, open(part, "wb") as f:
            shutil.copyfileobj(r, f)
        if sha256(part) != want:
            part.unlink()
            sys.exit(f"{name}: the checksum differs from the pinned one in pc/build.py")
        part.replace(archive)
    tmp = base / f"SDL2-{kind}.tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir()
    if name.endswith(".zip"):
        with zipfile.ZipFile(archive) as z:
            z.extractall(tmp)
    else:
        with tarfile.open(archive) as t:
            t.extractall(tmp, filter="data")
    (top,) = list(tmp.iterdir())          # the archive's one folder: SDL2-2.32.10
    top.rename(dest)
    shutil.rmtree(tmp)
    return dest


def sdl_native_linux():
    pk = shutil.which("pkg-config")
    if not pk:
        sys.exit("pkg-config not found: install libsdl2-dev")
    got = subprocess.run([pk, "--cflags", "--libs", "sdl2"], capture_output=True, text=True)
    if got.returncode:
        sys.exit("SDL2 not found: install libsdl2-dev")
    cflags = []
    for w in got.stdout.split():          # SDL's headers are system headers: their warnings do not stop the build
        if w.startswith("-I"):
            cflags += ["-isystem", w[2:]]
        elif w.startswith("-D"):
            cflags.append(w)
    libs = [w for w in got.stdout.split() if not w.startswith(("-I", "-D"))]
    return cflags, libs + ["-Wl,-rpath,$ORIGIN"], None


def sdl_package(kind, root_rel, lib_rel, dll_rel):
    """flags to compile with, the import library to link, and the DLL that goes beside the program"""
    root = sdl_files(kind) / root_rel
    inc = root / "include"
    if (inc / "SDL2" / "SDL.h").exists():
        inc = inc / "SDL2"
    return ["-isystem", str(inc)], [str(root / lib_rel)], root / dll_rel


def icons(folder):
    """marenox.png (256 x 256) and marenox.ico in folder: ICON_SRC's first picture, each dot made 8 times as large, never smoothed"""
    from PIL import Image
    folder.mkdir(parents=True, exist_ok=True)
    im = Image.open(ICON_SRC).convert("RGBA").crop((0, 0, 32, 32)).resize((256, 256), Image.NEAREST)
    im.save(folder / "marenox.png")
    im.save(folder / "marenox.ico", sizes=[(256, 256), (32, 32), (16, 16)])
    return folder / "marenox.png"


# The manifest: the narrow file calls (fopen, rename, remove) take UTF-8 names, so a folder with non-ASCII letters in its path
# (a user name, the program's folder) opens. Windows 10 version 1903 and later read this as the process code page.
MANIFEST = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
    </windowsSettings>
  </application>
</assembly>
"""


def icon_object(cc, folder):
    """the exe's icon and manifest as an object to link: windres (mingw) or llvm-rc (clang); None when there is no tool"""
    icons(folder)
    (folder / "marenox.manifest").write_text(MANIFEST, encoding="utf-8", newline="\n")
    (folder / "marenox.rc").write_text('1 ICON "marenox.ico"\n1 24 "marenox.manifest"\n', encoding="ascii")
    p = Path(cc)
    if "gcc" in p.name:                   # gcc (mingw): its own windres, next to it
        windres = tool([str(p.with_name(p.name.replace("gcc", "windres")))])
        if windres:
            out = folder / "marenox-icon.o"
            r = subprocess.run([windres, "-O", "coff", "marenox.rc", "-o", str(out)], cwd=folder, capture_output=True, text=True)
            if r.returncode:
                sys.exit(r.stdout + r.stderr)
            return out
    else:                                 # clang for Windows: LLVM's resource compiler, the object is a .res
        rc = tool(["llvm-rc"], "C:/Program Files/LLVM/bin/llvm-rc.exe")
        if rc:
            out = folder / "marenox-icon.res"
            r = subprocess.run([rc, "/FO", str(out), "marenox.rc"], cwd=folder, capture_output=True, text=True)
            if r.returncode:
                sys.exit(r.stdout + r.stderr)
            return out
    print("no resource compiler (windres or llvm-rc): the exe gets no icon")
    return None


def sdl_program(target):
    icon = None
    rules_header()
    if target == "win64":
        cc = os.environ.get("CC_WIN64") or "x86_64-w64-mingw32-gcc"
        if not shutil.which(cc):
            sys.exit(f"no {cc}: install mingw-w64 (gcc-mingw-w64-x86-64) or set CC_WIN64")
        cflags, links, dll = sdl_package("mingw", "x86_64-w64-mingw32", "lib/libSDL2.dll.a", "bin/SDL2.dll")
        links = links + ["-mwindows", "-static-libgcc"]
        folder, name = OUT / "win64", "win64"
        exe = folder / "marenox.exe"
        icon = icon_object(cc, folder)
    elif os.name == "nt":
        cc = compiler()
        if "gcc" in Path(cc).name:
            cflags, links, dll = sdl_package("mingw", "x86_64-w64-mingw32", "lib/libSDL2.dll.a", "bin/SDL2.dll")
        else:
            cflags, links, dll = sdl_package("VC", ".", "lib/x64/SDL2.lib", "lib/x64/SDL2.dll")
            cflags = cflags + ["-Dinline=__inline"]    # clang's intrin.h, which SDL's headers include, says inline; C89 has __inline there
        folder, name = OUT, "sdl"
        exe = OUT / "marenox.exe"
        icon = icon_object(cc, folder)
    else:
        cc = compiler()
        cflags, links, dll = sdl_native_linux()
        folder, name = OUT, "sdl"
        exe = OUT / "marenox"
    folder.mkdir(parents=True, exist_ok=True)
    if dll:
        shutil.copy2(dll, folder / "SDL2.dll")
    copy_tunes(folder)
    # the war for two (docs/MULTIPLAYER.md, step 2): the line of this system and meet.c, with PC_MEET (as the head program has them)
    # the Windows program's line is wire_win.c, also when it is cross-built from Linux (win64); the Linux line is wire_linux.c
    win = target == "win64" or os.name == "nt"
    wire_line = HERE / "wire_win.c" if win else WIRE_LINE
    wire_flags = [] if win else WIRE_FLAGS
    sources = CORE + NET + [HERE / "base.c", HERE / "sdl.c"] + game_sources() + MUSIC + WIRE_BASE + [wire_line, HERE / "meet.c"]
    return build(name, sources, flags=cflags + ["-DMUSIC_SDL", "-DPC_MEET"] + wire_flags,
                 links=links + (WIRE_LINKS_WIN if win else WIRE_LINKS) + ([icon] if icon else []), exe=exe, cc=cc)


def copy_tunes(folder):
    """music/full (the MP3s and music.json) beside the program, as the program looks for them; the packages carry them too"""
    dest = folder / "music" / "full"
    dest.mkdir(parents=True, exist_ok=True)
    for f in sorted(TUNES.glob("*.mp3")) + [TUNES / "music.json"]:
        shutil.copy2(f, dest / f.name)


MUSIC = [HERE / "music.c", HERE / "music" / "mp3.c"]      # the recorded tunes: SDL builds only (DOS never has them)


def game_sources():
    """the game's parts that exist; the ground test stands in as the program until pc/game.c does"""
    if (HERE / "game.c").exists():
        parts = [HERE / f"{n}.c" for n in ("view", "hand", "snd", "story", "game", "saves") if (HERE / f"{n}.c").exists()]
    else:
        parts = [HERE / "test" / "ground.c"]
        if (HERE / "snd.c").exists():
            parts.append(HERE / "snd.c")
    if not (HERE / "snd.c").exists():
        parts.append(HERE / "test" / "quiet.c")
    return parts


# ---- the wire's test programs (pc/wire*.c, pc/test/wire/): no window, no game; the line of this system and the tests of it ----
WIRE_BASE = [HERE / "wire.c", HERE / "wire_ws.c"]
WIRE_LINE = HERE / ("wire_win.c" if os.name == "nt" else "wire_linux.c")
WIRE_LINKS = ["-lws2_32", "-lwinhttp", "-ladvapi32"] if os.name == "nt" else ["-pthread"]
WIRE_LINKS_WIN = ["-lws2_32", "-lwinhttp", "-ladvapi32"]     # the Windows program, also when it is cross-built (win64 with mingw on Linux)
WIRE_EXE = ".exe" if os.name == "nt" else ""
WIRE_FLAGS = [] if os.name == "nt" else ["-D_POSIX_C_SOURCE=200112L"]     # clock_gettime and pthreads under -std=c89


def wire_tests():
    folder = OUT / "wire"
    tests = HERE / "test" / "wire"
    build("wire-test", WIRE_BASE + [WIRE_LINE, tests / "wire_test.c"], flags=WIRE_FLAGS, links=WIRE_LINKS,
          exe=folder / ("wire_test" + WIRE_EXE))
    build("wire-fuzz", [HERE / "wire_ws.c", tests / "fuzz.c"], flags=WIRE_FLAGS, links=WIRE_LINKS,
          exe=folder / ("wire_fuzz" + WIRE_EXE))
    war_net = [ROOT / "net" / "net.c", ROOT / "net" / "report.c", ROOT / "core" / "link.c"]
    build("wire-war", WIRE_BASE + [WIRE_LINE, tests / "wire_war.c"] + war_net,
          flags=WIRE_FLAGS + ["-DLINK_FORM_ONLY", "-I", str(ROOT)],
          links=WIRE_LINKS, exe=folder / ("wire_war" + WIRE_EXE))


def rules_header():
    """pc/gen/rules.h: NOX_RULES, the fingerprint of the rules (tools/rules_print.py), that meet.c sends in its hello"""
    gen = HERE / "gen"
    gen.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, str(ROOT / "tools" / "rules_print.py"), "--header", str(gen / "rules.h")], check=True)


def main(argv):
    if argv[:1] != ["wire"]:                # the wire's tests need no words (words.py reads TOML: Python 3.11 or later)
        subprocess.run([sys.executable, str(HERE / "words.py")], check=True)
    if argv[:1] == ["head"]:
        # the war for two: the line of this system (wire.c and its part) and meet.c, with PC_MEET; the tests of the line are in wire
        rules_header()
        build("head", CORE + NET + GAME + WIRE_BASE + [WIRE_LINE, HERE / "meet.c", HERE / "head.c"], flags=["-DPC_MEET"] + WIRE_FLAGS,
              links=WIRE_LINKS)
    elif argv == ["alone"]:
        build("head-alone", CORE + NET + GAME + [HERE / "head.c"])
    elif argv[:1] == ["test"] and len(argv) == 2:
        src = HERE / "test" / f"{argv[1]}.c"
        m = re.match(r"/\* with: (.*?) \*/", src.read_text(encoding="utf-8"))
        more = [HERE / "test" / "quiet.c" if w == "quiet" else HERE / w for w in (m.group(1).split() if m else [])]
        has_hand = HERE / "hand.c" in more or "../hand.c" in src.read_text(encoding="utf-8")   # head.c asks the hand: a stub when there is none
        stub = [] if has_hand else [HERE / "test" / "stub-hand.c"]
        if not (HERE / "game.c" in more or "../game.c" in src.read_text(encoding="utf-8")):   # head.c and sdl.c ask the game: a stub
            stub.append(HERE / "test" / "stub-game.c")
        build("test-" + argv[1], CORE + NET + [HERE / "base.c", HERE / "head.c", src] + more + stub)
    elif argv[:1] == ["wire"] and len(argv) == 1:
        wire_tests()
    elif argv in (["sdl"], ["win64"]):
        sdl_program(argv[0])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
