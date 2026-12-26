#!/usr/bin/env python3
"""Write a harness script: skip the intro, then for each set: switch to it, idle, walk.
usage: mkscript.py <outdir> set [set ...]   (prints the script)"""
import sys
import os
WALK = os.environ.get("WALK", "1") == "1"
out = sys.argv[1]; sets = sys.argv[2:]
UP = 0x40000052; LEFT = 0x40000050
# no Escape: with nothing to skip it opens the game menu, which pauses the game
f = 300
for s in sets:
    print(f'{f} lua start_script(function() {s}:switch_to_set() manny:put_in_set({s}) manny:setpos(0,0,0) end)')
    print(f'{f} mark load_{s}')
    print(f'{f+60} mark idle_{s}')
    print(f'{f+150} shot {out}/set_{s}.ppm')
    print(f'{f+160} mark walk_{s}')
    if WALK: print(f"{f+160} key {UP} down")
    print(f'{f+165} key {LEFT} down')
    print(f'{f+250} key {LEFT} up')
    print(f'{f+255} shot {out}/walk_{s}.ppm')
    if WALK: print(f"{f+260} key {UP} up")
    print(f'{f+260} mark end_{s}')
    f += 280
print(f'{f} mark end')
print(f'{f} quit')
