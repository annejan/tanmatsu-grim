#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""Report on /sd/grim/tprofile.bin, the tick profile of the engine task (tpk_profiler: where
the task was every 10 ms, with 20 code addresses from its stack and whether it ran or waited).

    tools/tprofile.py tprofile.bin application.elf grim.plg.elf [first second] [last second]

Like the port kit's tools/profile_report.py, with the engine plugin's addresses (from
0x48000000) looked up in the plugin's ELF, and the call chains of the samples that were in
the heap, in a critical section, or waiting.
"""
import collections
import glob
import os
import struct
import subprocess
import sys

STATES = {0: "running", 1: "ready", 2: "blocked", 3: "suspended", 4: "deleted"}
PLUGIN = 0x48000000


def resolve(app, plugin, addresses):
    tool = sorted(glob.glob(os.path.expanduser("~/.espressif/tools/**/riscv32-esp-elf-addr2line"), recursive=True))[-1]
    names = {}
    for elf, group in ((app, [a for a in addresses if a < PLUGIN]), (plugin, [a for a in addresses if a >= PLUGIN])):
        group = sorted(set(group))
        for i in range(0, len(group), 2000):
            part = group[i:i + 2000]
            out = subprocess.run([tool, "-f", "-C", "-e", elf] + ["0x%x" % a for a in part],
                                 capture_output=True, text=True, check=True).stdout.splitlines()
            for k, a in enumerate(part):
                names[a] = out[2 * k].split("(")[0][:70]
    return names


def main():
    data = open(sys.argv[1], "rb").read()
    samples = [struct.unpack_from("<23I", data, i) for i in range(0, len(data) - 91, 92)]
    samples = [(s[0], s[1], s[2] & 0xFF) + s[3:] for s in samples]
    if len(sys.argv) > 4:
        a = int(float(sys.argv[4]) * 100)
        b = int(float(sys.argv[5]) * 100) if len(sys.argv) > 5 else len(samples)
        samples = samples[a:b]
    names = resolve(sys.argv[2], sys.argv[3], [x for s in samples for x in (s[0], s[1]) + s[3:] if x])
    total = len(samples)
    print("%d samples, %.1f s" % (total, total / 100.0))
    for state, n in collections.Counter(STATES.get(s[2], "?") for s in samples).most_common():
        print("  %-9s %5d  %5.1f%%" % (state, n, 100.0 * n / total))

    def table(title, rows, key, limit=25):
        print("\n%s" % title)
        for name, n in collections.Counter(key(s) for s in rows).most_common(limit):
            print("%5d  %5.1f%%  %s" % (n, 100.0 * n / total, name))

    def chain(s, depth=6, skip=()):
        out = []
        for a in s[3:]:
            if a and not names[a].startswith(skip) and (not out or out[-1] != names[a]):
                out.append(names[a])
        return " < ".join(out[:depth])

    working = [s for s in samples if s[2] != 2]
    waiting = [s for s in samples if s[2] == 2]
    low = ("vPort", "xPort", "multi_heap", "heap_caps", "tlsf", "_malloc_r", "_free_r", "malloc", "free", "calloc",
           "realloc", "operator new", "operator delete", "esp_cpu", "rv_utils", "prv", "xQueue", "vTask", "xTask",
           "_lock", "lock_", "__retarget", "memcpy", "memset", "memcmp", "??")
    table("Working, by function:", working, lambda s: names[s[0]], 40)
    table("Working, by the first function on the stack that is not the heap, a lock or FreeRTOS:", working,
          lambda s: chain(s, 1, low) or "?", 30)
    def under(s, parent):
        # the function that the engine's main loop called: the last stack entry before it
        last = names[s[0]]
        for x in s[3:]:
            if not x:
                continue
            if names[x].startswith(parent):
                return last
            last = names[x]
        return "(not on the 20 stack words)"
    table("All samples, by what GrimEngine::mainLoop called:", samples, lambda s: under(s, "Grim::GrimEngine::mainLoop"), 15)
    table("All samples, by what GrimEngine::updateDisplayScene called:",
          [s for s in samples if any(x and names[x].startswith("Grim::GrimEngine::updateDisplayScene") for x in s[3:])],
          lambda s: under(s, "Grim::GrimEngine::updateDisplayScene"), 15)
    heap = [s for s in working if names[s[0]].startswith(low[:14]) or names[s[1]].startswith(low[:14])]
    table("Working in the heap or a critical section (%d samples), by chain:" % len(heap), heap,
          lambda s: names[s[0]] + " <- " + chain(s, 5, low), 20)
    table("Waiting (%d samples), by chain:" % len(waiting), waiting, lambda s: chain(s, 7), 20)


if __name__ == "__main__":
    main()
