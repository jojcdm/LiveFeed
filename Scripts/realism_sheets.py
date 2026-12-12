# LIVE FEED - labelled contact sheets and look statistics for one realism-loop round.
#   python Scripts/realism_sheets.py 0            sheets and stats for Saved/Playtest/Realism_R0
#   python Scripts/realism_sheets.py 1 0          the same, plus before/after pairs against round 0 (pairs_*.jpg)
import glob, os, re, sys
import cv2
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bwc_look_stats import stats  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Playtest")


def label(img, text, w=640):
    img = cv2.resize(img, (w, int(w * img.shape[0] / img.shape[1])), interpolation=cv2.INTER_AREA)
    cv2.rectangle(img, (0, 0), (9 * len(text) + 8, 20), (0, 0, 0), -1)
    cv2.putText(img, text, (4, 15), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (80, 255, 255), 1, cv2.LINE_AA)
    return img


def sheet(paths, out, cols=3, labels=None):
    tiles = [label(cv2.imread(p), (labels or {}).get(p, os.path.basename(p)[:-4])) for p in paths]
    while len(tiles) % cols:
        tiles.append(np.zeros_like(tiles[0]))
    rows = [np.hstack(tiles[i:i + cols]) for i in range(0, len(tiles), cols)]
    cv2.imwrite(out, np.vstack(rows), [cv2.IMWRITE_JPEG_QUALITY, 88])


def picks(folder):
    """Per step: up to 3 evenly spaced frames, or 6 for the 30 fps clips."""
    groups = {}
    for p in sorted(glob.glob(os.path.join(folder, "frames", "*.png"))):
        groups.setdefault(re.sub(r"_\d{3}\.png$", "", os.path.basename(p)), []).append(p)
    out = []
    for g in sorted(groups):
        f = groups[g]
        n = min(len(f), 6 if len(f) > 30 else 3)
        out += [f[int(round(i))] for i in np.linspace(0, len(f) - 1, n)]
    return out


def main():
    rnd = sys.argv[1]
    prev = sys.argv[2] if len(sys.argv) > 2 else None
    for lv in ("range", "motel"):
        folder = os.path.join(ROOT, "Realism_R" + rnd, lv)
        ps = picks(folder)
        if not ps:
            continue
        for old in glob.glob(os.path.join(folder, "sheet_*.jpg")):
            os.remove(old)
        for i in range(0, len(ps), 9):
            sheet(ps[i:i + 9], os.path.join(folder, "sheet_%02d.jpg" % (i // 9)))
        with open(os.path.join(folder, "stats.txt"), "w") as f:
            for p in ps:
                s = stats(cv2.imread(p))
                f.write(os.path.basename(p)[:-4].ljust(34) + str(s if not isinstance(s, dict) else {k: round(float(v), 2) for k, v in s.items()}) + "\n")
        if prev:
            seen, pairs, labels = set(), [], {}
            for p in ps:
                q = p.replace("Realism_R" + rnd, "Realism_R" + prev)
                step = re.sub(r"_\d{3}\.png$", "", os.path.basename(p))
                if step in seen or not os.path.exists(q):
                    continue
                seen.add(step)
                pairs += [q, p]
                labels[q] = "R%s %s" % (prev, os.path.basename(q)[:-4]); labels[p] = "R%s %s" % (rnd, os.path.basename(p)[:-4])
            for i in range(0, len(pairs), 8):
                sheet(pairs[i:i + 8], os.path.join(folder, "pairs_%02d.jpg" % (i // 8)), cols=2, labels=labels)
        print(lv, len(ps), "frames on sheets in", folder)


main()
