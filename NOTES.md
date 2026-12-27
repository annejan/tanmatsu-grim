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

## What grows from set to set (PC, round 4)

The casino's steady heap was 0.53 MB higher at a second visit 17 sets later
(round 3). Two dumps of the live heap by call stack (`GRIM_HEAPDUMP=1`,
script command `heapdump`, `scout/heapdiff.py`; `results/growth-round4.txt`,
64-bit build, +0.68 MB there):

- 0.35 MB keyframe animations: 6569 to 7219 nodes. Every set brings its own
  animations for Manny and its actors, and the costumes that hold them stay.
- 0.26 MB Lua: tables and the states of scripts that run on.
- 0.14 MB the rest: 12 more actors, a model, sound of a track that fades.

None of it is a leak of the port's cuts: the game keeps what it loaded. A
cure would be keyframe data that is dropped when no chore plays it and read
again on demand. Not built.

## Builds

| Build | What changed | Result |
|---|---|---|
| 1 (02f91b1) | The sibling's scaffold with the grim engine as the only plugin, TinyGL in the plugin, the patch, the timed run | Ran on the badge at about 12:50: see "First badge test" |
| 2 (d7ae643) | `sqrt()` on the FPU in the plugin (`port/grim_fastmath.h`), the docks before the casino in the timed run, no wait for a key after an error in a timed run | built, never ran: build 3 came first |
| 3 (5d755dc) | Float constants and float maths in the plugin (`-fsingle-precision-constant`, `sin` to `sinf` and so on), jump tables back on (`-fjump-tables -ftree-switch-conversion` against ESP-IDF's default), the kit's tick profiler, a count of heap calls a turn | built, never ran: the badge hung under another port |
| 4 (599b266) | List nodes of TinyGL's draw calls and dirty rectangles from a pool (`GRIM_NODE_POOL` in `port/grim_fastmath.h`) | PC: 3021 heap calls a frame in the casino become 385. Its plugin is in the card staging |
| 5 (af0b61f) | The picture on a second thread (`GRIM_ASYNC`, `scout/apply-cuts9.py`): `flipBuffer()` hands the compare, the rasteriser and the copy to the screen to a worker on core 1; the timed run measures docks and casino with and without | PC: 2258 frames of the seven-set tour identical to the same work done in turn |
| 6 (7aba14e) | Matrix inverse in single precision; time of the present job and of the wait for it in each line | Badge 14:19: docks, one thread, 5.13 turns a second idle and 5.14 turning. At the switch to the worker the engine's task stopped: ESP-IDF's `pthread_self()` asserts in a task that `pthread_create()` did not make |
| 7 (e01821f) | The app's 3D maths (`math/*.cpp`) with the float flags too, `floor`/`ceil`/`fmod` as float, thread identity from `xTaskGetCurrentTaskHandle()` | not run by itself |
| 8 (f23b516) | Timed run with the casino first, degrees turned and the name of the set in each line | Badge 14:31 to 14:33: see "Second badge test" |
| 9 (ba8028d) | The playable build: arrows as keys, Shift as the run key, F2 save and F3 load, speech and effects (WAV chunk walk), silent in-scene movies, a message past the pack, timed run armed by `timed.txt` | PC checks only |
| 10 | Timed run waits for the game's own start, walks left and right in place, logs the distance | not yet on the badge |

## Second badge test (build 8, 2026-12-26 14:31)

`out/build8/log.txt`, `out/build8/tprofile.bin` (not in git). Engine on
core 0; "2t" phases have the present worker on core 1. The phases
named turn_* are walking phases (LEFT held: Manny walks towards the left
of the picture, into a wall); "turning" below means that phase.

| Phase | Set | Turns a second | Worst turn | Present job a turn | Engine waited for it | Heap calls a turn |
|---|---|---|---|---|---|---|
| turn_cn | mo.set | 12.31 | 180 ms | 42.7 ms | - | 242 |
| idle_cn_2t | mo.set | 30.04 (22 pictures: nothing moved) | 79 ms | 7.5 ms | 2.2 ms | 201 |
| turn_cn_2t | mo.set | 14.02 | 206 ms | 47.0 ms | 31.0 ms | 237 |
| idle_dd_2t | dd.set | 6.64 | 1931 ms | 54.8 ms | 30.8 ms | 547 |
| turn_dd_2t | dd.set | 5.74 | 193 ms | 104.7 ms | 77.1 ms | 367 |
| idle_dd | dd.set | 6.62 | 248 ms | 65.6 ms | - | 320 |
| turn_dd | dd.set | 5.40 | 296 ms | 96.7 ms | - | 341 |

- The casino was not measured again. The script's jump into `cn.set`
  loaded it (8.2 s, 9.11 MB PSRAM free after), and within the next 7
  turns the game went on to `mo.set` by itself (7.1 s more). Build 1 did
  stay in the casino (3.90 and 4.28 turns a second then). The next timed
  run must hold the set, or start from a save made in the casino.
- Memory: PSRAM free at the first turn 27.07 MB, lowest in the whole run
  8.33 MB (during casino to `mo`), at the end 9.45 MB with a largest
  block of 8.91 MB. Internal RAM 43.6 KB free at the lowest. Loading the
  casino and leaving it fitted.
- The docks before and after, one thread: not measured in build 1; 5.13
  (build 6) and 6.62 idle, 5.14 and 5.40 turning (build 8 against 6: the
  app's maths in float).
- The worker gives little as built: 5.40 to 5.74 turning at the docks,
  6.62 to 6.64 idle. The engine waits 77 of the job's 105 ms: between
  two frames it has only some 30 ms of work that is not a TinyGL call.
  Transform, lighting and the making of draw calls (the other half of a
  turn) stay on core 0 and need the picture's context. To use core 1 for
  real, the engine's TinyGL calls must go into a queue that core 1 plays
  (the engine reads state back in `tglGetFloatv`, 11 places, and in
  `getScreenBoundingBox`: those need an answer without the queue).
- The three items of the first profile (build 1, casino) against this
  run's tick profile (docks, one thread, `tools/tphase.py`):
  `sqrt` 20.7 % is not in the list any more (below 0.3 %);
  `vPortClearInterruptMaskFromISR` 11.6 % became
  `vPortExitCriticalMultiCore` 1.6 % idle and under 1.2 % turning, with
  320 to 570 heap calls a turn against 3021 counted on the PC before
  the node pool; waiting 11.2 % became under 2 % (the waits in build 1's
  window were not split by cause; in this run the waits are card reads
  during loads and, in the 2t phases, the wait for the worker).
- What is left is flat: the rasteriser about 25 % (`putPixelTexture`,
  `fillTriangle`, `execute`, texel fetch), `gl_shade_vertex` 6 to 9 %,
  the compare of draw calls with the last frame about 8 %
  (`presentBufferDirtyRects`, `operator==`, `memcmp`), the rest of the
  front end 2 to 4 % a function.
- Game time against a slow picture: holds (corrected in round 7; the
  measurement is in "Round 6 on the PC"). This note first said that
  turning is not a fixed angle a second, from 272 to 509 degrees a second
  in these phases. That number measured nothing: the arrow keys walk
  Manny towards a side of the picture, and with LEFT held he walked into
  a wall and flapped there. On the PC a steady turn is 350.0 degrees a
  second and a walk 0.400 units a second at a frame time of 33 ms and of
  80 ms alike. Not measured on the badge yet.
  Speech: the test pack holds no spoken line. Music and effects played;
  the mixer's worst turn was 3.6 ms.
- First check by a person (the owner, watching this run of build 8 at
  about 14:31, the script playing by itself): "Grim Fandango looks and
  sounds great", and of its speed: "looked sooth enough to me" (smooth
  enough). That is picture on the panel and sound from the speaker in
  the start in Manny's office, the casino for a moment, `mo.set` at 12
  to 14 turns a second and the docks at 5.4 to 6.6. It covers no
  controls and no played scene.
- The tick profile file is the ring as it lay in memory: 6000 samples,
  the newest not last. `tools/tphase.py` puts them in order with the log
  clock of the profiler's start (`TPHASE_START`). addr2line has no name
  for libgcc and the ROM; the symbol table has.

## Round 6 on the PC (2026-12-26 afternoon): timing, keys, speech, memory, play pack

**Nothing in the game depends on the frame rate.** The same start of the
game with the frame time forced to 33, 80, 180 and 250 ms
(`scout/rate.py`, `STEP`): a steady turn is 350.0 degrees a second and a
straight walk 0.400 units a second at every step, and a spoken line
(`/moma006/`, 3.93 s of sound) keeps Manny talking for 4.36, 4.32, 4.14
and 4.00 s (the end is seen at the next frame). The badge's 272 to 509
degrees a second measured something else: the arrow keys walk Manny
towards that side of the picture, and with LEFT held he ran into a wall
and flapped between two directions (yaw -68.79, then -11 or 1). The
earlier "turning" phases were walking phases, and that is also how the
game left the casino in build 1 (through a door). In build 8 it left
because the game's own start script was still running when the test
jumped (8 s were not enough on the badge) and put Manny back in his
office. Build 10 waits for the start and walks left and right in place.

**Speech and sound effects were silent until now.** The remaster's WAV
files have a LIST chunk (26 bytes, "Lavf55.48.101") between `fmt ` and
`data`. The engine reads the data length at a fixed place, gets 26, and
every effect and spoken line ended after 26 bytes; the talk then lasted
its 500 ms minimum. This is upstream v2026.4.0 with this data, not a cut.
`scout/apply-cuts11.py` walks the chunks. What the owner heard at 14:31
was music only (`.imc`, another path).

**A silent in-scene movie stopped the program.** `lxws.snm` (set lx) has
no Wave chunk; the decoder makes an audio track at 0 Hz and
`Audio::makeRateConverter` asserts. `scout/apply-cuts12.py` gives it an
empty 22050 Hz track.

**Keys.** The sibling's backend moves a pointer with the arrows and
sends letters as a press and release at once. Here: the arrows are key
events (down when pressed, up when released), both Shift keys send
`KEYCODE_LSHIFT` (run), letters and Enter as before, F6 is ScummVM's own
menu. The game's F1 menu and its `q` exit do nothing in this build: the
remaster's menus are overlay pictures and a pointer, and the classic
path has neither (PC: Manny's place and the picture are the same with
and without the key). So saving is the port's: F2 writes `grim01.gsv`,
F3 reads it (`port/grim_test.cpp`, through `grim_port_key_hook`). PC:
save in the garage, jump to the office, load: back at the same place,
a line spoken after it; the file is 3.7 MB. Not tried on the badge:
any key, F6's menu on this engine, the time a 3.7 MB save takes.

**Full-screen cutscenes are still missing** (SCOUT.md "Cutscenes": the
remaster has them only as 1080p Theora). The game goes on without them;
the story has holes until they are transcoded.

**Memory, 32-bit PC build, real data, all cuts, speech in every set**
(`scout/tourpeaks.py`):

| Where | Peak while loading | With a line spoken |
|---|---|---|
| Start, Manny's office (year 1) | 20.18 MB | 18.62 |
| lb (year 1, in-scene movie) | 18.42 | 16.35 |
| Casino cn (year 2) | 22.09 | 21.43 |
| Docks dd | 21.17 | 20.33 |
| lx (elevator movies) | 21.01 | 21.07 |
| vi, ei, ac, ck (year 3) | 21.02, 19.98, 19.24, 17.52 | 17.81, 19.45, 17.53, 16.78 |
| ly (year 4, three movies) | 23.50 | 22.62 |
| th, me, mf, td (year 4) | 20.83, 19.04, 18.18, 18.18 | 19.71, 18.28, 16.58, 16.52 |

Speech costs under 0.6 MB and never made the peak. The casino's 22.09
is the point at which the badge had 8.33 MB free; `ly` is 1.41 MB more,
so about 6.9 MB would be left there. 19 sets of about 120 were tried.
`nq` did not load by a scripted jump (the scripts stopped there).

**Play pack** (`tools/playpack.py`, 102 MB, 29 files, in
`~/scout-data/grim-play-pack/`): DATA000.LAB whole, and for
Manny's office, the hallway, the lobby, the garage and Glottis' shop
(mo ha lo ga gs) the files with the set's name in front, everything
their scripts and costumes name, the English speech of the lines in
those scripts (966 files, 19.7 MB) and the music a PC tour opened (16.3
MB). That is the start of the game up to the drive out of the garage to
the first client; 5 of about 120 sets. A PC tour of the five sets on
the pack gives the same output as on the full game. Not played by a
person: a puzzle may want a file the scripts name in a way the tool
does not see. A step outside the pack ends in the engine's "Could not
find scene file tu.set"; the app then says that the test pack ends
there and that the save is kept (`main/main.c`), and returns to the
launcher on a key. By USB at 70 KB/s the pack takes about 24 minutes.
Under 100 MB with whole year 1 is not possible: year 1 in English is
388 MB (music 126, bitmaps 81, speech 67).

**PC binaries.** `scout/build-float.sh` with `OUT=scummvm-pack
DETECT=<folder>` links the port's detection table: without it a pack
is "Couldn't identify game" and the run shows the launcher (and my first
comparison of pack against full game compared nothing).

## Round 7 on the PC (2026-12-26 late afternoon): cutscenes, a way out, build 11

**Cutscenes play, on the PC.** The classic path has no full-screen film:
the Remastered edition holds them only as `MoviesHD/*.ogv`, 48 files of
1080p Theora, 1532 MB. Two sibling ports have films of their own formats
(DevilutionX, Fallout); none decodes Theora, and the skill names
nullislandspace/tanmatsu-videoplayer for the rule: H.264 in software is
about 100 ms a frame, Motion JPEG through the P4's hardware decoder is
fast at 5 to 10 times the file size. So:

- `tools/films.sh <game folder> <output folder> [small|large] [language]`
  makes one `.avi` for each film with ffmpeg, from the player's own copy:
  Motion JPEG (baseline, 4:2:0, standard Huffman tables), 15 pictures a
  second, IMA ADPCM sound at 22050 Hz mono in the chosen language. The
  films' picture is 4:3 in the middle of the 16:9 frame (black sides), so
  it is cut to 1440x1080 and scaled to 320x240 (small) or 640x480
  (large). Not 640x360 or 400x225: those would keep the black sides, and
  the hardware decoder wants multiples of 16. The files go to
  `/sd/grim/films/`. We ship no film.
- The engine's SMUSH player, when the `.snm` is not there, opens
  `films/<name>.avi` with a `FilmDecoder` (in the patch, from
  `scout/film.inc.cpp`): it reads the file chunk after chunk, keeps four
  pictures ahead so that their sound is queued first, decodes the ADPCM
  itself and hands each JPEG to `grim_port_jpeg()`. On the badge that is
  `jpeg_decoder_process()` (`port/grim_port.c`; the decoder is opened
  before ScummVM starts, while there is internal memory, as
  tanmatsu-kingdoms found); in the PC harness it is stb_image. A 320x240
  film is at the render's size already (GRIM_DIV=2) and is not halved; a
  640x480 one is halved like every other picture.
- Measured on the PC (`scummvm-float`, the badge's switches): a new game
  shows the logos, the whole intro with its subtitles, and then the
  office (pictures at frames 20, 140, 1500, 3400 looked at). All 2813
  pictures of the intro were decoded. The mixed sound against the film's
  own track: correlation 0.98 to 0.99 at 10, 60, 120 and 180 s, the same
  shift of 1729 or 1730 samples at each, so no drift. ScummVM's own MS
  IMA decoder gave one sample too few for each block (84 ms early after
  170 s), which is why the film player decodes the sound itself. Escape
  skips a film. A film started by script from the office returns to the
  office.

| All 48 films (51.4 minutes) | small, 320x240, q 5 | large, 640x480, q 7 |
|---|---|---|
| Size on the card | 492,535,402 bytes | 1,035,250,600 bytes |
| Mean read rate, sound included | 156 KB/s | 328 KB/s |
| Busiest second of pictures | 332 KB (`yr2intro`) | not measured |
| Largest picture | 23.6 KB | not measured |
| Largest file | `credits.avi`, 92.9 MB | `credits`, 201.9 MB |
| Time to make them, one core | 7 min 47 s | 5 min 24 s (measured as a size only) |

- Cost, estimated for the badge, not measured there: besides the decode,
  a film frame costs the engine 0.61 M instructions for the upload and
  blit (`updateDisplayScene`) and about 0.3 M for the flip without the PC
  backend's own part, 0.12 M for Lua and 0.13 M for the mixer: 1.2 to
  1.7 M a frame, 15 to 20 ms at build 1's 12.2 ms a million. The hardware
  decoder took 0.95 ms for 256x256 in the skill's table. The budget at 15
  pictures a second is 66 ms.
- Memory: the heap did not move during the intro on the PC (21.29 to
  21.37 MB, 64-bit, from the first to the last picture). By its parts a
  small film holds 154 KB for the decoded picture, the same again for
  the engine's copy and for the blit image, at most four JPEGs (under
  100 KB) and a second of sound: under 0.6 MB. The scene does not have
  to be freed first. A large film: 614 KB for each of the first two.
- Not known before a badge run: the colour order of the hardware
  decoder's RGB565 (set to BGR as tanmatsu-kingdoms has it), whether the
  timer task's 8 KB stack is enough for the call (the SMUSH decoder runs
  there too), the real time for each picture (the app logs "film: N
  pictures, U us each, worst W us" at the end of each film).

**Leaving during a film crashed, upstream too.** `~SmushPlayer` deleted
the second decoder and `~MoviePlayer` then closed and deleted
`_videoDecoder`, which was the same object while a film played. Found by
valgrind on the PC when the script quit in the intro. The patched copy
deletes the decoder that is not the current one.

**A way out and the port's keys.** The game's own menu needs the
remaster's overlay pictures, so F1 and `q` do nothing. As the sibling
ports do (OpenTTD, Ultima VII, RollerCoaster Tycoon 2): the power button
asks, and a second press within five seconds leaves. The question is one
line over the picture ("Leave? Power button again"), drawn by the
renderer's built-in font from a text that the port sets (`g_scoutNotice`
in the patch); F2 answers "Saved (F3 loads it)", F3 "No save yet" when
there is none. F2 and F3 do nothing during a film and say so. Leaving
goes through the engine's `quitGame()`; should the engine not come to
its end, the app restarts to the launcher four seconds after the second
press. The start screen now lists the keys: arrows, Shift, Enter, E, P,
I, Esc, the full stop, F2, F3 and the power button. On the PC the line,
its removal and the quit were tested by script (`notice`, `leave`); the
power button itself is for the badge.

**Build 11** (`out/build11/`, 40e5a07 and the commit after it): app
2,273,968 bytes (35 pages of 64 KB, 26 KB more than build 10), plugin
3,256,336 bytes of 3,538,944. The timed run ends with three more phases:
`f2_save` (the worst turn is the time of the save), `f3_load`, and
`leave` (the power button's path twice; the app is back in the launcher
before "GRIMTEST end" can appear). Two short films for the badge slot
are in `~/scout-data/sdcard/grim-films-test/` (`logos.avi`
0.86 MB, and the first 20 s of the intro, 2.56 MB): the game's own start
plays both. The whole small set is listed in
`~/scout-data/sdcard/MANIFEST-grim-films.txt` for the card
session.

## Third badge test (build 12, 2026-12-26 20:33 to 20:50)

Build 12 is build 11 with pictures saved by the timed run
(`/sd/grim/shots/NN_<phase>.raw`, RGB565 320x240). Two timed runs of 131 s
and one start as a player; logs and pictures in `out/build12/` (not in
git), eight pictures on `out/build12/sheet.png`. No crash, no fatal
error, no picture not decoded.

| Phase | Run 1, turns a second | Run 2 | Build 8 or 1 |
|---|---|---|---|
| Casino, standing (one core) | 26.67, 78 pictures | 19.44, 72 pictures | 3.90 (build 1) |
| Casino, walking (one core) | 9.74 | 9.50 | 4.28 (build 1) |
| Casino, standing, worker | 9.37 | 9.20 | - |
| Casino, walking, worker | 10.31 | 10.72 | - |
| Docks, standing, worker | 9.33 | 6.92 | 6.64 |
| Docks, walking, worker | 5.65 (one turn of 2.0 s) | 8.06 | 5.74 |
| Docks, standing (one core) | 6.64 | 6.92 | 6.62 |
| Docks, walking (one core) | 7.23 | 8.22 | 5.40 |

- Films: the hardware decoder takes 1.23 to 1.39 ms for a 320x240
  picture, worst 2.9 ms; 69 of 69 and 300 of 300 pictures decoded. The
  colours are right (BGR order): the LucasArts and Double Fine logos on
  the sheet. The timer task's stack is enough. The microphone heard the
  logo's sound at second 10 and the intro's from second 27 (-41 to -47
  dBFS against a room of -52 to -59) in all three starts. The picture
  rate of a film on the panel was not measured.
- The casino standing still is 19 to 27 turns a second only because
  nothing moves there then (72 to 78 pictures in 8 s); with the worker
  the same scene redraws every turn (9.2 to 9.4). Read the walking rows.
- Memory: lowest PSRAM free in the whole run 6.55 MB and 6.57 MB (during
  the casino's first seconds, with the intro film still playing; build 8
  had 8.33 MB without film and speech), 8.96 and 9.05 MB at the end with
  a largest block of 6.95 and 7.08 MB. Internal RAM 42.6 KB at the
  lowest.
- F2 wrote the save in 9.9 s and 6.7 s (the engine stands still that
  long); F3 loaded it in 10.0 s and 12.7 s and the docks came back
  (picture 16). Slow: the save is 3.7 MB.
- The power button's path left the game in both runs, 2.0 and 1.1 s
  after the first "press"; the launcher took BadgeLink mode after it.
- The office phase ended while the intro still played (Manny is in his
  office from the film's start), so the casino was loaded under the
  running film. It held.
- Started as a player (timed.txt reads 0): logos and intro play, 12.1 MB
  free in the film, no test line in the log. Nobody pressed a key: real
  keys are still untested.
- `-funsigned-char` on the PC (`scout/build-floatu.sh`, `scummvm-uchar`):
  the same script gives the same 418 first frames (both films, the
  office) and then the same scenes with other animation phases, as two
  runs of one binary with another heap layout do. No fault from the
  sign of `char` seen.

## Round 8 on the PC (2026-12-26 evening): save time, the long turn, the release build

Nothing of this round has run on the badge: build 13 (debug) and the
release build are untested there.

**Where the save's 7 to 10 s went.** On the PC the save turn is 70 M
instructions (the Lua state 34 M, the small picture in the save 27 M):
under a second on the badge. The file is 3.75 MB, uncompressed: the Lua
state is 3.22 MB of it, the actors 0.43 MB. So six to nine seconds were
the card: the engine's 64 KB pieces went through `fwrite()` from a plain
buffer, the path the skill gives as 0.3 to 0.4 MB/s. `port/fastread.c`
now wraps `fwrite` as it wraps `fread`: a write of 16 KB or more goes
through the 128-byte aligned buffer with `write()`. Compression was not
added: deflate of 3.7 MB costs the P4 more than the write saves.

**Where the load's 10 to 13 s went.** The load turn is 449 M
instructions on the PC, 4 to 5 s on the badge at the build 1 rate: the
actors' costumes are loaded again (237 M, of which the keyframe files
122 M, read field by field through three stream layers), the Lua state
109 M. It is a set load with a restore on top.

**The 2.0 s turn at the docks is not the worker.** About 6.2 s after
the docks are entered the game loads 25 files from `DATA002.LAB` in
1.9 s (a costume with its keyframes). In run 1 that fell 0.2 s into the
walking phase with the worker, in run 2 into the standing phase before
it (worst turn 1904 ms there). Every member opened the archive again:
`fopen()` takes 18 to 20 ms on this card, half a second for the 25.

**One change for both** (`GRIM_LABMEM`, `scout/apply-cuts15.py`): a
member of up to 256 KB is read whole through one file handle that stays
open for the archive used last, and handed out as a memory stream.
On the PC, instructions for the turn: casino load 620 M to 442 M, docks
load 465 M to 392 M, loading a save 561 M to 466 M; the pictures of
casino and docks are as before, the heap peak 0.09 MB higher (64-bit).
The badge also saves the `fopen()` of each member, which the PC does
not show.

**A line while it works.** F2 shows "Saving... a few seconds" and F3
"Loading... a few seconds" two turns before the engine starts, so the
line is on the panel while the game stands still; "Saved (F3 loads it)"
and "Loaded" follow. No bar: the engine does the save inside one frame.

**The release build** (`make build DEVICE=tanmatsu RELEASE=1`): app
2,049,072 bytes (32 pages), plugin 3,239,648 bytes. The timed run, its
pictures and the profiler calls are compiled out (`SCUMMVM_RELEASE` in
`port/grim_test.cpp`, `main/main.c`); the port's keys stay. ScummVM's
`grim-patch.lab` (9 KB, needed by the engine, not part of the game) is
inside the app, which writes it to `/sd/grim` when it is missing.
Staged with icons, licence and metadata in
`out/release-0.1.0/com.annejan.grim/` (not in git); the app
repository's validator passes on that folder. `reuse --include-submodules
lint`: compliant. `README.md`, `CHANGELOG.md` and
`.github/workflows/build.yml` (after tanmatsu-scummvm's and
tanmatsu-titus's) are new.

**scout/ stays.** It is the PC harness and one script for each step of
the patch, with the study's results in `results/` and `studies/`: the
record of how `patches/classic-path.patch` came to be and the way to
measure a change. All under the GPL in `REUSE.toml`; `stb_image.h` is
there for the harness only. Build logs and `__pycache__` left git.

## Fourth badge test (build 13 and the release pair, 2026-12-27 01:40 to 01:47)

One timed run of build 13 (118 s, `out/build13/log.txt`, not in git),
then the release app and its plugin, started once as a player. No crash
and no error line.

| | Build 12 | Build 13 |
|---|---|---|
| F2 save, the turn that stands still | 9.9 s and 6.7 s | 2.7 s |
| F3 load | 10.0 s and 12.7 s | 7.4 s |
| Casino load | 10.3 s and 13.4 s | 4.5 s |
| Docks load | 6.5 s | 4.7 s |
| Worst turn at the docks afterwards | 2.0 s and 1.9 s | 0.85 s |
| Docks standing, one core | 6.64 and 6.92 | 6.42 |
| Docks walking, one core | 7.23 and 8.22 | 7.77 |
| Docks walking, worker | 5.65 and 8.06 | 7.44 |
| Lowest PSRAM free | 6.55 MB | 7.11 MB |

- The card now holds the whole intro (187 s), and the script jumped to
  the casino under it: the four casino phases show the film, not the
  casino (57 to 62 turns a second, 120 pictures in 8.0 s). That is the
  film's rate on the panel: 15 pictures a second, as made. 672 pictures
  decoded at 1.39 ms each before the jump to the docks ended the film.
  The casino itself was not measured in this run.
- Internal RAM 42.7 KB free at the end; PSRAM 9.04 MB free at the end,
  largest block 7.34 MB.
- The release app (2,049,072 bytes, 32 pages) started with its plugin
  (3,239,648 bytes): the logo's sound came at second 9 to 10 as in every
  debug run (-45.7 dBFS at 1250 Hz against -55 before). No picture: the
  camera sees black in the dark room and a release build saves none.
  It was sent back to the launcher over JTAG; its own way out (the power
  button) needs a hand.
- Left on the card: `/sd/apps/com.annejan.grim/` (grim.bin, metadata.json,
  three icons, LICENSE; sizes checked) and `/sd/grim/engines/grim.plg`,
  the release pair. The app is not in AppFS. `timed.txt` reads 0 and a
  release build does not read it.

## Round 9 on the PC (2026-12-27 night): speed from the build 13 profile, last.txt, build 14

Nothing of this round has run on the badge.

**The profile of build 13 at the docks** (`out/build13/tprofile.bin`, one
core, standing and walking; `TPHASE_START=28.342 tools/tphase.py`, the
start of phase 1): flat, as before. By group, in percent of the samples,
standing and walking:

| Group | Functions | Standing | Walking |
|---|---|---|---|
| Rasteriser | `putPixelTexture`, `fillTriangle`, `putPixelDepth`, `getARGBAt`, `applyModulation` | 23 | 26 |
| Draw calls: made, compared, replayed | `presentBufferDirtyRects`, `RasterizationDrawCall()`, `captureState`, `applyState`, `operator==`, `memcmp`, `execute` | 22 | 20 |
| Vertices | `gl_shade_vertex`, `gl_vertex_transform`, `gl_transform_to_viewport`, `glopVertex` | 17 | 16 |
| The API's way in | `gl_add_op`, `gl_get_context`, `tgl*` | 9 | 6 |

The casino is not in that profile (the intro film played over it).

**The PC run for speed** (`scout/sp.sh`, script `sp.txt`: casino and docks,
41 frames standing and 60 walking each, the badge's switches) gives
instructions a frame and one hash over the picture hashes of all 900
frames. Two builds are compared with it, so the heap of both must lie at
the same addresses (Lua 3.1 hashes by address): the harness moves the break
to a fixed address before the first allocation (`fixedBreak()` in
`scout/hook.cpp`), the run needs `setarch -R`, and the binary, the script
and the log run under fixed names (`sp.sh` copies them: a path of another
length is in the first allocations and moves every later block). Another
layout of the heap is another run of the game: the same build gave 24.4 M
and 26.7 M a frame for the docks walking under two layouts. Compare two
builds under one layout only.

**Three steps, pictures identical** (`scout/apply-cuts16.py` to `18`):

| Step | What | Casino walking | Docks standing | Docks walking |
|---|---|---|---|---|
| before (build 13) | | 20.30 M | 26.59 M | 33.77 M |
| 16 | The textured pixel compiled into the span loop for opaque triangles (32 of 256 variants); upstream calls a function with 28 arguments for each pixel, 17 of them references, and two more functions from there | 18.00 | 23.48 | 28.60 |
| 17 | A span that lies inside the clip rectangle asks once, not for each pixel; palette texels read in the loop (no virtual call); `tglVertex`, `tglNormal`, `tglTexCoord` call their operation directly | 17.62 | 23.05 | 27.77 |
| 18 | The context's state saved once for a row of draw calls in a present and put back once, and not set again when the next call has the same state and clip rectangle; upstream saved, set and restored some 70 fields for every face | 17.12 | 22.32 | 26.70 |

That is 16 % fewer instructions in the casino and 21 % at the docks
(under the layout of `sp.sh` as it is now: 21.75 M to 18.09 M and 31.20 M
to 24.44 M, 17 % and 22 %).
A tour of 19 sets with walking (`tour9.txt`, 5618 frames) gives the same
hash for the build before and the build after: no picture differs.
Without the fixed heap the two builds differed from frame 423 on, by the
order of a Lua table, not by a pixel of the rasteriser.

Estimate for the badge, not measured: the docks walking from 7.8 to 9 or
10 turns a second, the casino from 9.6 to about 11. Calls with many
arguments cost more on RV32 than on the PC (eight go in registers), so
step 16 may give more there than here.

**What the rasteriser still costs at the docks.** 2644 triangles a frame
make 29,000 spans for 44,000 pixels: a span is 1.5 pixels long. The models
were made for 640x480; at 320x240 the cost is the set-up of a span (two
float divisions for the perspective) as much as the pixels. A triangle
routine for triangles of a few pixels would be the next step; it must give
the same pixels.

**Tried and left:** without dirty rectangles (`--no-dirtyrects`) the docks
walking cost 26.1 M against 27.8 M, but standing 27.7 M against 23.1 M and
the casino 25.1 M against 17.6 M. Lighting (`gl_shade_vertex`, 3.0 M a
frame, 7200 vertices with four to six lights) has nothing to take without
changing the order of float operations, and with it the pictures.

**Found on the way:** the rasteriser's variants are 1.37 MB of the plugin
(224 `putPixelTexture` and 272 `fillTriangle` bodies); fog, stencil and
blending variants are most of them. Leaving out what the game never uses
could give about 1 MB of PSRAM. Not done: it needs proof that the game
never asks for them.

**last.txt.** The app writes `/sd/grim/last.txt` when it has shown 30
pictures and at each new set (`grim_port_last()`, `port/grim_port.c`; the
call in `turn()`, `port/grim_test.cpp`): version and build kind, the set,
pictures shown and seconds since start, free and lowest PSRAM and internal
RAM. A second press of the power button writes "left by the power button"
first. Release builds write it too: a start check reads the file and needs
no camera.

**The timed run skips a long film.** With the whole intro on the card
(187 s) build 13's casino phases measured the film. Phase 0 now sends Esc
when a film has played for 8 s, and does not count a film as "in the
office".

**Build 14** (not in git): `out/build14/` (debug: application.bin
2,285,184, grim.plg 3,310,256 of the 3,538,944 area) and
`out/release-0.1.0/com.annejan.grim/` (grim.bin 2,049,680 = 32 pages,
engines/grim.plg 3,292,064). The pair of build 13 that is on the card is
kept in `out/release-0.1.0-b13/`.

**For a publication** (checked on 2026-12-27):
- History: one author, no session line, no game file, no picture of the
  game, no key or token. Home paths and the paths of a temporary folder
  stood in NOTES.md, SCOUT.md, `scout/run.sh` and `studies/*.json`, in 40
  lines over the commits. The repository was never published, so the
  history was written again with `git filter-repo --replace-text` (to `~`
  and `/tmp/scratch`): 29 commits before this one, 1.0 MB, the tree at the
  head the same as before (`1b9d66d`), and no commit holds such a path. All
  commit ids changed; this file cites the new ones. A bundle of the old
  history lies outside the repository and is not for publication.
- `reuse --include-submodules lint`: compliant. The app repository's
  validator passes on the staged folder.
- README for a player: where to buy, which 42 files to copy and from which
  folder of the installer, the films, the keys, what nobody tried by hand.
  `docs/release-0.1.0.md` is the text for the release.
- Open: no remote repository, so `repository_url` is not in the metadata
  and the CI file has never run; no play test by a person.

## Fifth badge test (build 14 and its release pair, 2026-12-27 02:32 to 02:41)

`out/build14/log.txt`, `last-debug.txt`, `last-release.txt`,
`release-panel-fb1.png` (not in git). One timed run of 123 s, no error
line, on the test pack. Turns a second:

| Phase | Build 13 | Build 14 |
|---|---|---|
| Casino standing, one core | (film) | 8.66 |
| Casino walking, one core | (film; build 12: 9.5 to 9.7) | 10.48 |
| Casino standing, worker | (film) | 10.22 |
| Casino walking, worker | (film; build 12: 10.3 to 10.7) | 11.35 |
| Docks standing, one core | 6.42 | 7.41 |
| Docks walking, one core | 7.77 | 8.51 |
| Docks standing, worker | 6.67 | 9.76 |
| Docks walking, worker | 7.44 | 8.95 |

- One run each, and the docks phases with the worker hold a late costume
  load in one build and not in the other (worst turn 847 ms in build 13's
  standing phase, 814 ms in build 14's): the standing figure with the
  worker is not a clean pair. One core: 15 % more standing, 10 % more
  walking, against 16 and 22 % fewer instructions on the PC. The part of
  a turn that is not instructions of the engine (waits, the copy to the
  panel, sound) does not shrink.
- Save turn 2.66 s, load 6.84 s, casino load 4.39 s, docks load 3.95 s.
- Lowest PSRAM 7.31 MB (in the casino), 9.21 MB free at the end with a
  largest block of 7.34 MB; internal RAM 42.6 KB at the lowest.
- The timed run's Esc skipped the intro after 8 s; the casino was measured.
- `last.txt` after the debug run: "left by the power button", `dd.set`,
  673 pictures in 122 s. Its first line reads "application
  f8d15ca-dirty": the project's name and `git describe` of the build's
  moment, not the app's name and version. To fix before a release.
- **The release pair draws.** Started once: `last.txt` says release build,
  running, `mo.set`, 71 pictures in 20 s, PSRAM 12.31 MB free. The panel's
  frame buffer over JTAG a minute in (the skill's method: `mipi_dpi_panel`
  at 0x4ff1540c in the release ELF, `fbs[]` at +60, 768,000 bytes, turned
  90 degrees) shows the intro film, Manny at his desk, in the right
  colours and 640x480 on the 800x480 panel. A first dump 17 s in was all
  black: between the logos and the intro the screen is black.
- `last.txt` is written at a new set only: a minute into the intro it
  still said 20 s. Enough for "it draws"; not a heartbeat.
- End state: AppFS without the app (51 pages free); on the card
  `/sd/apps/com.annejan.grim/grim.bin` 2,049,680 and
  `/sd/grim/engines/grim.plg` 3,292,064, the release pair of build 14,
  sizes checked; `timed.txt` reads 0; the card still holds the test pack.

## After publication (2026-12-27, from 02:41)

The repository is public (annejan/tanmatsu-grim, `b394506` as first
push). No history changes from here on.

- The CI file never ran on that push: it listened to `main`, the branch
  is `master`. Now both.
- The app's version comes from `metadata/metadata.json` (`PROJECT_VER` in
  CMakeLists.txt); `last.txt` starts with "Grim Fandango 0.1.0".
  `repository_url` is in the metadata.
- CI attaches the plugin as a plain file too (`grim-tanmatsu.plg`), for
  the app repository's entry. `tools/make-store.sh` makes that entry from
  one pair and refuses a debug plugin.
- The store folder `~/Projects/tanmatsu-grim-store` (not in git) holds
  the entry with a local release build as a stand-in, the release notes
  and the pull request text. The pair for the card and the store must be
  the one CI builds from the tag.
- The first CI run (52039767938, `bf4bb90`) is green. Its pair (app
  2,049,696 bytes, plugin 3,292,064) went to the card at 03:10, both files
  read back and compared equal. Started once: `last.txt` reads "Grim
  Fandango 0.1.0 (release build of Dec 27 2026 01:47:03)", running,
  `mo.set`, 71 pictures in 20 s. Back to the launcher with
  `badge_recover` and the local ELF of the same commit (CI keeps none).
  AppFS without the app; the card's metadata has `repository_url`.

## What builds 3 to 5 are based on (PC, 2026-12-26 afternoon)

- Heap calls in the casino, 100 frames, by call stack (`calldump` in
  `scout/hook.cpp`): 3021 a frame and 162 KB. 2093 are list nodes of
  `Common::List<TinyGL::DrawCall *>` (one for every draw call, in
  `glopEnd`), 540 list nodes of dirty rectangles, about 300 Lua. With the
  pool 385 are left.
- Double arithmetic left in the plugin after build 3, by `objdump` of
  `grim.plg.elf` (calls to `__muldf3` and the like, by function): in
  TinyGL and the engine's drawing only `TinyGL::MatrixInverse` (31 calls,
  `double inv[16]`) and `glopArrayElement` (arrays of doubles, not used
  by this game). The rest is Lua's number parser and the TTF text.
- Flags against RollerCoaster Tycoon 2's hot files: the plugin has `-O2`
  and no `-msave-restore`, as there. What was missing is ESP-IDF's
  `-fno-jump-tables -fno-tree-switch-conversion`, undone for the plugin
  in build 3.
- The second thread: nothing of TinyGL runs on two threads at once. The
  worker takes the frame at `flipBuffer()`; the engine goes on with
  scripts, animation and sound, and its next TinyGL call waits
  (`gl_get_context()` and the two blit image calls that do not pass
  through it). No second copy of anything, so no more memory but the
  worker's stack (48 KB, in PSRAM). What runs at the same time is the
  present of frame N and the game logic of frame N+1; the transform and
  lighting of the engine's own draw calls stay on core 0.
- A check that two runs draw the same needs the same heap addresses (Lua
  3.1 hashes by address, see `scout/run.sh`). A second thread changes
  them (blocks freed by another thread return to the arena at another
  moment), so "with the worker" against "without" differs from the first
  casino frame on, and says nothing. What does say something: the worker
  doing the work while the engine waits (`GRIM_ASYNC=2`) against the
  worker doing it at the same time (`GRIM_ASYNC=1`), with the node pool
  (no block changes thread): 0 of 2258 frames differ. The harness clock
  must not count calls from the worker thread either.
- The card staging for the owner's one card session:
  `~/scout-data/sdcard/grim/` (test pack 2, 51.5 MB, with
  the set the casino leads to) and `MANIFEST-grim.txt`.

## First badge test (build 1, 2026-12-26 about 12:50)

Debug build, engine on core 0, sound and picture on core 1, test pack on
the card, `out/build1/log.txt` and `profile.bin` (not in git).

Memory (PSRAM, bytes):

| When | Free | Largest block |
|---|---|---|
| Before ScummVM (BSP up, two panel framebuffers, the 3456 KB plugin area in .bss) | 28,368,232 | 28,311,552 |
| Engine's first turn (plugin loaded, backend buffers) | 27,068,084 | 26,738,688 |
| Lowest in the run (office, then the casino loaded and played) | 7,919,780 | - |
| Casino, steady | about 9,000,000 | - |

So the engine had 27.07 MB and used 19.15 MB at most, where the 32-bit PC
build counted 22.24 MB at the same point (casino, first visit, loading).
Round 3's highest figure plus 1 MB is 23.65 MB: it fits, with 3.4 MB to
spare by the PC's count and about 6.5 MB by the badge's. Internal RAM fell
from 323 KB to 46 KB free at the start and stayed there: allocations under
128 bytes go to internal RAM first (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL).

Speed, turns of the engine's main loop a second (every turn drew a picture):

| Phase | Turns a second | Worst turn |
|---|---|---|
| Casino, idle, 12 s | 3.90 | 598 ms |
| Casino, Manny turning, 6 s | 4.28 | 336 ms |
| Docks | not measured | |

The casino took 9.2 s to load. After Manny's turn the game left the casino
by itself for a set that is not in the test pack ("Could not find scene
file ci.set"), so the run ended before the docks. The app then waited for a
key; `badge_recover` brought the launcher back.

256 ms a turn for the casino's 21.07 million PC instructions is 12.2 ms a
million: twice the 5.6 the scout took as central, and above its pessimistic
10. The profile of core 0 in the casino (1000 samples a second) says why:

| Share | Where |
|---|---|
| 20.7% | `sqrt`: the double-precision function, in software (TinyGL's lighting and `Vector3::normalize`) |
| 2.5% | `__truncdfsf2`: double to float, same cause |
| 11.6% | `vPortClearInterruptMaskFromISR`: a sample that had to wait for interrupts to come back on (critical sections: the heap) |
| 11.2% | `esp_cpu_wait_for_intr`: the core idle, the engine waiting for something |
| 4.4% | addresses the tool does not know |
| about 5% | the triangle rasteriser (`fillTriangle`, `putPixelTexture`) |
| about 12% | TinyGL in front of it: lighting, the op list, draw calls and their state |
| 1.9% | VIMA sound decoding |

So the rasteriser is a small part: a second core for it alone gains little.
The first gains are sqrt on the FPU (build 2), then what the engine waits
for and the heap calls each frame.


## Lessons for the skill

- `sqrt()` on a float in C++ code that includes only `<math.h>` is the double function: software on the P4 (single-precision FPU). It was 21% of the engine's core in Grim Fandango's casino, with `__truncdfsf2` beside it. Look for `sqrt`, `__truncdfsf2`, `__extendsfdf2`, `__muldf3` in the first profile of any 3D engine. Fix without touching upstream: a force-included header with `#define sqrt(x) __builtin_sqrtf(x)` and `-fno-math-errno`. Source: port/grim_fastmath.h, NOTES.md "First badge test". Badge: yes (the profile; the fix is not yet measured). Belongs: symptoms/6-slow.md.
- The rate from PC instructions to P4 time depends on the kind of code: 12.2 ms a million measured for Grim Fandango (float code, double-precision library calls in software, data in PSRAM, 11% waiting; debug build, one core) against 4.0 for PicoDrive (integer code, data in internal RAM). The scout assumed 5.6 central and 10 pessimistic and was wrong by two. Software double maths, PSRAM misses and waits do not show in an instruction count: for a float engine, take 12 until a badge run says otherwise, and grep the RV32 objects for `__muldf3`, `__adddf3`, `sqrt`, `__truncdfsf2` before the estimate. Source: NOTES.md "First badge test". Badge: yes. Belongs: choosing.md.
- An app that shows an error and waits for a key hangs a timed run: with the test trigger set, restart to the launcher instead. `badge_recover` with the build's ELF brought the launcher back. Source: main/main.c (fatal_message). Badge: yes. Belongs: tanmatsu unattended.md.
- The badge's heap needed 3 MB less than the 32-bit PC count for the same scene (19.15 against 22.24 MB): glibc's 16-byte minimum chunk and the harness's 4 bytes a block against TLSF, and blocks under 128 bytes in internal RAM. A 32-bit PC heap figure is an upper bound. Source: NOTES.md "First badge test". Badge: yes. Belongs: storage-memory.md.

- To find what grows in a long run on the PC: keep every live block with its call stack (`backtrace()`, 8 addresses) in the malloc wrapper, dump the live bytes per stack at the same place in the game twice, and subtract. One 73 s run named the three causes that a peak figure could not. Source: scout/hook.cpp (hdAdd, hdDump), scout/heapdiff.py. Badge: no. Belongs: diagnostics.md, "Test on the host first".
- TinyGL's triangle rasteriser is 1.86 MB of RV32 code at -O2 (every option is a template argument): in the app it made a 4.47 MB binary, over the 3200K limit. In the plugin the app is 2.25 MB (35 pages) and the plugin 3.24 MB. Source: components/scummvm/CMakeLists.txt (tinygl_srcs), build.log of 02f91b1. Badge: no. Belongs: scaffold/size-and-make.md.

- A test pack for a game with archive files: log every file the engine opens on the PC, and every file it only asks for by name (an existence check loads nothing, but a missing set picture later crashed the PC build), then write the archives again with only those files. 41 MB instead of 1.3 GB, and the PC build can run on the pack before the badge does. Source: tools/testpack.py, scout/apply-cuts7.py. Badge: no. Belongs: storage-memory.md.
- Two workers under one parent session share one MCP claim: `badge_status` shows the other worker's claim as "(yours)". The claim does not keep them apart; messages must. Source: badge_status on 2026-12-26 12:10. Badge: yes. Belongs: shared-badge.md.
- ESP-IDF's `pthread_self()` (and so `pthread_equal(pthread_self(), x)`) asserts in a task that `pthread_create()` did not make, such as a port's main task; mutexes and condition variables work from any task. For "which thread am I" use `xTaskGetCurrentTaskHandle()`. A worker's stack can come from PSRAM with `esp_pthread_cfg_t.stack_alloc_caps`. Source: NOTES.md build 6. Badge: yes. Belongs: the tanmatsu skill, threads.
- An engine plugin linked with `--just-symbols` takes the app's copy of every template or inline function that the app also holds, whatever flags the plugin was built with: `Math::Vector3d::normalize()` came from the app's `matrix3.cpp` with a call to the double `sqrt`. List them with `nm` on the plugin's ELF (addresses below the plugin area) and give those app files the same flags. Source: NOTES.md build 7. Badge: yes. Belongs: port-game, plugins.
- Handing only the present (compare, rasterise, copy) to the second core gave 6 % on a TinyGL game, because the engine's next TinyGL call has to wait for it and half of the frame is the front end. Measure "job time" and "time waited for the job" before building more on it. Source: NOTES.md "Second badge test". Badge: yes. Belongs: port-game, speed.
- A scripted jump into a set can leave the game free to walk out of it: log the name of the set in every line of a timed run. Source: the same. Badge: yes.

- A number from a scripted key press needs a look at what the key does in that game first: "LEFT held" was a walk into a wall, and degrees a second meant nothing. Log position and direction each frame and read the raw series before the sum. Source: NOTES.md round 6. Badge: yes.
- Test a "does it depend on the frame rate" question on the PC with the frame time forced (33 to 250 ms), not on the badge. Source: the same. Badge: no.
- Check that sound effects and speech are really heard, by the length of a played line, not by "the mixer is busy": music hid that every WAV ended after 26 bytes. Source: the same. Badge: yes (the owner heard music only).
- A scripted jump at a fixed time after start can land inside the game's own start sequence on the badge, where loading takes longer: wait for a state (the start set, the player's actor), not for seconds. Source: build 8 against build 10. Badge: yes.
- badgelink has no delete: a marker file that changes the app's behaviour must be one the app can disarm itself (a first byte it rewrites). Source: `timed.txt`. Badge: no.
- A game whose films exist only in a codec the badge cannot decode (1080p Theora here): convert them on the player's PC with one ffmpeg command to Motion JPEG in an AVI (baseline, 4:2:0, sizes a multiple of 16) and give each picture to the P4's hardware JPEG decoder. Open the decoder before the engine starts. Look at a frame first: these films were 4:3 inside a 16:9 frame, so the asked 640x360 would have kept black sides. Source: NOTES.md round 7. Badge: not yet (PC only). Belongs: port-game, choosing and display.
- ScummVM's MS IMA ADPCM stream, fed one AVI chunk at a time through a queuing stream, gave one sample too few for each block: 84 ms early after 170 s. Compare the mixed output with the source track by cross-correlation at several times; a shift that grows is a decoder that drops samples. Source: NOTES.md round 7. Badge: no (PC).
- ScummVM's `Grim::SmushPlayer` deletes its second decoder in its destructor and the base class deletes `_videoDecoder` again: quitting during a film of the second kind uses freed memory (v2026.4.0, upstream with Theora too). Quit in the middle of every kind of playback under valgrind once. Source: NOTES.md round 7. Badge: no (PC).
- A turn of seconds some time after a scene is entered, with a row of "fopen took 19 ms" for one archive in the log, is a script that loads a costume late: every member of the archive opened the file again. Keep one handle open for the archive used last and read small members whole. Source: NOTES.md round 8. Badge: seen there (the turn), fix PC only. Belongs: port-game, symptoms (slow).
- A save game that the PC writes in under a second and the badge in 7 to 10 s: compare the PC's instruction count for the save turn with the file size first. 70 M instructions for 3.75 MB said "the card" before any badge profile. Source: NOTES.md round 8. Badge: the times; the split PC only.
- A file the engine needs that is neither the game's nor the app's code (ScummVM's grim-patch.lab) was on the card only because a test pack put it there: a release would have failed at the first start with the owner's own copy of the game. Start once from the list of files the README names, nothing else. Source: NOTES.md round 8. Badge: no.
- Two builds of a Lua 3.1 game (it hashes tables by address) draw the same frames on the PC only when their heaps lie at the same addresses: a bigger binary moves the break and frame 423 differed, with no pixel of the changed code involved. Move the break to a fixed address in the harness before the first allocation, run under `setarch -R`, and run binary, script and log under fixed path names (a path of another length moved the heap by 32 bytes and the run with it). Then one hash over all frames proves "pictures identical" for a speed change. Source: scout/hook.cpp (fixedBreak), scout/sp.sh, NOTES.md round 9. Badge: no. Belongs: diagnostics.md, "Test on the host first".
- A flat profile of a templated rasteriser can hide a per-pixel function call: TinyGL's `putPixelTexture` takes 28 arguments, 17 by reference, for each pixel, then calls two more functions. Compiling the pixel into its loop for the variants the game uses gave 15 % of a frame on the PC with identical pictures, for 52 KB of plugin. Count calls a frame with callgrind, not only cost. Source: scout/apply-cuts16.py. Badge: no (PC instructions). Belongs: symptoms/6-slow.md.
- At half resolution a 1998 model's triangles are 1.5 pixels a span: span set-up costs as much as pixels. Divide pixels by spans before tuning the pixel. Source: NOTES.md round 9. Badge: no.
- A release build that logs nothing should still leave one small file that says what it drew (version, scene, pictures shown, memory), written at the first pictures and at scene changes: the camera showed black for a dark room and nothing else told that the release app drew. Source: port/grim_port.c (grim_port_last). Badge: not yet.
- A timed run's phases must check the game's mode, not only its place: with the full intro on the card the "casino" phases measured a film. Source: NOTES.md "Fourth badge test", round 9. Badge: yes.
- An instruction count on the PC overstates a speed gain on the badge: 16 to 22 % fewer instructions a frame became 10 to 15 % more turns a second with one core. Waits, the copy to the panel and sound are in the turn and do not shrink. Say the PC figure as an upper bound. Source: NOTES.md "Fifth badge test". Badge: yes.
- A frame buffer dump over JTAG can be black for a good reason: 17 s after the start the game was between two films. Dump twice, some tens of seconds apart, before calling a release build blind. Source: the same. Badge: yes.
- A workflow copied from a repository with `main` does not run in one with `master`: nothing fails, no run appears. After the first push look for a run, not for a green mark. Source: .github/workflows/build.yml. Badge: no. Belongs: release.md.
- An optional file of the game that a test set happened to hold (commentary.lab) hid an `error()` at the start: the released build stopped at once with the owner's own, smaller copy of the files. Test with exactly the files the README names, as links in one folder on the PC, and read each `error()` on the start path for a file it wants. Source: NOTES.md "The afternoon of 2026-12-27". Badge: yes (the stop and the fix).
- An error screen that names a log which a release build does not write sends the user to an empty place. Show the engine's own text and write that text to one small file. Source: port/tanmatsu_system.cpp (fatalError). Badge: yes (the mismatch text in error.txt).
- A black picture with a box in it, in a test run of the PC, was the game's own message box at 320x240 and not scenery: it was called a hallway for a day. Name what a test picture shows before it counts as a pass, and compare with a picture of the same place from the original. Source: NOTES.md, the same section. Badge: the owner saw the box as a huge "Warning".
- An app and a plugin of different builds: say so on the app's own screen, with the file's path and what to copy. ScummVM's "Could not find suitable engine plugin" made the owner quit. Source: port/tanmatsu_plugins.cpp. Badge: yes (read from the panel over JTAG).
- A first line in the doubled font holds 47 letters on the 800 pixel panel: a longer one loses its end without a warning. Read every screen from the panel once; the PC's test drew the same screen in a window that was not checked for this. Source: the same. Badge: yes.
- The address of the BSP's `mipi_dpi_panel` taken from the ELF of an older build of the same app can still be right, and the value there shows it: a pointer to internal RAM, with two PSRAM addresses at +60 and +64. Check those before a dump; then a CI build without an ELF can be read too. `badge_recover` also works with the older ELF. Source: NOTES.md, the same section. Badge: yes.
- A picture counter that counts the game's pictures says nothing during a film, and nothing while nothing moves: `last.txt` was written 275 s after the start, after the whole intro, and a "0 pictures in 5 s" at rest was no stall. Measure speed while the figure walks. Source: the same. Badge: yes.
- A script on the card and a person at the keys do not mix: the last start of the release pair ended in another set and in the menu's Keys page, by keys that were not the test's. Ask for hands off for the minutes of a timed run, or do not count it. Source: the same. Badge: yes.

## Branch `nicer`: controls, films, screens, shinies (2026-12-27)

The owner asked to make the game nicer to play and to look at. Work is on
the branch `nicer`, from `5e0d8c3`; the pair on the card (CI build of
`bf4bb90`) is not touched. PC only until the coordinator gives a slot.

Before figures, `scout/sp.sh nicer-base` (instructions a frame): casino
standing 16.49 M, walking 18.09 M, docks standing 21.69 M, walking
24.45 M, picture hash `53479b32…`. Room on the badge: the release plugin
is 3,292,064 of 3,538,944 bytes (246,880 free), PSRAM never under
7.31 MB free.

### What was found first

`scout/luadis.py` lists a compiled script of the game (Lua 3.1 chunks,
strings stored inverted). With it the 818 scripts of the owner's copy
were read. The Remastered scripts already hold nearly all that was asked:

- **Modern and tank walking are both in `_controls.lua`**
  (`MarioStyleControl`, `TombRaiderControl`). The setting is the registry
  value `MovementMode`: `Character` is tank, anything else is modern. The
  port has run in modern mode since build 1 (`MarioControl` is 1 in
  Manny's office; measured with a probe script). Nobody chose that.
- **The rule at a camera cut is in the scripts too** (`_sets.lua`,
  `CheckForMaintainedHeadingBreak_*`): the old camera's direction is held
  until no direction is pressed or the stick has moved more than 30
  degrees. They hand the held direction to `WalkActorVector` as
  parameters 6 to 8. ScummVM 2026.4.0 reads only the first four, so today
  Manny turns round at a cut. Ours to write: about 20 lines.
- **A controller is mapped by the scripts** (`enable_joystick_controls`:
  stick, buttons 1 to 12 for use, pick up, look, inventory, run, menu,
  skip). The engine takes ScummVM's joystick events and passes them on,
  but cuts the stick to -1, 0 or 1. The backend sends no joystick event
  at all: `badge_hid` reads a pad, nothing asks it. Ours: the events,
  the stick as a fraction, run when it is pushed far.
- **Mouse.** `_mouse.lua` has hover, click, walk to an object, walk to a
  floor point and the verb choice. The data has 120 `.hot` files: for
  each camera of a set the hot spots as polygons in 640x480, with the
  object's text id, a kind (object or walk), a pointer shape and a walk
  target. ScummVM has stubs only: it never reads a `.hot` file,
  `QueryActiveHotspots` tests an empty list, `SetCursor`, `ShowCursor`,
  `GetFloorWalkPos`, `UpdateHotspot` and the verb buttons
  (`UpdateUIButtons`, overlays) do nothing, and no pointer is drawn.
  Ours: the reader, the test, the pointer, and the three verbs.
  What cannot be done well: the Remastered verb wheel and its pictures
  (they are overlay images that the classic path does not load). In its
  place: left button walks or uses, right button looks, middle button or
  both pick up; the name of the thing under the pointer as a line of
  text.
- **The game's own menu** (`menu_*.lua`) is drawn with overlay pictures
  and TrueType text that this engine does not have. It stays out; the
  port gets its own small menu.
- **No high-resolution art in this copy** beyond the films (`MoviesHD`,
  1.5 GB Theora) and the fonts (`FontsHD`, TrueType). The textures and
  backgrounds in the LAB files are the 1998 ones (materials 20.7 MB,
  backgrounds 119 MB as 640x480 16-bit). The `.setx` files hold the
  Remastered lights and shadow casters; they need a shader path.

### Plan, in building order

1. **Controls** (this commit and the next ones):
   - `WalkActorVector` with the held camera direction: 20 lines, no cost.
   - Tank or modern: a row in the port's menu and a key (Tab on the
     badge), written to the game's registry (`MovementMode`), so it is
     kept in `scummvm.ini`.
   - Controller: `badge_hid` pad state to joystick events (stick, D-pad,
     12 buttons); stick as a fraction with a dead zone, walk under 80 %,
     run over; plugged in and out at any time (the host is already
     running for the mouse). About 150 lines in the backend, 2 KB.
   - Mouse: `.hot` reader (120 files, 139 KB in all, 1 to 3 KB a set),
     polygon test, pointer drawn by the port at panel size, hidden after
     3 s without movement. About 300 lines, 6 KB of plugin, 0.05 M
     instructions a frame while the pointer shows.
   - Help: one screen with the keys of the device used last.
2. **Films**: measure the decode and the copy for the small and the
   large set on the PC, sound against picture over a long film, and the
   80 in-scene movies (SMUSH, 87 MB) by what they cost a frame.
3. **Screens**: a menu, loading and error screens in unscii-16 doubled
   (letter table 1.5 KB, CC0, credit to Viznut as in the OpenTTD port):
   back to the game, save, load (four slots with the set's name and the
   time), options (volume, text speed, speech and text, walking, the
   shinies), keys, leave. Resume: the last save is offered at the start.
4. **Shinies**, each measured with `sp.sh` and looked at: texture
   filter, dithered 16-bit, shadows, edges, the scaling to the panel,
   large films. Whatever is not nearly free in the casino becomes an
   option that is off, or switches off in heavy sets.

### Controls: done on the PC (commits `66a1c84`, `758f12a`)

**The inventory key stopped the game, in the published 0.1.0 too.** The
scripts build the inventory's two arrows from overlay pictures that the
classic path does not load. `AddHotspot` then gets nil for a number and
asserts (the badge build has asserts on: the app ends), and
`OverlayDimensions` answers nothing, so the script stops with an error
and the inventory stays open. On the PC the baseline binary aborts at
the key `I` (`n5.txt`). Two small changes in
`remastered/lua_remastered.cpp` make it open and close. Both faults are
upstream's with this data. Nobody had pressed `I` in a test: the README
listed it under "Keys" from the game's manual.

**What was built.**

| Part | Where | How it works |
|---|---|---|
| Camera cut rule | `lua_v1_actor.cpp`, `WalkActorVector` | uses the look vector the scripts hand over (parameter 7) and the set's correction (parameter 6) |
| Stick as a fraction | `grim_controls.cpp`, `handleJoyAxis` | dead zone a quarter, steps of an eighth; over 80 % calls the actor's `set_run` |
| Pad buttons | `handleJoyButton` | ScummVM's numbers to the scripts' buttons: A use, B pick up, X look, Y inventory, D-pad walk, shoulder run |
| Tank or modern | `scoutWalkMode()` | the lines of the game's own preferences menu; kept as `movement` in the application part of `scummvm.ini` (the game is started as `grim:grim`, whose own settings are not written) |
| Mouse | `grim_controls.cpp`, from `scoutLoadHots()` | reads `<set>.hot`, tests the polygons of the current camera, sets the pointer through ScummVM's cursor manager, writes the name; a click calls `WalkToObject(o, verb)` or `WalkPath({place})` |
| Floor click | `scoutFloorAt()` | the camera's ray through the pixel, cut with the walk sectors; else the nearest sector |
| Pad on the badge | `port/usb_mouse.c`, `port/tanmatsu_events.cpp`, `pumpPad()` | `badge_hid` state to joystick events; a pad taken out reads as let go |
| Tab, F1, Select | `port/grim_test.cpp`, `portKey()` | Tab changes the walking, F1 and Select show a line with the main keys of the device used last |

**Tested on the PC** (`scout/sp.sh` with a script; the harness has the
new commands `joy`, `joybtn`, `mouse`, `mbtn`, `hover`, `walkmode`):

- A forced camera change in Manny's office while Right is held
  (`n3.txt`): with the rule Manny keeps his direction until the key is let
  go, then takes the new camera's; with `GRIM_NOHOLD=1` (upstream's
  behaviour) he turns at once.
- Stick half and full, the D-pad, tank walking by keys and by stick, and
  back to modern (`n4.txt`); the mode is read back from `scummvm.ini` at
  the next start (`n9a.txt`, `n9b.txt`).
- Y opens the inventory, B closes it (`n4.txt`), `I` likewise (`n5.txt`).
- The badge build compiles: debug app 2,286,048 bytes (864 more), plugin
  3,319,584 (9,328 more than build 14), of 3,538,944.
- Mouse (`n7.txt`, `n8.txt`): the ring and "computer", the arrow and
  "door"; a click on the floor walks there, through a camera change;
  right on the computer walks to it and Manny says his line; left on the
  door walks across the room and out to the corridor (`ha.set`).

**Not done or not as good.** 33 of the 835 hot spots are of the kinds
"dynamic" (they follow an actor) and "special": the mouse does not see
them, the keys do. In the inventory and in a dialogue the pointer does
nothing: the left button is Enter, the wheel moves. Climbing by mouse
(the scripts' `ClimbToMouse`) is left out. The pointer is drawn by the
backend, so the PC pictures do not show it: its shape was read from the
log, not looked at. The pad's shoulder buttons, triggers and stick
clicks all mean run, because `badge_hid` names them differently from
pad to pad. Nothing of this was on the badge.

**Cost.** Casino walking 17.37 M instructions a frame (before 17.39 M),
casino standing 18.08 M (before 18.07 to 18.68 M between two runs of
the same binary), with the same pictures up to the change of set. The
docks are another run of the same scene (the heap starts 1.2 KB higher,
and Lua 3.1 orders its tables by address): 21.44 M and 26.84 M against
22.62 M and 26.98 M. The hot spots of a set are at most 3.7 KB of text.

**A harness fault found on the way.** The size of the caller's
environment changed the pictures of a run (`BIN=` set or not: other
hashes, 5 % other cost). `sp.sh` now starts the game with `env -i` and
its own variables, and copies a clean `scummvm.ini` first.

**The inventory fix alone** is the branch `fix-inventory` (`ba7ae5b`,
master plus the two changes in `remastered/lua_remastered.cpp`). Built
on the PC by itself (`build-host/scummvm-fix`): `I` opens the inventory
and `I` again closes it, no script error; the speed run gives casino
18.11 M and 17.42 M, docks 21.46 M and 26.83 M, the same picture hash
as the `nicer` binary (`94e355a8…`). Its pictures differ from the
baseline's from the docks on for the reason above: the heap starts
1.2 KB higher. No badge build of this branch was made here; CI makes
one when it is pushed.

### Crashes found by playing every set (PC, 2026-12-27 about 05:00)

After the inventory crash the coordinator asked to press every inventory,
look, use and talk key once in each set the harness can reach.
`~/scout-data/grim-run/sweep/run.sh` starts the game fresh for each of
the 129 sets in the scripts' set table, jumps there, and presses I, E,
Enter, P, `.` and the arrows. One run through all sets does not work: a
jump leaves cut-scene state behind and the run sticks a few sets later.

Five faults stopped the game. The first four are in the published 0.1.0;
the fifth by reading its code (0.1.0 was not run for it).

| Where | What | Fix |
|---|---|---|
| sets `at`, `de` and every `it_*` model | "Could not find material fr_wheel.mat!". Our own filter for other languages' speech (`GRIM_ONELANG`) dropped 26 game files whose names begin like a language code | `lab.cpp`: only names that end in `.wav` |
| `bi` (the Blue Casket) | the Remastered `bi.set` has a line `always_merge 1` in each of 32 sectors; the reader stops at it | `sector.cpp`: the line is skipped |
| `hl` | "Sector normal is (0,0,0)" | `sector.cpp`: such a sector hands the point back |
| `bi`, `nq` | "Allocator out of memory: couldn't allocate more memory from linear allocator": 753 and 817 KB of draw calls on the PC against our 640 KB | `GRIM_DCMEM` 1024; costs 768 KB of PSRAM (two buffers) |
| F2 between the films of the start | the engine's save writes the number of a set that is not there yet | the port refuses: "No saving yet" |

The PC figures for draw-call memory are from a 64-bit build; the badge's
are smaller by an unknown part, so 1024 has more room there than here.

Not reached by a jump: `do`, `hk`, `inv_naut`, `tp`. Lua errors after
the keys only in `cu`, `cv` (`ew.lua:439`) and `zw` (`sh.lua:291`,
closing an inventory that the jump never set up): judged to come from
the jump, not from play.

The same fixes without the rest of `nicer` are on the local branch
`fix-crashes` (`a7547cd`, from master `ba7ae5b`). Its patch was made by
`diff` from the patched tree and applies; the branch itself was not
compiled.

### Films: done on the PC

**What plays.** The scripts name 130 films. 48 are full-screen and are
all in `MoviesHD` and all converted by `tools/films.sh`. 80 are
in-scene SMUSH films in the `MOVIE*.LAB` files and play through the
engine's own decoder as before. One, `binoplug`, is in neither place.

**The large set, straight to the panel.** `tools/films.sh ... large`
makes 640x480 films: 48 files, 1,036,965,192 bytes against 492,535,402
for the small set. It is prepared in `/home/annejan/scout-data/grim-films-large`.
Until now such a film was decoded at 640x480 and halved to the game's
320x240 picture. Now `gfx_tinygl.cpp` hands the decoded frame to the
backend (`grim_port_film`), which mixes the game's picture over it
where that is not black (`port/film_mix.h`: subtitles and notices) and
presents 640x480 without the PPA's doubling. `GRIM_FILMHALF=1` in
`/sd/grim/switches.txt` gives the old way back. `GRIM_FILMZERO=1`
presents the decoder's buffer itself when no text is drawn, with two
decoder buffers in turn; that needs the PPA to read a buffer of the JPEG
decoder and is not tried.

Looked at on the PC (`~/scout-data/grim-run2/out/f1-sheet.png`): the
logos and the intro are clearly sharper, the subtitle stands over the
film in both.

| Intro, PC instructions a picture | |
|---|---|
| small set | 7.68 M |
| large, halved (before) | 28.40 M |
| large, direct | 25.62 M |
| large, direct, no copy | 25.56 M |

Nearly all of that is the PC's software JPEG decoder (stb), which the
badge does not use. The estimate for the badge, not measured: hardware
decode about 5 ms (1.23 to 1.39 ms measured for 320x240, by pixels), the
engine's copy of 614 KB 12 to 15 ms and the mixer's copy the same (PSRAM
at 88 to 106 MB/s), the text check 2 ms, the engine's own turn 15 to
20 ms: 46 to 57 ms of the 66 ms a picture at 15 a second. It fits, with
little room. Extra memory while a large film plays: 614 KB of decoder
buffer and two 640x480 present buffers (1.23 MB against 0.31 MB).

**Skipping.** Esc and the other keys as before; on a pad A or B. The
power button and Start open the menu, also in a film; it has no Save and
Load rows then. F2 and F3 in a film answer "No saving in a film (Esc
skips)".

### Screens: done on the PC

`port/port_font.h` is unscii-16 (CC0, Viznut's credit in the header as
in the OpenTTD port), `port/port_screen.h` draws with it at 800x480 in
the look of `~/Projects/emulator-menu-design/DESIGN.md`: letters
doubled for rows, one and a half for small lines, one blue bar for the
row in use, a foot line with the keys of the device used last.

- **Start and error screens** (`main/main.c`) use it instead of PAX's
  Sky Mono. On the PC the same code was drawn into a picture and looked
  at. On the badge the picture goes to the panel through
  `pax_set_pixel`, so PAX's orientation applies: not seen on a badge.
- **The menu** (`port/grim_menu.cpp`): Back to the game, Save and Load
  with four slots, Options (volume, text speed, voice and text, walking,
  keys), Leave. It is drawn by the port over the whole panel
  (`grim_port_cover`), the engine and its sound are paused. Each save
  has a side file `grimNN.inf` with the time and the set's name ("27 Dec
  05:12  Manny's Office"), with the inventory open the name of the set
  behind it.
- **Resume.** Leave saves slot 0 and goes to the launcher; the next
  start shows "Continue" with that line, or "New game".
- **Options** are kept in the application part of `scummvm.ini` and
  written when the menu closes.
- **Subtitles.** The Remastered fonts are sized for 1080 lines; at 240
  the speech font is 8 pixels high. `GRIM_FONTPCT` scales the two speech
  fonts (`treb13bs`, `kino14s`), 150 by default: 12 pixels, 24 on the
  panel. 200 was looked at too: lines of speech beside Manny then fold
  into eight rows. The other fonts stay: they stand in boxes and lists.

**Tested on the PC**, pictures looked at (`~/scout-data/grim-run2/out`):

- menu by keys, pad (D-pad, stick, A, B) and mouse; slot change; options
  changed and read back from `scummvm.ini` at the next start;
- F2 and F3 and the menu's Save and Load in the middle of a talk with
  Eva (`d1`), with the inventory open (`d3`: after the load the
  inventory is open again, closes, Manny walks), and refused in a film
  (`d2`); Leave in a film;
- Leave, then Continue at the next start: same place.

Two faults came out of these tests. The pad's A and B were compared with
ScummVM's button numbers, but the port sends its own (A is 0): B chose
and A did nothing. And the save between the start's films (above).

**Cost of the new defaults.** Same binary, old settings against new
(`GRIM_DCMEM` 640 and `GRIM_FONTPCT` 100 against 1024 and 150): casino
19.67 and 19.33 M instructions a frame with the old settings, 18.07 and
17.41 M with the new; docks 21.16 and 28.46 M old, 22.66 and 26.90 M
new. Two runs of the same
setting differ by up to 1.5 M (the heap's addresses order Lua's tables),
so there is no change to see. Heap peak on the PC 26.21 MB against
25.38 MB: 0.82 MB more, 0.77 MB of it the draw-call memory. The badge
build compiles: debug app 2,289,568 bytes, plugin 3,333,936 of
3,538,944 (205,008 free).

**Not on a badge yet:** everything in this section and the two before
it. Most at risk: the cover and the direct film at 800x480 and 640x480
through the display code, the start screen through PAX's orientation,
the pad's button numbers, the timing of large films.

**The sweep again with the fixes** (`sweep/summary.txt`, draw-call
memory set to 8 MB so that the need shows): all 129 runs end without a
stop. The highest draw-call need is 817,088 bytes (`nq`), then 752,972
(`bi`), 618,744 and 607,736; everything else is under 550 KB. So 1024 KB
holds every set with 200 KB to spare on the PC. The heaviest set is `bi`
with 19.8 M instructions a frame standing, as heavy as the docks. The
summary's draw-call and cost columns stand one line too low (each line
shows the set before it); the heap column stayed empty.

### Shinies (PC, 2026-12-27 about 06:00)

What our cuts took from the picture is less than the list in the task
supposed. Shadows and lights were never cut: TinyGL draws both as
upstream does. The game's colours are 16-bit in the data, and TinyGL
draws in 16 bits: there is nothing to dither from. The panel gets the
picture doubled exactly (320x240 to 640x480), which is as sharp as
doubling can be. This copy has no Remastered textures or backgrounds
(see "What was found first"). That leaves the half-size picture itself
and the texture filter.

| Shiny | Casino, M instructions a frame | Heap peak | To see | Verdict |
|---|---|---|---|---|
| as released | 17.1 to 18.5 | 26.2 MB | | |
| linear texture filter (no `GRIM_NEAREST`, no `GRIM_TEX8`) | 17.3 to 17.5 | 35.3 MB | nothing at this size | no: 9 MB, the textures become 32-bit |
| full-size picture (`GRIM_DIV=1`), which also smooths the edges | 22.6 to 22.8, docks walking 48.8 | 39.0 MB | all sharp | no: memory, and twice the time at the docks |
| **painted backgrounds at full size, figures at half** (`Picture: nice`) | 0.75 more (0.03 to 1.10) | 0.72 MB more | backgrounds as sharp as the full-size picture | built, as an option, off by default |

**Picture: nice** (`port/nice_mix.h`, `gfx_tinygl.cpp` from
`scoutUnderUse()`, `bitmap.cpp` `scoutLoadFullBm()`). The backgrounds
are paintings of 640x480, halved at load. With the option on, the
engine reads the background of the camera in use once more as painted
(one at a time, 614 KB, and 154 KB for its halved copy) and hands both
to the backend. The backend makes the panel's 640x480 picture itself:
where a pixel of the game's picture still equals the halved background,
nothing stands before it and the four painted pixels are shown; every
other pixel (a figure, an object's picture, text, the pointer) is
doubled as before. A row of the game's picture that is all background
and was so the last time in that buffer is compared but not written
again. A film, the menu, a dimmed screen and a shake use the old path
by themselves. Backgrounds of more than one image are left out.

Looked at (`~/scout-data/grim-run2/out`: `nice-mo-crop.png`,
`nice-cn.png`, `nice-dd.png`, `nt1-sheet.png`, `nt2-sheet.png`,
`tn-sheet.png`): Manny's office, the casino, the docks of year 2, a
camera change, the inventory, save and load, a set change, the start
with large films, speech text over it, the menu row and back. The
filing cabinets, the dock's girders and the casino's wall are plainly
sharper; the figures keep their blocks, which shows more against a
sharp wall.

**Cost.** The mix is 0.75 M PC instructions a frame on average (0.56
M at the docks, where 125 of 240 rows stay untouched; 0.89 M in the
office). By the measured factor that is 7 to 11 ms a frame on the
badge, and it moves about 1 MB through PSRAM, so 10 to 15 ms is the
honest guess: a tenth more on a turn in the casino. It runs on the
engine's thread (`GRIM_ASYNC` is off on the badge). A change of camera
reads and unpacks the painting: 14 M instructions more on a change
that takes 41.5 M already, so about 0.2 s more, and the card's time for
up to 614 KB. Memory on the badge: 0.77 MB for the two backgrounds and
0.92 MB for the larger present buffers, 1.7 MB in all, while the option
is on. The default (fast) does none of this: two tests of a flag a
frame. Two runs of the same binary in the fast setting give the same
figures to the last digit (18.53, 17.43, 22.17, 28.25 M); against the
binary before the shinies the difference is inside what the heap's
layout does (17.11, 18.34, 21.65, 24.84 M).

Not done: switching the option off by itself in heavy sets. The slot
must first show what it costs there.

The badge build compiles: debug app 2,290,960 bytes, plugin 3,336,512
of 3,538,944 (202,432 free). It has two switches more for the slot:
`GRIM_FILMS=<folder>` takes the films from another folder of `/sd/grim`
(tested on the PC), and the console's film line now gives the pictures
a second.

### Slot plan for `nicer` (about 25 minutes, silent)

Files: `build/tanmatsu/application.bin` as `com.annejan.grim` in AppFS,
`build/tanmatsu/plugins/grim.plg` to `/sd/grim/plugins/`; on the card
the full game, `/grim/films` (small) and `/grim/films-large`. Keep the
released pair's plugin as a copy to put back. Each step: start, read
the console and `/sd/grim/last.txt`, one camera picture.

1. **Start screen and start** (3 min). The "Loading" screen in
   unscii-16: upright, not mirrored, right colours. Then the logos and
   Manny's office. Free PSRAM in `last.txt` against 7.31 MB before
   (expected about 0.77 MB less: draw-call memory).
2. **Menu** (4 min). Power button: the menu covers the whole panel
   (800x480), game and sound stop; Down, Enter, Esc work; Save in slot
   2, Load it; Options, change the volume; close. Power twice must not
   leave the app. Leave: back in the launcher, `grim00.gsv` on the card;
   start again: Continue.
3. **Speed, fast picture** (4 min). The timed run in the office and the
   casino (`GRIM_TEST` as in build 14): turns a second against 8.7 to
   11.4 in the casino. It must not be lower.
4. **Picture: nice** (5 min). Switch it on in Options (or
   `GRIM_NICE=1` in `/sd/grim/switches.txt`). Look: sharp background,
   no tearing, no wrong rows after a camera change, Manny not cut out
   wrongly. Timed run again in the office and the casino: turns a
   second, the wait at a camera change, free PSRAM (expected 1.7 MB
   less). Decide from that whether it may be the default in light sets.
5. **Large films** (5 min). A line `GRIM_FILMS=films-large` in
   `/sd/grim/switches.txt` for this step; take it out after. The intro
   from the start: the console's line "film: N pictures in M ms (R a
   second)" at its end (wanted: 15.0, and N equal to the film's 658;
   fewer means pictures were left out to keep up with the sound), the
   subtitle readable. Sound in step cannot be heard in a silent slot:
   the picture count is the measure. Then once with `GRIM_FILMZERO=1`:
   picture intact, time a picture.
6. **Text and keys** (2 min). A line of speech at 150 %: readable in the
   camera picture. F2, F3 notices. If a pad or mouse is plugged in: A,
   B, D-pad in the menu, the pointer in the nice picture.
7. **End** (2 min). Released plugin back on the card, AppFS copy
   removed, BadgeLink mode, claim released.

Stop at once and report when: the menu does not close, the picture
stays torn, or free PSRAM falls under 4 MB.

## The afternoon of 2026-12-27: the stop at the start, the boxes, the final check

**The stop at the start.** The CI pair of `a7547cd` stopped on the owner's
card with "ScummVM stopped with an error". Cause: the Remastered code
calls `error()` when `commentary_def.txt` (inside `commentary.lab`) is
missing; the test pack had held that file, the card of the owner (the 28
files of the README) did not. Shown on the PC with links to exactly the
card's files (`~/scout-data/grim-run2/cardview`): exit 134 before, Manny
in `mo.set` after. Now a warning. The error screen named a log that a
release build does not write; it now shows the engine's text and writes
`/grim/error.txt`.

**App and plugin of different builds.** The owner read "Could not find
suitable engine plugin" after my own start of a new app with the old
plugin. The app now says which file does not belong and what to copy.

**The "Warning" box.** The Remastered script shows "This game does not
automatically save" at the first visit of the hallway, with the game's
own box at 320x240, unreadable when doubled: the owner saw a huge
"Warning". The flag `ha.has_shown_warning` is set at each menu turn, and
any other `query_menu` box is drawn on the port's own screen with the
answer marked. My pictures of a "hallway" from the PC runs before were
this box.

**Script on the card** (debug builds): `/sd/grim/script.txt` with
`<ms> key|lua|port|pos|shot|leave` lines, armed by `timed.txt` = 1, which
the app sets back to 0. Used for every badge check of this day.

**The owner by hand**, on the debug build of the tree before `92ab32f`:
"Plays well actually", "controller works", "Saving and loading works . .
didn't get a warning . . both fast and nice work". Not by hand: the
message boxes on the port's screen, the three space keys, a mouse.

**Final check of `6c40879` on the badge (about 18:00 to 18:35).**
- CI pair (app 2,056,096 bytes, CRC-32 0x7de739fc in AppFS; plugin
  3,321,504 bytes, SHA-256 39fd9d51... read back from the card). Started
  with no script: the panel's buffer over JTAG about 100 s in shows the
  intro film (the Bone Wagon) at 640x480 in the right colours. The CI
  build has no ELF: the panel's address from the ELF of `92ab32f` held
  (value 0x4ff3d00c, buffers 0x4836c4c0 and 0x48427d00 at +60).
- Debug app with the CI plugin: the mismatch screen, read from the panel.
  Its first line was cut after "of the same": 47 letters fit. Shortened
  after this check to "The app and its engine file do not match."; that
  change is not in the CI pair of `6c40879`.
- Debug pair with a script and `GRIM_FILMS=films-large`: both logos at
  14.9 pictures a second (69 in 4541 ms, 122 in 8089 ms, none dropped);
  Picture set to nice through the menu (free PSRAM 10.3 to 8.7 MB);
  jump to `ha.set`: mode 2, no box; save in slot 4 (the owner's slots 0
  and 1 untouched), a walk of 145 mm, load: the saved place again. With
  nice on: 18 pictures in 2.0 s of walking in the hallway, 19 in 2.1 s in
  the office. At rest the counter stands still (0 in 5 s): the game
  draws nothing new. Lowest free PSRAM 7.84 MB.
- The office with Picture nice, read from the panel: the painted
  background at 640x480, Manny at half resolution in front of it.
- End: CI pair back and read back; `script.txt` and `switches.txt` one
  comment line each, `timed.txt` 0, `scummvm.ini` as before the check
  (Picture fast, no slot), `error.txt` overwritten with a line that says
  it is a test's leftover. `grim04.gsv` (3,729,681 bytes) is the test's
  save: no tool deletes on the card.
- The last start of the CI pair, no script: `last.txt` says release
  build, running, `ha.set`, 30 pictures in 275 s, lowest free PSRAM
  9.76 MB; the panel showed the menu's Keys page. Neither is where an
  untouched start ends (`mo.set`, no menu): keys came in at the badge.
  The page itself is whole and readable. So "one start, `last.txt` at
  `mo.set`" was not got.
- Pictures: `~/scout-data/grim-final-1227/`.
