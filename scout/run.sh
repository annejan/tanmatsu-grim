#!/bin/sh
# run.sh <name> <script> [prefix command...]: one headless run of scummvm-classic on core 11.
# Output in $R/out/<name>.{out,log}. BIN, STEP and RENDER can be set in the environment.
R=${R:-~/scout-data/grim-run}
B=${BIN:-$HOME/Projects/tanmatsu-grim/build-host/scummvm-classic}
name=$1; script=$2; shift 2
cd $R && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy GRIM_STEP_MS=${STEP:-66} GRIM_SCRIPT=$script GRIM_LOG=$R/out/$name.log \
  taskset -c 11 "$@" $B --config=$R/home/scummvm.ini --renderer=software --path=$R/remastered --debuglevel=${DBG:-2} $EXTRA grim:grim > $R/out/$name.out 2>&1
echo rc=$?
