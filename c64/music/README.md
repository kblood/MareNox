# C64 music player (SID)

The 6502 side of the music tool. `tools/music.py` writes the tune data, models the player in Python and
checks this player against the model, frame by frame, in `mos-sim` (llvm-mos). Music format: `docs/MUSIC.md`.

## Files

- `music.s`: the player (llvm-mos assembler). Entries below.
- `psid.s`, `psid.ld`: a PSID file around the player. The payload loads at `$1000`; `psid_init` starts the tune,
  the play routine is `music_frame` (50 times a second, PAL). `python tools/music.py sid TUNE OUT.sid` builds it.

## Entries (music.s)

| Entry | Input | What it does |
|---|---|---|
| `music_start` | A, X = address of tune data (lo, hi) | Clears the voice and filter records, starts the tune at its first pattern. |
| `music_change` | A, X = tune | Switches at the end of the pattern that plays now; at once if the tune has ended; ignored after `music_stop`. |
| `music_frame` | none | One frame (1/50 s). Writes all 25 SID registers, `$D400`-`$D418`. |
| `music_stop` | none | Gates off, `$D418` = 0. Later `music_frame` calls do nothing. |
| `music_borrow3` | A = frames | Voice 3 is the game's for that many frames: the player does not write its registers. |

## Tune data layout

All offsets are from the start of the tune; words are little endian. `tools/music.py encode` writes it.

- Header, 16 bytes: `[0]` speed (frames per row), `[1]` rows, `[2]` volume, `[3]` flags (bit 0 = once),
  `[4]` loop index, `[5]` play list length, `[6]` pattern count, `[7]` instrument count,
  `[8]` word: pattern address table offset (306), `[10]` word: instrument address table offset,
  `[12]` word: play list offset, `[14]` word: 0.
- Pitch table at 16: 97 words, `T[n]` = chip frequency of pitch n = 0..96, with n = 57 at A-4 (440 Hz).
  Then 96 bytes `Dq[n]` = (T[n+1]-T[n]) >> 4 for the fine steps.
- Pattern address table: one word per pattern. Instrument address table: one word per instrument.
- Play list: one byte per entry, the pattern index.
- Pattern: rows of 9 bytes: 3 cells of `[note code, instrument, gate frames]`.
  Note code 0 = continue, 1 = release, 2 + n = note n.
- Instrument record: 22-byte header (AD, SR, wave count, arp count, arp flags, pulse start/step/from/to,
  vibrato delay/quarter frames/step, slide, filter mode/from/to/step/res/round), then the wave control bytes,
  then the arp offsets (signed half tones).

## Memory

- Zero page: 22 bytes at `$20` (section `.zp.music`): tune pointers, the instrument, cell and record pointers.
- Data: `music_rec` (4 records of 40 bytes: voices 0-2, then the filter) and the player's variables.
- Code: about 2.2 KB. The PSID payload is about 2.9 KB with the 690-byte test tune.

## Status

- All 25 registers match the Python model in every frame of the 899-frame test (`features` tune with a voice-3
  borrow at frame 150 and a tune change at frame 300). Run: `python tools/music.py --selftest`.
- Cycles: NOT yet within budget. Measured in mos-sim with the test harness (its register dump costs about 520
  cycles a frame): mean 3531, worst 5851 cycles a frame. The goal is 1400 at worst. The costs are mostly
  `upd_voice` (about 550 per voice a frame: the frequency multiply, vibrato, arp, wave, walk) and the note starts.
  Reaching the goal needs one voice routine per voice with absolute addresses, and a precomputed fine-pitch table.
