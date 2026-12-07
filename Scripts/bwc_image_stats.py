# LIVE FEED - image statistics of night bodycam frames vs game screenshots (all scaled to 640x360).
# python -I bwc_image_stats.py <clips dir> <game screenshot>...
import sys, os, glob
import cv2
import numpy as np

def stats(img):
    img = cv2.resize(img, (640, 360), interpolation=cv2.INTER_AREA)
    img[:40, 380:] = 0   # overlay text area
    g = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY).astype(np.float32)
    hp = g - cv2.GaussianBlur(g, (0, 0), 1.5)
    dark = (cv2.GaussianBlur(g, (0, 0), 3) < 50) & (cv2.GaussianBlur(g, (0, 0), 3) > 8)
    hsv = cv2.cvtColor(img, cv2.COLOR_BGR2HSV)
    lap = cv2.Laplacian(g, cv2.CV_32F)
    return dict(noise=hp[dark].std() if dark.sum() > 500 else np.nan, black=np.percentile(g, 2), median=np.median(g),
                clip=(g > 250).mean() * 100, sat=hsv[..., 1][g > 30].mean(), sharp=np.percentile(np.abs(lap), 99))

rows = {}
for clip in sorted(glob.glob(os.path.join(sys.argv[1], "*.mp4"))):
    cap = cv2.VideoCapture(clip); n = int(cap.get(cv2.CAP_PROP_FRAME_COUNT)); acc = []
    for f in np.linspace(n * 0.05, n * 0.95, 60).astype(int):
        cap.set(cv2.CAP_PROP_POS_FRAMES, f); ok, img = cap.read()
        if ok and cv2.cvtColor(img, cv2.COLOR_BGR2GRAY).mean() < 70:
            acc.append(stats(img))
    if acc:
        rows[os.path.basename(clip)[:24] + f" ({len(acc)} night fr)"] = {k: np.nanmedian([a[k] for a in acc]) for k in acc[0]}
for shot in sys.argv[2:]:
    rows["GAME " + os.path.basename(shot)] = stats(cv2.imread(shot))
print(f"{'source':44s} noise  black median clip%  sat  sharp99")
for k, v in rows.items():
    print(f"{k:44s} {v['noise']:5.2f} {v['black']:5.1f} {v['median']:6.1f} {v['clip']:5.2f} {v['sat']:5.1f} {v['sharp']:6.1f}")
