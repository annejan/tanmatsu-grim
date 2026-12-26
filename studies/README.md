# Two read-only studies after the no-go (2026-12-26)

`trimming.json` and `routes.json` are the full results (copied from `/tmp`, which is lost at a
reboot). Nothing in them was built. This is the short form.

## trimming.json: what can still be cut, and the room on the badge

Verdict of the study: on paper it fits in every scene, with about 5 MB to spare in the worst case.

- Room for the engine: 25.2-26.4 MB, counted from ScummVM's own badge figure (30.6 MB PSRAM free
  at the end of a Beneath a Steel Sky game, `tanmatsu-scummvm/NOTES.md:95-98`), minus the 4.19 MB
  plugin area, 0.14 MB larger buffers, 0.2-0.35 MB of later costs and a fragmentation reserve.
  The scout's 21-22 MB started from 28.4 MB, which is a Duke3D figure, and from 2.9 MB of
  640x480 buffers.
- Corrections to the scout: the casino peak is not inflated by a skipped exit script (the exit
  scripts ran); the "office 32.5 MB" is the load of the roof; the street, not the festival, needs
  the most draw-call memory (2,578 KB in one frame).
- Cuts, low-high MB: pack the draw calls 4.2-5.7; packed keyframes 2.4-3.4 (casino); no raw file
  cache 0.7-3.1; stop the looping movie at a set change 1.7; flush TinyGL at a set change 1.2-2.2;
  unpack bitmaps one image at a time 2.3-2.5 (roof load; 5 MB in the office tube scene); 8-bit
  texel buffers 0.18-1.82; subtitle table on the card 1.05-1.6; Lua tables sized to fit 0.35-1.05;
  shadow arrays on demand 0.42; bitmap fonts 0.45-0.75; SMUSH without two copies 0.23-0.46.
- Expected after six cuts (no draw-call or Lua work): casino about 27.3 MB, return to the office
  about 26.5 MB, without SDL.
- Open: only 8 sets from a new game; 640x480 in-scene movies need about 1.7 MB more; no late save.

## routes.json: other routes

Verdict of the study: no single route is enough.

Ranked: compact keyframes; a small Grim-only renderer in place of TinyGL (office 6.0-6.4 MB,
casino 7.5-7.9 MB, counted; a prototype replays six captured frames at 7.3-8.7 M PC instructions
for a casino frame); a 1.5 MB plugin area (2.6 MB, only without TinyGL); right-sized Lua tables;
save games written in pieces (removes a 4 MB peak at each save); engine code mapped from flash;
assets on demand; Lua functions in flash; a prebuilt Lua image.

Its room figure, 23.5-24.5 MB, is the scout's 21-22 MB plus 2.5 MB for the smaller plugin area.
It inherits the scout's wrong start value.

Refuted there:

- MMU demand paging: 64 KB pages; the casino touches 23 MB in 150 frames.
- Compressed RAM: needs the same paging.
- Flash as run-time swap: writes stall both cores, 4 MB takes 15-60 s.
- One app image over 3200K: does not start.
- `/int` or `ota_1` as extra space: destroys owner files or launcher updates.
- ESP-IDF's run-from-PSRAM option: moves code into PSRAM.
- Old ResidualVM: no remaster support, larger textures.
- Other small-machine ports: none found.
- Emulating or recompiling the original: too slow, too big, no original program in the data.
- Stripped scripts or one language: no memory gain.
- Lua split by year: unproven.
