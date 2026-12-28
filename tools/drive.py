#!/usr/bin/env python3
"""Plays the app on the emulator like a person: presses, turns, screenshots of every page, and what it costs.
    ENAGA_EMULATOR=... python3 -B tools/drive.py      Enaga is ../enaga, or the folder in ENAGA"""
import os, sys
from pathlib import Path
APP = Path(__file__).resolve().parent.parent; E = Path(os.environ.get("ENAGA") or APP.parent / "enaga"); OUT = APP / "build" / "screens"
sys.path[:0] = [str(E / "tools"), str(E / "tests"), str(os.environ["ENAGA_EMULATOR"])]
from emulate import MS, Emulation
from test_cache import data_symbol
from display import png
KEY = dict(OK=23, CLR=30, F1=19, F2=26, F3=20, F4=27, F5=22, F6=29, F7=21, F8=28, LEFT=24, RIGHT=18, SEL=9, STEP1=32)
class Drive:
    def __init__(s): s.emu = Emulation(APP, keep_audio=True); s.sym = {}; OUT.mkdir(parents=True, exist_ok=True); s.held = {}
    def at(s, n):
        if n not in s.sym: s.sym[n] = data_symbol(s.emu.app_elf, n)
        return s.sym[n]
    def rd(s, n, i=0): return int.from_bytes(s.emu.cpu.read(s.at(n) + 4 * i, 4), "little")
    def wr(s, n, v, i=0): s.emu.cpu.write(s.at(n) + 4 * i, (v & 0xffffffff).to_bytes(4, "little"))
    def run(s, ms):
        e = s.emu.run(int(ms * MS))
        if e["error"] or "FATAL" in s.emu.log(): sys.exit(f"stopped: {e['error']} {s.emu.log()[-5:]}")
    def key(s, k, f1=False):
        k = KEY[k] if isinstance(k, str) else k
        if f1: s.emu.key(KEY["F1"], True); s.run(20)
        s.emu.key(k, True); s.run(45); s.emu.key(k, False); s.run(50)      # sooner, and Enaga's debouncing can make two presses one
        if f1: s.emu.key(KEY["F1"], False); s.run(20)
    def report(s, p, r): s.emu.cpu.uart_receive(1, bytes([0xB0 | p, r & 0x7F, r >> 7]))
    def down(s, p, reading=6000): s.held[p] = reading; [(s.report(p, reading), s.run(4)) for _ in range(2)]
    def up(s, p): s.held.pop(p, None); [(s.report(p, 0), s.run(4)) for _ in range(2)]
    def hold(s, ms):                                    # the panel repeats a held pad's reading
        for _ in range(int(ms // 8)): [s.report(p, r) for p, r in s.held.items()]; s.run(8)
    def pad(s, p, reading=6000, f1=False):
        if f1: s.emu.key(KEY["F1"], True); s.run(20)
        s.down(p, reading); s.hold(24); s.up(p); s.run(20)
        if f1: s.emu.key(KEY["F1"], False); s.run(20)
    def turn(s, k, n): s.emu.turn(k, n); s.run(60)
    def shot(s, name): s.run(80); f, _ = s.emu.cpu.oled_frame(); (OUT / f"{name}.png").write_bytes(png(f))
    def cost(s, label, ms=2700):
        for i in range(8): s.wr("g_phase_max", 0, i); s.wr("g_phase_sum", 0, i)
        for n in ("g_blocks", "g_draw_max", "g_draw_sum", "g_draws"): s.wr(n, 0)
        s.run(ms); b = max(1, s.rd("g_blocks")); m = sum(s.rd("g_phase_sum", i) for i in range(8)) * 16 / b; w = max(s.rd("g_phase_max", i) for i in range(8)); d = max(1, s.rd("g_draws"))
        print(f"{label}: audio {m / 4960:.1f} % on average, {w / 4960:.0f} % at worst; a frame of the screen {s.rd('g_draw_sum') * 16 / d / 372e3:.1f} ms, {s.rd('g_draw_max') / 372e3:.1f} at worst ({d * 1000 / ms:.0f} a second); overruns {s.emu.report().get('audio_overruns')}", flush=True)

# Enaga's emulator cuts a folder name to eight letters. A unit uses all of TRANSMISSION.
FOLDER = os.environ.get("CARD_FOLDER", "TRANSMISSION"[:8])
class Unit(Drive):
    def __init__(s, files=None): s.emu = Emulation(APP, name=FOLDER, keep_audio=True, card_files=files or {}); s.sym = {}; OUT.mkdir(parents=True, exist_ok=True); s.held = {}
    def ready(s, limit=30000):
        ms = 0
        while not s.rd("g_ready"): s.run(100); ms += 100; assert ms < limit, "never ready"
        s.run(1100); return ms
def check(what, ok): print("ok  " if ok else "FAIL", what); bad.append(what) if not ok else None
bad = []

if __name__ == "__main__":
    d = Drive(); ms = 0
    while not d.rd("g_ready"):
        d.run(100); ms += 100
        if ms == 400: d.shot("00-starting")
        if ms > 40000: sys.exit("never ready")
    print(f"all eight sounds ready {ms} ms after starting")
    t = 0
    while d.rd("g_drawn") < 8 and t < 60000: d.run(20); t += 20
    print(f"all eight portraits {t} ms after the sounds")
    d.key("F5"); d.run(300); t += 300
    d.cost("while the other sides are made", 1500); t += 1500
    while d.rd("g_turning") < 8 and t < 60000: d.run(200); t += 200
    print(f"all eight can turn {t} ms after the sounds"); d.shot("01-machine")
    d.cost("playing, a track page")
    for i, n in enumerate(("machine2", "strike", "pattern", "copy", "need", "mod")):
        d.pad(1 if i == 0 else 2 * i + 1); d.run(300); d.shot(f"0{i + 2}-{n}")
    d.pad(11, f1=True); d.run(3000); d.shot("07-mod-dealt"); d.cost("MOD"); d.pad(6); d.pad(5); d.turn(1, 3); d.shot("08-track4-pattern-turned")
    for k, n, f in (("F2", "link", 0), ("F3", "project", 0), ("F4", "deal", 0), ("F7", "mixer", 0)): d.key(k, f); d.run(400); d.shot(f"1-{n}")
    d.key("STEP1", True); d.key("OK", True); d.shot("20-dealt"); t = 0
    while t < 20000:
        d.run(100); t += 100
        if t > 200 and d.rd("g_making") == 0xffffffff: break
    print(f"F1 + OK: all eight made again in {t} ms, playing on")
    d.key("F4"); d.run(500); d.pad(4); d.pad(10); d.shot("20-locked"); d.key("OK", True); d.run(1500); d.shot("20-locked-dealt"); d.cost("DEAL, two locked"); d.pad(4); d.pad(10); d.key("F2")
    d.cost("after dealing, LINK"); d.key(33, True); d.key("F8"); d.shot("21-scenes")
    d.key("F6", True); d.run(600); d.shot("22-perform")
    for p, n in ((1, "loss"), (3, "freeze"), (5, "flood"), (7, "starve"), (9, "cut"), (11, "rewind"), (13, "swap")):
        d.down(p, 9000); d.hold(900)
        if n in ("loss", "flood"): d.shot(f"23-{n}")
        d.up(p); d.run(300)
    d.key("F2", True); d.run(800); d.shot("24-visual"); d.cost("the visualizer")
    d.wr("g_rate", 100); d.cost("full bitrate"); d.wr("g_rate", 20); d.run(1500); d.shot("25-visual-low")
    d.key("F2"); d.run(300); d.shot("26-link-low"); d.cost("3 kbps, LINK")
    d.wr("g_rate", 52); d.key("F6"); d.run(1500); d.shot("28-space"); d.cost("SPACE"); d.turn(3, -100); d.cost("SPACE, MIX at 0"); d.turn(3, 35)
    d.key("CLR"); d.shot("27-undone"); print(d.emu.log()[-3:])
    w = d.emu.audio_wav(); (OUT / "session.wav").write_bytes(w[0] if isinstance(w, tuple) else w)
