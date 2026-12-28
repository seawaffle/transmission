#!/usr/bin/env python3
"""Saves, switches off, and on again, on the emulator: what was there has to come back.  python3 -B tools/saving.py"""
import tempfile
from drive import *
folder = f"/ENAGA/DATA/{FOLDER}/"; tmp = Path(tempfile.mkdtemp())
d = Unit(); d.ready(); first = d.rd("g_mark")
d.key("F3"); d.shot("80-project"); d.key("STEP1", True); d.key("OK", True); d.run(1500); d.key(33, True)
d.key("F3", True); d.run(100); d.shot("81-saved"); d.run(1500); d.shot("82-project")
d.key("OK"); d.shot("83-menu"); d.key(25); d.key("OK"); d.turn(4, 3); d.shot("84-name"); d.key("CLR"); d.key(25); d.key("OK"); d.run(300); d.shot("85-load"); d.key("CLR"); d.key("CLR")
d.key("F5"); d.pad(6); d.pad(1); d.turn(4, 0); d.key("CLR", True); d.run(200); d.key("F5"); d.run(1500); left = d.rd("g_mark"); before = d.rd("g_kept")
check("the set changed", left != first)
d.run(17000); check("a copy was kept by itself", d.rd("g_kept") > before)
d.key("F3"); d.key("OK", True); d.run(2500); left = d.rd("g_mark")      # changed again just before it goes off
r = d.emu.power_off(); check("switched off cleanly", not r["error"])
files = {}
for n in ("AUTOSAVE",):
    data = d.emu.card_file(folder + n + ".TRN"); check(n + ".TRN on the card", bool(data)); (tmp / n).write_bytes(data or b""); files[folder + n + ".TRN"] = tmp / n
name = (tmp / "AUTOSAVE").read_bytes()[6:14].rstrip(b"\0").decode(); data = d.emu.card_file(f"{folder}{name}.TRN"); check(f"{name}.TRN on the card", bool(data))
(tmp / name).write_bytes(data or b""); files[f"{folder}{name}.TRN"] = tmp / name; print(f"{len(data)} bytes")
d = Unit(files); ms = d.ready(); check("switched on: the same set", d.rd("g_mark") == left); print(f"ready {ms} ms after starting")
d.key("F3"); d.run(300); d.shot("86-back"); d.key("OK"); d.key(25); d.key(25); d.key("OK"); d.run(400); d.shot("87-list"); d.key("OK"); d.run(100); d.shot("88-loaded"); d.run(1500); saved = d.rd("g_mark")
check("loaded the saved one", saved not in (left, first)); d.key("CLR"); d.run(1500); check("CLR brings the other back", d.rd("g_mark") == left); d.shot("89-undone")
d.key("F5"); d.run(1000); d.key("F3", True); d.run(1000); print("overruns", d.emu.report().get("audio_overruns")); check("saved while playing, with no dropout", not d.emu.report().get("audio_overruns"))
sys.exit(1 if bad else 0)
