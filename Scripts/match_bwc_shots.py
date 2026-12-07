# LIVE FEED - gunshot candidates where an audio impulse and a 1-2 frame video brightness spike coincide.
import sys, os, glob
import numpy as np
from scipy.io import wavfile

root = sys.argv[1]
for npz in sorted(glob.glob(os.path.join(root, "analysis", "*.npz"))):
    name = os.path.splitext(os.path.basename(npz))[0]
    d = np.load(npz); rows = d["rows"]; fps = float(d["fps"]); n = len(rows)
    sr, x = wavfile.read(os.path.join(root, "audio", name + ".wav")); x = x.astype(np.float32) / 32768
    hop = sr // 200; m = len(x) // hop
    fr = x[:m * hop].reshape(m, hop); peak = np.abs(fr).max(1); rms = np.sqrt((fr ** 2).mean(1)) + 1e-6
    spike = np.zeros(n)
    for t in range(4, n - 5):
        base = np.median(np.concatenate([rows[t-4:t-1], rows[t+3:t+6]]), axis=0)
        spike[t] = np.sort(rows[t] - base)[-6:].mean()
    hits = []
    for i in range(100, m - 40):
        bg = np.median(rms[i-100:i-4])
        if bg < 1e-4:   # pre-event buffer: no audio
            continue
        if peak[i] > 0.5 and peak[i] / bg > 15 and peak[i] / max(peak[i-2:i].max(), 1e-4) > 2.5:
            if hits and i - hits[-1][0] < 16:
                continue
            t = i * hop / sr; f = int(round(t * fps))
            w = spike[max(0, f-3):f+4]
            if len(w) and w.max() > 25:
                hits.append((i, t, f, peak[i], peak[i] / bg, w.max(), max(0, f-3) + int(w.argmax()) - f))
    print(name, len(hits))
    for i, t, f, p, r, s, off in hits:
        print(f"  t={t:8.3f}s frame {f:6d}  audio {p:.2f} (x{r:4.0f})  video spike {s:5.1f} at {off:+d} frames")
