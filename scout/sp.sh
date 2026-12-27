#!/bin/sh
# sp.sh <name> [prefix command...]: the speed run (casino and docks, standing and walking) with the
# badge's switches; prints the mean instructions a frame of each marked window and a hash of all
# picture hashes, to compare a change with the run before it.
R=${R:-$HOME/scout-data/grim-run}
n=$1; shift
export GRIM_NEAREST=1 GRIM_LEAN=1 GRIM_ONELANG=1 GRIM_FREEMOVIE=1 GRIM_FLUSH=1 GRIM_NOCACHE=1 GRIM_ONEBM=1 GRIM_KEYPACK=1 GRIM_TEX8=1 GRIM_DCPACK=1 GRIM_SUBTAB=1 GRIM_SAVESTREAM=1 GRIM_LABMEM=1 GRIM_DIV=2 GRIM_DCMEM=${GRIM_DCMEM:-1024} GRIM_FONTPCT=${GRIM_FONTPCT:-150} GRIM_FBHASH=1
D=$(cd $(dirname $0) && pwd)
# The binary, the script and the log run under fixed names: their paths are in the program's first
# allocations, and a name of another length moves every later block (see fixedBreak() in hook.cpp).
rm -f $R/sp-bin && cp ${BIN:-$D/../build-host/scummvm-float} $R/sp-bin
cp ${SCRIPT:-$D/sp.txt} $R/sp-script.txt
# and the same settings each time: a run that changes one (the walking mode) writes it to the file
[ -f $R/scummvm.ini.clean ] && cp $R/scummvm.ini.clean $R/home/scummvm.ini
# and no saves of the port's menu: with grim00.gsv the game starts with the question to continue
[ -n "$KEEP" ] || rm -f $R/saves/grim0?.gsv $R/saves/grim0?.inf
# The environment too: its size moves the stack, and with it the pictures of a run (found on
# 2026-12-27: the same binary gave other pictures with BIN= set than without). So the run gets
# an environment of its own: the switches above, and any other GRIM_ variable of the caller.
env -i PATH="$PATH" HOME="$HOME" R="$R" ${DATA:+DATA=$DATA} $(env | grep '^GRIM_' | tr '\n' ' ') BIN=$R/sp-bin EXTRA="--random-seed=7 $EXTRA2" \
  sh $D/run.sh sp-run $R/sp-script.txt ${@:-setarch -R}
mv $R/out/sp-run.log $R/out/$n.log; mv $R/out/sp-run.out $R/out/$n.out
awk '$1=="#"&&$3=="mark"{m=$4} $1=="f"&&m!=""{s[m]+=$3;c[m]++} END{for(k in s) if(k!="end") printf "%s %.2f M over %d frames\n",k,s[k]/c[k]/1e6,c[k]}' $R/out/$n.log | sort
awk '$1=="x"{print $2,$3}' $R/out/$n.log | md5sum
