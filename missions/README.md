# The missions as rules

One file a mission, `<side>-<nr>.toml`; the story is in `docs/missions/<side>.md`, the rules it may use in `core/mission.h`. All machines play the same 32 x 32 tiles.

    python core/missions.py                    # makes core/missions.h from all of them
    python core/missions.py test [name ...]    # plays them: about 5 seconds each, all at the same time
    python core/missions.py test quorum-1 -v   # one, with what happens and maps on the way
    python core/missions.py test quorum-1 --idle -v    # the same when nobody does anything

A mission is good when: nobody who does nothing wins it; its `play` wins it with at least 4 of 5 seeds, and not before two thirds of the words of the timetable are said; every limit below holds.

```toml
foe = "mandate"            # the enemy. third = true: things of the third side may come too, on the enemy's side
night = 0                  # rows of the night at the start, 0-43; it moves a tile north every 8 s and 12 rows are dark; row y is dark
                           # while 0 <= night + y - 32 < 12 (of 44)
sand = 400                 # ours; also helium, foe_sand, foe_helium. In steps of 10 and 4
clock = 720                # seconds the player sees count down; 0: none. In steps of 8. It ends nothing: say so in win or lose
computer = false           # true: the enemy builds and attacks by itself, as in a war without a mission. It needs its main building
buildings = ["hive"]       # what we may build (ids of rules/roster.toml)
units = ["mote"]           # and make
win = ["helium 200"]       # all of them must be true
hold = 0                   # for so many seconds
lose = ["time 720", "gone 1 core"]     # any of them. Looked at first: "time" in lose and in win at the same second is lost

map = """                  # 16 lines of 16 letters; a letter is 2 x 2 tiles
................           # . dust, s sand, d dark sand, r rock, b boulder, c crater rim, i ice
"""                        # boulders stop all, the rim stops legs and wheels. Tile row and column 0 and 31 are walls

[places]                   # tiles, x from the west, y from the north
base = [4, 26]

[task]                     # at most 3 lines of 36 signs, | between them; also [won], [lost] and any number of [say.<name>]
en = "Raise a hive on the dark sand.|Bank 200 helium in 12 minutes."
da = "..."
```

`timetable`, a line each, times in seconds from the start and in order:

    0    house core @base as core        # it stands; its north-west corner is there. "as" gives a name (at most 8 names a mission)
    0    unit 4 mote @base               # as near to there as there is room; a name goes to the first of them
    180  raise refinery 20,8             # it is begun and must be built
    240  unit 2 trooper @road
    240  attack @base                    # all units put since the last order (at most 8) go there and shoot at what they meet. Or: move, hunt <name>
    240  say hauler
    600  computer on                     # the enemy plays by itself from now on (or off)
    554  stone 90 @mast3                 # 90 damage on 3 x 3 tiles
    300  dust 14,16                      # the 2 x 2 tiles there become dust: a wall opens
    300  rich foe 200 0                  # sand and helium for foe or us
    700  march @base                     # everything of the enemy that can shoot attacks there

Idle fighters help each other: when somebody is hit, all of the same side who stand within 7 tiles of the one who shot come. Small waves against
a camp that stands together are lost; test with `--idle`. Remnant units use shafts and hide by themselves (`core/README.md`, "Rules as built").

Conditions for `win` and `lose`:

    time 720 | helium 200 | sand 1000
    gone 2 mast1 mast2       at least 2 of these are destroyed
    at 3 eye a b c @exit     at least 3 of these are within 2 tiles of there
    no-houses foe            it has none left, and the timetable brings no more
    no-fighters us
    free 3 @ring             no unit of the enemy within 3 tiles
    stand 1 @switch          one of our fighters within 1 tile
    houses 2 thorn | units 6 spark

`play` shows that it can be won. Each text is a list of its own; all lists run side by side, each does its next line as soon as it can:

    build hive 12,20         waits until it can be paid and has room
    make 3 spark             where they are made, one order after the other
    field 14,22              all our hives and refineries gather there
    wait 200                 until this second
    until units 6 spark      any condition from above
    army attack @landing     every fighter; or move
    send eye move @exit      a named one, or a kind: send stilt attack 20,9
    hunt eye trooper1        a named one after a named enemy; "army" for all
    fire glass @freight      the big weapon
    again                    from the top of this list
```
