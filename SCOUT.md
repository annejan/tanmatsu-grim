# Grim Fandango on the Tanmatsu: scout

Date: 2026-12-26. Work on the PC only. Nothing ran on the badge. The ScummVM
port (`~/Projects/tanmatsu-scummvm`, ScummVM v2026.4.0) was read, not changed.

**Later rounds changed the result. The third round (at the end of this file)
measures the memory cuts in a 32-bit build: 24.2 MB against a limit of 25.2 MB,
a go for memory on the PC, with conditions. The verdict below is the first
round's.**

**Round 4 ran on the badge (2026-12-26, `NOTES.md`, "First badge test").
Two corrections to everything below:**

- **The rate from PC instructions to P4 time was wrong for this engine:
  12.2 ms for each million measured** (the casino: 21.07 M instructions, 256 ms
  a turn of the main loop on one core, debug build), not the 5.6 central or
  10 pessimistic that this file uses. PicoDrive measured 4.0 on the badge:
  integer code with its data in internal RAM. This engine is float code with
  double-precision calls in software (`sqrt` was 21% of the core), its data
  in PSRAM, and it waits (11% idle). Every frame rate below is too high by a
  factor of two.
- **Memory is better than estimated:** 27.07 MB of PSRAM is free for the
  engine (not 25.2), and the badge's heap used 19.15 MB where the 32-bit PC
  build counted 22.24 MB.
- The whole files for the card are 2.59 GB. The 1.3 GB "English only" figure
  counts files inside the archives; the archives hold all languages.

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

---

# Second round: 320x240 built and measured, two cores, 32-bit heap

Date: 2026-12-26, later the same night. PC only. Two tests, each with a stop
rule from the coordinator. Test A (speed) passed its rule. **Test B (memory)
failed its rule: the result is no-go.**

The game data was unpacked again (only the files the classic path opens,
2.6 GB, and `commentary.lab`: without it the remaster's scripts stop with
"Unable to find commentary definition").

## What was built

`scout/apply-cuts.py` changes copies of five more ScummVM files
(`engines/grim/gfx_tinygl.cpp`, `engines/grim/lab.cpp`,
`graphics/tinygl/zblit.cpp`, `graphics/tinygl/zdirtyrect.cpp`, and one line in
`grim.cpp`). `scout/classic-path.patch` is now the whole difference (617
lines). Each cut has a switch in the environment, so one binary gives before
and after:

| Switch | Cut |
|--------|-----|
| `GRIM_DIV=2` | Render at 320x240. Game coordinates stay 640x480. Backgrounds, object bitmaps and text are halved at load with a box filter (key colour kept), z-bitmaps and movie frames with one sample; blit positions are halved. |
| `GRIM_NEAREST=1` | Nearest texels in place of bilinear. |
| `GRIM_LEAN=1` | One 16-bit copy of each bitmap: opaque bitmaps as one surface in the frame buffer's format, keyed bitmaps as lines only, z-bitmaps 16-bit and widened through a table at the blit. The loader's copy is freed. |
| `GRIM_DCMEM=<KB>` | Size of each of the two TinyGL draw-call memories. |
| `GRIM_ONELANG=1` | The LAB table leaves out the five other speech languages (as a repacked card would). The compact LAB table itself (12 bytes and a name for each member) is always on. |
| `GRIM_CLIP=l,t,r,b` | Rasterise only this part of the screen (for the two-core count). |

The pictures of the lean build are the same, byte for byte, as those of the
plain 320x240 build in four of six scenes; in the other two 1% of the bytes
differ (actors in another animation phase).

## Test A: speed at 320x240

Median M host instructions for each frame (`results/frames-320x240.txt`).
Frames a second at the central factor (5.6 ms for each million) in brackets.

| Scene | 640x480 | 320x240 | 320x240 nearest | nothing rasterised | slower screen half | raster on core 1 |
|-------|--------:|--------:|----------------:|-------------------:|-------------------:|-----------------:|
| Office, idle (mean) | 6.0 (12.4) | 6.0 (8.2) | 6.0 (8.1) | 6.0 | 6.0 | 6.0 (30) |
| Festival, turning | 28.9 | 14.8 | 14.4 (12.4) | 7.9 | 12.5 (14.3) | 8.0 (22) |
| Roof | 34.2 | 17.9 | 17.9 (10.0) | 11.7 | 15.5 (11.5) | 11.7 (15.2) |
| Street | 25.4 | 19.0 | 19.0 (9.4) | 15.5 | 18.0 (9.9) | 15.5 (11.5) |
| **Casino, turning** | 39.7 | 23.7 | **23.2 (7.7)** | 15.2 | **19.9 (9.0)** | **15.2 (11.7)** |
| **Docks with bees** | 44.1 | 29.8 | **27.0 (6.6)** | 16.2 | **25.9 (6.9)** | **16.4 (10.9)** |

- The first estimate (casino about 22 M, docks about 29 M) was right.
- Nearest texels give little: 2% in the casino, 10% at the docks.
- "Nothing rasterised" is the part that cannot leave the first core as the code
  is: game logic, animation, and TinyGL's vertex work at the time of the call.
  It is 15-16 M in the busy sets. Callgrind (`results/cgsplit-320-noraster.txt`):
  TinyGL transform, light and its call list 9.2-9.4 M, draw-call queue and dirty
  rectangles 1.4-1.6 M, malloc and memcpy 1.5 M, matrix maths 0.7-0.9 M, sound
  and speech decode 1.0 M, Lua 0.2 M.
- **Two screen halves, each core one half** (the idea in the task): counted by
  running with the raster limited to the top, bottom, left or right half. The
  slower half decides. It helps the casino (9.0 fps) and not the docks (6.9 fps
  left and right, 6.6 top and bottom): the actors are all in one half.
- **Raster on the second core while the first core makes the next frame:**
  frame time is the larger of the two parts. Casino 15.2 M (11.7 fps), docks
  16.4 M (10.9 fps). TinyGL already keeps two draw-call memories, but textures,
  blit images and screen reads are shared between the cores then. This is a
  change in TinyGL's present path with locking, not a free result.
- At the pessimistic factor (10 ms for each million): casino 4.3 fps on one
  core, 6.6 with the raster on core 1; docks 3.7 and 6.1.
- Set change to the street at 320x240: 13 frames, 555 M, worst frame 270 M
  (640x480: 869 M and 426 M). With the lean bitmaps: 462 M and 206 M.

**Stop rule A** (casino and docks under 8 fps at the central factor with two
cores): not met with the raster on the second core (11.7 and 10.9 fps). Met for
the docks with the simple split in two halves (6.9 fps). Test B was done.

## Test B: memory, 32-bit build with the cuts

The 32-bit libraries were there (`g++ -m32`, `/usr/lib/libSDL2-2.0.so.0`,
`libfreetype.so.6`, `libz.so.1`); nothing was installed. Build in
`build-host32/`. Valgrind has no 32-bit tools on this host, so the harness now
counts the heap itself: its own `malloc`, `free`, `calloc`, `realloc` and
`memalign` add the usable size of each block plus one `size_t`, and log the
value now and the highest value since the last log line.

All cuts on: 320x240, nearest texels, lean bitmaps, compact LAB table, one
speech language, draw-call memory 2 x 3072 KB (`results/heap-cuts.txt`):

| Scene | 32-bit, steady | 32-bit, highest | 64-bit, steady |
|-------|---------------:|----------------:|---------------:|
| First office | 28.0-30.6 MB | **32.5 MB** | 31.8-35.0 MB |
| Roof | 29.0 MB | 31.7 MB (while it loads) | 33.5 MB |
| Casino | 35.6 MB | **38.3 MB** (while it loads) | 39.7 MB |
| Street | 30.5 MB | 33.9 MB (while it loads) | 34.5 MB |
| Docks | 32.3 MB | 33.7 MB | 36.7 MB |
| Festival | 28.7 MB | 31.1 MB | 32.6 MB |
| Lobby (the smallest) | 26.4 MB | 28.2 MB | 30.1 MB |

About 1.6 MB of each figure is SDL's surfaces, which the badge does not have.
The casino and later rows are upper bounds (the forced set switch does not run
the old set's exit script). The office and the lobby are not.

**Stop rule B** (over 21 MB peak in any scene after the cuts): met in every
scene. The smallest is 24.8 MB without SDL's share; the first room of the game
is 26.4-30.9 MB. **No-go.**

Where it stays (massif on the 64-bit build with the same cuts,
`results/massif-lean-64.txt`; roof, 31.2 MB):

| Part | MB |
|------|---:|
| Lua state and objects made by scripts | 8.9 |
| TinyGL draw-call memory, 2 x 3072 KB | 6.3 |
| Small allocations | 1.9 |
| Keyframe animations (5.6 in the casino) | 1.7 |
| Bitmaps, all copies | 1.8 |
| SDL surfaces (host only) | 1.6 |
| SMUSH decoder buffers | 1.5 |
| Costumes, actors, sets | 1.3 |
| Texel buffers (2.4-3.1 in the casino) | 1.2 |
| ScummVM core, fonts | 1.7 |
| LAB tables (was 10.3) | 0.9 |
| Raw file cache (2.6 in the casino) | 0.9 |
| TinyGL colour, z and stencil buffers (was 2.15) | 0.5 |

- The bitmap cut did what it should: the office's 45.5 MB became under 2 MB.
- The first report's estimate was wrong in two places. The draw-call memory
  cannot go to 2 x 0.5 MB: the festival needs between 2048 and 3072 KB in each
  of the two (TinyGL keeps every vertex of the frame, about 150 bytes each,
  and the frame before it). And the Lua state does not shrink to 60%: the
  32-bit build is only 3.5-4 MB smaller than the 64-bit build in total.
- What is left is the game itself: all scripts of all sets are loaded at the
  start. The 1998 box asked for 32 MB of RAM.
- A further 4-5 MB could come from one draw-call memory (dirty rectangles off,
  which doubles the frame cost), smaller SMUSH buffers and bitmap fonts. That
  brings the office to about 22-26 MB: still not under 21 MB, and with no room
  for a set change.

## The picture at 320x240

Before and after, for the owner (PNG, not in git):

- `~/scout-data/grim-shots/office-640x480.png`, `office-320x240.png`, `office-320x240-doubled.png`
- `~/scout-data/grim-shots/casino-640x480.png`, `casino-320x240.png`, `casino-320x240-doubled.png`
- `~/scout-data/grim-shots/docks-640x480.png`, `docks-320x240.png`, `docks-320x240-doubled.png`
- `~/scout-data/grim-shots/street-640x480.png`, `street-320x240.png`, `street-320x240-doubled.png`

`-doubled` is the 320x240 frame with each pixel doubled, as the panel would
show it. My view: the scenes stay readable and the actors keep their shape;
the fine detail of the backgrounds (the casino mural, the tiles) is gone. No
screenshot has a line of text in it: text at half size was built but not
judged.

## Verdict of the second round

- Speed: 6.6-7.7 fps in the two busiest sets on one core at 320x240, about
  11 fps if the rasteriser moves to the second core, 30 fps in quiet rooms
  (central factor; 4-6.6 fps pessimistic). Enough for an adventure, with work.
- Memory: 26-38 MB against about 21 MB, measured on a 32-bit build with every
  cut of the first report in place. **No-go on this badge.** It would fit a
  board with 64 MB of PSRAM.
- No estimate of the work is given, because the result is not a go.

# Third round: the cuts built and measured (2026-12-26)

After the second no-go the owner asked for more options. Two read-only studies
(`studies/`) found more memory on paper. This round builds those cuts in the
32-bit PC build and measures them. Nothing ran on the badge.

## Verdict of the third round

**Memory: go, measured on the PC.** With the six cuts and packed draw calls
the highest heap in 20 set visits, 10 later points of the game and a save and
restore is 24.2 MB, against a limit of 25.2 MB. With one more cut (the subtitle
table as an index, built and measured too) it is 22.7 MB. The no-go of the
second round was a memory no-go; that reason is gone.

Three things keep it from a plain go:

- Saving must be written in pieces. As the engine is, a save in the casino
  takes 4.4 MB more for a moment (27.1 MB). The cut is built here and measured:
  0.3 MB more for a save, 1.2 MB more for a restore.
- The limit itself comes from one old reading on the badge (30.6 MB of PSRAM
  free, 2026-12-07). The first thing to do on the badge is to read it again.
- Speed did not change: 6.5 fps at the docks and 8.5 fps in the casino on one
  core (central factor). The rasteriser on the second core, or the small
  renderer, is still needed for the busy sets.

## Which room figure is right

The two studies disagree on the room for the engine.

- 25.2-26.4 MB (`studies/trimming.json`): starts from ScummVM's own badge
  reading, 30.6 MB of PSRAM free at the end of a Beneath a Steel Sky game
  (`tanmatsu-scummvm/NOTES.md:95-98`), and takes off the 4.19 MB plugin area,
  0.14 MB for larger buffers, 0.2-0.35 MB of later costs and a reserve of
  0.5-0.9 MB for fragmentation.
- 23.5-24.5 MB (`studies/routes.json`): my own 21-22 MB of the second round
  plus 2.5 MB for a plugin area of 1.5 MB.

The first is right. The second inherits my wrong start value: 28.4 MB was a
Duke3D reading, and I took off 2.9 MB of 640x480 buffers that a 320x240 build
does not have. Its 2.5 MB is also not available in this design: a 1.5 MB
plugin area holds the engine only when TinyGL (1.65 MB of code) is gone.
Corrected in the same way, the second figure would be about 27.8 MB with the
small renderer, not 23.5. Both rest on one rounded reading of a build that is
19 days old. This report uses 25.2 MB as the limit and also shows 23.5 MB.

## What was built

All switches are environment variables of the patched build
(`scout/classic-path.patch`, made by `scout/apply-cuts.py` and
`apply-cuts3.py` to `apply-cuts6.py`). The second round's switches stay on in
every run: `GRIM_DIV=2 GRIM_NEAREST=1 GRIM_LEAN=1 GRIM_ONELANG=1`.

Step 1, six cuts:

| Switch | What it does |
|---|---|
| `GRIM_FREEMOVIE` | Frees the decoder and both pictures of a movie that has ended, and stops a movie that still plays at a set change. |
| `GRIM_FLUSH` | Empties TinyGL's two draw-call lists and its texture leftovers before and after a set change. |
| `GRIM_NOCACHE` | Does not keep a copy of each file that was read (fonts stay). |
| `GRIM_ONEBM` | Halves each image of a bitmap as soon as it is unpacked, not all of them at the end. |
| `GRIM_KEYPACK` | Keeps keyframes packed: a channel that never changes is stored once. The arithmetic is the same. |
| `GRIM_TEX8` | Keeps textures as 8-bit indices with their palette, not as 32-bit texels. |

Step 2, `GRIM_DCPACK`: a draw call keeps a pointer to its state, and calls
with the same state share one block (372 bytes each before). A vertex that is
inside the screen keeps 28 bytes (the integer screen point, which is all the
rasteriser reads) in place of 156. A call with clipped vertices keeps 68 bytes
a vertex (what the clipper reads as well). Both lists stay. The two draw-call
memories are 640 KB each (`GRIM_DCMEM=640`) in place of 3,072 KB.

Two more, outside the plan:

- `GRIM_SUBTAB`: the subtitle table (9,632 lines, 1.7 MB as a string map) is
  an index of 16 bytes a line; a lookup reads the text from the file.
- `GRIM_SAVESTREAM`: a save game is written and read through a 64 KB window,
  not one whole section in memory. The file is not compressed (3.7 MB in place
  of 0.9 MB); the layout is the same.

The Lua tables were not touched.

## How it was measured

- 32-bit build (`build-host32/`), one core. The heap is counted by the
  harness's own `malloc` (usable size plus one word a block), without the
  blocks that SDL itself asks for. MB is 10^6 bytes.
- Tour (`scout/tour3.sh`): a new game, then 19 sets by a forced set change
  (the exit scripts run), 280 frames in each, then the office again and the
  casino again. "Load" is the highest heap while the set loads, "after" the
  highest until the next set change.
- Later points of the game (`scout/jumps.sh`): the game has a developer jump
  (`jump_script("<code>")` in `_system.lua`) that sets the puzzle state of a
  later point and goes there. Ten codes work from a new game: `gb tc sd cr gh
  tp tf dm mf ts`, with the right costumes (the sailor suit, the last year).
  Each is one run. A save game made by play was not available, and a save made
  by script holds no more than these states.
- The harness now gives the same frames in two runs. It did not before: SDL
  asks udev and D-Bus at start, the answers differ in length, the heap
  addresses move, and Lua 3.1 orders its tables by address. Fixed with
  `--joystick=-1`, both buses unreachable and a fixed `rand()` (`scout/run.sh`,
  `scout/hook.cpp`).

## Memory: measured peaks

MB, 32-bit, without SDL. Full tables: `results/heap-round3.txt`.

| Set | Before, load / after | Step 1, load / after | Step 2, load / after | With subtitle index |
|---|---:|---:|---:|---:|
| office (start) | 28.25 | 26.74 | 21.76 | 20.19 |
| roof (rf) | 31.87 / 29.00 | 25.93 / 25.17 | 20.95 / 20.20 | 19.39 / 18.63 |
| casino (cn) | 38.16 / 35.64 | 28.79 / 27.90 | 23.81 / 22.95 | 22.24 / 21.39 |
| street (st) | 35.53 / 30.68 | 27.85 / 25.30 | 22.90 / 20.33 | 21.34 / 18.77 |
| docks (dd) | 33.57 / 32.54 | 27.97 / 27.32 | 22.99 / 22.34 | 21.43 / 20.75 |
| festival (fe) | 32.26 / 28.77 | 27.07 / 24.57 | 22.17 / 19.60 | 20.59 / 18.03 |
| lo | 28.64 / 27.50 | 24.44 / 23.92 | 19.46 / 18.95 | 17.90 / 17.38 |
| pk | 29.50 / 29.07 | 25.25 / 24.34 | 20.27 / 19.36 | 18.70 / 17.79 |
| ga | 30.40 / 29.23 | 25.38 / 24.53 | 20.40 / 19.56 | 18.84 / 17.99 |
| tu | 29.12 / 28.07 | 24.42 / 23.45 | 19.44 / 18.47 | 17.88 / 16.91 |
| le | 30.52 / 28.97 | 24.74 / 23.95 | 19.77 / 18.95 | 18.20 / 17.41 |
| hq | 31.90 / 32.11 | 25.69 / 25.87 | 20.71 / 20.89 | 19.09 / 19.33 |
| bk | 31.85 / 29.25 | 25.10 / 24.01 | 20.12 / 19.03 | 18.56 / 17.47 |
| ce | 30.49 / 29.25 | 24.88 / 24.01 | 19.90 / 19.03 | 18.34 / 17.47 |
| hh | 30.97 / 29.94 | 25.18 / 24.36 | 20.20 / 19.38 | 18.64 / 17.82 |
| ks | 30.77 / 29.70 | 24.92 / 24.02 | 19.94 / 19.04 | 18.38 / 17.48 |
| bw | 31.22 / 29.87 | 25.22 / 24.19 | 20.24 / 19.21 | 18.67 / 17.65 |
| lm | 32.10 / 31.22 | 25.49 / 24.82 | 20.52 / 19.85 | 18.95 / 18.28 |
| office again | 36.43 / 30.86 | 26.38 / 25.33 | 21.40 / 20.35 | 19.84 / 18.79 |
| casino again | 39.25 / 36.93 | 29.19 / 28.51 | 24.21 / 23.48 | 22.65 / 21.89 |
| **highest** | **39.25** | **29.19** | **24.21** | **22.65** |

The casino is reached here by a normal set change, twice. The second visit is
the highest point of every run.

Later points of the game, highest heap of the run (jump and after):

| Jump | Before | Step 1 | Step 2 | With subtitle index |
|---|---:|---:|---:|---:|
| gb | 30.94 | 25.35 | 20.37 | 18.81 |
| tc | 30.22 | 24.95 | 19.97 | 18.40 |
| sd | 29.42 | 24.95 | 19.97 | 18.40 |
| cr | 30.72 | 24.95 | 19.97 | 18.40 |
| gh | 32.80 | 25.70 | 20.72 | 19.16 |
| tp | 33.00 | 25.82 | 20.85 | 19.28 |
| tf | 35.12 | 26.43 | 21.45 | 19.88 |
| dm | 32.67 | 25.66 | 20.68 | 19.11 |
| mf | 33.44 | 26.17 | 21.19 | 19.63 |
| ts | 35.97 | 27.81 | 22.83 | 21.27 |

The stop rules of the round:

- Step 1: every peak at most 29.4 MB. Measured 29.19 MB: on to step 2. The
  Lua-table cut was not needed and was not made.
- Step 2: 25.2 MB for a go. Measured 24.21 MB: 0.99 MB under in the worst
  place (the second casino load), 2.2 MB or more under in every other set.
- Against 23.5 MB: both casino loads are over (23.81 and 24.21 MB, by 0.31 and
  0.71 MB). The casino after the load (22.95 and 23.48 MB) and every other set
  and jump are under. With the subtitle index everything is under: the highest
  is 22.65 MB, 0.85 MB under 23.5 and 2.55 MB under 25.2.

With 768 KB draw-call memories every figure of step 2 is 0.26 MB higher
(highest 24.47 MB).

### Draw-call memory

The most that one frame needs of one memory, KB:

| Set | Not packed | Packed |
|---|---:|---:|
| street | 2,493 | 515 |
| docks | 2,268 | 464 |
| hq | 2,254 | 562 |
| casino | 2,034 | 355 |
| ce | 1,750 | 483 |
| roof | 1,585 | 272 |
| ts (jump) | 1,606 | 436 |
| office | 863 | 147 |

The tour runs without an "Allocator out of memory" at 576 KB; 640 KB leaves
14 % over the worst frame found (562 KB). A set that was not visited can need
more, and today a full memory is a fatal error: the port must draw the list
early when the memory is full, not stop.

### What each cut gave

One cut at a time on top of "before" (`results/heap-round3.txt`):

| Cut | Estimate of the study | Measured |
|---|---|---|
| Free finished movies | 1.7 | 1.76 in the three sets after the office (roof, casino, street), 0 later: the engine frees the movie itself when the next one plays. 0 at the highest peak. |
| Flush TinyGL at a set change | 1.2-2.2 | 1.0-2.3 while a set loads (2.33 at the highest peak), 0 after the load. |
| No raw file cache | 0.7-3.1 | 0.7 at the start, growing to 4.7 by the end of the tour: the cache grows with every set. The largest single gain. |
| Bitmaps one at a time | 2.3-2.5 (roof), 5 (office) | 0.24 at the roof load, 3.25 at the return to the office, 0 elsewhere. |
| Packed keyframes | 2.4-3.4 (casino) | 1.86 in the casino, 0.3-1.0 elsewhere. Less than the estimate. |
| 8-bit textures | 0.18-1.82 | 0.17-1.98 (1.22 at the highest peak). |
| Packed draw calls | 4.2-5.7 | 4.98 with 640 KB memories, 4.72 with 768 KB. |
| All six | casino about 27.3, office again about 26.5 | casino 28.5 after the load (29.2 while it loads), office again 25.3 (26.4). |
| Subtitle index | 1.05-1.6 | 1.56 |

### Save and restore

In the casino, step 2 build (`results/heap-round3.txt`):

| | Before the save | Highest in the save | Highest in the restore |
|---|---:|---:|---:|
| Engine as it is | 22.89 | 27.08 | 26.72 |
| In pieces (`GRIM_SAVESTREAM`) | 22.89 | 23.13 | 23.99 |
| In pieces, with subtitle index | 21.33 | 21.56 | 22.43 |

Without the cut a save is over 25.2 MB in the casino and at the docks. The
picture after a restore is right (looked at). A side effect found on the way:
the lean-bitmap switch of the second round freed the pixels of the save-game
screenshot and the save crashed; fixed in `apply-cuts6.py`.

## Pictures

28 scenes were compared with the build before the cuts, byte for byte
(`scout/cmpshots.py`, `results/pictures-round3.txt`): one screenshot in each
of the 18 sets of the tour and one after each of the 10 jumps.

- The same run twice: 18 of 18 the same.
- All cuts (step 2, also with the subtitle index): 12 of 18 sets and 10 of 10
  jumps the same, byte for byte.
- Six sets differ: casino, docks, festival, hq, le, street, in 0.04-1.4 % of
  the pixels. I looked at all six (before, after, difference): in each it is
  one or two moving figures in another phase of their idle animation (two
  players in the casino, the clown at the festival, pigeons). Background,
  textures and the other figures are the same.
- The cause is not a cut. A control run with no cut and only larger draw-call
  memories (which moves the heap) differs in the same six sets by the same
  amount, and so does every single cut, also the three that touch no pixel
  (no file cache, flush, bitmaps one at a time). These sets have idle scripts
  whose order follows Lua's table order, and that follows heap addresses.
- The subtitle index was checked inside the game: all 9,632 entries of the
  map looked up through the index, 0 differ. No screenshot has text in it.

Sheets for the owner (not in git): `~/scout-data/grim-shots/round3-*.png`.

## Speed

Instructions a frame on the PC (64-bit build, 320x240, median of 60 frames,
millions; `results/frames-round3.txt`):

| Scene | Before | Step 1 | Step 2 | fps on the P4, central / pessimistic |
|---|---:|---:|---:|---|
| Office | 6.15 | 6.15 | 5.91 | 30 / 17 |
| Festival, turning | 14.21 | 15.03 | 14.11 | 12.7 / 7.1 |
| Roof | 18.46 | 20.39 | 19.08 | 9.4 / 5.2 |
| Street | 18.86 | 19.72 | 18.57 | 9.6 / 5.4 |
| Casino, turning | 23.61 | 24.24 | 21.07 | 8.5 / 4.7 |
| Docks | 29.28 | 31.45 | 27.40 | 6.5 / 3.6 |

The six cuts cost 3-10 % (palette lookups, packed keyframes); packed draw
calls give that back and a little more. The factor is the one of the earlier
rounds (5.6 ms a million instructions central, 10 ms pessimistic, from the
PicoDrive and OpenTTD scouts) and is not measured for this engine.

## The three routes that were left out

- Small renderer in place of TinyGL: not needed for memory. Still wanted for
  speed: the docks are at 6.5 fps on one core, and the second round measured
  about 11 fps with the rasteriser on the second core. One of the two is
  needed for the busy sets.
- Engine code mapped from flash: not needed. The plugin is 2.6-3.1 MB, with
  FreeType 3.0-3.6 MB, of the 4.19 MB area.
- Script paging: not needed. All 124 set scripts are in memory from the start
  and the figures above include them.

## Not measured

- The free PSRAM on the badge today, and the heap on the badge's allocator
  with these cuts (the study measured a reserve of 0.5-0.9 MB with the second
  round's build; it is inside the 25.2 MB).
- A long game. The casino after its load is 0.53 MB higher on the second
  visit, 17 sets later (22.95 and 23.48 MB): about 0.03 MB a set visited. If
  that goes on for all of about 100 sets it is 2.5 MB or more, which the step 2
  build does not have (0.99 MB) and the build with the subtitle index only
  just has (2.55 MB). What grows was not found.
- Sets outside the 19 of the tour and the 10 jumps, and their draw-call need.
- Time for a frame on the P4, and the two-core split.
- Movies at 640x480 inside a scene, text on screen at half size, sound.
- The Lua-table cut (0.35-1.05 MB on paper) was not built: a reserve.

## Files of the third round

- `scout/apply-cuts3.py` (six cuts), `apply-cuts4.py` (packed draw calls),
  `apply-cuts5.py` (subtitle index), `apply-cuts6.py` (save in pieces);
  `scout/classic-path.patch` is the result of all of them.
- `scout/tour3.sh`, `jumps.sh`, `batch3.sh`, `batch3b.sh`, `frames3.sh`: the runs.
- `scout/peaks.py`, `gains.py`, `heapstats.py`, `cmpshots.py`: the tables.
- `scout/hook.cpp`: heap without SDL, draw-call memory a frame, fixed
  `rand()`, `save` and `load` commands, an allocation trace (`GRIM_MTRACE`)
  and a frame hash (`GRIM_FBHASH`) that found the udev and D-Bus cause.
- `results/heap-round3.txt`, `pictures-round3.txt`, `frames-round3.txt`.
- `studies/`: the two studies and a summary.

What can be deleted (nothing was deleted):

- `~/scout-data/grim-remastered/` (2.7 GB, unpacked game data)
- `~/scout-data/grim-run/` (links, logs, screenshots of every run, two save games, callgrind and massif output)
- `~/Projects/tanmatsu-grim/build-host/`, `build-host32/`, `build-rv32/` (not in git)
- `~/.local/share/scummvm/`: made by ScummVM itself on its first
  run of this scout (02:38). It holds only `saves/grim.008` and `saves/grim.009`,
  20 bytes each, from a save test of the third round that used the default save
  folder by mistake. Later runs save in `~/scout-data/grim-run/saves/`.
- Keep `~/scout-data/grim-shots/` until the owner has seen it.
