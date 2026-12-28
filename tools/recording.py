#!/usr/bin/env python3
"""Records on the emulator, twice, and compares the files with what came out of the unit.  python3 -B tools/recording.py [folder to keep them in]   needs numpy"""
import numpy as np
from drive import *
class Unit(Drive):
    def __init__(s): s.emu = Emulation(APP, keep_audio=True, card_mib=128); s.sym = {}; OUT.mkdir(parents=True, exist_ok=True); s.held = {}
bad = []
def check(what, ok): print("ok  " if ok else "FAIL", what, flush=True); bad.append(what) if not ok else None
def wav(b):
    x = np.frombuffer(b[44:44 + (len(b) - 44) // 6 * 6], "u1").reshape(-1, 2, 3).astype(np.int32)
    assert int.from_bytes(b[40:44], "little") == len(b) - 44, "the header's length"
    return ((x[:, :, 0] << 8 | x[:, :, 1] << 16 | x[:, :, 2] << 24) >> 8) / 8388608.0
d = Unit()
while not d.rd("g_ready"): d.run(100)
d.key("F5"); d.run(25000)
d.cost("before"); d.key("F4", True); d.run(20); print("frames to catch up", d.rd("g_behind")); ms = 0
while d.rd("g_behind") > 1000 and ms < 20000: d.run(50); ms += 50
print(f"caught up in {ms} ms"); d.shot("90-rec"); d.pad(1); d.run(200); d.shot("91-rec"); d.cost("keeping up"); d.key("F8"); d.run(200); d.shot("92-rec"); d.key("F2", True); d.run(200); d.shot("93-rec"); d.run(5000)
d.key("F4", True); d.run(100); d.shot("94-last-bar"); d.run(3500); d.shot("95-saved")
d.key("OK", True); d.run(6000); d.key("F4", True); d.run(3000); d.key("F5"); d.run(1000); d.shot("96-ringing"); d.run(19000); check("stopping ended the second by itself", d.rd("g_behind") == 0)
print("overruns", d.emu.report().get("audio_overruns")); check("no dropout", not d.emu.report().get("audio_overruns"))
w = d.emu.audio_wav(); w = w[0] if isinstance(w, tuple) else w; i = w.index(b"data") + 8; heard = np.frombuffer(w[i:i + (len(w) - i) // 8 * 8], "<i4").reshape(-1) / 2147483648.0
r = d.emu.power_off(); check("switched off cleanly", not r["error"])
for n in ("TAKE 01", "TAKE 02"):
    b = d.emu.card_file(f"/RECORD/{n}.WAV"); check(n + ".WAV on the card", bool(b))
    if not b: continue
    x = wav(b); print(f"{n}: {len(x) / 48000:.3f} s, {len(b)} bytes, peak {20 * np.log10(abs(x).max() + 1e-9):.1f} dBFS, average {20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-9):.1f}"); check(n + " has sound in it", abs(x).max() > .02)
    # MASTER is where it starts, so the file should be what came out, but for its two smoothed ends.
    # Lined up by five seconds of it, as a part of how loud each place is: a short piece finds louder places that are only like it.
    k = 48000 * 4; a = x[k:k + 48000 * 5].reshape(-1); N = 1 << 25; power = np.concatenate([[0], np.cumsum(heard ** 2)])
    m = np.fft.irfft(np.fft.rfft(heard, N) * np.conj(np.fft.rfft(a, N)))[:len(heard) - len(a)] / np.sqrt(power[len(a):-1] - power[:-len(a) - 1] + 1e-3)
    at = int(m.argmax()) - 2 * k; y = heard[at:at + 2 * len(x)].reshape(-1, 2) if at >= 0 else None
    off = 1 if y is None else np.abs(y[60:-600] - x[:len(y)][60:-600]).max(); print(f"{n}: at most {20 * np.log10(off + 1e-9):.0f} dBFS from what came out")
    check(n + " is what was heard", off < 1e-4)
    bars = len(x) / (48000 * 240 / 104)                                     # TEMPO is where it starts
    if n == "TAKE 01": print(f"{n}: {bars:.4f} bars"); check(n + " is whole bars", abs(bars - round(bars)) < .002)
    if len(sys.argv) > 1: (Path(sys.argv[1]) / f"{n}.WAV").write_bytes(b)
sys.exit(1 if bad else 0)
