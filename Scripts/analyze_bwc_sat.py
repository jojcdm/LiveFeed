# LIVE FEED - per frame, count near-white pixels per 36 row bands and 8 column bands (muzzle flash saturates).
import sys
import cv2
import numpy as np
cap = cv2.VideoCapture(sys.argv[1]); out = []
while True:
    ok, f = cap.read()
    if not ok:
        break
    s = cv2.resize(f, (320, 180), interpolation=cv2.INTER_AREA)
    g = s.max(axis=2)
    m = (g > 235).astype(np.float32)
    m[:22, 150:] = 0   # burned-in overlay text
    out.append(cv2.resize(m, (8, 36), interpolation=cv2.INTER_AREA))
np.save(sys.argv[2], np.array(out, dtype=np.float32))
