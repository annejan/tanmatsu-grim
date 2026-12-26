#!/usr/bin/env python3
"""rate.py make <step ms> <set> <out script>: a script that, at a fixed frame time, jumps to a set,
holds LEFT for 6 s, then UP for 3 s, and logs the actor's place (pos lines) around both.
rate.py read <log>...: degrees and distance a second from the pos lines of each log."""
import sys, math, re
if sys.argv[1] == "make":
    step, st, out = int(sys.argv[2]), sys.argv[3], sys.argv[4]
    f = lambda sec: int(sec * 1000 / step)
    if st == "start":
        # the game's own start: Manny in his office where the game puts him, under the player's keys
        L = [(f(22), "pos turn0"), (f(22), "key 0x40000050 down"), (f(26), "pos turn1"), (f(26), "key 0x40000050 up"),
             (f(27), "pos walk0"), (f(27), "key 0x40000051 down"), (f(29), "pos walk1"), (f(29), "key 0x40000051 up"),
             (f(30), "pos say0"), (f(30), 'lua start_script(function() manny:say_line("/moma006/") end)'),
             (f(45), "pos end"), (f(45) + 1, "quit")]
    else:
      L = [(f(20), "lua start_script(function() %s:switch_to_set() manny:put_in_set(%s) manny:setpos(0,0,0) end)" % (st, st)),
           (f(32), "pos turn0"), (f(32), "key 0x40000050 down"), (f(38), "pos turn1"), (f(38), "key 0x40000050 up"),
           (f(39), "pos walk0"), (f(39), "key 0x40000052 down"), (f(42), "pos walk1"), (f(42), "key 0x40000052 up"),
           (f(43), "pos end"), (f(43) + 1, "quit")]
    open(out, "w").write("".join("%d %s\n" % l for l in L))
else:
    for p in sys.argv[2:]:
        P = {}
        rows = []
        for l in open(p):
            m = re.match(r"pos (\d+) ms (\d+) x (\S+) y (\S+) z (\S+) yaw (\S+) talking \d (\w+)", l)
            if m:
                P[m.group(7)] = int(m.group(2))
            m = re.match(r"yaw (\d+) (\S+) (\d) (\S+) (\S+)", l)
            if m:
                rows.append((int(m.group(1)), float(m.group(2)), m.group(3) == "1", float(m.group(4)), float(m.group(5))))
        # turning: degrees a second in the frames in which the yaw moved the same way as in the frame before
        # (a steady turn, not the snap at a wall); walking: speed in the frames with an unchanged yaw
        turn, walk = [], []
        for a, b, c in zip(rows, rows[1:], rows[2:]):
            dt = (c[0] - b[0]) / 1000.0
            if dt <= 0:
                continue
            d1 = (b[1] - a[1] + 180) % 360 - 180
            d2 = (c[1] - b[1] + 180) % 360 - 180
            if abs(d2) > 0.01 and abs(d2 - d1) < 0.01:
                turn.append(abs(d2) / dt)
            dist = math.hypot(c[3] - b[3], c[4] - b[4])
            if abs(d2) < 0.01 and abs(d1) < 0.01 and dist > 1e-5 and math.hypot(b[3] - a[3], b[4] - a[4]) > 1e-5:
                walk.append(dist / dt)
        med = lambda v: sorted(v)[len(v) // 2] if v else float("nan")
        talk = [r[0] for r in rows if r[2] and "say0" in P and r[0] >= P["say0"]]
        print("%-24s steady turn %6.1f deg/s (%d frames); straight walk %.3f units/s (%d frames); %s" %
              (p.split("/")[-1], med(turn), len(turn), med(walk), len(walk),
               "talking %d to %d ms after the call" % (talk[0] - P["say0"], talk[-1] - P["say0"]) if talk else "no talk seen"))
