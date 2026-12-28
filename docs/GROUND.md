# Sheets of ground and effects
Sizes in tiles stand in `tools/check_art.py` (`GROUND`, `EFFECTS`). Order: left to right, then the next row.

| Sheet | Tiles |
|---|---|
| dust | 4 kinds that can lie beside each other in any order |
| sand | row 1: full, 4 kinds; row 2: half empty, 4 kinds |
| dark | the same for the rich, dark sand with a little violet glitter |
| rock | 16 pictures numbered by which neighbours are rock too: +1 north, +2 east, +4 south, +8 west |
| boulder | whole, whole (other shape), cracked, broken |
| rim | crater rim, 16 as for rock |
| ice | 4 kinds |
| scorch | burnt ground after fire, 4 kinds, laid over other ground |
| wall | rampart of burnt sand, 16 as for rock |

Effects, frames in a row: `boom` 6, `bigboom` 8, `smoke` 6, `puff` 6 (dust behind wheels; hangs long, no air), `spark` 4; `shot` = 2 frames each for bullet, rocket, thrown
rock, laser; `beam` 4 (the burning glass); `cursor` = the four corners of a frame as one tile, at rest, at rest 2, "attack here", "go here".
There is no air: explosions are quick white flashes, sparks in straight lines and dust that falls back in arcs. No fireballs, no mushroom clouds.

**Night** changes only the ground's own colours, on every machine: on the C64 the two shared colours, in the fine set `dust0`-`dust4` and `helium0` (table `NIGHT_COLOURS` in
`tools/board.py`; an Amiga does it with the copper). Units and buildings keep their colours and shine. So: no unit may depend on dust colours for its outline.
`python tools/board.py test-results/board.png` lays everything out as a moment of the game and prints how well each unit stands out: at least 60 in sun and night, both sets.
