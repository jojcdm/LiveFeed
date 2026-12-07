# LIVE FEED - gunshots are broadband cracks: rank impulses by high-pass (>3 kHz) peak over background.
import sys, os, glob
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

sos = butter(4, 3000, "highpass", fs=48000, output="sos")
for path in sorted(glob.glob(os.path.join(sys.argv[1], "*.wav"))):
    sr, x = wavfile.read(path); x = x.astype(np.float32) / 32768
    h = sosfilt(sos, x)
    hop = sr // 200; m = len(x) // hop
    hp = np.abs(h[:m*hop].reshape(m, hop)).max(1)
    hr = np.sqrt((h[:m*hop].reshape(m, hop) ** 2).mean(1)) + 1e-7
    fp = np.abs(x[:m*hop].reshape(m, hop)).max(1)
    ev = []
    for i in range(200, m - 50):
        bg = np.median(hr[i-200:i-4])
        if bg < 1e-5:
            continue
        r = hp[i] / bg
        if r > 40 and hp[i] == hp[i-10:i+11].max():
            # duration of HF burst above 10% of its peak
            j = i
            while j < i + 60 and hp[j] > 0.1 * hp[i]:
                j += 1
            ev.append((r, i * hop / sr, hp[i], fp[i], (j - i) * 5))
    ev.sort(reverse=True)
    print(os.path.basename(path))
    for r, t, p, f, dur in sorted(ev[:12], key=lambda e: e[1]):
        print(f"  t={t:8.3f}s  HF peak {p:.2f} x{r:5.0f}  full-band {f:.2f}  HF tail {dur} ms")
