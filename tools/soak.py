#!/usr/bin/env python3
"""Mashes the app at random on the emulator for a while: every page, deals, siblings, scenes, mutes, undo, held effects,
files, DRIFT. Fails on a crash, a stall, an audio overrun or silence. python3 -B tools/soak.py [seconds] [seed]"""
import random, sys
from drive import *
secs = float(sys.argv[1]) if len(sys.argv) > 1 else 60; r = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
d = Drive(); start = 0
while not d.rd("g_ready"): d.run(100); start += 1; assert start < 400, "never ready"
d.key("F5"); done = {}; ms = [0]; run = d.run
def counted(x): run(x); ms[0] += x
d.run = counted
def act(n, f): done[n] = done.get(n, 0) + 1; f()
def sibling(): p = 2 * r.randrange(8); d.down(p); d.key("OK"); d.up(p)
def effect():
    d.key("F6", True); up = [2 * r.randrange(7) + 1 for _ in range(r.choice([1, 1, 2]))]; [d.down(p, r.randrange(4000, 15000)) for p in up]
    low = [2 * r.randrange(8) for _ in range(r.randrange(3))]; [d.down(p, r.randrange(4000, 15000)) for p in low]; d.hold(r.randrange(200, 1500)); [d.up(p) for p in low + up]
def files():                                            # OK on PROJECT, then about in the menu
    d.key("F3"); d.key("OK")
    for _ in range(r.randrange(2, 9)): r.choice([lambda: d.key(25), lambda: d.key(17), lambda: d.key("OK"), lambda: d.key("OK"), lambda: d.key("CLR"), lambda: d.key(18), lambda: d.turn(4, r.choice([-2, -1, 1, 2, 5]))])()
    if r.random() < .5: d.key("F2")
A = [("track", 6, lambda: d.pad(2 * r.randrange(8))), ("page", 8, lambda: d.pad(2 * r.randrange(7) + 1)), ("turn", 14, lambda: d.turn(r.randrange(5), r.choice([-6, -3, -1, 1, 3, 6]))),
     ("coarse", 3, lambda: (d.emu.key(KEY["F1"], True), d.run(20), d.turn(r.randrange(5), r.choice([-3, 3])), d.emu.key(KEY["F1"], False), d.run(20))), ("push", 3, lambda: d.key(r.choice([0, 1, 2, 3]))),
     ("deal track", 4, lambda: d.key("OK")), ("deal all", 1, lambda: d.key("OK", True)), ("deal page", 4, lambda: d.pad(2 * r.randrange(7) + 1, f1=True)), ("sibling", 3, sibling), ("undo", 3, lambda: d.key("CLR")), ("record", 1, lambda: d.key("F4", True)), ("roll knobs", 3, lambda: d.key("CLR", True)),
     ("mute", 2, lambda: d.pad(2 * r.randrange(8), f1=True)), ("store", 2, lambda: d.key(32 + r.randrange(16), True)), ("recall", 3, lambda: d.key(32 + r.randrange(16))), ("global page", 5, lambda: d.key(r.choice(["F2", "F3", "F4", "F7", "F8"]))),
     ("visual", 1, lambda: d.key("F2", True)), ("drift", 2, lambda: (d.key("F8"), d.turn(0, r.choice([-30, 20, 60, 90])), d.turn(1, r.choice([-60, 60])))), ("select", 3, lambda: d.key("SEL")), ("effect", 5, effect), ("stop/play", 1, lambda: (d.key("F5"), d.run(200), d.key("F5"))), ("top", 1, lambda: d.key("F5", True)),
     ("save", 2, lambda: d.key("F3", True)), ("files", 4, files)]
most = 20; last = []
while ms[0] < secs * 1000:
    n, _, f = r.choices(A, [a[1] for a in A])[0]; act(n, f); d.run(r.choice([10, 60, 250]))
    top = max(d.rd("g_phase_max", i) for i in range(8)) / 4960; last = (last + [n])[-6:]
    if top > most + 3: most = top; print(f"  {ms[0] / 1000:5.1f} s: a block of {top:.0f} %, at place {max(range(8), key=lambda i: d.rd("g_phase_max", i))}, after {last}", flush=True)
d.key("F2"); d.key("F3"); d.shot("90-after-soak"); print("kept on the card", d.rd("g_kept"), "times; DRIFT ended at", d.rd("g_drift")); blocks = d.rd("g_blocks"); d.wr("g_blocks", 0); d.run(1000); b = d.rd("g_blocks")
print(f"{ms[0] / 1000:.0f} s, {sum(done.values())} actions:", ", ".join(f"{k} {v}" for k, v in sorted(done.items())))
over = d.emu.report().get("audio_overruns"); worst = max(d.rd("g_phase_max", i) for i in range(8)) / 4960
print(f"worst audio block {worst:.0f} %, overruns {over}, blocks in the last second {b} (750 expected), slowest frame {d.rd('g_draw_max') / 372e3:.1f} ms")
sys.exit(0 if not over and 740 < b < 760 else 1)
