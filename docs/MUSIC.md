# Music

Dark science fiction: slow, low, much space, one thing that glitters. Composed by us, for the three voices of the SID, and played from the same text on every
machine. No melody, bass line or chord row taken from an existing piece.

## The tunes: `music/<name>.mus`
| Name | When | Length |
|---|---|---|
| title | the title page | 60-90 s, loops |
| briefing | before a mission | 30-45 s, loops |
| `<side>-calm` | nobody shoots | 60-90 s, loops |
| `<side>-battle` | fighting | 45-60 s, loops |
| `<side>-victory` | won | 10-20 s, once, may end on a held chord |
| defeat | lost | 10 s, once |

| Side | Sound |
|---|---|
| Quorum | exact, cold: pulse waves that slowly change width, arpeggios like a machine counting (groups of 9), ring modulation like glass. Minor with a raised fourth |
| Mandate | heavy and human: a low saw through the filter, a drum like a heartbeat in a helmet, a slow trumpet-like line that nearly becomes a march |
| Remnant | wood, metal, breath: triangle and noise, struck pipes, an uneven beat (7/8), a small tune somebody hums. The only side that has warmth |

`calm` and `battle` of a side have the **same speed, the same rows in a pattern and the same key**: the game changes from one to the other at the end of a pattern, and it must sound
as if it had been meant. Battle keeps the calm tune's motif in another voice. Sounds of the game take voice 3 for a moment, so the tune must stand on voices 1 and 2.

## The text
```
tune quorum-calm
speed 6                 # frames (1/50 s) a row; 2 to 15
rows 32                 # rows a pattern: the same for all patterns of a tune
once                    # only for tunes that do not loop
loop 2                  # begins again at the third entry of `play` (0 is the first)

instrument glass
  wave tri+ring         # one form a frame, the last one stays: "noi pul pul tri" ; forms: tri saw pul noi, with +ring or +sync; "off" is silent
  pulse 2048 step 24 from 512 to 3584     # start, change a frame, turns round at the ends
  adsr 2 9 8 10         # attack decay sustain release, 0-15 as on the chip
  arp 0 3 7             # half tones added, one a frame, round and round. "arp 12 0 stay" runs once and keeps the last
  vibrato 20 speed 5 after 12   # depth in hundredths of a half tone, frames for a quarter wave, frames before it begins
  slide 30              # hundredths of a half tone a frame from the note before to this one
  filter lp from 20 to 90 step 1 res 8    # lp bp hp; cutoff 0-255; walks from-to, then stays; "round" at the end: walks back and forth
end

pattern A
  C-2 bass | ...       | G-4 glass
  ...      | D#3 pad   | ---
  C-2 bass /3 | ...    | ...        # /3: only for 3 frames, then released
end

play A A B C
```
Three columns are the three voices. `C-2`: note and octave 0-7, sharps as `C#2`, A-4 is 440 Hz. `...`: goes on. `---`: released. A pattern has exactly `rows` lines. `volume 0-15` before
`play` sets the loudness (12 if missing). `#` after a space begins a remark, except inside a note. There is one filter: the last note begun with a filter instrument owns it, and only
that instrument's voice goes through it.

## The tool: `tools/music.py`
- `python tools/music.py check music/x.mus` : faults with line numbers; length in seconds; notes a voice; how many bytes.
- `... wav music/x.mus built/x.wav` : what the chip would play (own model of the SID with envelopes and filter, 44.1 kHz).
- `... sid music/x.mus built/x.sid` : a PSID for PAL with our own player, for SID players and a real C64.
- `... data music/x.mus built/x.bin` : what the game's player on the C64 reads. Layout in `c64/music/README.md`.
Tests are silent: nothing here ever plays a sound by itself; it only writes files.
