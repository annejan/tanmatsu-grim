#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Make the cutscenes for the badge from your own copy of Grim Fandango Remastered.
#
#   tools/films.sh <game folder> <output folder> [small|large] [language]
#
# <game folder> is the one that holds MoviesHD/ (48 .ogv films, 1080p Theora).
# The output is one .avi for each film: copy them to /sd/grim/films/ on the card.
#   small (default): 320x240, the size the badge draws the game at; about 0.4 GB in all
#   large:           640x480; about 0.9 GB in all, and the port halves each picture again
# language: eng (default), spa, fre, ger, ita or por: the film's speech.
#
# The films' picture is 4:3 in the middle of a 16:9 frame, so the sides are cut off.
# Motion JPEG (baseline, 4:2:0, a multiple of 16 pixels each way: what the badge's
# hardware decoder takes) at 15 pictures a second, sound IMA ADPCM 22050 Hz mono.
# Needs ffmpeg. Nothing is changed in the game folder.
set -e
in=$1 out=$2 size=${3:-small} lang=${4:-eng}
[ -d "$in/MoviesHD" ] && [ -n "$out" ] || { sed -n '5,17p' "$0"; exit 2; }
case $size in
small) scale=320:240 q=5 ;;
large) scale=640:480 q=7 ;;
*) echo "size: small or large"; exit 2 ;;
esac
mkdir -p "$out"
for f in "$in"/MoviesHD/*.ogv; do
    name=$(basename "$f" .ogv | tr A-Z a-z)
    [ -s "$out/$name.avi" ] && continue
    # The number of the sound track in that language; the first one when the film has no such track.
    n=$(ffprobe -v error -select_streams a -show_entries stream_tags=language -of csv=p=0 "$f" | grep -n "^$lang" | head -1 | cut -d: -f1)
    amap="0:a:$(( ${n:-1} - 1 ))?"
    ffmpeg -v error -nostdin -y -i "$f" -map 0:v:0 -map "$amap" \
        -vf "crop=ih*4/3:ih,fps=15,scale=$scale:flags=lanczos" \
        -c:v mjpeg -pix_fmt yuvj420p -huffman default -q:v $q \
        -c:a adpcm_ima_wav -ar 22050 -ac 1 \
        -f avi "$out/$name.avi.part"
    mv "$out/$name.avi.part" "$out/$name.avi"
    echo "$name.avi"
done
