# The web version (also Windows and Linux until they have their own window)

One page, no server needed: `web/built/mare-nox.html` holds everything (rules core as WebAssembly, pictures, tunes, scenes) and starts by a double click.
The look is the **fine** picture set, big square dots, never smoothed. The rules are the core's alone: the page never keeps its own copy of a rule.

## Files and who calls whom
| File | What | Gives |
|---|---|---|
| `web/build.py`, `web/glue.c` | core to `built/core.wasm`, roster to `built/data.js` | |
| `web/core.js` | the core with names: read it first | `loadCore()` |
| `web/view.js` | draws the map | `createView(canvas, core, opt)` |
| `web/ui.js` | hand and panel | `createUI(opt)` |
| `web/sound.js` | tunes and effects | `createSound()` |
| `web/story.js` | plays `scenes/*.scene` | `createStory(opt)` |
| `web/main.js` | menu, clock, war, end | |
| `web/bundle.py` | everything into one file | `built/mare-nox.html` |

`me` is the player's slot, 0 or 1; the enemy is `me ^ 1`. Languages: `da` and `en`, every word on the screen in both, from `web/texts.js` (`export const TEXT = {key: {en, da}}`; each
module may add its own keys there: append only, one line a key).

### view.js
```
const view = createView(canvas, core, {me, lang, images});
view.resize(cssWidth, cssHeight)
view.camera = {x, y, zoom}          // x, y: the tile (may be a fraction) in the canvas's upper left corner; zoom 1, 2 or 3: 32, 64, 96 dots a tile
view.toTile(px, py) -> {x, y}       // fractions
view.events(list)                   // once after every core.tick(), with core.events()
view.draw(alpha, ui)                // alpha 0..1: how far we are into the next tick; ui: see below
view.minimap(ctx, x, y, size, ui)
loadImages() -> Promise<images>     // all of art/*/fine, as data already in the bundle
```
Units glide: a unit that made its step at tick t stands `alpha` of the way between its old and new tile; the step lasts until `u_wake` (at most 40 ticks). Sheets: `docs/ART.md` and `docs/GROUND.md`
(five headings, the other three mirrored; heading from `u_dir`; when it shoots it faces its target). Buildings: pictures 1-4 follow `b_left` against the roster's `seconds * 10 / 4`, 5 and 6
take turns when done, 7 below half health, and rubble for a while where it stood. What lies in fog: never seen is black; seen before shows ground and nothing alive, darker;
seen now is clear. The night is a colour change of the ground with one hard edge, not a grey film (`NIGHT_COLOURS` in `tools/board.py`). Health bar over what is hurt or chosen. Shots, booms, dust, scorch from the
events. The player only sees shots and deaths in cells he sees.

### ui.js
```
const ui = createUI({root, canvas, core, view, sound, lang, me});
ui.selected   Set of unit numbers      ui.building   chosen building or null
ui.placing    kind being placed or null   ui.box   {x0, y0, x1, y1} in tiles or null     ui.aim   building about to fire its big weapon or null
ui.frame()    once a picture: scrolling, panel        ui.tick()    once after every core tick: messages, drops the dead from the choice
ui.destroy()
```
Mouse: left chooses or drags a box; with units chosen, left on ground or enemy orders (attack-move on ground when A is held or the attack button is on), the right button cancels a placing or an aim first, else orders the chosen units that take orders, and with none of those it lets go of the building and the choice; wheel
zooms; the edge of the screen, arrows, WASD and middle drag scroll; Ctrl+1-9 makes a group, 1-9 calls it, twice centres; Esc lets go; space goes to the last alarm; P pauses. Double click chooses all
of that kind on the screen. Touch: tap, drag, two fingers scroll and zoom; the buttons 1 2 3 over the map (a tap calls a group, a second tap looks at it, a hold of half a second stores the chosen units; `web/gbar.mjs` places them, `web/test/gbar.test.mjs` checks the place). They show where any pointer is coarse (a touch laptop too), never on a fine-pointer desktop, where the keys do the groups. Panel on the right (below on narrow screens): small map on top, sand, helium and power, then what can be built or made
with picture, price and what it needs, greyed with the reason when it cannot. The panel is where Dune-like games live or die: everything reachable in two clicks.

### sound.js
```
const sound = await createSound();   sound.unlock()   // on the first click
sound.music(name | null, {fade})     // names: music/*.mus       sound.effect(name, {near: 0..1})
sound.volume = {music, effects}      sound.muted = true | false
```
Tunes are played live by the same SID model as `tools/music.py`, from the `.mus` files. **The default in every automatic test is muted.** Muted stops the recorded tune; when sound comes back it starts again from the beginning.
A `music.json` or a tune file that fails to load is tried again the next time that tune is asked for.

### story.js
```
const story = createStory({canvas, lang, sound});
await story.play('quorum-1')  -> {picks: [1, 2]}       // key or click: next text; Esc: leave
```
The same timing and pictures as `tools/scene.py`, with its C64 look.

### main.js
Menu (title picture, tune `title`): *Free war* (your side, enemy, map, seed), *Watch* (two computers), *Story* (the intro and the briefings that exist), language, sound. Battle: 10 ticks a second whatever the
picture rate, speed x1, x2, x4; music `<side>-calm`, `<side>-battle` from the first shot near ones own until 12 s without one, `<side>-victory` or `defeat` at the end; the end screen shows time, made,
lost. `?test=1&a=0&b=1&map=0&seed=1&ticks=600&lang=da` starts muted, plays that many ticks at once, draws one picture and sets `document.title` to `ready`: for the pictures the build machine takes.

## How two play
Two people, one war, two browsers (`web/together.mjs`, `web/room.mjs`, `web/room-page.mjs`, `web/war-two.mjs`; the relay in `relay/`, see `docs/RELAY.md`).
The war is the same on both pages: each page runs the whole war, and the players send each other only their orders (`docs/MULTIPLAYER.md`).

1. **Make a room.** On the title, Together, then Make a room. The page shows the code (six letters) and a link to the room. The link is
   the game's address with `#room=CODE` after it, so the other player can open it directly. Copy it with Copy the link (the page says so
   when the browser lets it copy; otherwise the link is selected to copy by hand).
2. **Join.** The other player opens the link, or Together, then Join with a code, and types the code (small letters and spaces are fine).
   Both pages say who is here.
3. **Kind and sides.** The host chooses the kind of war: against each other, or side by side against the computer. It also chooses the map
   and the sides. The relay draws the corners and the night, so the two pages never disagree on them.
4. **Ready and start.** Each player presses I am ready. The host presses Start the war once both are ready. The war screen comes up on both pages
   at the same step.
5. **In the war.** The mouse and the keys are as in a war alone: click to choose, right-click to order, the build and make lists, M lays mines,
   S stops, Esc clears. The top bar has the war menu (Pause, Offer a draw, Give up, Leave), the speed (x1 and x2; only the host sets it), and
   Look here (then a click on the map, or Alt with a click), which puts a mark on the other player's map.
6. **When the other is gone.** A line that stands still for one second shows "Waiting for the other player" with the seconds; after ten
   seconds the host is asked whether the computer should take the other side (Let the computer take over, Go on waiting, Leave). A
   line that is lost is tried again by the page on its own; the page says so and says when it is back.
7. **The end.** Victory, Defeat or Draw, the time, the units made and lost, as in a war alone. Give up ends the war for the other side as
   a win. A draw needs both players to agree. Back to the menu leaves the room.

Leaving the page during a war together asks first: the other player's war goes on without you, and the computer may take your side.

Tests: `node --test web/test/war-two.test.mjs` (two real engines through the relay in node) and `node web/two.mjs web/built/mare-nox.html
test-results/shots` in the `two` job of `web.yml` (two browsers, one English and one Danish on a phone-sized page, through the real relay).
The pictures are `test-results/shots/two-*.png`, the report `two-report.txt`. Nothing here runs on the owner's PC.

*Measured in the `two` job on 2026-12-31 (GitHub, Chromium; a link joins the room in Firefox and WebKit too):* with 40 ms of delay each way an
order is answered in 170 ms (median; 90 %: 198 ms) at double speed, and neither page waited over 100 ms. The sums of both pages are equal at every
50th step. The whole table is in docs/MULTIPLAYER.md. **Not measured:** a tab that the browser itself has hidden. The test browsers do not hide
one, so the page is told that it is hidden and its timers run once a second; it still kept 20 steps a second.

The autosave of a war alone stays when a war together ends: a war together writes none and takes none away.

## Tests
`node web/test.mjs`: whole games have the PC's checksums. `.github/workflows/web.yml`: builds, runs the tests, opens the bundle in a browser without a window, takes pictures and clicks through a
battle; fails on any error in the console. Then `web/play.mjs` (the campaign and orders with the mouse), `web/ends.mjs` (a won and a lost
mission with their end boxes, the sixth mission's scenes, the hidden ending in Danish, Save, a reload, Continue, a saved file loaded again)
`web/breaks.mjs` (two tabs keep both progress marks; a storage that refuses every write says so at Save and the war goes on;
a cut save is refused in words at Continue),
and `web/music.mjs` (the recorded tunes over http: the title in the menu, calm and battle in a battle, the loop jump, mute, and the page from file://).
Browsers are never started on the owner's PC.
