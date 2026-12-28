#!/usr/bin/env python3
"""Makes web/built/mare-nox.html: the whole web game in one file that opens from file:// without a server.

  python web/bundle.py

Steps: web/build.py (core.wasm and data.js), web/scenes-build.py (scenes.js), built/tunes.js (music/*.mus as text),
then esbuild through npx bundles web/main.js with the pictures as data URLs, and index.html gets the script.
Then, to check it: open the file in a browser with ?test=1 (web/shots.mjs does that in CI).
web/built/site/ has the page with music/full/ beside it (the recorded tunes play there over http, not from file://).
"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
BUILT = HERE / "built"
ESBUILD = "esbuild@0.25.5"           # pinned: the bundle is the same on every run
OUT = BUILT / "mare-nox.html"


def run(args):
    print("+", " ".join(str(a) for a in args), flush=True)
    subprocess.run([str(a) for a in args], check=True, cwd=str(ROOT))


def write_tunes():
    """web/built/tunes.js: the tunes as text, by name (music/<name>.mus); sound.js plays them."""
    tunes = {}
    for p in sorted((ROOT / "music").glob("*.mus")):
        tunes[p.stem] = p.read_text(encoding="utf-8")
    BUILT.mkdir(parents=True, exist_ok=True)
    with open(BUILT / "tunes.js", "w", encoding="utf-8", newline="\n") as f:
        f.write("// made by web/bundle.py from music/*.mus\nexport const TUNES = " + json.dumps(tunes, ensure_ascii=False) + ";\n")
    return len(tunes)


def esbuild(entry, out_js):
    npx = shutil.which("npx")
    if not npx:
        raise SystemExit("npx is needed to run esbuild (install node 22)")
    run([npx, "--yes", ESBUILD, str(entry), "--bundle", "--format=iife", "--minify", "--target=es2020",
         "--legal-comments=none", "--loader:.png=dataurl", "--log-level=warning", "--outfile=" + str(out_js)])


def main():
    BUILT.mkdir(parents=True, exist_ok=True)
    run([sys.executable, HERE / "build.py"])
    run([sys.executable, HERE / "scenes-build.py"])
    print("tunes: %d" % write_tunes())
    js = BUILT / "app.js"
    esbuild(HERE / "main.js", js)
    code = js.read_text(encoding="utf-8")
    # a script inside a script must not end early
    code = code.replace("</script", "<\\/script").replace("<!--", "<\\!--")
    html = (HERE / "index.html").read_text(encoding="utf-8")
    if "<!--MN-SCRIPT-->" not in html:
        raise SystemExit("index.html has no <!--MN-SCRIPT--> place")
    html = html.replace("<!--MN-SCRIPT-->", "<script>\n" + code + "\n</script>")
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(html)
    print("%s: %d bytes" % (OUT.relative_to(ROOT).as_posix(), os.path.getsize(OUT)))
    write_site()


def write_site():
    """web/built/site/: the page and the recorded tunes (music/full/) beside it, as the page finds them.
    The one file has no folder: it plays the notes until a folder of tunes is beside it."""
    site = BUILT / "site"
    full = ROOT / "music" / "full"
    shutil.rmtree(site, ignore_errors=True)
    (site / "music").mkdir(parents=True)
    shutil.copy(OUT, site / "mare-nox.html")
    if full.is_dir():
        shutil.copytree(full, site / "music" / "full", ignore=shutil.ignore_patterns("recipe.toml", "README.md", "*.wav"))
    print("%s: the page and music/full" % (site.relative_to(ROOT).as_posix()))


if __name__ == "__main__":
    main()
