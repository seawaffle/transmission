#!/usr/bin/env python3
"""How different the dealt sets sound, from build/host-test/sets.f32 (tests/deal.cpp, SETS=...): twelve seconds each.
Measures tone balance, how it moves, and the rhythm of its level, as the prototype did. python3 tools/variety.py"""
import sys
from pathlib import Path
import numpy as np
SR = 48000
def feature(x):
    m = x.mean(1); n = 1024
    F = abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(m, 2048)[::n] * np.hanning(2048))) ** 2; fr = np.fft.rfftfreq(2048, 1 / SR)
    ed = np.geomspace(60, 12000, 19); B = np.stack([F[:, (fr >= a) & (fr < b)].sum(1) for a, b in zip(ed, ed[1:])], 1)
    bal = np.log10(B.sum(0) / B.sum() + 1e-4); cen = (np.log2(fr[1:] + 1) * F[:, 1:]).sum(1) / (F[:, 1:].sum(1) + 1e-9); L = B.sum(1) + 1e-9; act = L > L.max() * 1e-4
    env = np.sqrt(np.square(m[:len(m) // 480 * 480].reshape(-1, 480)).mean(1)); env /= env.max() + 1e-9
    M = abs(np.fft.rfft(env - env.mean())) / len(env); mf = np.fft.rfftfreq(len(env), .01)
    mb = [np.log10(np.sqrt((M[(mf >= a) & (mf < b)] ** 2).sum()) + 3e-3) for a, b in ((.3, 1.5), (1.5, 4), (4, 9), (9, 20), (20, 50))]
    lm = np.log10(F.mean(0)[4:] + 1e-12)
    return np.concatenate([bal * .45, np.array(mb) * 1.6, [cen[act].std() * 1.2, (lm.mean() - np.log10(F.mean() + 1e-12)) * .5, env.mean() * 4]])
def spread(X):
    F = np.array([feature(x) for x in X]); D = np.linalg.norm(F[:, None] - F[None], axis=2); np.fill_diagonal(D, np.inf); N = D.min(1); D[np.isinf(D)] = np.nan
    return F, D, N
if __name__ == "__main__":
    p = sys.argv[1] if len(sys.argv) > 1 else str(Path(__file__).resolve().parent.parent / "build/host-test/sets.f32")
    x = np.fromfile(p, "f4").reshape(-1, 12 * SR, 2).astype(float); F, D, N = spread(x)
    print(f"{len(x)} sets: median distance {np.nanmedian(D):.2f}, to the nearest other {np.median(N):.2f} (least {N.min():.2f}); closer than 1.0 to another: {(N < 1).sum()}")
