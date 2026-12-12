# LIVE FEED - image-look statistics, real bodycam clips vs game screenshots (numbers only; writes no frames).
# python -I bwc_look_stats.py <clips dir> <game screenshot>...
#
# Per frame (scaled to 640x360 unless noted; the burned-in overlay corner is masked):
#   median, black (2nd pct), white (98th pct) brightness 0-255; clip% (> 250)
#   sat     mean HSV saturation where not dark
#   sharp   99th percentile |Laplacian| (edge crispness)
#   detail  share of high-frequency energy in mid-tone areas (fine texture surviving compression)
#   noise   high-pass std in flat dark areas (sensor noise)
#   block   8x8 block-edge step vs inside-block step at the native size (H.264 blocking; 1.0 = none)
#   cast    mean (R - B) in mid-tones (+ = warm)
# Frames are split into "lit" (median >= 60: indoor lights, day) and "dark"; the game's range is "lit".
import glob
import os
import sys

import cv2
import numpy as np


def blockiness(g):
    g = g.astype(np.float32)
    dx = np.abs(np.diff(g, axis=1))
    cols = np.arange(dx.shape[1])
    edge = dx[:, (cols % 8) == 7].mean()
    inner = dx[:, (cols % 8) != 7].mean()
    return edge / max(inner, 1e-3)


def stats(img):
    h, w = img.shape[:2]
    full = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    block = blockiness(full[int(h * 0.15):, : int(w * 0.6)])
    img = cv2.resize(img, (640, 360), interpolation=cv2.INTER_AREA)
    img[:40, 380:] = 0   # overlay text
    g = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY).astype(np.float32)
    keep = np.ones_like(g, bool)
    keep[:40, 380:] = False
    sm = cv2.GaussianBlur(g, (0, 0), 3)
    hp = g - cv2.GaussianBlur(g, (0, 0), 1.5)
    dark = (sm < 50) & (sm > 8) & keep
    mid = (sm > 50) & (sm < 200) & keep
    lap = np.abs(cv2.Laplacian(g, cv2.CV_32F))[keep]
    hsv = cv2.cvtColor(img, cv2.COLOR_BGR2HSV)
    b, _, r = [c.astype(np.float32) for c in cv2.split(img)]
    band = g - cv2.GaussianBlur(g, (0, 0), 4)
    return dict(
        median=np.median(g[keep]), black=np.percentile(g[keep], 2), white=np.percentile(g[keep], 98),
        clip=(g[keep] > 250).mean() * 100, sat=hsv[..., 1][(g > 30) & keep].mean(),
        sharp=np.percentile(lap, 99),
        detail=(hp[mid].std() / max(band[mid].std(), 1e-3)) if mid.sum() > 2000 else np.nan,
        noise=hp[dark].std() if dark.sum() > 500 else np.nan,
        block=block, cast=(r - b)[mid].mean() if mid.sum() > 2000 else np.nan)


KEYS = ["median", "black", "white", "clip", "sat", "sharp", "detail", "noise", "block", "cast"]


def show(name, d):
    print(f"{name:40s} " + " ".join(f"{d[k]:6.2f}" for k in KEYS))


if __name__ == "__main__":
    print(f"{'source':40s} " + " ".join(f"{k:>6s}" for k in KEYS))
    for clip in sorted(glob.glob(os.path.join(sys.argv[1], "*.mp4"))):
        cap = cv2.VideoCapture(clip)
        n = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
        lit, dark = [], []
        for f in np.linspace(n * 0.03, n * 0.97, 90).astype(int):
            cap.set(cv2.CAP_PROP_POS_FRAMES, f)
            ok, img = cap.read()
            if not ok:
                continue
            s = stats(img)
            (lit if s["median"] >= 60 else dark).append(s)
        for tag, acc in (("lit", lit), ("dark", dark)):
            if len(acc) >= 5:
                show(f"{os.path.basename(clip)[:24]} {tag} ({len(acc)})", {k: np.nanmedian([a[k] for a in acc]) for k in KEYS})
    for shot in sys.argv[2:]:
        show("GAME " + os.path.basename(os.path.dirname(shot))[-12:] + "/" + os.path.basename(shot)[:18], stats(cv2.imread(shot)))
