# LIVE FEED - real chest-camera motion statistics from the analysed clips.
# Units: degrees, assuming Axon Body 3 equidistant fisheye ~146 deg diagonal -> ~5.1 px/deg at 640 px wide.
import sys, os, glob
import numpy as np
PX_PER_DEG = 5.1
allw = []
for p in sorted(glob.glob(os.path.join(sys.argv[1], "*.npz"))):
    d = np.load(p); fps = float(d["fps"])
    dx = d["dx"] / PX_PER_DEG; dy = d["dy"] / PX_PER_DEG
    ok = (np.abs(dx) < 15) & (np.abs(dy) < 15) & (d["luma"] > 25)   # drop cuts/garbage
    win = int(4 * fps); walk = []
    for s in range(0, len(dx) - win, win // 2):
        if ok[s:s+win].mean() < 0.95:
            continue
        y = np.cumsum(np.where(ok[s:s+win], dy[s:s+win], 0)); y = y - np.polyval(np.polyfit(np.arange(win), y, 2), np.arange(win))
        x = np.cumsum(np.where(ok[s:s+win], dx[s:s+win], 0)); x = x - np.polyval(np.polyfit(np.arange(win), x, 2), np.arange(win))
        F = np.abs(np.fft.rfft(y * np.hanning(win))); fr = np.fft.rfftfreq(win, 1 / fps)
        band = (fr > 1.3) & (fr < 3.5)
        k = np.argmax(F * band); ratio = F[k] / (np.median(F[band]) + 1e-9)
        if ratio > 4:   # clear step rhythm
            walk.append((fr[k], y.std(), x.std(), np.abs(dy[s:s+win]).mean() * fps, np.abs(dx[s:s+win]).mean() * fps))
    sp = np.hypot(dx[ok], dy[ok]) * fps
    print(os.path.basename(p)[:30], f"angular speed deg/s median {np.median(sp):5.1f} p90 {np.percentile(sp,90):5.1f} p99 {np.percentile(sp,99):6.1f}")
    if walk:
        w = np.array(walk); allw.append(w)
        print(f"   {len(w)} rhythmic (walking/running) windows: step freq {np.median(w[:,0]):.2f} Hz, pitch sway SD {np.median(w[:,1]):.2f} deg, yaw SD {np.median(w[:,2]):.2f} deg, mean |pitch rate| {np.median(w[:,3]):.1f} deg/s")
if allw:
    w = np.vstack(allw)
    print("ALL rhythmic windows", len(w), f"step {np.median(w[:,0]):.2f} Hz (IQR {np.percentile(w[:,0],25):.2f}-{np.percentile(w[:,0],75):.2f}), pitch SD {np.median(w[:,1]):.2f} deg (IQR {np.percentile(w[:,1],25):.2f}-{np.percentile(w[:,1],75):.2f}), yaw SD {np.median(w[:,2]):.2f} deg")
    lo = w[w[:,0] < 2.4]; hi = w[w[:,0] >= 2.4]
    for name, q in (("walk (<2.4 Hz)", lo), ("run (>=2.4 Hz)", hi)):
        if len(q):
            print(f"  {name}: n={len(q)} pitch SD {np.median(q[:,1]):.2f} deg, yaw SD {np.median(q[:,2]):.2f} deg, pitch rate {np.median(q[:,3]):.1f} deg/s")
