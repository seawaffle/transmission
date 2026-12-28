#!/usr/bin/env python3
"""The worst audio block, by its place in the codec's slot of eight, as sets are dealt.  python3 -B tools/peaks.py [deals]"""
from drive import *
d = Drive(); d.run(200)
while not d.rd("g_ready"): d.run(200)
d.key("F5"); d.key("F4"); top = [0] * 8
for n in range(int(sys.argv[1]) if len(sys.argv) > 1 else 8):
    d.key("OK", True); d.run(1500); [d.wr("g_phase_max", 0, i) for i in range(8)]; d.run(2500)
    p = [d.rd("g_phase_max", i) / 4960 for i in range(8)]; top = [max(a, b) for a, b in zip(top, p)]
    print("deal", n + 1, " ".join(f"{x:3.0f}" for x in p), flush=True)
print("worst ", " ".join(f"{x:3.0f}" for x in top), "% of a block, by place in the slot")
names = ["LOSS", "FREEZE", "FLOOD", "STARVE", "DRAIN", "REWIND", "STALL"]; d.key("F6", True)
def worst(): return [d.rd("g_phase_max", i) / 4960 for i in range(8)]
for n in range(3):
    for i, name in enumerate(names):
        [d.wr("g_phase_max", 0, k) for k in range(8)]; d.down(2 * i + 1, 15000); d.hold(1500); d.up(2 * i + 1); print(f"{name:7}", " ".join(f"{x:3.0f}" for x in worst()), flush=True); d.run(200)
    d.key("OK", True); d.run(3000)
[d.wr("g_phase_max", 0, k) for k in range(8)]
[(d.down(2 * i, 15000), d.run(20)) for i in range(8)]; d.run(400); [d.up(2 * i) for i in range(8)]; print("all eight struck", " ".join(f"{x:3.0f}" for x in worst()))
[d.wr("g_phase_max", 0, k) for k in range(8)]; d.key("F2"); d.turn(0, 60); d.run(1500); print("RATE full", " ".join(f"{x:3.0f}" for x in worst()))
