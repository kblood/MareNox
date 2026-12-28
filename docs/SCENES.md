# The stories between missions

Pictures, few words, music, and small tricks that a C64 does well. Fancy means: something always moves, and nothing is in a hurry. One text file a scene, one program that
plays it on the PC and draws what a C64 would show, and later one player on each machine.

## The text: `scenes/<name>.scene`
```
scene intro
music title
picture earthrise dissolve      # cut | fade | wipe | dissolve | scan (line by line, as a bad transmission)
part capsule 40 60 to 120 48 in 6.0   # a moving part from art/scenes/parts, from x y to x y (0-319, 0-151) in seconds; frames run at 6 a second
stars 3                         # layers of stars behind the picture's black (0 to 3)
say da "2061. Jorden er løbet tør|for plads til at tænke."
say en "2061. Earth has run out|of room to think."
wait 2.0                        # after the text has been written, or `wait key`
face tally left                 # a speaker's face; its mouth moves while `say` writes
effect glitch 0.4               # glitch | flash | shake | tint blue 2.0 | shadow 5.0 (the night runs over the picture) | scanlines on/off
sound beep                      # blip beep hum rumble door radio
clear                           # parts and faces away
choose da "Tænd" "Sluk" en "On" "Off" -> lights_on lights_off    # goes on at a mark, sets a flag of that name
mark lights_on
end
```
`|` ends a line. At most 3 lines of 36 signs; æ ø å are in the letters. Always `da` and `en` together. Letters come one by one, 25 a second.

## What the C64 can do here, so use it
- Picture: multicolour bitmap, 160 x 152 seen, black below it for the text. Loading the next one takes about half a second: hide it behind `scan` or `glitch`.
- Up to 8 parts beside each other on a line (each 24 x 21, double size possible), for free: ships, lamps, a hand, dust, the cursor of a terminal.
- Colour changes at a line, 50 times a second: horizon light, scan lines, the shadow running over the ground, alarm light. The cheapest strong effect there is.
- Shaking and sliding the whole picture by up to 7 dots.
- A face of 64 x 64 whose mouth has 3 states: change of letters or 4 sprites.
- Not: full moving pictures, zooms, turning, half-transparency.
