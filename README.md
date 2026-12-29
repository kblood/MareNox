# Mare Nox (working title)

Mare Nox is a small real-time strategy game about a war for the Moon, with three sides, three ways of living and one
shadow that never stops moving. One set of rules runs on the Commodore 64, the Amiga, DOS, Windows, Linux and the web.
A web version is online at https://www.dionysus.dk/bevy/marenox/.

The first release is [version 0.1.0](https://github.com/kblood/MareNox/releases/tag/v0.1.0). The version in progress is 0.2.0. Its player's notes are in [CHANGELOG.md](CHANGELOG.md), and the
release procedure is in [docs/RELEASE.md](docs/RELEASE.md).

## Versions

| Version | Runs on | How to get it (release files `mare-nox-VERSION-...`) | State |
|---|---|---|---|
| Windows | A 64-bit Windows PC; a mouse. Which Windows versions it runs on is not tested yet | `-windows.zip`: unzip the folder, start `marenox.exe` | The whole game. Checked in CI on virtual screens, without sound. Real sound devices not tried |
| Linux | A desktop with SDL2 | `-linux.tar.gz`: unpack, run `./marenox` | As Windows; the SDL2 library is in the package |
| DOS | A 486 with 8 MB, VGA mode 13h, a mouse driver; a Sound Blaster 8 bit is optional | `-dos.zip`: `MARENOX.EXE`, `MARENOX.DAT`, `README.TXT`, run `MARENOX` | The same rules and pictures as Windows, checked in DOSBox-X and run on the 486 core of a MiSTer, without mouse and sound there. Not run on a real 486 |
| Commodore 64 | A PAL C64 with a joystick in port 2, a 1351 mouse in port 1 or the keyboard alone, and an EasyFlash cartridge or a C64 Ultimate | `-c64.zip`: `mare-nox.crt` for a cartridge | The intro, the campaign, the free war without a task, saved wars on the cartridge. Checked in VICE and in our Python model of the C64 (not a machine). Run on the C64 core of a MiSTer with joystick, mouse and keys: the intro, the menus, the start of a mission, Save and Continue. Not run on a real cartridge |
| Amiga | An A500 with 512 KB chip and 512 KB slow RAM at `$C00000` (1 MB in all), or an A1200 | `-amiga.zip`: `mare-nox-amiga.adf`, boots from DF0 (only when the release has it) | The campaign and the free war. Two war saves, won missions, language and sound level are saved on the disk. Campaign and free war checked in vAmiga and on a MiSTer (A500 with Kickstart 1.3, A1200 with Kickstart 3.1). War saves checked on the host. Not run on a real Amiga |
| Web | A current browser | `-web.zip`: open `mare-nox.html`; or the page online (above) | The whole game in one page, the watch of two computers, saves in the browser's storage. Checked in headless Chromium |

Each package carries a README in English, then in Danish. The release also has `SHA256SUMS.txt`.

## Repository

- [docs/PLAN.md](docs/PLAN.md): how the work is split, who owns which folder
- [docs/GAME.md](docs/GAME.md): the rules of the game
- [rules/roster.toml](rules/roster.toml): every number of every unit and building, the only place where they stand
- [docs/STORY.md](docs/STORY.md): the world, the people, the campaigns
- [docs/MUSIC.md](docs/MUSIC.md), [docs/ART.md](docs/ART.md), [docs/SCENES.md](docs/SCENES.md): formats and style
- [docs/PC.md](docs/PC.md), [docs/DOS.md](docs/DOS.md), [docs/C64.md](docs/C64.md), [docs/AMIGA.md](docs/AMIGA.md),
  [docs/WEB.md](docs/WEB.md): the platforms
- [docs/RELEASE.md](docs/RELEASE.md): how a release is made and checked; [CHANGELOG.md](CHANGELOG.md): what each version has
- [packages/](packages/) and [dos/README.TXT](dos/README.TXT): the players' READMEs, checked by `tools/check_release_texts.py`

Names, numbers and rules are our own, and nothing is taken from another strategy game. The tunes are composed by us; the
recorded tunes were made with OpenAI's sound generation, and the large story pictures with an image generator, then cut and
checked by us (see [docs/MUSIC.md](docs/MUSIC.md) and [docs/ART.md](docs/ART.md)).

## Licence

MIT or Apache-2.0, as you like. The texts are in [LICENSE-MIT](LICENSE-MIT) and [LICENSE-APACHE](LICENSE-APACHE).
