# LIVE FEED - contact sheets for one inspection route: the last picture of every step (6 for filmed steps), 3 x 4 a sheet.
#   python Scripts/route_sheets.py <round> <route>
import glob, os, re, sys
import cv2
import numpy as np
root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Playtest", "Realism_R" + sys.argv[1], sys.argv[2])
groups = {}
for p in sorted(glob.glob(root + "/frames/*.png")):
    groups.setdefault(re.sub(r"_\d{3}\.png$", "", os.path.basename(p)), []).append(p)
pick = []
for g in sorted(groups, key=lambda s: int(s.split("_")[0])):
    f = groups[g]
    pick += [f[int(i)] for i in np.linspace(0, len(f) - 1, 6)] if len(f) > 20 else [f[-1]]
for old in glob.glob(root + "/sheet_*.jpg"):
    os.remove(old)
for i in range(0, len(pick), 12):
    tiles = []
    for p in pick[i:i + 12]:
        t = cv2.resize(cv2.imread(p), (640, 360), interpolation=cv2.INTER_AREA)
        cv2.putText(t, os.path.basename(p)[:-4], (6, 352), 0, 0.5, (0, 0, 0), 3); cv2.putText(t, os.path.basename(p)[:-4], (6, 352), 0, 0.5, (80, 255, 255), 1)
        tiles.append(t)
    tiles += [np.zeros_like(tiles[0])] * (-len(tiles) % 3)
    cv2.imwrite(root + "/sheet_%02d.jpg" % (i // 12), np.vstack([np.hstack(tiles[k:k + 3]) for k in range(0, len(tiles), 3)]), [1, 85])
print(len(pick), "pictures on", (len(pick) + 11) // 12, "sheets")
