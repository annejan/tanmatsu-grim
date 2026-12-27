# Grim Fandango for Tanmatsu

Grim Fandango (LucasArts, 1998) on the [Tanmatsu](https://tanmatsu.cloud)
badge (ESP32-P4, 800x480, no GPU). The engine is
[ScummVM](https://www.scummvm.org) 2026.4.0 with its `grim` engine and its
software renderer TinyGL, drawn at 320x240 and scaled to the panel.

**Status:** not released. Scripts tested it on the badge: the start of the
game, the casino and the docks run with films, speech and music, and saving,
loading and leaving work. Nobody has played it by hand yet, and the whole
game has not been on the badge. "Not tried by hand" below lists what that
leaves open.

You need the files of the game. The app and this repository contain no game
data: **buy
[Grim Fandango Remastered on GOG](https://www.gog.com/en/game/grim_fandango_remastered)**.
The app
plays the original game that is inside the Remastered edition, not the
remastered pictures.

## Game data

Install the game on a PC and find the folder with the `.LAB` files. GOG's
Linux installer is a zip file with a script in front: `unzip` opens it
without running it, and the folder is `data/noarch/game/bin`. Copy these to
`/grim` on the SD card (2.6 GB, 42 files):

| On the card | What |
|---|---|
| `/grim/DATA000.LAB` to `DATA004.LAB`, `DATA006.LAB`, `DATA007.LAB` | the game |
| `/grim/VOX0000.LAB` to `VOX0004.LAB` | speech |
| `/grim/YEAR0MUS.LAB` to `YEAR5MUS.LAB` | music |
| `/grim/MOVIE00.LAB` to `MOVIE04.LAB` | the small films inside scenes |
| `/grim/CREDITS.LAB`, `/grim/grim.en.tab` | credits, texts |
| `/grim/FontsHD/` | the fonts |
| `/grim/commentary.lab` | optional: the developers' commentary (123 MB), which the app does not play |

`commentary.lab` (the developers' commentary, 123 MB) is optional: the app
does not play it. A build before 2026-12-27 stopped at its start without
that file. The other `grim.*.tab` files, `MoviesHD` and the rest of the
folder are not needed. When a file is missing the app says so: an
error stops the game with the engine's own text on the panel, and that text
is also written to `/grim/error.txt`. On Linux:

```
cd <game folder>
mkdir -p <card>/grim
cp *.LAB grim.en.tab <card>/grim/
cp -r FontsHD <card>/grim/
```

### Cutscenes

The Remastered edition has its cutscenes as 1080p films (`MoviesHD/*.ogv`),
which the badge cannot play. Convert them once on the PC, with
[ffmpeg](https://ffmpeg.org) installed:

```
tools/films.sh <game folder> films
cp -r films <card>/grim/
```

That takes about 8 minutes and makes 48 files of 0.49 GB together, which go
to the card as `/grim/films`. Without them the game runs, but skips
every cutscene. Any key but the menu's skips a film; on a gamepad A or B.

`tools/films.sh <game folder> films large` makes the films at 640x480
instead of 320x240: 1.04 GB. The app shows such a film straight on the
panel, at four times the pixels of the game's own picture, with the
subtitles over it. `tools/films.sh` without arguments shows the other
options (another language for the speech).

### Switches

A file `/grim/switches.txt` on the card changes a setting at the start,
one `NAME=value` on a line:

| Line | Does |
|---|---|
| `GRIM_FONTPCT=100` | the text of speech at the game's own size (the app uses 150) |
| `GRIM_FILMS=films-large` | the films come from `/grim/films-large` |
| `GRIM_NICE=1` | Picture: nice from the start |
| `GRIM_FILMHALF=1` | a 640x480 film is halved to the game's picture |
| `GRIM_FILMZERO=1` | a 640x480 film without subtitle goes to the panel without a copy (not tried on a badge) |

## Keys

| Key | Does |
|---|---|
| Arrows | walk; with Shift: run |
| Enter, or the left space key | use, talk |
| E, or the middle space key | look at |
| P, or the right space key | pick up, put away |
| I | inventory |
| Esc | skip a film |
| . | skip a line of speech |
| Power button | the menu: save, load, options, leave |
| F2 | save in the slot chosen last |
| F3 | load that slot |
| Tab | tank or modern walking |
| F1 | all keys, on one page |
| Volume keys | volume |

Walking is modern at the start: Manny goes where the arrow points on the
screen, and keeps his direction through a camera cut until you let go.
Tab changes to tank walking, the way of 1998: up is forward, left and
right turn. The choice is kept.

A USB gamepad or mouse can be plugged in and taken out at any time.

| Gamepad | Does |
|---|---|
| Left stick | walk; pushed all the way: run |
| D-pad | walk |
| A | use, talk; choose |
| B | pick up, put away |
| X | look at |
| Y | inventory |
| A shoulder button | run |
| A or B in a film | skip it |
| Start | the menu |
| Select | all keys, on one page |

| Mouse | Does |
|---|---|
| Left button | walk there; on a thing: walk to it and use it |
| Right button | look at the thing; in a film or cut scene: skip |
| Middle button | pick the thing up |
| Wheel | the inventory's items, the lines of a dialogue |

The pointer shows what it is on: a ring over a thing, with its name, and an
arrow over a way out. It goes away after three seconds of rest and at any
key. In a dialogue the left button chooses.

## The menu

The power button, or Start on a gamepad, opens the menu, and closes it
again. The game and its sound stand still meanwhile.

| Row | Does |
|---|---|
| Back to the game | closes the menu |
| Save, Load | one of four slots: Left and Right choose it. The row shows the place and the time of what is in it |
| Options | volume, text speed, speech and text, tank or modern walking, the picture (fast or nice), and the page with all keys |
| Leave | saves where you are and goes back to the launcher |

Up and Down move, Left and Right change a value, Enter chooses, Esc goes
back. On a gamepad that is the D-pad or the stick, A and B; with a mouse a
click chooses and the right button goes back. The line at the bottom shows
the keys of the device you used last.

Picture: nice shows the painted backgrounds at their full 640x480 behind
the figures, which stay at half size. It costs some speed in busy places
and a short wait at each change of camera; fast is the default.

After Leave, the next start asks: Continue, or New game. The options are
kept on the card in `/grim/scummvm.ini`, the saves in `/grim/saves`. During
a film there is no saving or loading: the menu then has no such rows.

A message box of the game itself (a question with Yes and No) is shown on
the same kind of screen: Left and Right change the answer, Enter gives it.
The game's note that it does not save by itself is left out: Leave saves.

The game's own menu is not there: the Remastered edition draws it with
pictures this app leaves out. This menu takes its place.
The four slots are `/grim/saves/grim01.gsv` to `grim04.gsv`, each with a small
`.inf` file for the row's text; Leave writes `grim00.gsv`. F2 and F3 save
and load the chosen slot without the menu.

The app writes `/grim/last.txt` when it has drawn its first pictures and at
each new scene: the version, the scene, the pictures shown and the free
memory. It tells that a start worked when nobody looked at the panel.

## Limits

- 6 to 10 pictures a second in busy scenes (the docks of year 2: 6 to 8),
  more in quiet ones. Game time follows the clock, so walking and speech
  keep their speed.
- A save or a load takes some seconds and the game stands still meanwhile.
- English texts only.
- A USB mouse and a USB gamepad work, but were not yet tried on a badge.
- Escape from Monkey Island (the same engine) does not fit in memory.

## What was tried

On 2026-12-27 the owner played the start of the game by hand on the badge,
with the badge's keys and with a USB gamepad: walking, the menu, saving and
loading, and both picture settings. Scripts did the rest: every set of the
game was entered once on a PC and the main keys pressed there.

Not tried:

- the game played to its end, on the badge or on a PC;
- a USB mouse on the badge (by script on the PC only);
- the 640x480 films on the badge;
- an install from the launcher's app list.

## Install

A release on GitHub has the app (`grim-tanmatsu.bin`) and its engine
(`grim-tanmatsu.plg`, and the same file in `grim-tanmatsu-engines.zip` as
`engines/grim.plg`), built by GitHub Actions. To build it yourself:

`make build DEVICE=tanmatsu RELEASE=1` makes
`build/tanmatsu-release/application.bin` and
`build/tanmatsu-release/plugins/grim.plg`. The app goes into AppFS
(`make install`), the plugin to `/sd/apps/com.annejan.grim/engines/` or
`/grim/engines/` on the card. App and plugin belong to each other: always
copy both.

The build needs ESP-IDF 6.0.2 (`make prepare` gets it) and applies
`patches/classic-path.patch` to copies of ScummVM's files; the submodule
stays as upstream published it.

## How it fits

The engine is too big for the app partition, so it is a plugin that the app
loads from the card into PSRAM. The patch makes the engine read the
Remastered edition's files as the original game, draws at half resolution,
keeps memory low (the casino leaves 6.5 MB of the badge's 32 MB free) and
hands the picture's last steps to the second core. `NOTES.md` has the
measurements, `SCOUT.md` the study before the port. `scout/` holds the PC
test harness and one script for each step of the patch.

## Licence

GPL-3.0-or-later, as ScummVM. `REUSE.toml` and `LICENSES/` have the details
for each part. Grim Fandango is a game of LucasArts; this project is not
connected to them or to Double Fine.
