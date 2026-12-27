#!/bin/sh
# run.sh <name> <script> [prefix command...]: one headless run of scummvm-classic on core 11.
# Output in $R/out/<name>.{out,log}. BIN, STEP and RENDER can be set in the environment.
R=${R:-$HOME/scout-data/grim-run}
B=${BIN:-$HOME/Projects/tanmatsu-grim/build-host/scummvm-classic}
name=$1; script=$2; shift 2
# Two runs draw the same frames only when SDL does not ask udev and D-Bus (their answers differ
# in length from run to run, the heap addresses with them, and Lua 3.1 hashes by address): the
# joystick is off (--joystick=-1) and both buses are unreachable. rand() is fixed in hook.cpp.
export DBUS_SESSION_BUS_ADDRESS=disabled: DBUS_SYSTEM_BUS_ADDRESS=disabled:
mkdir -p $R/saves
cd $R && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy GRIM_STEP_MS=${STEP:-66} GRIM_SCRIPT=$script GRIM_LOG=$R/out/$name.log \
  taskset -c 11 "$@" $B --config=$R/home/scummvm.ini --renderer=software --path=${DATA:-$R/remastered} --debuglevel=${DBG:-2} --joystick=-1 --savepath=$R/saves $EXTRA grim:grim > $R/out/$name.out 2>&1
echo rc=$?
