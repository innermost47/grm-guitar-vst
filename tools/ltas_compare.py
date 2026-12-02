# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Anthony Charretier
"""Third-octave long-term spectra of renders against a reference recording, dB of each one's total (40 Hz-16 kHz).

Usage: python tools/ltas_compare.py reference.wav render.wav [render.wav...]
"""
import sys
import numpy as np
import scipy.io.wavfile as w
import scipy.signal as s


def load(p):
    sr, x = w.read(p)
    x = x.astype(float)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return sr, x / (np.abs(x).max() + 1e-12)


CENTRES = [40 * 2 ** (k / 3) for k in range(0, 27)]


def ltas(path):
    sr, x = load(path)
    f, p = s.welch(x, sr, nperseg=8192)
    tot = p[(f > 40) & (f < 16000)].sum()
    crest = 20 * np.log10(1 / np.sqrt((x ** 2).mean()))
    return [10 * np.log10(p[(f >= c / 2 ** (1 / 6)) & (f < c * 2 ** (1 / 6))].sum() / tot + 1e-20) for c in CENTRES], crest


ref, rc = ltas(sys.argv[1])
rows = [(p,) + ltas(p) for p in sys.argv[2:]]
print("  Hz    ref " + " ".join(f"{i:>6d}" for i in range(len(rows))))
for k, c in enumerate(CENTRES):
    print(f"{c:5.0f} {ref[k]:6.1f} " + " ".join(f"{r[1][k] - ref[k]:+6.1f}" for r in rows))
print(f"crest {rc:5.1f} " + " ".join(f"{r[2]:6.1f}" for r in rows))
for i, r in enumerate(rows):
    err = np.sqrt(np.mean([(a - b) ** 2 for a, b in zip(r[1][3:24], ref[3:24])]))
    print(f"{i}: {r[0]}  rms difference 63 Hz-10 kHz {err:.1f} dB")
