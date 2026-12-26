# Grim Fandango on the Tanmatsu: scout

Date: 2026-12-26. Work on the PC only. Nothing ran on the badge. The ScummVM
port (`~/Projects/tanmatsu-scummvm`, ScummVM v2026.4.0) was read, not changed.

## Verdict

**No-go as a plugin of the port as it is. A go is possible only as a large
project with cuts in the engine and in TinyGL, and memory decides it.**

| # | Question | Verdict | Key number |
|---|----------|---------|------------|
| 1 | Runs with TinyGL, no GPU | go with cuts | Remastered mode does not run; a 3-file patch runs the remaster's data in classic mode at 640x480 RGB565 |
| 2 | CPU | go with cuts | 4-12 M host instructions a frame in quiet sets, 20-49 M in busy sets: estimate 15-45 fps and 2-9 fps |
| 3 | Memory | no-go as is, borderline after cuts | host heap 57-70 MB steady, 96-104 MB in the first office; about 21-22 MB is free on the badge |
| 4 | Code size | go with cuts | 2.58 MB (TinyGL at -Os) to 3.10 MB of the 4 MB plugin area, plus FreeType |
| 5 | Data on the card | go | 2.6 GB for one full copy, 1.3 GB with English speech only; all of it streams |
| 6 | Input | go | the backend must send real key down and key up for arrows and letters |
| 7 | Changes for a go | see the list | 9 changes; Escape from Monkey Island does not come along |

Biggest risk: memory. The estimate after all cuts is 20-25 MB against 21-22 MB
free. That estimate has 32-bit sizes that were not measured.

## What was measured and what is an estimate

Measured on the PC (x86-64, GCC 15, one core):

- that the game starts and plays in nine sets with the software renderer
  (screenshots),
- instructions for each frame (hardware counter, `perf_event_open`),
- the split by part (callgrind),
- heap (massif, heaptrack, `mallinfo2`),
- RV32 code size (the port's toolchain `riscv32-esp-elf` esp-15.2.0 and the
  port's flags, trial link with `--gc-sections`),
- file sizes and the read pattern (`strace`).

Estimates:

- every time and frame rate on the P4,
- every memory figure "on the badge",
- the Theora cutscene cost (ffmpeg's scalar decoder, not ScummVM's libtheora),
- everything about Escape from Monkey Island.

Conversion from host instructions to P4 time: **5.6 ms for each million
(central), 10 ms for each million (pessimistic)**. Source: the PicoDrive and
OpenTTD scouts (`~/Projects/tanmatsu-picodrive`, `~/Projects/tanmatsu-openttd/SCOUT.md`),
which took it from ports that were measured on the badge. No factor was measured
for this engine. Grim's hot code is float arithmetic (vertex transform, light)
and 32-bit pixel work with memory traffic in PSRAM. The factor comes from
integer code. The pessimistic figure is the safer one for this game.

## The owner's copy

`~/Downloads/gog_grim_fandango_remastered_2.3.0.7.sh` was unpacked with `unzip`
into `~/scout-data/grim-remastered/` (outside all repositories; the
installer was never executed). In `data/noarch/game/bin`:

| Files | Size | Contents | Used in classic mode |
|-------|------|----------|----------------------|
| `DATA000`-`DATA004.LAB`, `DATA006`, `DATA007` | 414 MB | the 1998 assets in the original formats (`.bm`, `.zbm`, `.mat`, `.3do`, `.key`, `.cos`, `.set`, Lua bytecode) | yes |
| `MOVIE00`-`MOVIE04.LAB` | 87 MB | only the 80 small in-scene videos (`.snm`) | yes |
| `VOX0000`-`VOX0004.LAB` | 1535 MB | speech in six languages (English 251 MB, 11,974 files; 237-289 MB for each other language) | yes |
| `YEAR0MUS`-`YEAR5MUS.LAB` | 552 MB | music (`.imc`) | yes |
| `MoviesHD/*.ogv` (48 files) | 1532 MB | all full-screen cutscenes: Theora 1920x1080, 29.97 fps, 2.5 Mbit/s, 54.5 minutes | no |
| `MATERIALS.lab`, `IMAGES.LAB` and patches | 1388 MB | HD textures, PNG overlays | no |
| `commentary.lab` | 123 MB | developer commentary | no |
| `FontsHD/*.ttf` | 0.5 MB | TrueType fonts; only 4 of the original `.laf` bitmap fonts are present | yes |

ScummVM detects it as "Grim Fandango (Remastered/Windows/English)"
(`engines/grim/detection_tables.h`: `VOX0001.LAB`, md5
`0ff872fb353707fbdb9579038d4cf31c`, 382,736,476 bytes, flag `ADGF_REMASTERED`).
It also needs `grim-patch.lab` from ScummVM's `dists/engine-data`.

The remaster has **no full-screen cutscene in the original SMUSH format**
(`intro.snm`, `logos.snm` and the others are absent). See "Cutscenes".

## 1. Does it run with TinyGL

Host build: `scout/configure-host.sh` (out of tree, `--opengl-mode=none`, only
`grim` and `monkey4`, no PNG, Theora, MPEG-2, Vorbis or MP3, as in the port),
run with `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy` and `--renderer=software`.

- **Remastered mode, unchanged engine: does not run.** It asks for a 1600x900
  renderer (`createRenderer(1600, 900)`), loads PNG overlays (segfault in
  `Grim::loadImage` without PNG) and plays the cutscenes as 1080p Theora.
  TinyGL has no overlay drawing. Not usable on the badge at any setting.
- **Classic path with a patch of three files: runs.** `scout/classic-path.patch`
  (16 changed lines in `grim.cpp`, `resource.cpp`, `remastered/overlay.cpp`)
  makes the renderer 640x480, does not open `images.lab`, makes overlays empty
  and scales the TrueType sizes by 480/1080. The log says
  `TinyGL front buffer pixel format: RGB565@2`. Screenshots show the office,
  the festival, the roof, the street, the casino, the docks, the lobby, the
  garage and the tube room with correct pictures.
- What does not work in this path: the full-screen cutscenes (no file), and the
  remaster's menus and dialogs. They use HD coordinates and overlays. Set `ha`
  raised a warning dialog that never closed in the harness. The original main
  menu and dialog code path must be restored for remaster data. This is port
  work that was not done here.
- Resolution: fixed at 640x480 by the engine. Depth: 16-bit RGB565 colour, a
  32-bit z-buffer (`uint`, 1.23 MB) and an 8-bit stencil buffer (0.31 MB).
  There is no setting for a lower resolution. The backgrounds are 640x480
  bitmaps that the TinyGL driver copies 1:1, and the z-bitmaps go 1:1 into the
  z-buffer. A lower resolution means a change in `gfx_tinygl.cpp`: scale
  bitmaps and z-bitmaps at load, scale blit positions, text and movie frames.
- The port never changes the ScummVM submodule. Every change below must be
  a patched copy that the port's build compiles in place of the original, as
  `scout/build-classic.sh` does on the host.

## 2. CPU

Harness: `scout/hook.cpp` wraps SDL's event, clock, audio and timer calls. The
clock is virtual (66 ms a frame, the game's own 15 fps), sound and timers run
from the main thread, so each run gives the same instruction counts. Sound
mixing and decoding are inside every figure. Dirty rectangles are on (the
default).

Million host instructions for each frame (`results/frames-640x480.txt`,
`results/frames-tour.txt`), and the P4 estimate:

| Scene | Median | p95 | P4 central | P4 pessimistic |
|-------|-------:|----:|-----------:|---------------:|
| Office `mo`, in-scene video on the tube | 6.0 (mean 13.8) | 26.4 | 34 ms, 30 fps (mean 13 fps) | 60 ms, 17 fps |
| Office `mo`, idle | 6.0 (mean 12.4) | 27.1 | 30 fps (mean 14 fps) | 17 fps |
| Lobby `lo`, packing room `pk`, `bw`, `bk` | 3.6-5.0 | 7-23 | 36-50 fps | 20-28 fps |
| `ga`, `ks`, `ce`, `hh`, `le`, `tu` | 7.0-11.9 | 10-21 | 15-25 fps | 8-14 fps |
| Festival `fe`, Manny turns | 28.8 | 31.3 | 161 ms, 6.2 fps | 288 ms, 3.5 fps |
| Street `st`, idle | 26.0 | 26.8 | 6.9 fps | 3.8 fps |
| Roof `rf`, idle | 34.1 | 34.8 | 5.2 fps | 2.9 fps |
| Casino `cn`, about 10 actors, 2143 faces | 38.5 | 40.2 | 216 ms, 4.6 fps | 385 ms, 2.6 fps |
| `lm` | 43.9 | 57.6 | 4.1 fps | 2.3 fps |
| Docks `dd` with the bees | 49.3 | 79.8 | 276 ms, 3.6 fps | 493 ms, 2.0 fps |
| Set change to `st`, 13 frames | sum 869, worst frame 426 | | 4.9 s | 8.7 s |
| New game start | about 1200 in two frames | | 6.7 s | 12 s |

Of the 18 sets in the tour, 10 have a median under 12 M and 8 are between 20
and 49 M. Set change and start times do not include the SD card.

Other modes: without dirty rectangles (`--no-dirtyrects`) a frame costs 42-46 M
in `mo`, `fe`, `rf`, `st`, 91 M in the casino and 89 M at the docks
(`results/frames-640x480-nodirtyrects.txt`). The game's dialog mode (dimmed
stored screen) cost 73 M for each frame.

Split by part, exclusive cost (callgrind, `results/cgsplit.txt`,
`results/cgsplit-detail.txt`), in M instructions for each frame:

| Part | Office idle (12.5) | Festival (29.0) | Casino (40.7) | Docks (54.1) |
|------|-------:|-------:|-------:|-------:|
| TinyGL rasteriser (spans, pixels) | 4.17 | 13.63 | 18.52 | 29.41 |
| TinyGL transform, clip, light, API | 3.34 | 3.91 | 9.44 | 10.47 |
| Blit and colour conversion (`Graphics::crossBlit`) | 1.33 | 5.15 | 4.05 | 3.41 |
| TinyGL dirty rectangles, draw-call queue | 0.65 | 1.02 | 1.81 | 1.78 |
| libc (memcpy, memset, malloc) | 0.75 | 1.07 | 1.78 | 2.05 |
| In-scene video and speech codecs (Blocky16, VIMA) | 0.46 | 0.49 | 0.48 | 0.49 |
| Sound mixer and rate conversion | 0.31 | 0.31 | 0.31 | 0.64 |
| Animation, models, costumes | 0.11 | 0.17 | 0.29 | 0.41 |
| Lua interpreter and opcodes | 0.14 | 0.22 | 0.21 | 0.14 |
| Lua garbage collector | 0.09 | 0.03 | 0.11 | 0.09 |

- The renderer is 70-85% of a busy frame. Lua, animation and sound together
  are under 1.5 M for each frame (under 10 ms on the P4).
- In the casino the rasteriser's cost is `putPixelTexture` 6.24 M,
  `fillTriangle` 6.21 M, the bilinear texel fetch 2.46 M and colour modulation
  1.85 M. The transform side costs 3400-4800 instructions for each face
  (`GfxTinyGL::drawModelFace`, immediate mode, one `tglBegin` for each face).
- Sound: the mixer callback costs 114-245 thousand instructions for 1024
  sample frames, iMuse 355-448 thousand for each call: about 12-20 M a second
  together, 7-11% of one P4 core at the central factor.
- In-scene SMUSH video (`mo_ts.snm`): 0.68 M for each decoded frame.
- One Lua garbage collection is 4.3 M (24-43 ms): a visible hitch, not a stall.
- A set change spends 40% in `crossBlit` and `colorToARGB`: the driver converts
  each bitmap two times at load.

Estimate at 320x240 with nearest texels: the pixel parts (rasteriser, blit,
dirty rectangles) fall to a quarter, the transform part stays. Casino about
22 M (8 fps central, 4.4 fps pessimistic), docks about 29 M (6 and 3.4 fps),
office mean about 8 M (21 and 12 fps). This was not measured.

The 1998 game drew at 15 fps at most, and an adventure stays playable at
6-8 fps. At 2-4 fps (busy sets, 640x480, pessimistic) the tank controls are
hard to use.

### Cutscenes

The remaster's full-screen cutscenes are 1080p Theora. The badge cannot decode
that (and the port builds without Theora). Three ways:

1. **Transcode on the PC** to small Theora files. Counted with ffmpeg's scalar
   decoder (`-cpuflags 0`, difference between an 8 s and a 4 s clip of
   `intro.ogv` at 15 fps): 640x360 costs 2.6 M for each frame, 400x224 costs
   1.1 M, Vorbis 22 kHz stereo 7 M a second. With colour conversion that is an
   estimated 20-40 ms for each frame on the P4 against a budget of 66 ms. The
   whole set of 48 files (54.5 minutes) would be about 96 MB at 640x360 or
   62 MB at 400x224. This needs libtheora and a Vorbis decoder in the port
   (size not measured) and a patch that maps the classic movie names to these
   files.
2. **The original 1998 CD release.** Its `MOVIE0x.LAB` files hold the
   cutscenes as SMUSH 640x480, which the engine decodes with no extra library.
   The owner would need the two original CDs (or their files: `DATA000`-`004`,
   `MOVIE00`-`04`, `VOX0000`-`0004`, `YEAR0MUS`-`YEAR4MUS.LAB`) and the patch
   `gfupd101.exe`. GOG sells only the remaster. The cost of a full-screen SMUSH
   frame was not measured (no file).
3. Play without cutscenes. The story is not understandable then. Not an option.

## 3. Memory

Budget on the badge (estimate from the port's notes): 28.4 MB of PSRAM free
when the app has started, minus the 4 MB plugin area, minus about 2.9 MB of
backend buffers for a 640x480 16-bit game: **about 21-22 MB for the engine.**

Host heap in use (64-bit, `results/heap-tour.txt`, `results/massif-split.txt`):

- Peak 95.6 MB (massif and heaptrack agree) in the first office, `mo`;
  97-104 MB while the office is on screen.
- 58-70 MB in most other sets, 80-85 MB on the roof and in the packing room.
- Across a set change the heap goes up by 2-20 MB while the new set loads and
  the old one is still held (for example 79.6 to 84.8 MB into `st`, then 74.3).

Composition (massif), in MB:

| Part | Office `mo` (95.6) | Lobby `lo` (57.2) | Casino `cn` (70.2) |
|------|------:|------:|------:|
| Bitmaps: z-bitmaps as RGBA32 and a copy (`createBitmap`) | 22.64 | 2.46 | 2.46 |
| Bitmaps: TinyGL blit images (converted copy, line lists) | 17.19 | 2.12 | 2.12 |
| Bitmaps: 16-bit pixels as loaded | 5.66 | 0.61 | 0.61 |
| TinyGL draw-call queues (2 x 5 MB, fixed) | 10.49 | 10.49 | 10.49 |
| LAB file tables (54,505 entries, about 190 bytes each) | 10.31 | 10.31 | 10.31 |
| Lua state and objects made by scripts | 8.83 | 8.72 | 8.90 |
| SDL surfaces (host only) | 6.17 | 6.17 | 6.17 |
| Textures: TinyGL texel buffers | 2.02 | 4.72 | 9.70 |
| Textures: material source data | 0.61 | 0.38 | 1.26 |
| Keyframe animations | 1.11 | 1.11 | 5.59 |
| Small allocations (under the massif threshold) | 3.35 | 2.78 | 3.30 |
| TinyGL colour, z and stencil buffers | 2.15 | 2.15 | 2.15 |
| Raw file cache | 0.82 | 0.83 | 2.54 |
| Costumes, actors, sets | 1.31 | 1.31 | 1.32 |
| Movies (SMUSH) | 0.69 | 1.44 | 1.44 |
| ScummVM core, fonts, other | 2.3 | 2.3 | 2.3 |

Sound holds under 0.2 MB: speech and music stream.

What the numbers say:

- The office holds 5.66 MB of 16-bit bitmap data (object states: 25 images)
  and the TinyGL driver turns that into 45.5 MB: each image is copied, then
  converted to 32-bit, then stored again as a blit image with line lists.
- The bilinear texel buffer stores 4 texels of 32 bits for each source texel:
  16 bytes for each 8-bit source texel.
- The draw-call queues are 2 x 5 MB by default; the engine does not pass a
  smaller size.
- The LAB tables keep a `Common::Path` and a shared pointer for each of the
  54,505 members of all archives. 43,979 of them are speech lines in six
  languages.
- The harness changes sets with a forced switch, so the exit scripts of the old
  set do not run. The casino column may hold textures and keyframes of earlier
  sets. It is an upper bound.

Estimate for the badge after the cuts of section 7 (not measured; Lua and
table sizes on 32-bit taken as 60% of the 64-bit size):

| Part | Lobby-like set | First office |
|------|------:|------:|
| Bitmaps, one 16-bit copy | 1.9 | 5.7 |
| Draw-call queues, 2 x 0.5 MB | 1.0 | 1.0 |
| LAB tables, one language, 32-bit | 2.0 | 2.0 |
| Lua and script objects | 5.5 | 5.5 |
| Texel buffers, nearest | 1.2 | 0.5 |
| TinyGL buffers | 2.15 | 2.15 |
| Small allocations, core, fonts | 4.0 | 4.0 |
| Keyframes, materials, cache, costumes, movies | 5.0 | 4.5 |
| **Total at 640x480** | **about 23** | **about 25** |
| **Total at 320x240** (bitmaps and buffers a quarter) | **about 20** | **about 20** |

Against 21-22 MB. There is no margin at 640x480 and almost none at 320x240.
The transient at a set change comes on top. This is the result that decides
the project, and it rests on estimates. A 32-bit host build (`-m32`) with the
bitmap and queue changes would measure it on the PC before any badge work.

## 4. Code size

Compiled with the port's toolchain and flags (`scout/rv32-size.sh`:
`-march=rv32imafc_zicsr_zifencei -mabi=ilp32f`, plugin objects at -O2), without
a change to the port:

| Part | Size |
|------|-----:|
| `grim` and `monkey4` engine objects (137 files) | text 798,491 at -O2 (648,015 at -Os), data 16,199, bss 23,681 |
| TinyGL (25 files) and what else the engine adds, all objects at -Os | text 1,955,741, of which `ztriangle.o` 1,636,035 and `zblit.o` 190,533 |
| The three rasteriser files at -O2 | `ztriangle.o` 2,019,086, `zblit.o` 310,957, `zline.o` 27,499 |
| **Trial link, engine + TinyGL at -Os, `--gc-sections`** | **2,584,296 bytes** |
| **Trial link, rasteriser files at -O2** | **3,104,514 bytes** |

- The plugin area is 4 MB (code, data and bss in one block). The largest
  plugin today is 641 KB.
- TinyGL cannot go into the app: the release app is 2848 KB of 3200 KB. It must
  be linked into the plugin, as FreeType is for Z-Vision.
- The remaster data needs TrueType fonts: FreeType adds an estimated
  0.4-0.5 MB (the port measured +499 KB when it tried it in the app). Total
  3.0-3.6 MB of 4 MB. It fits, with 0.4-1.0 MB left.
- `ztriangle.cpp` is 1.6-2.0 MB because every combination of rasteriser
  options is a template instance. The game uses a few of them. A trimmed copy
  would return more than 1 MB.
- Not measured: how much the app grows from the symbols the plugin needs
  (`math/`, the HMI audio effects, `detection.o` 16 KB). The app has about
  350 KB free.
- Theora and Vorbis for transcoded cutscenes are not in these figures.

## 5. Data on the card

| Set | Size |
|-----|-----:|
| Everything the classic path can open (DATA, MOVIE, VOX, MUS, CREDITS, table, fonts) | 2.59 GB |
| The same with English speech only (the VOX archives repacked on the PC) | about 1.31 GB |
| Not needed (HD materials, images, commentary, 1080p movies) | 3.04 GB |
| Transcoded cutscenes, if that way is chosen | 0.06-0.10 GB |

Read pattern (`strace` of a run through the office, the lobby and the casino):
34 MB read in total, 22 MB of it in the first seconds. The largest single read
is 610 KB (one 640x480 bitmap). Music reads in 4 KB steps, speech in steps up
to 270 KB. Each member opens its archive again (899 opens of `DATA000.LAB`);
on FAT that is cheap after the first open, but it is 900 `fopen` calls. Nothing
needs a whole archive in memory. The cost is the table of members (section 3).

## 6. Input

The game is keyboard-only with tank controls. The engine's keymap
(`engines/grim/grim.cpp`): arrows held to walk and turn, Shift to run,
E examine, U use, P pick up or put away, I inventory, period to skip a line,
Escape to skip a cutscene, Return, F1 for the menu, digits in some puzzles.

The badge has all these keys. The port's backend today moves the mouse pointer
with the arrows and sends letters as a key down and key up in the same poll.
For this engine it must send key down when the key goes down and key up when
it is released, for the arrows, Shift and the letters, and must not move the
pointer. The purple diamond can stay the ScummVM menu. No mouse is needed.

## 7. What must change for a go

In order of need:

1. **Classic path for remaster data** (the 3-file patch, plus the original
   menus and dialogs in place of the remaster's HD ones).
2. **Bitmap storage in the TinyGL driver:** keep one 16-bit copy, keep
   z-bitmaps 16-bit and widen them when they are copied into the z-buffer.
   Office: 45.5 MB to about 5.7 MB. Also removes most of the set-change cost.
3. **Draw-call queue size:** pass a small `drawCallMemorySize` (10.5 MB to
   about 1 MB; the real need must be measured in the busiest set).
4. **LAB tables:** a compact sorted table, and speech repacked to one language.
5. **Resolution 320x240, doubled to 640x480 on the panel** (the panel is 480
   high, so 2x fits exactly). Quarter of the pixel work and of the bitmap and
   buffer memory. Text at 320x240 will be coarse; drawing text at panel
   resolution on top is a further change.
6. **TinyGL options:** nearest texels (a quarter of the texel memory, about
   2.5 M less in a busy frame), dirty rectangles on (already the default; they
   halve most frames), no stencil buffer if shadows are turned off. TinyGL has
   no dither option to turn off. A 16-bit z-buffer is a change in TinyGL itself
   (`uint` is fixed) and saves only 0.6 MB at 640x480.
7. **Rasteriser files at -O2, the rest of TinyGL at -Os**, and a trimmed
   `ztriangle.cpp`.
8. **Cores:** the game loop, Lua and the renderer on one core; the sound mixer,
   iMuse and movie decode on the other (the port's mixer already runs apart).
   That moves only 1-2 M of a frame. A real gain needs the rasteriser on the
   second core (TinyGL queues its draw calls and draws them at the present, so
   the screen could be split in two halves). That is a redesign with no
   measurement behind it.
9. **Input:** real key down and key up (section 6). **Cutscenes:** one of the
   two ways in section 2.

Escape from Monkey Island: the `monkey4` sub-engine is in the same plugin and
is inside the code figures above. It does not come along. It needs Bink video
and MP3 (both off in the port), its backgrounds are textures in place of
bitmaps, its models are larger, and its data (two CDs) is not here. Nothing of
it was measured. Decide on it only after Grim runs.

## Questions for the owner

1. Is 6-8 fps in the busy sets (festival, casino, docks) at 320x240 good enough
   to go on, with 15 fps and more in the quiet rooms?
2. Cutscenes: transcode the remaster's films on the PC (needs Theora in the
   port), or do you have the original 1998 CDs?
3. One language of speech on the card (1.3 GB) or all six (2.6 GB)?
4. The next step that settles memory is a 32-bit host build with changes 2-4.
   It is PC work of about a day. Start it, or stop here?

## Files

- `scout/configure-host.sh`, `scout/build-hook.sh`, `scout/build-classic.sh`:
  the host build without OpenGL, with the harness and the classic-path patch.
- `scout/hook.cpp`: virtual clock, scripted keys and Lua, instruction counter,
  heap log, callgrind markers, screenshots.
- `scout/classic-path.patch`: the three engine files, against v2026.4.0.
- `scout/run.sh`, `scout/mkscript.py`, `scout/scenes.sh`: runs.
- `scout/framestats.py`, `scout/cgsplit.py`, `scout/heapstats.py`,
  `scout/massifsplit.py`, `scout/heapsplit.py`: results from the logs.
- `scout/rv32-size.sh`: RV32 sizes with the port's toolchain.
- `scout/lablist.py`: lists a LAB archive. `scout/icount.c`: instruction count
  of a command.
- `results/`: the tables behind this file.
- Game data and run output: `~/scout-data/` (not in any
  repository; 5.3 GB unpacked, safe to delete).
