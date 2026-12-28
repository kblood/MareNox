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
| `music_frame` | none | One frame (1/50 s). Writes the SID registers, `$D400`-`$D418`. |
| `music_stop` | none | Gates off, `$D418` = 0. Later `music_frame` calls do nothing. |
| `music_borrow3` | A = frames | Voice 3 is the game's for that many frames: the player does not write its registers. The game puts its own values in them; the player writes attack/decay and sustain/release again when voice 3 comes back. |

## Tune data layout

All offsets are from the start of the tune; words are little endian. `tools/music.py encode` writes it.

- Header, 16 bytes: `[0]` speed (frames per row), `[1]` rows, `[2]` volume, `[3]` flags (bit 0 = once),
  `[4]` loop index, `[5]` play list length, `[6]` pattern count, `[7]` instrument count,
  `[8]` word: pattern address table offset, `[10]` word: instrument address table offset,
  `[12]` word: play list offset, `[14]` word: 0.
- Fine frequency table at 16: 97 * 16 words, entry `16 * n + k` = chip frequency of pitch n + k/16 half tones
  (n = 0..96, n = 57 at A-4 = 440 Hz). The player takes n and k from the pitch; the model reads the same words.
  The table is 3104 bytes: it is the largest part of the tune data.
- Pattern address table: one word per pattern. Instrument address table: one word per instrument.
- Play list: one byte per entry, the pattern index.
- Pattern: rows of 9 bytes: 3 cells of `[note code, instrument, gate frames]`.
  Note code 0 = continue, 1 = release, 2 + n = note n.
- Instrument record: 22-byte header (AD, SR, wave count, arp count, arp flags, pulse start/step/from/to,
  vibrato delay/quarter frames/step, slide, filter mode/from/to/step/res/round), then the wave control bytes,
  then the arp offsets (signed half tones).

## Timing rules (the model does the same)

- The voices are updated in turn, 0, 1, 2, then the filter. A voice reads its cell in the frame of its number
  (voice 0 in frame 0, voice 1 in frame 1, voice 2 in frame 2) when the speed is 3 or more: then at most one voice
  reads new data in a frame. At speed 1 or 2 all voices read in frame 0, as before.
- Frequency, pulse and control go out every frame. Attack/decay and sustain/release go out in the frame a note
  starts (and in the first frame after the game gives voice 3 back).

## Memory

- Zero page: 29 bytes at `$20` (section `.zp.music`): tune pointers, temporaries of the voice code.
- Data: 321 bytes: the records (`rec_block`, one per voice and one for the filter, about 90 bytes each, the instrument's
  wave and arp list is copied into each voice's record: 32 bytes) and the player's variables.
- Code: 7595 bytes (`.text`, from the PSID build of the 690-byte test tune). One copy of the voice code per voice
  (macros `VOICE`, `UPD`, `WALK`, `SLIDE`, `START`, `WRITE`): absolute addresses, no index or pointer for the state.
  Before the rewrite the code was about 2.2 KB; the copies are what made it bigger.

## Status

- Selftest (`python tools/music.py --selftest`): the features tune with a voice-3 borrow at frame 150 and a tune change
  at frame 300 (899 frames): all 25 registers equal to the model in every frame. Then all 12 tunes of the game,
  1500 frames each from the start: all 25 registers equal to the model in every frame of every tune.
- Cycles per frame, mos-sim, `music_frame` only (the register dump of the test is not counted), 1500 frames of each tune:

| Tune | Before mean / worst | After mean / worst |
|---|---|---|
| briefing | 2562 / 4034 | 1253 / 2188 |
| defeat | 2619 / 4309 | 1173 / 1961 |
| mandate-battle | 2644 / 4066 | 1267 / 2065 |
| mandate-calm | 2672 / 4572 | 1301 / 2224 |
| mandate-victory | 2666 / 4560 | 1265 / 2233 |
| quorum-battle | 2649 / 4190 | 1179 / 1922 |
| quorum-calm | 2813 / 4239 | 1491 / 2327 |
| quorum-victory | 2956 / 4320 | 1549 / 2185 |
| remnant-battle | 2827 / 4553 | 1360 / 2115 |
| remnant-calm | 2484 / 4487 | 1186 / 2197 |
| remnant-victory | 2891 / 4524 | 1394 / 2203 |
| title | 2098 / 3925 | 1040 / 2020 |
| test features (899 frames with events) | 3531 / 5851 | 1851 / 3476 (mean of the 899 frames of the selftest) |

- Goal 1400 mean and 2200 worst: NOT yet met on every tune. Over the mean: quorum-calm, quorum-victory. Over the worst:
  mandate-calm, mandate-victory, quorum-calm, quorum-victory, remnant-victory (the selftest prints each tune).
- Open: the worst frames are the frames in which a note starts (about 400 cycles for the copy of the instrument) with
  the other voices running every feature (slide, arp, vibrato, pulse walk). The next steps would be to start notes
  in two parts (the copy in the frame after) and to shorten the pulse walk's 16-bit compares.
- Open: the code is now 7.6 KB and each tune carries 3 KB of frequency table. If that is too much for the cartridge,
  the table can be one shared copy in the player (`tools/music.py` would then write it as an include).
