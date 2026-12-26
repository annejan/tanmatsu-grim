#!/bin/sh
# Print the measurement script: eight windows, each between cgon and cgdump.
# Screenshots are taken one frame before a window: one costs 70 M instructions.
# usage: scenes.sh <dir for screenshots>
O=$1
sw() { echo "$1 lua start_script(function() $2:switch_to_set() manny:put_in_set($2) manny:setpos(0,0,0) end)"; }
LEFT=0x40000050
cat <<END
44 shot $O/w1.ppm
45 cgon
45 mark w1_mo_video
145 cgdump
145 mark -
300 cgon
300 mark w2_mo_idle
360 cgdump
360 mark -
END
sw 365 fe
cat <<END
465 key $LEFT down
469 shot $O/w3.ppm
470 cgon
470 mark w3_fe_turn
530 cgdump
530 mark -
531 key $LEFT up
END
sw 540 rf
cat <<END
639 shot $O/w4.ppm
640 cgon
640 mark w4_rf_idle
700 cgdump
700 mark -
709 cgon
709 mark w5_load_st
END
sw 710 st
cat <<END
722 cgdump
722 mark -
869 shot $O/w6.ppm
870 cgon
870 mark w6_st_idle
930 cgdump
930 mark -
END
sw 935 cn
cat <<END
1035 key $LEFT down
1039 shot $O/w7.ppm
1040 cgon
1040 mark w7_cn_turn
1100 cgdump
1100 mark -
1101 key $LEFT up
END
sw 1105 dd
cat <<END
1204 shot $O/w8.ppm
1205 cgon
1205 mark w8_dd_idle
1265 cgdump
1265 mark -
1270 quit
END
