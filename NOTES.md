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
| 1 (c85ded4) | The sibling's scaffold with the grim engine as the only plugin, TinyGL in the plugin, the patch, the timed run | Ran on the badge at about 12:50: see "First badge test" |
| 2 (e994461) | `sqrt()` on the FPU in the plugin (`port/grim_fastmath.h`), the docks before the casino in the timed run, no wait for a key after an error in a timed run | built, never ran: build 3 came first |
| 3 (ffa8fd9) | Float constants and float maths in the plugin (`-fsingle-precision-constant`, `sin` to `sinf` and so on), jump tables back on (`-fjump-tables -ftree-switch-conversion` against ESP-IDF's default), the kit's tick profiler, a count of heap calls a turn | built, never ran: the badge hung under another port |
| 4 (28d7007) | List nodes of TinyGL's draw calls and dirty rectangles from a pool (`GRIM_NODE_POOL` in `port/grim_fastmath.h`) | PC: 3021 heap calls a frame in the casino become 385. Its plugin is in the card staging |
| 5 (87d4f3e) | The picture on a second thread (`GRIM_ASYNC`, `scout/apply-cuts9.py`): `flipBuffer()` hands the compare, the rasteriser and the copy to the screen to a worker on core 1; the timed run measures docks and casino with and without | PC: 2258 frames of the seven-set tour identical to the same work done in turn |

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
- TinyGL's triangle rasteriser is 1.86 MB of RV32 code at -O2 (every option is a template argument): in the app it made a 4.47 MB binary, over the 3200K limit. In the plugin the app is 2.25 MB (35 pages) and the plugin 3.24 MB. Source: components/scummvm/CMakeLists.txt (tinygl_srcs), build.log of c85ded4. Badge: no. Belongs: scaffold/size-and-make.md.

- A test pack for a game with archive files: log every file the engine opens on the PC, and every file it only asks for by name (an existence check loads nothing, but a missing set picture later crashed the PC build), then write the archives again with only those files. 41 MB instead of 1.3 GB, and the PC build can run on the pack before the badge does. Source: tools/testpack.py, scout/apply-cuts7.py. Badge: no. Belongs: storage-memory.md.
- Two workers under one parent session share one MCP claim: `badge_status` shows the other worker's claim as "(yours)". The claim does not keep them apart; messages must. Source: badge_status on 2026-12-26 12:10. Badge: yes. Belongs: shared-badge.md.
