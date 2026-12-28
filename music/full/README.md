# Full music: recorded tunes for the PC, Windows and web games

The PC, Windows and web games play these recorded tunes. DOS, C64 and Amiga keep playing the notes
of `music/*.mus`. A tune with no file here is played from its `.mus` as before.

## Files
- `<name>.mp3`: 44.1 kHz stereo, 128 kbit/s constant, about -16 LUFS (integrated, ITU-R BS.1770),
  true peak under -1 dBTP (the tool aims at -1.3 dBTP so the MP3 overshoot stays under -1).
- `music.json`: per tune `{"start": S, "loop": L, "seconds": T}` in seconds of the MP3.
  `loop` 0 means the tune is played once; then `start` is 0.
- `recipe.toml`: one line per tune, the way it was made (see the comments in the file).

## Playing a looped tune
Playing begins at 0. A loop tune is: the intro (before S), 0.5 s of the loop's end (just before S), the
loop (S to S+L), and 0.5 s of the loop's beginning (after S+L). The player plays to S+L and jumps back
to S. The 0.5 s on each side give a little room if a decoder shifts everything by a few milliseconds.
A tune that is not in this folder is played from its `.mus`. Change between calm and battle: a
cross-fade of about 1 s.

## Where the WAVs come from
The source WAVs are not in git (`*.wav` and `/test-results/` are ignored). They were made with OpenAI's
sound generation, from our own written descriptions of each tune. The recipe names the WAV path
(relative to the repo folder).

## How a tune is made or replaced
1. Put a 48 kHz stereo WAV on disk. Find the first downbeat and the bar length:
   `python tools/full_music.py beat WAV BPM`.
2. Set the tune's line in `recipe.toml`: `wav`, `start` (a downbeat, at least 0.5 s in), `length`
   (loop length in seconds, a whole number of bars), `mode` (`loop` or `once`), `free` (usually
   false), `gain` (trim, dB), `xfade_ms` (10 to 60).
   A tune that turns round at a downbeat takes `turn` = that downbeat and `start` = a second later: the
   tool carries the sound on past the turn, so both sides of the jump are the same sound.
3. `python tools/full_music.py make NAME` writes `NAME.mp3` and its line in `music.json`. It prints the
   seam it found (shift in ms and its score; a score near 1 is a seam that continues as music).
4. `python tools/full_music.py check NAME` decodes the MP3 and measures it: length against the json,
   loudness, true peak, clipping, silence, and the level across the jump.
5. Commit `recipe.toml`, the `.mp3` and `music.json`. Keep the WAV out of git.

`make` needs numpy, scipy, soundfile and lameenc (`pip install --user lameenc`; LAME is LGPL and is
only a tool here, it is not shipped). `check` decodes through libsndfile's MP3 support.

## Notes on the measures
- The seam search (`free` false) keeps the loop length exact and moves the start up to 40 ms to where the
  sound after the loop end goes on like the sound at S (correlation of 50 ms windows). `free` true lets the
  length move up to 40 ms the same way. Each seam is cross-faded (equal power, 10 to 60 ms) so the last
  sample of the loop comes out where the sample before S was.
- The MP3 encoder adds no gapless information, so a decoder starts about 1105 samples (25 ms) late. The
  tool measures the decoded file, so the loudness is set on what the decoder plays.
- The jump check compares what the jump goes to with what the file goes on with (fault above 1 dB or under
  0.95 likeness). The click figure is information only: a downbeat after a quiet end reads high by itself.
- Single peaks are turned down by a limiter (at most 6 dB), so one hard stroke does not make a tune quiet.
