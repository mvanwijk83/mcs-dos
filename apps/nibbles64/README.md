# Nibbles for MCS-DOS

Single-player C64 adaptation of the supplied QBasic NIBBLES.BAS, originally
copyright (C) Microsoft Corporation 1990. The game runs as a native
[MCS-DOS 2.3 application](../../NATIVE.md). No RAM expansion is needed.

## Play

Mount `dev/native.d64`, select its drive and type `NIBBLES.COM`. You can
also copy [nibbles.com](nibbles.com) to a disk as a PRG. Launch it from
MCS-DOS, since it depends on the active shell display and return gateway.

Guide Sammy through the numbers 1 to 9 in sequence. Move onto the digit
to collect it. Each pickup adds its value to your score and twice its
value to the growth queue. Collecting 9 advances the level and resets
Sammy's length. A complete level earns 45 points. Hitting a wall or
your own body costs 10 points and one of five lives. Restart that level
at 1. Scores can go negative.

| Action | Keyboard | Joystick in port 2 |
|---|---|---|
| Continue from the title | Any key except quit | Fire |
| Set skill, 1–100 | Type a number, then Return | Tap left or right, then fire |
| Speed up with each new level | Y or N | Left for yes, fire for no |
| Select monitor | M or C | Left for mono, fire for color |
| Start or resume | Space | Fire |
| Steer | W, A, S, D | Up, left, down, right |
| Pause | P | — |
| Play again | Y or N | Fire for yes, left for no |
| Return to DOS | Q or RUN/STOP | Choose no at game over |

Sammy keeps moving after you release a direction. A direct reversal is
ignored. Try the default skill of 40 first. The last obstacle pattern
repeats from level 10 onward, as in the BASIC source.

## Build and test

Run these commands from the repository root with the [Oscar64 SDK](../../sdk/README.md)
configured. The first command only needs Node.js and Oscar64. The disk
tests also use ca65, ld65, VICE and a built development cartridge.

```text
node apps/nibbles64/build.js
node tests/nibbles.js
node tests/nibbles.js --ntsc
node tests/native-examples.js --publish
```

The [build script](build.js) compiles [nibbles.c](nibbles.c), keeps the
map and listing under `build/nibbles64`, and puts the COM next to the source.
The disk build includes NIBBLES as a separate interactive program so
DEMO.BAT can still finish unattended.

## Porting notes

* The score line occupies row zero. The walls enclose a 38×22 interior.
  Each move covers one square 8×8 character in either direction. All ten
  layouts use roughly half the original width and height. The corner
  openings in level 5 and the gaps in the dotted walls remain passable.
* One byte per screen position records empty space, wall or snake. Standard
  text mode uses reverse spaces with individual cell colors. The game saves
  192 bytes of the active font for the dialog edges and a sprite pattern.
  Six expanded sprites behind the text provide the dialog background.
* Two 256-byte circular arrays hold the body coordinates. The upper bound
  before the level resets is 2 + 2 × (1 + … + 9) = 92. Halving growth
  preserves roughly the same board coverage as the half-height version.
  No heap is needed.
* The KERNAL jiffy clock replaces BASIC's machine-speed calibration loop.
  Each move averages (116 − skill) / 8 jiffies. At 60 ticks per second
  this gives about 4.2 cells/s at skill 1, 6.3 at 40 and 30 at 100.
  The optional acceleration adds five skill points per cleared level up
  to 100. This implements the original Y/N prompt's intent. The supplied
  listing checks for P there, a choice the prompt never accepts.
* SID voice 1 uses a 50% pulse and separate PAL and NTSC pitch tables.
  The opening, round-start, pickup and collision phrases follow the
  original PLAY commands. The sequencer advances during input polling.
* The game uses KERNAL input and direct hardware access. On exit it
  silences the SID, restores the font, sprite pointers and VIC settings,
  clears the screen and returns status zero via MCS-DOS EXIT.
