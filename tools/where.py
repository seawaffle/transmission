#!/usr/bin/env python3
"""Where the processor is, function by function, on the emulator: in three of BENCH's cases, or while dealt sets are being made.
    python3 -B tools/where.py            about 8 minutes
    python3 -B tools/where.py making     about 5
On a unit, `unit profile` does the same. "(Enaga)" is Enaga itself and mostly the processor at rest."""
import bisect, collections
from drive import *
sys.path.insert(0, str(E / "tools"))
import usb_debug
d = Unit(); d.ready()
functions = sorted(usb_debug.elf_functions(next(E.glob(f"build/apps/{APP.name}/*.elf")))); starts = [f[0] for f in functions]
def name(pc):
    i = bisect.bisect_right(starts, pc) - 1
    return functions[i][2] if i >= 0 and pc < functions[i][0] + max(functions[i][1], 4) else "(Enaga)" if pc < starts[0] else "(other)"
def look(counts, times, cycles):
    for _ in range(times): d.emu.run(cycles, cycles); counts[name(d.emu.cpu.state()["pc"])] += 1
def show(label, counts, top=26):
    print("\n" + label); n = sum(counts.values()); [print(f"{100 * v / n:6.2f}  {k[:110]}") for k, v in counts.most_common(top)]; sys.stdout.flush()
if "making" in sys.argv:
    c = collections.Counter(); d.key("CLR")
    for _ in range(4):
        d.key("STEP1", True); d.key("OK", True); d.run(60)
        while d.rd("g_making") != 0xffffffff and sum(c.values()) < 9000: look(c, 100, 19973)
    show("% of the processor while sounds are made", c)
else:
    d.key("F3"); d.key("OK"); [d.key(25) for _ in range(5)]; d.key("OK")
    for case, label in ((1, "DEFLT"), (4, "MODS"), (5, "MAX")):
        while d.rd("g_bench") != case: d.run(200)
        while d.rd("g_making") != 0xffffffff: d.run(100)
        d.run(3500); c = collections.Counter(); look(c, 2600, 9973); show(f"% of the processor, {label}", c)
