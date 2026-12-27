# Changelog

## 0.1.0 (not released)

The first version.

- Grim Fandango with the files of Grim Fandango Remastered (GOG), on ScummVM
  2026.4.0 and its software renderer, at 320x240.
- Speech, music and sound effects.
- Cutscenes from films that `tools/films.sh` makes on a PC from the game's own
  files; the badge decodes their pictures in hardware.
- Walking as in the Remastered edition (Manny goes where the arrow points,
  and keeps his direction through a camera cut) or as in 1998 (tank); a USB
  gamepad and a USB mouse.
- A menu on the power button: four save slots with place and time, volume,
  text speed, voice and text, walking, picture, the keys, and Leave, which
  saves and offers to continue at the next start. F2 saves, F3 loads.
- Picture: nice shows the painted backgrounds at 640x480 behind the
  half-size figures.
- 640x480 films, when `tools/films.sh ... large` made them.
- An error shows the engine's own text and writes it to `/grim/error.txt`;
  an engine file of another build is named on the screen.
- English texts.
- `/grim/last.txt` tells what the app drew last: version, scene, pictures
  shown, free memory.
