# LIVE FEED - find muzzle-flash candidates in analysed bodycam clips: short (1-2 frame) brightness spikes,
# whole-frame or in a horizontal band of rows (rolling shutter).
import sys, glob, os
import numpy as np

for path in sorted(glob.glob(os.path.join(sys.argv[1], "*.npz"))):
    d = np.load(path)
    rows, fps = d["rows"], float(d["fps"])
    n = len(rows)
    score = np.zeros(n)
    for t in range(4, n - 5):
        base = np.median(np.concatenate([rows[t-4:t-1], rows[t+3:t+6]]), axis=0)
        cur = np.maximum(rows[t], rows[t+1]) if False else rows[t]
        diff = cur - base
        score[t] = np.sort(diff)[-6:].mean()   # strongest ~1/6 of rows
    # local maxima only
    cand = [t for t in range(5, n - 5) if score[t] == score[t-3:t+4].max() and score[t] > 12]
    cand = sorted(cand, key=lambda t: -score[t])[:15]
    print(os.path.basename(path), f"{fps:.2f} fps")
    for t in sorted(cand):
        diff = rows[t] - np.median(np.concatenate([rows[t-4:t-1], rows[t+3:t+6]]), axis=0)
        lit = np.where(diff > max(6, 0.4 * diff.max()))[0]
        nxt = (rows[t+1] - np.median(np.concatenate([rows[t-4:t-1], rows[t+3:t+6]]), axis=0)).max()
        print(f"  frame {t:6d}  t={t/fps:7.2f}s  score {score[t]:5.1f}  rows {lit.min() if len(lit) else -1:2d}-{lit.max() if len(lit) else -1:2d}/36"
              f"  next-frame peak {nxt:5.1f}  luma {d['luma'][t-1]:.0f}->{d['luma'][t]:.0f}->{d['luma'][t+1]:.0f}->{d['luma'][t+3]:.0f}")
