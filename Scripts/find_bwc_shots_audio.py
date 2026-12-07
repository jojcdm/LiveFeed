# LIVE FEED - find gunshot candidates in bodycam audio: very fast-rising, near-clipping impulses.
import sys, glob, os
import numpy as np
from scipy.io import wavfile

for path in sorted(glob.glob(os.path.join(sys.argv[1], "*.wav"))):
    sr, x = wavfile.read(path)
    x = x.astype(np.float32) / 32768.0
    hop = int(sr * 0.005)
    n = len(x) // hop
    fr = x[:n * hop].reshape(n, hop)
    peak = np.abs(fr).max(axis=1)
    rms = np.sqrt((fr ** 2).mean(axis=1)) + 1e-6
    ev = []
    for i in range(100, n - 40):
        bg = np.median(rms[i - 100:i - 4])               # 0.5 s before
        rise = peak[i] / max(peak[i - 2:i].max(), 1e-4)  # jump within 10 ms
        if peak[i] > 0.35 and peak[i] / bg > 12 and rise > 2.5:
            if ev and i - ev[-1][0] < 16:                # 80 ms refractory
                continue
            # decay: how long until rms falls to 1/4 of the impulse rms
            j = i
            while j < min(n - 1, i + 100) and rms[j] > rms[i] * 0.25:
                j += 1
            clip = (np.abs(fr[i:i + 4]) > 0.98).sum()
            ev.append((i, peak[i], peak[i] / bg, (j - i) * 5, clip))
    print(os.path.basename(path), len(ev), "impulses")
    for i, p, r, dec, clip in ev:
        t = i * hop / sr
        print(f"  t={t:8.3f}s  peak {p:.2f}  x{r:5.0f} over bg  decay {dec:3d} ms  clipped samples {clip}")
