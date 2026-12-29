# Release

A release is the files of one commit of main, named for players, checked, and put on GitHub. The workflow is
`.github/workflows/release.yml`; it is started by hand. The changelog is `CHANGELOG.md`, one section a version.

## What goes in a release
Files are named `mare-nox-VERSION-PLATFORM`, for example `mare-nox-0.1.0-windows.zip`:

| File | Made by (the run it comes from) | Inside |
|---|---|---|
| `-windows.zip` | pc.yml, job Linux (the artifact `pc-linux`) | `mare-nox/`: `marenox.exe`, `SDL2.dll`, `MARENOX.DAT`, tunes, `README.txt`, `licences/` |
| `-linux.tar.gz` | pc.yml, job Linux (`pc-linux`) | `mare-nox/`: `marenox`, `libSDL2-2.0.so.0`, `MARENOX.DAT`, tunes, desktop entry, icon, `README.txt`, `licences/` |
| `-dos.zip` | dos.yml (`dos`) | `MARENOX.EXE`, `MARENOX.DAT`, `README.TXT` |
| `-c64.crt` | c64.yml (`c64-game`) | the EasyFlash cartridge image |
| `-amiga.adf` | amiga.yml (`amiga-bench`), only when that run is green on the same commit | `mare-nox-amiga.adf`, the 880 KB disk |
| `-web.zip` | web.yml (`web-shots`) | the page `mare-nox.html` and `music/full/` beside it |
| `SHA256SUMS.txt` | the workflow | the checksum of every file above |
| `RELEASE_NOTES.md` | the workflow | the version's section of `CHANGELOG.md`, the commit and the run ids |

The workflow builds nothing. It takes the files from the artifacts of the runs above, so the same build and the same
checks that ran on the commit are the ones that ship.

## The commit
- Without a commit given, the workflow takes the newest commit on main (of the last 300) that has a **green** run of
  pc.yml, dos.yml, c64.yml and web.yml. All of the files come from that commit, and the notes say which commit it is.
- A commit given (the `commit` input, a full id on main) is used as it is; its four runs must be green.
- amiga.yml is optional. Its run must be green on the same commit; if it is not, the release has no Amiga disk and
  the notes say so.
- A commit with no runs (a docs-only change does not start the code workflows) is passed over. This is by design: the
  files always come from a commit that was built and tested.

## Running it
1. Put the version's section in `CHANGELOG.md` on main: a line `## 0.1.0` and the text under it.
2. Actions, Release, Run workflow. Enter the version (like `0.1.0`), and `publish` = **no**.
3. The run checks every file and uploads one artifact, `mare-nox-VERSION`, with the files, `SHA256SUMS.txt` and the notes.
   Download it and check it by hand: sizes, that the zips open, that `sha256sum -c SHA256SUMS.txt` is OK.
4. Only when that is right: run it again with `publish` = **yes**. It makes the tag `vVERSION` on the picked commit and
   the GitHub release with the files, the checksums and the notes. It stops if the tag or the release exists already.

Publishing is the owner's step. A release with `publish` = yes is public at once: check the artifact first.

## What the checks look at
- The version is `N.N.N`, and CHANGELOG.md has its section.
- The four required runs and the optional Amiga run are green on the same commit; their artifacts are there.
- Each zip and tar opens without a damaged member.
- The Windows package holds the program, `SDL2.dll`, the data file, the tunes and the licences (SDL2, dr_mp3, the
  repository's two licences). The Linux package holds the same, with the SDL2 library.
- The DOS zip holds the program, the data file and the README.
- The web zip holds the page and the tunes.
- The cartridge starts with the `C64 CARTRIDGE` header; the Amiga disk is 901 120 bytes.
- The checksums match.
- A DOS zip without a `licences/` folder is a warning, not a failure (see Licences).

## Licences
Each package carries the licence texts of what is in it: the Windows and Linux packages carry SDL2 (zlib licence) and
dr_mp3 (public domain or MIT-0), and both carry the repository's two licences. The DOS package does not yet carry the
texts of Open Watcom (Sybase Open Watcom Public Licence) and DOS/32 Advanced DOS Extender; docs/DOS.md lists them, and
the release shows a warning until they are added. Not checked by a lawyer.

## When a run is red
A release is made only from green runs. If the picked commit is missing a green run, push a fix (or re-run the
workflow of that platform) and start the release again; a `commit` input can pick an older green commit, if one has
all the runs.
