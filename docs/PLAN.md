# The plan

1. **Papers and tools** (now): story, missions, units, balance, music, scenes, pictures, and the first program on a C64.
2. **The trial**: one map, Quorum against Mandate, a hive, a hauler, three buildings a side, one battle, on the C64. If it plays well there, it plays everywhere.
3. The Remnant with its tunnels; all buildings; a computer player; six missions.
4. The same core on Windows, Linux and the web (Bevy or bevy-retro's window), on the Amiga (rust-amiga) and DOS (rust-dos).
5. The rest of the campaigns.

**One core.** The rules are C89 in `core/`, whole numbers only, no library, no memory asked for: llvm-mos builds it for the C64, clang for DOS, the web and the PC, GCC for the
Amiga. After every tick a checksum of the state is the same everywhere. `games/pyramid` of bevy-retro already works this way.

## Who owns what
Everybody writes only in their own folders. Shared papers (`docs/GAME.md`, `STORY.md`, `ART.md`, `MUSIC.md`, `SCENES.md`, `C64.md`, `rules/roster.toml`) are changed by the
coordinator alone; a wish for a change goes into the lane's report.

| Lane | Owns |
|---|---|
| world | docs/WORLD.md |
| missions | docs/missions/ (story), missions/ (rules) |
| units | docs/UNITS.md |
| balance | balance/fight.py, docs/BALANCE-FIGHTS.md |
| economy | balance/economy.py, docs/BALANCE-ECONOMY.md |
| scenes | scenes/ |
| scene player | tools/scene.py |
| music tool | tools/music.py, c64/music/ |
| composers | music/<their tunes>.mus |
| core | core/ |
| C64 game | c64/game/, c64/test/ |
| pictures | art/<side>/, art/ground/, art/effects/, art/scenes/ as the coordinator says |

All lanes work in the same checkout, `C:/Devstuff/GameDev/MareNox`, branch `main`. Commit only your own files, named one by one or as your folder:
`git add <paths> && git commit -m "..." -- <paths> && git push`. Never `git add -A`, never pull, rebase, stash, reset, checkout or force here: others are writing beside you. If git says
that `index.lock` exists, wait 5 seconds and try again; never delete it. Never kill processes you did not start. No sound is played.

## Version 0.2

The version in progress is **0.2.0**: its section of [CHANGELOG.md](../CHANGELOG.md) is the players' list, and the
release texts in `packages/` and `dos/README.TXT` name it. The changes are measured from the state that the 0.1.0 section
describes. 0.1.0 has not been published.

**What 0.2 holds.**
- Saves: Amiga war saves in two places on the disk, with Continue on the title; the game time in a PC save no longer
  wraps (save version 2, older saves refused); a war that ends while its words are up is kept on the PC.
- Controls: the speed keys work on Windows, Linux and DOS; Ctrl with 1 to 9 makes a group on the Amiga; the arrow keys
  move the map on the Amiga; the Amiga's speeds 2 and 4 run at two and four times the normal pace.
- Rules: a war where both sides lose their last building in one tick is a draw; a mine does not make sand buildable;
  a whisper into a full side takes no machine.
- The computer levels (`core/ai.c`): easy pays less and waits 6.8 minutes; normal pays the Mandate 6 eighths and waits
  3.2 minutes; hard pays the Quorum 8 eighths and its Remnant diggers keep normal's pace. Computer shaft and mast aims
  use the enemy main building only once it has been seen.
- Missions: the scripts and the task texts of the 18 missions, checked against the game (the mission files, `missions/`).
- Words: one name per thing on the PC, the web and the C64; a second reading of the Danish texts.
- The public site: play, story and docs pages for each version, in English and Danish.

**What is done.** On `next` at commit 8732b3c, measured on this PC:
- `python core/test/run.py`: exit 0, rules 75 hold on the PC and on the 6502; fight, walk and game checksums the same;
  missions 18; computer games 144; saved games 10 402 bytes on the PC and 9 170 on the 6502; a million junk orders, sum
  07c6 on the PC and in WebAssembly.
- `python core/missions.py test`: 18 of 18 ok.
- `python c64/game/build.py`: 64 of 64 banks. `python c64/game/test.py`: exit 0, 28 parts, all well, the rich part
  included.
- `node --test web/test/*.test.mjs` after `web/build.py`: 215 tests, all pass.
- The Docs checks (`tools/check_missions.py`, `tools/check_art.py`, `scenes/check.py`, `tools/test/test_workflows.py`,
  `tools/full_music.py check`, `tools/check_release_texts.py 0.2.0`) pass on this PC.

**What is open.**
- The Amiga, DOS and C64 versions have not run on their real machines. Windows and Linux have not run with real sound
  devices.
- The Amiga's second floppy drive (DF1) is not tested. The Amiga figures in `docs/AMIGA.md` come from the runs named there
  and were not measured again for this text.
- The save path of the C64 cartridge on a C64 Ultimate is untried.
- Balance: a good player against hard wins 29.4 % (226 of 768), against a target of 40 to 70 % (`docs/BALANCE.md`,
  "Final figures, seeds 1001-1016"). Computer against computer on map 801 gives the leading side 61.4 % (limit 62).
- The public play page (`site/docs/play.html`) still says that + and - do not work in 0.1.0. They work on Windows, Linux
  and DOS in this version.

**Questions for the owner.**
- Should the first public release be 0.2.0, with 0.1.0 never published?
- Should the release go out with the "not tested on real hardware" lines as they are, or wait for runs on a real Amiga,
  a C64 and a 486?
- Is the rich-war check (normal grows by 15 units from an empty start; a crowd of 36 holds the pace) the test for normal's
  armies, or should a longer war be measured as well?
- Should the target of 40 to 70 % against hard change, or the hard level?
- The computer still sees more than a player at every level: `army()` reads the enemy's whole building list (hard marches
  at the first building when none is seen), and `aim_place()` aims a turret at the enemy's main building, seen or not.
  Both are written as exceptions in the header of `core/ai.c`. Do they stay?
- The Amiga's make.py keeps 12 KB free in the chip part and in the slow part (`FREE_LEFT`), and the slow part had 15 828
  bytes free in the build of commit 76ee038 (its message). Does the floor stay where it is?
- Should the public play page change with this version, and when?
