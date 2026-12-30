# Trial maps

Each map is 16 x 16 letters (32 x 32 tiles); a letter is 2 x 2 tiles. `mapgen.py` makes `maps.h` from these texts.

Letters: `.` dust, `s` sand, `d` dark sand (rich: helium too), `r` rock, `b` boulder, `c` crater rim, `i` ice (not used here).

All six have a rock base in the north-west corner (main building at tile 3,3) and one in the south-east (tile 26,27), turned 180 degrees:
letter (row, col) equals letter (15 - row, 15 - col). In `core/test/game.c` the maps are numbers 2 to 7 of the table `MAPS`:
strait 2, islands 3, rims 4, plain 5, boulders 6, poor 7 (0 open and 1 crater are the old ones).

| name (en) | navn (da) | idea (en) | idee (da) |
|---|---|---|---|
| strait | strait / sund | A band of crater rims across the middle with one gap, 4 tiles wide. Walkers must use the gap; hovering units fly over the rims. | Et bælte af kraterrande tværs over midten med ét hul, 4 fliser bredt. Gangere skal gennem hullet; svævere flyver over randene. |
| islands | islands / øer | Rock hills with sand between them. No rims, no boulders. | Klippebakker med sand imellem. Ingen kraterrande og ingen klippeblokke. |
| rims | rims / kraterkransen | A ring of crater rims with a gap at two places around rich dark sand in the middle. | En ring af kraterrande med to huller om den rige mørke sand i midten. |
| plain | plain / sletten | Open ground with much sand. No obstacles but the bases. | Åbent land med meget sand. Ingen forhindringer ud over baserne. |
| boulders | boulders / klippeblokkene | Rough ground: heaps of boulders and a crater rim wall that walkers must go round; hovering units take the short way over it. | Ru grund: klippeblokke og en kraterrand som gangere må gå uden om; svæverne tager den korte vej over. |
| poor | poor / det fattige | Little sand near each base; the rest lies in the middle. | Lidt sand nær hver base; resten ligger i midten. |

## What each map must hold (checked by hand-made scripts, not kept here)

- Sand at least 6000 loads (60 a tile; 4000 for `poor`): plain 22080, islands 12000, strait 10560, poor 9120, rims 8640, boulders 8160.
- Sand within 8 tiles of each base: 7 to 21 tiles.
- At least 5 places for a 3 x 3 building near each base (dust or rock, no sand): 7 to 13 found.
- A way for walkers between the bases (not through boulders or rims).

The bases are at 3,3 and 26,27 as in `game.c`. A main building is 3 x 2 tiles from its top-left tile: 3,3 covers 3-5 x 3-4, and its turn covers 26-28 x 27-28, so 26,27 is the exact turn. `mapgen.py` checks it.

Run a game on one of them: `core/built/game.exe 0 1 5 1 20000` (sides, map number, seed, most ticks).
