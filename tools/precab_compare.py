# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Anthony Charretier
"""What each amplifier gave its cabinet: the long-term spectrum with the cabinet's response taken out.
usage: python tools/precab_compare.py reference.wav reference_ir.wav render.wav render_cab.wav
(render_cab.wav: written by tools/djent_probe next to its render)"""
import sys
import numpy as np
import scipy.io.wavfile as w
import scipy.signal as s

C = [40 * 2 ** (k / 3) for k in range(0, 27)]


def load(p):
    sr, x = w.read(p)
    x = x.astype(float)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return sr, x / (np.abs(x).max() + 1e-12)


def bands(f, p):
    return np.array([p[(f >= c / 2 ** (1 / 6)) & (f < c * 2 ** (1 / 6))].mean() for c in C])


def ltas(path):
    sr, x = load(path)
    f, p = s.welch(x, sr, nperseg=8192)
    return bands(f, p)


def ir(path):
    sr, h = load(path)
    H = np.abs(np.fft.rfft(h, 65536)) ** 2
    return bands(np.fft.rfftfreq(65536, 1 / sr), H)


def norm(v):
    db = 10 * np.log10(v + 1e-30)
    return db - db[C.index(min(C, key=lambda c: abs(c - 1000)))]


ref = norm(ltas(sys.argv[1]) / ir(sys.argv[2]))
ours = norm(ltas(sys.argv[3]) / ir(sys.argv[4]))
print("  Hz  ref-amp  our-amp  diff   (dB, 0 at 1 kHz)")
for c, a, b in zip(C, ref, ours):
    print(f"{c:6.0f} {a:7.1f} {b:7.1f} {b - a:+6.1f}")
