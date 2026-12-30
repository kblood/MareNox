# Windows, Linux and DOS: one program

320 x 200 dots, 256 colours, C89, whole numbers only. On Windows and Linux the picture stands in a window (SDL2), each dot made 2, 3 or 4 times as large, never smoothed;
under DOS it is VGA mode 13h on a 486 with 8 MB. Same look, same data file, same rules (`core/`, with missions). The pictures are the **fine** set halved (every 2 x 2
block has one colour, so nothing is lost): tiles of 16 x 16.

`pc/pc.h` is the contract: read it first. Nobody but the coordinator changes it, `pc/base.c`, `pc/head.c`, `pc/pack.py`, `pc/words.py`; wishes go in the report.
`pc/words.toml` is everybody's: append only, add your keys at the end and commit at once.

| Lane | Owns |
|---|---|
| platform | `pc/sdl.c`, `pc/build.py`, `pc/package.py`, `.github/workflows/pc.yml` |
| DOS | `dos/`, `docs/DOS.md`, `.github/workflows/dos.yml` |
| view | `pc/view.c`, `pc/pack_art.py`, `pc/test/view.c` |
| hand | `pc/hand.c`, `pc/test/hand.c` |
| sound | `pc/snd.c`, `pc/pack_sound.py`, `pc/test/snd.c` |
| story | `pc/story.c`, `pc/pack_story.py`, `pc/test/story.c` |
| joiner (after them) | `pc/game.c`, then all of `pc/` |

## Build and look, on any machine, without a window
    python pc/pack.py                              # pc/built/MARENOX.DAT
    python pc/build.py test view                   # pc/built/test-view(.exe): one part with the core and head.c
    ./pc/built/test-view test-results/my.txt       # plays a script: wait, move, click, key, shot FILE.png (pc/head.c)
    python pc/build.py head                        # the whole game without a window
Run from the repository's root. A picture is 20 ms on `head.c`'s clock whatever the machine, so every run is the same. Look at your pictures (PNG) enlarged.

## The screen
| | |
|---|---|
| 0,0 320 x 8 | strip: sand, helium, power made and used, the mission's clock |
| 0,8 240 x 192 | the map: 15 x 12 tiles, scrolls dot by dot |
| 240,8 80 x 192 | panel: small map 64 x 64 at 248,10; below it what is chosen, and what can be built or made as pictures (2 beside each other), with price; whatever does not fit scrolls |

Units glide: a unit that made its step at tick t stands `alpha` of the way between its old and its new tile (event `NOX_EV_STEP`; until `u_wake`, at most 40 ticks).
What stands in `docs/WEB.md` about view, hand and sound (fog, night, buildings that grow, damage, choice, groups, keys, messages, near and far) holds here too, and `web/*.js` shows
how it was done. Colours: the view draws ground and buildings in 1..32, adds 32 at night (ground only) and 64 where nobody looks now; `team0`-`team3` become `C_TEAM + 4 * side`.

## The budget on a 486 (66 MHz, VGA on the local bus)
The picture is 64 000 bytes; 25 pictures a second must hold with 80 units, 35 is the wish. So: ground is copied row by row in whole tiles (memcpy of 16, no test a dot); only
sprites test for the transparent dot, and pack_art.py stores them as runs (skip, count, dots); panel and strip are drawn again only where something changed... but `scr`
is the whole truth: whoever changes a part draws it whole. No division a dot, no floats. A tick of the core takes about 5 ms there.
Data: at most 4 MB together, all of it in memory.
The sound: 11 025 samples a second under DOS, 44 100 in the window; `snd_mix` may use a tenth of a 486 at 11 025.

## Who draws the pointer
`hand.c`, last of all, in the war; `story.c` and the menus their own.

## The wire

The line to the relay on Windows and Linux (docs/MULTIPLAYER.md, "Machine by machine"; the relay's messages are in docs/RELAY.md).
The game's picture never waits for it: the system's calls run in a thread of their own.

| File | Does |
|---|---|
| `pc/wire.h` | the contract: open, state, send, take, close (whole messages only) |
| `pc/wire_int.h` | between the queues and the systems' parts; only `pc/wire*.c` and the wire tests include it |
| `pc/wire.c` | the queues, the state and the thread, the same on both systems |
| `pc/wire_win.c` | Windows: a WebSocket over TLS from the system's WinHTTP (Windows 8 and later), loaded at the first use, so the game still starts without it |
| `pc/wire_linux.c` | Linux: TCP from the system's sockets; TLS from the system's OpenSSL, opened with dlopen at the first use (`libssl.so.3`, or `libssl.so.1.1`). The relay's certificate and name are checked against the system's store; a failed check ends the line. Without OpenSSL the line is not opened and the game goes on alone |
| `pc/wire_ws.c`, `pc/wire_ws.h` | WebSocket (RFC 6455) as the client needs it, by hand, with no I/O, no memory and no clock |
| `pc/test/wire/wire_test.c`, `wire_war.c`, `fuzz.c`, `run.mjs` | the tests: the line, nonsense servers, the relay, TLS (trusted, untrusted, another name), a 200000-stream fuzz, two seats of a war |

Build and test (Linux and Windows, no window):

```sh
python pc/build.py wire                          # pc/built/wire: the wire tests (C89, -Werror)
node pc/test/wire/run.mjs pc/built/wire          # Windows: the TLS checks are on Linux only
node pc/test/wire/run.mjs pc/built/wire --tls    # Linux (CI): with TLS against a certificate made in the job
```

**Linux and the system's OpenSSL.** Playing together on Linux needs OpenSSL 3 or 1.1 on the system (`libssl.so.3` or
`libssl.so.1.1`). Most desktops have one. Without it the Together page says that the line is not safe and plays alone.
The package does not carry OpenSSL.

**Sizes (Windows, clang, measured 2026-12-30 on this PC):** the window program `marenox.exe` was 566,272 bytes at v0.2.0
and is 647,168 bytes now (+80,896, about 14 %); the headless program `head.exe` was 478,208 and is 563,712 (+85,504).
Linux sizes were not measured on this PC.

## Together

Two people play one war from two machines: the program of this file and the page in the browser can meet in one room.
The room, the seats and the orders go through the relay (`relay/`, docs/RELAY.md); the war itself is the same core on
both ends (`core/`), and the engine that counts steps and compares sums is `net/net.c` (docs/MULTIPLAYER.md, "How it works").

| File | Does |
|---|---|
| `pc/meet.h`, `pc/meet.c` | the line of a war for two: the room made or joined, both seats ready, seat 0 begins the war, the steps due by the clock (100 ms, 50 at double speed), a lost line tried again (1, 2, 4, 8, 8 ... seconds, five minutes), the room's end. C89; built only with `PC_MEET` |
| `pc/game.c` (the Together part) | the war's callbacks for the engine: the orders go through `link_do`, the sums through `nox_checksum32`, and the page's words (wait line, pause, speed, give up, draw, look, the chosen units of the shared side) |
| `pc/head.c`, `pc/test/two.mjs`, `pc/test/cross.mjs`, `pc/test/screen.mjs` | the test programs: `head make URL script` and `head join URL CODE script` play a war by script; `--shared` makes the host's war the shared side; `--relay URL` is the room's pages |
| `pc/test/war_sums.py` | the same war on every machine: the smoke scripts' dumps, compared between the Linux and Windows jobs |

How to test (no window needed):

```sh
python pc/build.py head                          # pc/built/head(.exe)
node pc/test/two.mjs                             # two head programs through a relay on 127.0.0.1: a duel, a cut line, two refusals
node pc/test/screen.mjs                          # the war's screen with two heads: the wait line, the menu's pause, give up, looks, the end words
node pc/test/cross.mjs                           # the PC program against the page's engine in node, both ways, duel and shared (needs python web/build.py)
python pc/test/war_sums.py test-results/sums     # the dumps of the smoke wars (same bytes on Linux and Windows: the same-machines job)
```

In CI, `pc.yml` runs `two.mjs` and `cross.mjs` on Linux, `cross.mjs` on Windows (the web core and the data file come from the
Linux job), and `war_sums.py` on both systems; the job `same-machines` compares the two folders with `diff -r`.

**Not yet tested:** a war between two real machines (the relay here is on 127.0.0.1); delay and loss on the real line; the
Windows package as a player's install with the relay on the web server; a hidden window (its clock). The shared side with
two real players has been played by scripts only.
