# Release

A release is the files of one commit of main, named for players, checked, and put on GitHub. The workflow is
`.github/workflows/release.yml`; it is started by hand. The changelog is `CHANGELOG.md`, one section a version.

## What goes in a release
Files are named `mare-nox-VERSION-PLATFORM`, for example `mare-nox-0.1.0-windows.zip`. Every package has a README in
English, then in Danish: the Windows and Linux packages take `packages/windows-linux.txt`, the C64 and Amiga zips
`packages/c64.txt` and `packages/amiga.txt`, the web zip `packages/web.txt`, and the DOS zip has `dos/README.TXT`.
The texts are checked by `tools/check_release_texts.py` (in the Docs workflow and at the start of this release).

| File | Made by (the run it comes from) | Inside |
|---|---|---|
| `-windows.zip` | pc.yml, job Linux (the artifact `pc-linux`) | `mare-nox/`: `marenox.exe`, `SDL2.dll`, `MARENOX.DAT`, `music/full/`, `README.txt`, `licences/` |
| `-linux.tar.gz` | pc.yml, job Linux (`pc-linux`) | `mare-nox/`: `marenox`, `libSDL2-2.0.so.0`, `MARENOX.DAT`, `music/full/`, desktop entry, icon, `README.txt`, `licences/` |
| `-dos.zip` | dos.yml (`dos`) | `MARENOX.EXE`, `MARENOX.DAT`, `README.TXT` (ASCII, CRLF), `licences/` |
| `-c64.zip` | c64.yml (`c64-game`): the cartridge `marenox.crt`; the zip is made by the release | `mare-nox.crt`, `README.txt`, `licences/` |
| `-amiga.zip` | amiga.yml (`amiga-bench`), only when that run is green on the same commit; the zip is made by the release | `mare-nox-amiga.adf` (the 880 KB disk), `README.txt` (Latin-1), `licences/` |
| `-web.zip` | web.yml (`web-shots`): the folder `web/built/site/` | `mare-nox.html`, `music/full/`, `README.txt`, `licences/` |
| `SHA256SUMS.txt` | the workflow | the checksum of every file above |
| `RELEASE_NOTES.md` | the workflow | the version's section of `CHANGELOG.md`, the commit and the run ids |

The workflow builds nothing. It takes the files from the artifacts of the runs above, so the same build and the same
checks that ran on the commit are the ones that ship. The READMEs of the zips it makes come from `packages/` at the
commit picked (below), and `tools/check_release_texts.py` runs on them first.

## The commit
- Without a commit given, the workflow takes the newest commit on main (of the last 300) that has a **green** run of
  pc.yml, dos.yml, c64.yml, web.yml and docs.yml. All of the files come from that commit, and the notes say which commit it is.
- A commit given (the `commit` input, a full id on main) is used as it is; its five runs must be green.
- amiga.yml is optional. Its run must be green on the same commit; if it is not, the release has no Amiga disk and
  the notes say so.
- The code workflows start only when their own files change, so the newest commit on main may lack some of the runs. Then
  the release stops and says so, instead of taking an older commit with older notes: start the missing workflows on main by
  hand (Actions, the workflow, Run workflow; amiga.yml too when the release shall have the disk), or give a commit.

## Running it
1. Put the version's section in `CHANGELOG.md` on main: a line `## 0.1.0` and the text under it. Its READMEs are in
   `packages/` and `dos/README.TXT`; `python tools/check_release_texts.py 0.1.0` checks them. The run reads the section
   and the READMEs from the picked commit, the same commit as the files, so they must be on main before its runs.
2. Actions, Release, Run workflow. Enter the version (like `0.1.0`), and `publish` = **no**.
3. The run checks every file and uploads one artifact, `mare-nox-VERSION`, with the files, `SHA256SUMS.txt` and the notes.
   Download it and check it by hand: sizes, that the zips open, that `sha256sum -c SHA256SUMS.txt` is OK.
4. Only when that is right: run it again with `publish` = **yes**, with the `commit` input set to the commit the checked
   artifact's notes name (the `## The commit` line of the run summary) and the `reviewed` input set to the id of the
   publish = **no** run you checked (the number in its URL). The workflow stops unless that run is a green Release run of
   that commit. It then makes the tag `vVERSION` on that commit and the GitHub release with the files of the reviewed run,
   the checksums and the notes, so what you checked is what is published. It stops if the tag or the release exists already.

Publishing is the owner's step. A release with `publish` = yes is public at once: check the artifact first.

## What the checks look at
- The version is `N.N.N`, and CHANGELOG.md has its section; the texts pass `tools/check_release_texts.py`.
- The five required runs (pc, dos, c64, web and docs) and the optional Amiga run are green on the same commit; their artifacts are there.
- With publish = yes, the reviewed run is the one published: the commit given is its commit, and the files are its files.
- Each zip and tar opens without a damaged member.
- The Windows package holds the program, `SDL2.dll`, the data file, the tunes, the README and the licences (SDL2, dr_mp3,
  the repository's two licences). The Linux package holds the same, with the SDL2 library and the desktop entry.
- The DOS zip holds the program, the data file, the README (plain ASCII, CRLF) and the licence texts of Open Watcom and
  DOS/32A. A DOS zip without them fails the release.
- The C64 zip holds the cartridge, which starts with the `C64 CARTRIDGE` header, and its README.
- The Amiga zip, when present, holds the disk (901 120 bytes) and its README.
- The web zip holds the page, the tunes and its README.
- The checksums match.

## Licences
Each package carries the licence texts of what is in it: the Windows and Linux packages carry SDL2 (zlib licence) and
dr_mp3 (public domain or MIT-0), and every package carries the repository's two licences. The DOS
package carries the texts of Open Watcom (Sybase Open Watcom Public Licence 1.0) and DOS/32 Advanced DOS Extender
(`dos/licences/`, put in the zip by `dos/build.py`). Not checked by a lawyer; read them before a sale.

## When a run is red
A release is made only from green runs. If the picked commit is missing a green run, push a fix (or re-run the
workflow of that platform) and start the release again; a `commit` input can pick an older green commit, if one has
all the runs.
