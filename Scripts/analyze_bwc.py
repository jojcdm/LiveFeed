# LIVE FEED - per-frame measurements of real body-worn-camera clips (reference only, clips are not in the repo).
# Usage: python -I analyze_bwc.py <clip.mp4> <out.npz>
# Stores per frame: mean luma, 36-row luma profile, global translation between frames (phase correlation, px at
# 640 wide), rotation estimate, sharpness, and per-channel means.
import sys
import cv2
import numpy as np

src, dst = sys.argv[1], sys.argv[2]
cap = cv2.VideoCapture(src)
fps = cap.get(cv2.CAP_PROP_FPS)
n = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
src_w = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
W = 320
luma, rows, dx, dy, rot, sharp, rgb = [], [], [], [], [], [], []
prev = None
win = None
while True:
    ok, f = cap.read()
    if not ok:
        break
    h = int(f.shape[0] * W / f.shape[1])
    s = cv2.resize(f, (W, h), interpolation=cv2.INTER_AREA)
    g = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.float32)
    # mask burned-in timestamp/overlay band at top (Axon draws text at top right)
    luma.append(g.mean())
    rows.append(cv2.resize(g.mean(axis=1, keepdims=True), (1, 36), interpolation=cv2.INTER_AREA).ravel())
    rgb.append(s.reshape(-1, 3).mean(axis=0)[::-1])
    sharp.append(cv2.Laplacian(g, cv2.CV_32F).var())
    c = g[int(h * 0.12):, :]   # skip overlay text
    if win is None:
        win = cv2.createHanningWindow((c.shape[1], c.shape[0]), cv2.CV_32F)
    if prev is not None:
        (sx, sy), _ = cv2.phaseCorrelate(prev, c, win)
        # rotation: log-polar phase correlation of magnitude spectra is overkill; use left/right halves' vertical shift
        half = c.shape[1] // 2
        (_, ly), _ = cv2.phaseCorrelate(prev[:, :half], c[:, :half])
        (_, ry), _ = cv2.phaseCorrelate(prev[:, half:], c[:, half:])
        dx.append(sx * 2); dy.append(sy * 2); rot.append((ry - ly) * 2 / (half * 2))
    else:
        dx.append(0); dy.append(0); rot.append(0)
    prev = c
np.savez_compressed(dst, fps=fps, luma=np.array(luma), rows=np.array(rows), dx=np.array(dx), dy=np.array(dy),
                    rot=np.array(rot), sharp=np.array(sharp), rgb=np.array(rgb), size=np.array([src_w]))
print(src, fps, len(luma), "frames")
