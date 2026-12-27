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

`commentary.lab`, the other `grim.*.tab` files, `MoviesHD` and the rest of
the folder are not needed. When a file is missing the app says so. On Linux:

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
every cutscene. `tools/films.sh` without arguments shows its options (a
larger picture, another language for the speech).

## Keys

| Key | Does |
|---|---|
| Arrows | walk; with Shift: run |
| Enter | use, talk |
| E | look at |
| P | pick up, put away |
| I | inventory |
| Esc | skip a film |
| . | skip a line of speech |
| F2 | save |
| F3 | load that save |
| Tab | tank or modern walking |
| F1 | the main keys of the device used last |
| Power button | leave: it asks, press it again |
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
| Start | skip a film |
| Select | the pad's main buttons |

| Mouse | Does |
|---|---|
| Left button | walk there; on a thing: walk to it and use it |
| Right button | look at the thing; in a film or cut scene: skip |
| Middle button | pick the thing up |
| Wheel | the inventory's items, the lines of a dialogue |

The pointer shows what it is on: a ring over a thing, with its name, and an
arrow over a way out. It goes away after three seconds of rest and at any
key. In a dialogue the left button chooses.

The game's own menu is not there: the Remastered edition draws it with
pictures this app leaves out. F2, F3 and the power button are the app's own.
There is one save game, `/grim/saves/grim01.gsv`.

The app writes `/grim/last.txt` when it has drawn its first pictures and at
each new scene: the version, the scene, the pictures shown and the free
memory. It tells that a start worked when nobody looked at the panel.

## Limits

- 6 to 10 pictures a second in busy scenes (the docks of year 2: 6 to 8),
  more in quiet ones. Game time follows the clock, so walking and speech
  keep their speed.
- A save or a load takes some seconds and the game stands still meanwhile.
- English texts only.
- No mouse, no gamepad.
- Escape from Monkey Island (the same engine) does not fit in memory.

## Not tried by hand

Scripts pressed the keys in every test so far. Nobody has yet:

- played with the real keys, or pressed F2, F3 or the power button;
- judged the speech, its timing against the lips, or the subtitles at
  320x240;
- played past Manny's office: the whole game was never on the badge, and 46
  of the 48 cutscenes never played there;
- installed the app from the launcher.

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
