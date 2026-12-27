# Grim Fandango for Tanmatsu 0.1.0

Not published yet: this is the text for the release when a play test has
passed.

Grim Fandango (LucasArts, 1998) on the Tanmatsu, on ScummVM 2026.4.0 with
its software renderer.

**You need the game.** Buy
[Grim Fandango Remastered on GOG](https://www.gog.com/en/game/grim_fandango_remastered)
and copy its files to `/grim` on the SD card (2.6 GB); the README says which.
The app plays the original game inside the Remastered edition. For the
cutscenes, run `tools/films.sh` once on a PC (ffmpeg, about 8 minutes,
0.49 GB) and copy the result to `/grim/films`.

## What works

- The game at 320x240, scaled to the panel, with speech, music and effects.
- Cutscenes, 15 pictures a second, decoded by the badge's JPEG hardware.
- One save game: F2 saves (about 3 s), F3 loads (about 7 s).
- The power button asks, and leaves at the second press.

## Limits

- 6 to 10 pictures a second in busy scenes, more in quiet ones. Walking and
  speech keep their speed.
- The game's own menu is not there; English texts only; no mouse or gamepad.

## Install

From the badge's app repository, or by hand: `grim.bin` into AppFS and
`engines/grim.plg` to `/sd/apps/com.annejan.grim/engines/`. The two files
belong to each other.

## Thanks

The ScummVM team and the ResidualVM team before them, for the `grim` engine
and TinyGL.
