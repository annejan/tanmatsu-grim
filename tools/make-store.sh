#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The app repository's entry for Grim Fandango, from one build's pair:
#   tools/make-store.sh <grim-tanmatsu.bin> <grim-tanmatsu.plg> <store folder>
# makes <store folder>/com.annejan.grim with grim.bin, engines/grim.plg, the
# metadata, the icons and the licence. App and plugin must be of one build:
# the app loads no other plugin.
set -e
[ $# = 3 ] || { sed -n '4,9p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
out=$3/com.annejan.grim
rm -rf "$out"
mkdir -p "$out/engines"
cp "$1" "$out/grim.bin"
cp "$2" "$out/engines/grim.plg"
cp "$here/metadata/metadata.json" "$here/metadata/icon16.png" "$here/metadata/icon32.png" "$here/metadata/icon64.png" "$out/"
cp "$here/LICENSE" "$out/LICENSE"
# A release must not hold the debugging aids.
if grep -q -a "GRIMTEST start" "$out/engines/grim.plg"; then
    echo "the plugin is a debug build" >&2
    exit 1
fi
ls -l "$out" "$out/engines"
sha256sum "$out/grim.bin" "$out/engines/grim.plg"
