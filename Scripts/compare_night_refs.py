# LIVE FEED - compare motel captures against the night reference photos in Jack's asset pack (2026-12-10).
# The photos are phone/DSLR stills (different exposure and tone curve from a bodycam), so only ratios are compared:
#   light colour   mean rgb of the brightest 2% (not clipped), as r/g and b/g
#   key/fill       luminance ratio of the 95th to the 25th percentile (how hard the pools fall into dark)
#   dark share     fraction of the frame below 8% luminance
#   shadow tint    b/g and r/g of the 10-30th percentile band
# Run: python -I Scripts/compare_night_refs.py <refs dir> <captures dir>  (captures: a playtest motel folder)
import glob
import os
import sys

import numpy as np
from PIL import Image

REFS = {
    "motel_room_bedside_lamp_nightstand": "room",
    "motel_room_dim_lamp_tv": "room",
    "motel_walkway_night_iphone14": "walkway",
    "parking_lot_rain_night_wikimedia": "lot",
}
CAPS = {"room": ("room_light_on", "room_walk", "room_scan"), "walkway": ("walkway_walk", "walkway_corner"),
        "lot": ("lot_walk", "lot_scan")}


def lin(a):
    a = a / 255.0
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)


def stats(path):
    im = Image.open(path).convert("RGB")
    im.thumbnail((960, 960))
    a = np.asarray(im, dtype=np.float64)
    h = a.shape[0]
    a = a[int(h * 0.06):int(h * 0.94)]      # off the overlay text of the captures
    rgb = lin(a)
    y = rgb @ np.array([0.2126, 0.7152, 0.0722])
    flat = y.ravel()
    p = np.percentile(flat, [10, 25, 30, 95, 98])
    hi = (y >= p[4]) & (a.max(axis=2) < 250)
    if hi.sum() < 50:
        hi = y >= p[3]
    band = (y >= p[0]) & (y <= p[2])
    def ratio(mask):
        m = rgb[mask].mean(axis=0) + 1e-6
        return m[0] / m[1], m[2] / m[1]
    lr, lb = ratio(hi)
    sr, sb = ratio(band) if band.sum() > 50 else (float("nan"), float("nan"))
    return dict(light_rg=lr, light_bg=lb, key_fill=p[3] / max(p[1], 1e-4), dark=float((y < 0.08 ** 2.2).mean()),
                shadow_rg=sr, shadow_bg=sb)


def fmt(d):
    return (f"light r/g {d['light_rg']:.2f} b/g {d['light_bg']:.2f} | key/fill {d['key_fill']:6.1f} | dark {d['dark'] * 100:4.0f}% "
            f"| shadow r/g {d['shadow_rg']:.2f} b/g {d['shadow_bg']:.2f}")


def mean(ds):
    return {k: float(np.nanmean([d[k] for d in ds])) for k in ds[0]}


def main():
    refs, caps = sys.argv[1], sys.argv[2]
    for name, area in REFS.items():
        f = os.path.join(refs, name + ".jpg")
        if os.path.exists(f):
            print(f"REF  {area:8s} {name[:34]:34s} {fmt(stats(f))}")
    for area, steps in CAPS.items():
        files = [f for s in steps for f in glob.glob(os.path.join(caps, f"*_{s}.png"))]
        if files:
            print(f"GAME {area:8s} {len(files):3d} frames {'':23s} {fmt(mean([stats(f) for f in files]))}")


main()
