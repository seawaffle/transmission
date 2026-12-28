#!/usr/bin/env python3
"""Seven dealt sets, the damages and the works (MORE=1: RATE falling, and siblings), as an mp3 to listen to.  python3 -B tools/listen.py out.mp3 [seed]   needs ffmpeg"""
import os, subprocess, sys
from pathlib import Path
app = Path(__file__).resolve().parent.parent
subprocess.run([sys.executable, "-B", str(Path(os.environ.get("ENAGA") or app.parent / "enaga") / "tools/host_test.py"), str(app), "listen"], check=True, stdout=subprocess.DEVNULL)
print(subprocess.run(["./build/host-test/listen"], cwd=app, env={**os.environ, "SEED": sys.argv[2] if len(sys.argv) > 2 else "1"}, check=True, capture_output=True, text=True).stdout)
subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", "48000", "-ac", "2", "-i", str(app / "build/host-test/listen.f32"), "-b:a", "256k", sys.argv[1]], check=True)
