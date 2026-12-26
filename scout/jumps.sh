#!/bin/sh
# jumps.sh <name> [VAR=1 ...]: one fresh game for each of the game's own developer jumps
# (jump_script("<code>") in _system.lua: it sets the puzzle state of a later point in the game and
# goes to the set). Prints for each code the highest heap during the jump and after it (MB, without
# SDL) and the draw-call memory. Shots in out/<name>/<code>.ppm.
O=${O:-$HOME/scout-data/grim-run/out}
name=$1; shift
CODES=${CODES:-gb pk tb mo tu tc mm sd gs cr le pb fe rf sg sm sp gh tp tr tf hk si dm sl mg ce lm hl ci dd ks he de wc mf ts me}
mkdir -p $O/$name
for c in $CODES; do
  { echo "45 mark office"; echo "100 lua PrintDebug = function(s) print(\"PD \" .. s) end start_script(jump_script, \"$c\")"
    echo "100 mark jump"; echo "400 mark idle"; echo "470 shot $O/$name/$c.ppm"; echo "470 mark end"; echo "480 quit"; } > $O/$name/$c.txt
  env EXTRA="--random-seed=7" GRIM_DIV=2 GRIM_NEAREST=1 GRIM_LEAN=1 GRIM_DCMEM=${DCMEM:-3072} GRIM_ONELANG=1 "$@" \
    BIN=${BIN:-$HOME/Projects/tanmatsu-grim/build-host32/scummvm-classic} timeout 300 $(dirname $0)/run.sh ${name}_$c $O/$name/$c.txt setarch -R >/dev/null 2>&1
  st=ok
  grep -aq "Invalid jump" $O/${name}_$c.out && st=invalid
  grep -aq "Allocator out of memory" $O/${name}_$c.out && st=dc-full
  grep -q "mark end" $O/${name}_$c.log || st="$st,stopped-early"
  python3 $(dirname $0)/heapstats.py $O/${name}_$c.log | awk -v c=$c -v st="$st" '$1=="jump"{j=$5; dj=$(NF-1)} $1=="idle"{i=$5; di=$(NF-1)} END{printf "%-3s jump %6.2f idle %6.2f MB  draw calls %5d KB  %s\n", c, j, i, (dj>di?dj:di), st}'
done
