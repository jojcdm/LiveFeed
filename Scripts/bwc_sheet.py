# LIVE FEED - contact sheet of consecutive frames around a frame index (for visual inspection).
# python -I bwc_sheet.py clip.mp4 frame out.png [before] [count] [width]
import sys
import cv2
import numpy as np

src, f0, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
before = int(sys.argv[4]) if len(sys.argv) > 4 else 2
count = int(sys.argv[5]) if len(sys.argv) > 5 else 8
W = int(sys.argv[6]) if len(sys.argv) > 6 else 400
cap = cv2.VideoCapture(src)
start = max(0, f0 - before)
cap.set(cv2.CAP_PROP_POS_FRAMES, max(0, start - 60))
idx = max(0, start - 60)
frames = []
while len(frames) < count:
    ok, f = cap.read()
    if not ok:
        break
    if idx >= start:
        h = int(f.shape[0] * W / f.shape[1])
        s = cv2.resize(f, (W, h), interpolation=cv2.INTER_AREA)
        cv2.putText(s, f"{idx} ({idx - f0:+d})", (6, h - 8), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 255), 1)
        frames.append(s)
    idx += 1
cols = 4
rows = [np.hstack(frames[i:i+cols] + [np.zeros_like(frames[0])] * (cols - len(frames[i:i+cols]))) for i in range(0, len(frames), cols)]
cv2.imwrite(out, np.vstack(rows))
