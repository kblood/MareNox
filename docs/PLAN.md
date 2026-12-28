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
