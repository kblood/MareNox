# Pictures

Everything is seen from above, light from the upper left, the ground dark and quiet, so that what matters glows. Two sets of everything:

| Set | For | Tile | Colours |
|---|---|---|---|
| **fine** | Amiga, DOS, PC, web | 32 x 32, drawn on a grid of 2 x 2 dots: every 2 x 2 block has one colour, so the picture is really 16 x 16 and a tool can halve it for Amiga and DOS | the 32 of `art/palette.json` |
| **c64** | C64 | 8 x 16, each dot is seen twice as wide | see below |

Transparent is alpha 0, everything else alpha 255. No half-transparent edges, no smoothing, no drop shadow outside the tile. PNG, RGBA.
`python tools/check_art.py` says what is wrong. **Nothing counts as done before it says OK.**

## The look of the sides
| Side | Shapes | Colours (fine) | On the C64 (a cell's one free colour) |
|---|---|---|---|
| Quorum | thin legs, petals, triangles, nothing with a front seat; hangs together like frost | black-blue metal, cyan and white light | cyan (3), white (1) |
| Mandate | square, bolted, wheels, hazard stripes, windows with light in them | light grey, orange-yellow, red lamps | yellow (7), red (2) |
| Remnant | round, patched, welded from other things, chimneys, cloth | rust, green lamps, warm windows | green (5), yellow (7) |

Each side must be told from the others by its **outline alone**. Team colour: the four dots `team0`-`team3` in the palette are changed by the game; use them for a
stripe or lamp on everything (about a tenth of the picture).

## Units: `art/<side>/fine/units/<id>.png` and `art/<side>/c64/units/<id>.png`
| | cell | columns | rows |
|---|---|---|---|
| fine | 32 x 32 | 5: N, NE, E, SE, S (the others are mirrored) | 4: move a, move b, shoot or work, wreck |
| c64 | 8 x 16 | 4: N, E, S, W | 3: move a, move b, shoot or work |

So fine is 160 x 128 and c64 32 x 48. A unit fills 60 to 90 % of its cell. "Move b" must differ visibly: legs, wheels, a light.

## Buildings: `art/<side>/fine/buildings/<id>.png` and `.../c64/buildings/<id>.png`
A row of 8 pictures of the whole building, each (tiles wide x 32) x (tiles high x 32), on the C64 (tiles wide x 8) x (tiles high x 16):
1 foundation, 2 frame, 3 walls and crane, 4 nearly done, 5 done, 6 done (second picture: a light, a turning part), 7 damaged with smoke, 8 rubble.
**The building of a building is the show**: every side builds in its own way. The Quorum's unfold and grow from one point like ice; the Mandate's are bolted together from
crates by a crane; the Remnant's are pushed up from below out of a hole.

## Ground: `art/ground/fine/*.png`, `art/ground/c64/*.png`
Sheets as `tools/check_art.py` lists them. Tiles must join on all sides.

## C64 rules for units, buildings and ground (multicolour letters)
A cell is 4 dots wide (8 of the screen) and 8 high. In each cell: transparent (the ground's colour shines through), black, light grey, and **one** more colour, the same for the
whole cell: white, red, cyan, purple, green, blue or yellow. Exact values:
`black #000000, light grey #b2b2b2, white #ffffff, red #842f2a, cyan #78cbc6, purple #994da6, green #5aa34c, blue #3e31a2, yellow #eada70`.
Draw it anew by hand for this size; a shrunk picture is mud. Big shapes, black outline where it helps, one bright dot that lives.

## Big pictures: `art/scenes/<name>.png` (320 x 200)
For the stories between missions. Any colours. The lowest 48 dots stay black: the text stands there. Dark pictures with one light in them, few big shapes, much black: the C64 gets
its version from the same picture by a tool (160 x 152, 3 colours and black in each cell of 4 x 8), and only what is simple survives that. No letters in the
pictures. No real persons, no logos.
Parts that move lie by themselves as `art/scenes/parts/<name>.png`, frames in a row, each frame 24 x 21 (or a multiple), at most 3 colours and transparent.
Speakers: `art/scenes/faces/<name>.png`, 4 frames of 64 x 64 in a row: still, mouth half, mouth open, blink. Only the mouth or eyes differ.

## How to draw
Large pictures: with the image generator, then cut to size and look at them. Small ones (units, buildings, ground): never shrink a generated picture and call it done. Set them
dot for dot, by a script or as text, using generated pictures as models if that helps. Look at each sheet enlarged 6 times before it is delivered, and keep the enlarged sheet
as `look.png` in the lane's folder `art/<lane>/`.
Original designs only: nothing that somebody would know from a film or another game.
