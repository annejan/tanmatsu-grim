# Grim Fandango for Tanmatsu: notes

The scout (rounds 1 to 3, on the PC only) is in `SCOUT.md`. This file is the
port's own record, from round 4 (2026-12-26, about 11:40) on.

## The human's answers

- 2026-12-26 about 03:30: the game data is the owner's GOG copy,
  `~/Downloads/gog_grim_fandango_remastered_2.3.0.7.sh`. Never run the
  installer: unzip only. Unpacked in `~/scout-data/grim-remastered`.
- 2026-12-26 about 11:40 (through the coordinator): "yes you may remove any
  game that has SD backup", in answer to whether to make room on the badge
  and start the port with a badge test. Theme Hospital left AppFS.
- Its own app, slug `com.annejan.grim`. The released ScummVM app
  (`com.annejan.scummvm`) stays untouched.
- Local commits only: no push, no tag, no GitHub repository.

## Decisions

- Sibling: `~/Projects/tanmatsu-scummvm` at 0.7.2 (bac3ca5), copied whole:
  `main/`, `components/scummvm/{port,plugin}`, the Makefile, sdkconfigs.
  ScummVM is the same pin, v2026.4.0 (7d2709d), an unchanged submodule.
- The engine is a plugin (`grim.plg`, in `/sd/grim/engines`): the app with
  the engine linked in would pass the 50-page limit.
- TinyGL is part of ScummVM's core, so it is in the app, at -O2.
- The engine's changes are one patch, `patches/classic-path.patch`, applied
  at configure time to copies of 15 files in the build folder
  (`components/scummvm/CMakeLists.txt`). It is made on the PC:
  `scout/apply-cuts*.py` in `build-host/`, then
  `diff -ru patched.orig patched -x obj`.
- The patch reads its switches with `getenv()`; `main/main.c` sets them
  (`set_engine_switches`): half resolution (320x240), nearest sampling, the
  six memory cuts, packed draw calls with 2 x 640 KB, the subtitle index,
  saves in pieces.
- Folder on the card: `/sd/grim` holds the game's files themselves, with
  `scummvm.ini`, `saves/`, `engines/`, `log.txt`, `stdout.txt`.
- FreeType is linked into the plugin: the remaster has only 4 of the
  bitmap fonts, the rest is TrueType (`FontsHD/`).
- Escape from Monkey Island (`monkey4`) is not built.
- Engine on core 0, sound and the PPA picture on core 1, as the sibling.
- Timed run: a file `/sd/grim/test.txt` makes the plugin's
  `port/grim_test.cpp` take the game to the casino and the docks and print
  `GRIMTEST` lines, then quit to the launcher.
- Test pack: `tools/testpack.py` makes LAB files with only the files a PC
  run used (41 MB instead of 1.3 GB), for uploads over USB. The app's
  detection knows the pack by a file `GRIMTEST.BIN` (a copy of
  `detection_tables.h` with one more entry, made at configure time).

## Badge protocol

- One badge, several sessions. redneck-rampage's worker
  (a95e100011de701ae) is first. My app and its 27 pages do not fit
  together: tell it when I wait; it uninstalls and writes "free".
- Claim only on a plain "free", no `wait_seconds`, `badge_status` before
  every step, slots of at most 10 minutes, SD folder `/sd/grim` only.
- The MCP server shows the other worker's claim as "(yours)": both workers
  run under one session. Only the messages keep us apart.
- Uninstall `com.annejan.grim` after each round; remove no other app.
- USB in debug mode with no claim can mean the owner is playing: read the
  console first and wait.
- No esptool, no `make flash`, no `idf.py flash`.
- Builds on two cores: `taskset -c 10,11 make build DEVICE=tanmatsu`.

## Builds

| Build | What changed | Result |
|---|---|---|
| 1 | The sibling's scaffold with the grim engine as the only plugin, TinyGL, the patch, the timed run | see below |

## Lessons for the skill

- A test pack for a game with archive files: log every file the engine opens on the PC, and every file it only asks for by name (an existence check loads nothing, but a missing set picture later crashed the PC build), then write the archives again with only those files. 41 MB instead of 1.3 GB, and the PC build can run on the pack before the badge does. Source: tools/testpack.py, scout/apply-cuts7.py. Badge: no. Belongs: storage-memory.md.
- Two workers under one parent session share one MCP claim: `badge_status` shows the other worker's claim as "(yours)". The claim does not keep them apart; messages must. Source: badge_status on 2026-12-26 12:10. Badge: yes. Belongs: shared-badge.md.
