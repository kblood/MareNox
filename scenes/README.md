# Scenes: the stories between the missions

Text files that tell the story: one `.scene` file a scene. Format and commands: [docs/SCENES.md](../docs/SCENES.md). Names of pictures, faces and parts:
[docs/PICTURES.md](../docs/PICTURES.md). Tunes: [docs/MUSIC.md](../docs/MUSIC.md). Check everything with `python scenes/check.py` (exit 1 on a fault).

## The scenes
| Scene | When | Length | Picture ends |
|---|---|---|---|
| `intro` | first start, before mission 1 | 78 s in Danish, 77 s in English (check.py) | title, earthgrid, hall, moonrise, lastship, mine, marenox, landing, core |
| `win-quorum`, `win-mandate`, `win-remnant` | a won mission of that side | 10 s each | masts, landing, mine |
| `defeat` | a lost mission | 8 s | defeat |
| `end-quorum` | the Quorum's last mission (the vote) | 45 s, two branches | end-quorum |
| `end-mandate` | the Mandate's last mission | 54 s | end-mandate |
| `end-remnant` | the Remnant's last mission | 52 s | end-remnant |
| `end-hidden` | all three campaigns done | 45 s | end-hidden |

Times are at the Danish text; the English one is within a second of it. Times are counted by the check, not by hand.

## Motifs that come back (keep them, do not explain them)
- **The lamp not lit.** Intro: a lamp on a string in the mine. End-quorum: the middle lamp of the hall stays dark, and the player may light it or not.
- **The telephone nobody takes.** End-hidden: the blinking phone, Mr. Vale's call, nobody answers. Briefings may show the phone, never answered.
- **The names.** End-remnant: six names read on the radio, one by one; Old Bo is "not on the list". Win-remnant: he is on it now. Invent new names
  for every new scene, never a real person's.
- **451 to 449.** The 2058 vote. Intro core: "Nej: 451. Ja: 449." End-quorum: "We remember the 449."
- **Asking, not forcing.** "You can only ask them." (intro). "You never asked." (end-mandate). Use it, do not repeat it word for word.
- **The shadow** runs north, one line at a time: intro, end-quorum, defeat. Always the picture's own `effect shadow 5.0`.

## Who speaks
- **Quorum**: Tally, in numbers, no anger: `face tally left`. Short sentences, "we", counts.
- **Mandate**: Commander Ines Okafor-Lund, `face ines right`, and the radio: "Over." "Over and out." Clipped, a little rough.
- **Remnant**: Old Bo, `face bo right`, low, "this one". Signe Marr (19, `face signe left`) is in the Remnant's scenes too, and may
  speak in briefings, but never with Bo in the same scene: only one face shows at a time.
- **Mr. Vale**: only in end-hidden. Friendly, short, never explains.

## Rules for the briefings (written after these scenes)
- Pictures for briefings: `brief-quorum`, `brief-mandate`, `brief-remnant`. Tune: `briefing`. Transitions from SCENES.md only.
- Max 3 lines of 36 signs per `say`. Always `say da` then `say en` on the next line. Danish with æ ø å, never é or quotes inside text.
- 15 to 30 seconds per briefing. Two moving things at most; a line of colour, a part, or a shadow is enough.
- Do not describe what the picture shows; say what the mission needs. Dry, short, no speeches.
- No `wait key`. Times are seconds. Finish with `end`.
- Do not copy a line from the end scenes or the intro. A new motif needs a line in this README first.

## Model of time (check.py)
Letters at 25 a second (`|` not counted), a picture change 0.5 s, `wait` as written. Parts and effects run beside the text and must not
be meant to last longer than the scene. A `choose` is timed per branch; each branch must end with `end`.

## Open points
- Music files and picture files do not exist yet; the check reads the names from the docs only.
- One face at a time; the player's format for two faces is not decided. Wish for the scene player: say what `face` does when two come.
- `effect flash` and `effect shake` take an optional time; the player must choose its default.
