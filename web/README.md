# Mare Nox on the web

One file, `built/mare-nox.html` (about 1.25 MB): open it with a double click. No server, no packages at run time.

## Build and check

```
python web/build.py              # the rules core to WebAssembly, the names and prices from rules/roster.toml
python web/scenes-build.py       # the story scenes
python web/bundle.py             # everything into built/mare-nox.html (esbuild 0.25.5 through npx)
node --test web/test/*.test.mjs  # the modules, in node (no browser); campaign.test.mjs builds core/test/mission.c with clang
node web/test.mjs                # the web core gives the same games as the PC build (needs core/built/game)
```

The saves and the progress when they break (two tabs, a full storage, a cut save) are checked by `node web/breaks.mjs`.
The browser check is `node web/shots.mjs web/built/mare-nox.html test-results/shots` (Playwright 1.52.0, Chromium). It takes the
campaign's pictures too (the menu, a side's missions, the briefing, the first three missions at the start and after 60 s, a won
and a lost end). It runs
only on GitHub Actions (`.github/workflows/web.yml`): the pictures and the bundle go to the branch `web-shots`.
Any error in the page or the console fails the run.
The layout is measured in the page too (`web/layout.mjs`): seven screens (title, sides, missions of a side, briefing, a war
with a chosen building, a war at night, a victory) at 390 x 844, 360 x 640, 844 x 390, 1280 x 720 and 1920 x 1080, the numbers
in `layout.txt` beside the pictures. The page is only measured there; the rules are judged in node by `judgeLayout`, and
`node --test web/test/layout.test.mjs` breaks each rule with made-up numbers. The rules: a phone's buttons are 44 css px (the
title and the sides on a phone on its side too); every menu button is wholly in the window and the menu does not scroll; the
words 13 px or more; the menu's buttons as wide as the title's on a phone held up; the top line of a war is one row; the
bars above and below the map take at most 45 % of a phone held up; a build row is whole when it is inside the panel and the
window, and a war shows at least one whole row (two at 390 x 844) without scrolling; on a phone the rows that can be bought come
first; a row says a thing once; the small map is 120 px held up and 100 px on a phone on its side; the victory box is over the
map only (not over the panel or the top bar); nothing is wider than the window; on a desktop the menus and the briefing use
60 % of the width (50 % at 1920).

## How to play (en)

**Menu.** *Campaign* is the story in order: three sides of six missions. *Trial battle* is you against the computer.
*Watch two computers* plays two computers and lets you look. *Story* plays the introduction and the briefings.
*Language* and *Sound* are on the menu. The language is kept in the browser for the next visit (a save made in Danish continues in Danish).

**Campaign.** Choose a side, then a mission. A done mission is ticked; the next one after a win is open, the others are
locked. Each mission starts with its briefing (the first time, the introduction before it). The war shows three lines of
task at the start; *Task* shows them again. The clock (when the mission has one) shows the time left. The timetable's
words come in a line over the bottom of the map, one at a time. *Menu* leaves the war for the list of missions.
The end shows what was said; *Next* goes on with the win and the next briefing, *Again* plays the same mission with a new
seed, *Missions* goes back to the list. Progress is kept in the browser; when the browser refuses storage (a file opened from
a private window, for example), it lives for this visit only. *open all* at the foot of the campaign menu opens every
mission (for looking; it does not count as won). The hidden ending comes when the sixth mission of all three sides is won.
What a mission lets you build and make is the mission's own; the rest is not on the build and make lists.

**Tips.** A free war shows its tips one at a time in the message line of the panel, the same words as the PC: the goal at 5 s, the first collector, the power, the first fighter, sand piling up, dark sand, a scout. Each shows once in a war, 20 s apart, never over an alarm. *Advice: off* on the title switches them off; the choice is kept in the browser. *How to play* is on the title and in a war (beside Attack and Pause, the war stands still while its seven pages are open).

**Saved games.** In a war, *Save* keeps it in the browser and *File* downloads it as a file. The title has *Continue* (one line for each save the browser holds, the newest first: the manual save and the autosave,
with its side, mission or free war, map, game time and date) and *Load a saved game file*. The page also saves by itself every two
minutes of a war and when the page is hidden. A damaged or cut file is refused with a sentence, and the war on the screen stays.

**Trial battle.** Choose your side (*You play*), the enemy (*Against*), a map, a seed (the same seed gives the same game) and the computer's
level: *Easy* first, then the one you chose last (kept in the browser).
*Start* begins. The top bar has *Menu*, the speed (x1, x2, x4) and the clock (game minutes and seconds).

**The map.** Left click chooses a unit or a building. Drag a box to choose several units. With units chosen, a click on
the ground moves them, a click on an enemy attacks it; the *Attack* button makes a click on the ground attack-move.
Right click cancels a placing or an aim first, else orders the chosen units; with none of them to order it lets go of the building and the choice. The wheel zooms. Scroll with the edge of the screen, the arrows, WASD or a middle drag.
Ctrl+1 to 9 makes a group, 1 to 9 calls it, twice centres on it. Esc lets go. Space goes to the last alarm. P pauses.
On a phone: tap, drag, two fingers to scroll and zoom. A second finger while a box is drawn takes the box away.
A big weapon (the glass, the driver, the hammer) is aimed by two taps on a touch screen: the first shows a ring where it hits,
the second on the same place fires; a tap elsewhere moves the ring. *Cancel* over the map's lower edge lets go of an aim or of a
building to place (a mouse: one click fires, right click cancels). With units chosen, the row *Attack*, *Stop*, *Clear* stands
above the lists: *Stop* sends the units to stop where they are (S does the same), *Clear* empties the choice (Esc too).
On a touch screen (any pointer coarse, so also a touch laptop with a trackpad), upright or lying, three 44 px buttons *1 2 3* stand
over a corner of the map (`gbar.mjs` places them clear of the bars, the mission words, the panel, Cancel and the middle of the map).
The page reads the rectangles only where the buttons show (never on a desktop). The sizes of the words are the CSS's numbers in the
node test, not a browser measure; the browser check is play.mjs (main only). A tap calls a group, a second tap soon after looks at it; a hold of half a
second stores the chosen units. A filled group shows how many of its units live; an empty one looks empty. They show only with
units chosen or a filled group, and not after the war.

**The panel** (right, or below on a phone). The small map is on top. Under it: sand, helium and power ("made, used").
Then what you have chosen: its health, its queue and its list. *Build* lists the buildings of your side with the price and
the time; a building in grey says why it cannot be built yet (*too little sand*, *needs Hive*, *no signal here*).
Click a building in the list, then a green square on the map. A building that makes units shows its list under the
selection; click a unit to queue it.

**Your units and enemies.** Your units and buildings have a cyan ring or a cyan bar under them; the enemy's are red.
Bars over a unit show its health when it is hurt or chosen (green, amber, red as it gets low).

**Power.** Buildings use power and some make it. With less power than is used, everything goes at half pace; the panel
says so.

**Sand and helium.** Sand pays for most things. Each side gathers it in its own way: Quorum with motes from a hive
(give the hive a field by a click on the ground), Mandate with haulers to a refinery, Remnant with borers. A main building
scrapes together a little sand by itself.

**Night.** A band of shadow moves from south to north. Solar power gives nothing in it and everybody sees less.

**The end.** A battle ends when the core says one side has won. The end screen shows time, made, lost and alive; *Play again*
starts the same battle again.

## Recorded music
The page plays the recorded tunes of `music/full/` (see `music/full/README.md`) when that folder is beside the page: `web/built/site/`
has the page and the folder together. A tune with no file plays from its `.mus` notes, and so does a tune until its file has loaded.
The files load over http only: a page opened from `file://` cannot read them, so it plays the notes. Muted, the recorded tune is stopped
and it starts again from its beginning when the sound comes back. A failed read is tried again the next time the tune is asked for.
`node web/music.mjs web/built/site test-results/shots` checks it in the browser (CI only).

## Not there yet
- The scripted battles (web/battle-shots.mjs) play one battle per side; their balance is not judged here.
- No sound is checked in the build; the sound test runs in node.
- Most of the map is black until it has been seen (the fog is the game; a minimap of the known land is not there).
- Watch mode is checked by picture only; the mouse play in the check covers the Quorum side's hive and the trial setup.
- Frame time in a real browser is not measured.
- Languages: English and Danish only.
- The touch check (play.mjs part 4) makes its taps by Chrome's touch emulation; the aim ring of a big weapon is checked in node only
  (no charged big weapon is reachable in the play check's war in time). The groups 1 2 3 are checked for size and place at
  844 x 390 and 390 x 844 (play.mjs); the node test `web/test/gbar.test.mjs` checks the place at six sizes.
- The missions' clock is in seconds (`g_limit`), the timetable's times in seconds as in `missions/README.md`.
- The campaign's picture check is by picture only; the layout of the words over the map is seen in the CI pictures.
