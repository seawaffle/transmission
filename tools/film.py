#!/usr/bin/env python3
"""Films the app on the emulator: the screen at 30 frames a second with its sound, and what is pressed underneath.
    ENAGA_EMULATOR=... python3 -B tools/film.py out.mp4"""
import subprocess, sys
from drive import *
import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont
FPS = 30; FONT = ImageFont.truetype("/usr/share/fonts/opentype/inter/InterDisplay-Medium.otf", 44) if Path("/usr/share/fonts/opentype/inter").exists() else ImageFont.load_default(44)
class Film(Drive):
    rolling = False; frames = []; t = 0.; due = 0.; text = ""
    def run(s, ms):
        if not s.rolling: return super().run(ms)
        while ms > 1e-6:
            d = min(ms, max(.05, s.due - s.t)); super().run(d); s.t += d; ms -= d
            if s.t >= s.due - 1e-3:
                from display import pixels
                s.frames.append((np.frombuffer(bytes(pixels(s.emu.cpu.oled_frame()[0])), "u1").reshape(128, 128).copy(), s.text)); s.due += 1000 / FPS
    def say(s, text): s.text = text
d = Film()
while not d.rd("g_ready"): d.run(100)
while d.rd("g_turning") < 8: d.run(200)
d.key("F5"); d.run(300)
def busiest(n, turns=4):                                # the tracks that turn most, and never rest
    least = [1 << 40] * 8
    for _ in range(turns):
        a = [d.rd("g_spun", i) for i in range(8)]; d.run(1200); least = [min(l, d.rd("g_spun", i) - a[i]) for i, l in enumerate(least)]
    global least_of; least_of = max(least)
    return sorted(range(8), key=lambda i: -least[i])[:n]
one, two = busiest(2)
for _ in range(12):                                     # a set with somebody always playing, for SPACE's sake
    a = d.rd("g_spun", one); d.run(1500)
    if d.rd("g_spun", one) != a and d.rd("g_spun", two) and least_of > 9000: break
    d.key("OK", True); d.run(2500)
    while d.rd("g_turning") < 8: d.run(200)
    one, two = busiest(2)
before = len(d.emu.audio_wav()[0] if isinstance(d.emu.audio_wav(), tuple) else d.emu.audio_wav()); d.rolling = True
d.say(f"Track {one + 1}: turned by its own sound"); d.pad(2 * one); d.pad(1); d.run(4500)
d.say(f"Track {two + 1}"); d.pad(2 * two); d.run(3500)
d.say("STRIKE"); d.pad(3); d.run(3000)
d.say("COPY: black is what was kept, grey what was lost"); d.pad(7); d.run(3000)
d.say("STICK turned up: it hangs on"); [d.emu.turn(1, 1) or d.run(40) for _ in range(50)]; d.run(3500); [d.emu.turn(1, -1) or d.run(20) for _ in range(50)]
d.say("NEED: in black, what it gets of the link"); d.pad(9); d.run(3500)
d.say("NEED turned up"); [d.emu.turn(0, 1) or d.run(40) for _ in range(70)]; d.run(3500)
d.say("MOD: two modulators, as one ribbon"); d.pad(11); d.pad(11, f1=True); d.run(6500)
def kind(want):
    while d.rd("g_trick", one) != want: d.emu.turn(0, 1 if d.rd("g_trick", one) < want else -1); d.run(60)
d.pad(2 * one); d.pad(13)
for k, what in ((1, "TRICK. SPILL: its pitches come one after another"), (2, "BLOOM: they gather until it lands"), (3, "HANG: it sticks until the next")): d.say(what); kind(k); d.run(5500)
kind(0)
d.say("F1 + the pad deals it another two"); d.pad(11, f1=True); d.run(6500)
d.say("LINK: all eight, as they play"); d.key("F2"); d.run(5000)
d.say("F6: SPACE"); d.key("F6"); d.run(3500)
def ratio(want, ms):                                    # some of a quick hand's clicks are lost, so it looks
    while True:
        now = d.rd("g_ratio"); now -= (now >> 31) << 32
        if now == want: return
        d.emu.turn(1, 1 if now < want else -1); d.run(ms)
d.say("RATIO to the middle: an echo"); ratio(0, 50); d.run(3500)
d.say("RATIO just off it: they slip apart"); ratio(8, 120); d.run(3500)
d.say("RATIO away from it: a room"); ratio(70, 50); d.run(2000)
d.say("DECAY to the top: HOLD"); [d.emu.turn(2, 1) or d.run(40) for _ in range(60)]; d.run(4000); [d.emu.turn(2, -1) or d.run(20) for _ in range(50)]
d.say("F4: DEAL. The form of the set"); d.key("F4"); d.run(3000)
d.say("F1 + OK: deal all eight"); d.key("OK", True); d.run(4000)
d.say("Tracks 3 and 6 locked"); d.pad(4); d.run(700); d.pad(10); d.run(2000)
d.say("Dealt again: those two stay"); d.key("OK", True); d.run(5500); d.pad(4); d.pad(10); three = busiest(1, 2)[0]
d.say(f"Track {three + 1} of the new set"); d.pad(2 * three); d.pad(1); d.run(4000)
d.say("F1 + F6: PERFORM"); d.key("F6", True); d.run(3500)
d.say("Holding FREEZE: it stops dead"); d.down(3, 6000); d.hold(1800); d.up(3); d.say("Letting go"); d.run(1800)
d.say("Holding REWIND: it runs backwards"); d.down(11, 6000); d.hold(2200); d.up(11); d.say("Letting go"); d.run(1500)
d.say("Holding LOSS"); d.down(1, 9000); d.hold(3000); d.up(1); d.say("PERFORM"); d.run(1500)
d.say("Holding DRAIN: it rings out"); d.down(9, 6000); d.hold(2600); d.up(9); d.say("Letting go: back on the beat"); d.run(2200)
d.say("Holding STALL, harder and harder"); d.down(13, 1500); [(d.held.__setitem__(13, 1500 + 480 * i), d.hold(110)) for i in range(28)]; d.up(13); d.say("Letting go"); d.run(2000)
d.say("F1 + F2: the visualizer"); d.key("F2", True); d.run(5000)
d.say("Turning the bitrate down"); [d.emu.turn(4, -4) or d.run(330) for _ in range(8)]; d.run(3000)
d.say("MIXER: worn ink is what didn't get through"); d.key("F7"); d.run(6000)
d.say("F3: PROJECT. Hollow: it was never saved"); d.key("F3"); d.run(4000)
d.say("F1 + F3: saved, under a name it makes up"); d.key("F3", True); d.run(4500)
d.say("SWING up: worn, as it isn't saved yet"); [d.emu.turn(1, 1) or d.run(40) for _ in range(60)]; d.run(3500)
d.say("Saved again"); d.key("F3", True); d.run(3500)
d.say("SCENES: this set is stored in scene 1"); d.key("F8"); d.key("STEP1", True); d.run(2500)
d.say("DRIFT up: one by one, they move to other scenes")
while d.rd("g_drift") < 88: d.emu.turn(0, 1); d.run(30)
d.run(11000)
d.say("DEAL: each band is of its track's scene"); d.key("F4"); d.run(14000)
w = d.emu.audio_wav(); w = w[0] if isinstance(w, tuple) else w; i = w.index(b"data") + 8; body = w[i:]; n = int(d.t * 48) * 8; (OUT / "film.raw").write_bytes(body[-n:])
print(f"{len(d.frames)} frames, {d.t / 1000:.1f} s, overruns {d.emu.report().get('audio_overruns')}")
W, H = 1080, 1188; p = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "gray", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-f", "s32le", "-ar", "48000", "-ac", "2", "-i", str(OUT / "film.raw"), "-af", "volume=-3dB,alimiter=limit=0.6:level=false", "-c:v", "libx264", "-crf", "17", "-preset", "medium", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", "-shortest", sys.argv[1]], stdin=subprocess.PIPE)
bars = {}
for f, text in d.frames:
    if text not in bars:
        im = Image.new("L", (W, 136), 18); ImageDraw.Draw(im).text((28, 62), text, 235, FONT, anchor="lm"); bars[text] = np.asarray(im)
    o = np.full((H, W), 18, "u1"); o[28:1052, 28:1052] = cv2.resize(f, (1024, 1024), interpolation=cv2.INTER_NEAREST); o[1052:] = bars[text]; p.stdin.write(o.tobytes())
p.stdin.close(); p.wait()
