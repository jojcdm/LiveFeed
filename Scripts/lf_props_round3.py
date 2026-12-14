# LIVE FEED - meshes and art for round 3's environment fixes (E3-01 diner and fuel station; more groups below).
# Plain Python (numpy, Pillow, OpenCV), uses lf_props_exterior's mesh builder:
#   python Scripts/lf_props_round3.py [group ...]      writes Saved/Round3/src/*.obj and *.png
# Scripts/place_round3.py imports them into /Game/LiveFeed/Round3 and puts them in the maps. One mesh per material; names on signs are invented.
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lf_props_exterior import Mesh, dot, norm, value_noise  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Saved", "Round3", "src")


class TMesh(Mesh):
    """Mesh with its own UVs: faces added by quad() or sheet() carry an image rectangle, the rest get UVs in metres."""
    def __init__(self):
        super().__init__()
        self.uv = {}

    def quad(self, p, r, flip=False):
        """p: the four corners, top pair first, clockwise seen from the front on paper. Unreal's Y runs the other way round, so there the
        first corner is the top right one and the picture r (u0, v0, u1, v1; v down, 0-1) is turned to read right in the game."""
        n = len(self.v)
        self.v += [tuple(q) for q in p]
        f = (n + 3, n + 2, n + 1, n)                       # counter-clockwise from the front
        self.uv[len(self.f)] = {n: (r[2], r[1]), n + 1: (r[0], r[1]), n + 2: (r[0], r[3]), n + 3: (r[2], r[3])}
        self.f.append(tuple(reversed(f)) if flip else f)
        return self

    def sheet(self, nu, nv, fn, r=(0, 0, 1, 1), flip=False):
        """A bent sheet fn(u, v), v down the picture, with an image rectangle over it."""
        n = len(self.v)
        self.v += [tuple(fn(i / nu, j / nv)) for j in range(nv + 1) for i in range(nu + 1)]
        U = lambda k: r[2] - (r[2] - r[0]) * k / nu                               # turned, as in quad()
        V = lambda k: r[1] + (r[3] - r[1]) * k / nv
        for j in range(nv):
            for i in range(nu):
                a = n + j * (nu + 1) + i
                f = (a + nu + 1, a + nu + 2, a + 1, a)
                self.uv[len(self.f)] = {a: (U(i), V(j)), a + 1: (U(i + 1), V(j)), a + nu + 2: (U(i + 1), V(j + 1)), a + nu + 1: (U(i), V(j + 1))}
                self.f.append(tuple(reversed(f)) if flip else f)
        return self


def write(mesh, name, smooth=40.0):
    uvs = getattr(mesh, "uv", {})
    key, vid, fn, around = {}, [], [], {}
    for p in mesh.v:
        vid.append(key.setdefault(tuple(round(c * 200) for c in p), len(key)))
    for fi, f in enumerate(mesh.f):
        n = [0.0, 0.0, 0.0]
        for i in range(len(f)):
            a, b = mesh.v[f[i]], mesh.v[f[(i + 1) % len(f)]]
            n[0] += (a[1] - b[1]) * (a[2] + b[2])
            n[1] += (a[2] - b[2]) * (a[0] + b[0])
            n[2] += (a[0] - b[0]) * (a[1] + b[1])
        fn.append(tuple(q / 2 for q in n))
        for i in f:
            around.setdefault(vid[i], []).append(fi)
    un = [norm(n) for n in fn]
    cs = math.cos(math.radians(smooth))
    out, vn, vt, fl = ["# LIVE FEED lf_props_round3.py"], [], [], []
    out += ["v %.4f %.4f %.4f" % (p[0], -p[1], p[2]) for p in mesh.v]
    for fi, f in enumerate(mesh.f):
        ax = max(range(3), key=lambda k: abs(un[fi][k]))
        ua, va = [(1, 2), (0, 2), (0, 1)][ax]
        c = []
        for i in f:
            acc = [0.0, 0.0, 0.0]
            for g in around[vid[i]]:
                if dot(un[g], un[fi]) >= cs:
                    acc = [acc[k] + fn[g][k] for k in range(3)]
            n = norm(acc)
            vn.append("vn %.4f %.4f %.4f" % (n[0], -n[1], n[2]))
            if fi in uvs:
                u, v = uvs[fi][i]
                vt.append("vt %.5f %.5f" % (u, 1 - v))
            else:
                vt.append("vt %.4f %.4f" % (mesh.v[i][ua] / 100.0, mesh.v[i][va] / 100.0))
            c.append("%d/%d/%d" % (i + 1, len(vt), len(vn)))
        fl.append("f " + " ".join(reversed(c)))
    os.makedirs(SRC, exist_ok=True)
    with open(os.path.join(SRC, name + ".obj"), "w") as h:
        h.write("\n".join(out + vt + vn + fl) + "\n")
    return sum(len(f) - 2 for f in mesh.f)


# ---------------------------------------------------------------------------------------------------------------
# The shop art sheet: 4096 x 4096, cells in pixels
# ---------------------------------------------------------------------------------------------------------------
CELL = {"menu0": (0, 0, 1024, 512), "menu1": (1024, 0, 2048, 512), "menu2": (2048, 0, 3072, 512), "open": (3072, 0, 4096, 512),
        "shelf": (0, 512, 2048, 1536), "cooler": (2048, 512, 4096, 1536), "pump": (0, 1536, 1024, 3584),
        "post0": (1024, 1536, 1536, 2304), "post1": (1536, 1536, 2048, 2304), "post2": (2048, 1536, 2560, 2304), "post3": (2560, 1536, 3072, 2304),
        "pass": (3072, 1536, 4096, 2048), "floor": (3072, 2048, 4096, 3072), "bar": (1024, 2304, 3072, 3072), "hours": (1024, 3072, 1536, 3584),
        "panel": (3072, 3072, 4096, 3584), "shelf2": (1536, 3072, 3072, 3584),
        "fasciaG": (0, 3584, 4096, 3840), "fasciaD": (0, 3840, 4096, 4096)}


def C(name, pad=2):
    a = CELL[name]
    return ((a[0] + pad) / 4096, (a[1] + pad) / 4096, (a[2] - pad) / 4096, (a[3] - pad) / 4096)


BLK, SCR = ("ariblk.ttf", "arialbd.ttf"), ("segoescb.ttf", "georgiab.ttf")


def font(sz, names=("arialbd.ttf",)):
    from PIL import ImageFont
    for n in names:
        try:
            return ImageFont.truetype(n, sz)
        except OSError:
            pass
    return ImageFont.load_default()


def fbm(w, h, base=4, octaves=5, seed=0):
    """0-1 cloud noise; base = features across the width."""
    import cv2
    import numpy as np
    g = np.random.default_rng(seed)
    out, amp, tot = np.zeros((h, w), np.float32), 1.0, 0.0
    for o in range(octaves):
        n = base * 2 ** o
        out += amp * cv2.resize(g.random((max(int(round(n * h / w)), 2), n)).astype(np.float32), (w, h), interpolation=cv2.INTER_CUBIC)
        tot += amp
        amp *= 0.5
    return out / tot


def goods(w, h, rows, seed, cold=False):
    """Shelves of packs: boxes, bags, cans and bottles with labels, each with its own shade, gaps and price strips."""
    import numpy as np
    from PIL import Image, ImageDraw
    r = random.Random(seed)
    im = Image.new("RGB", (w, h), (16, 17, 18) if not cold else (150, 168, 178))
    d = ImageDraw.Draw(im)
    pal = [(178, 30, 28), (214, 150, 24), (28, 74, 150), (30, 120, 58), (230, 226, 214), (96, 44, 120), (236, 100, 20), (16, 120, 140), (60, 34, 22), (190, 196, 200)]
    rh = h / rows
    for j in range(rows):
        base, x = (j + 1) * rh - rh * .13, 6
        while x < w - 10:
            c = r.choice(pal)
            kind = r.choice(("bottle", "can")) if cold else r.choice(("box", "bag", "can", "box"))
            pw = {"box": r.uniform(.34, .62), "bag": r.uniform(.45, .65), "can": .27, "bottle": .24}[kind] * rh
            ph = {"box": r.uniform(.55, .80), "bag": r.uniform(.6, .78), "can": .42, "bottle": .80}[kind] * rh
            for _ in range(r.randint(2, 5)):
                if x + pw > w - 6 or r.random() < .07:
                    x += pw * .6
                    break
                s = r.uniform(.75, 1.05)
                cc = tuple(int(q * s) for q in c)
                top = base - ph
                pale = tuple(min(255, int(q * .35 + 160)) for q in c)
                if kind == "bottle":
                    d.rounded_rectangle((x, base - ph * .74, x + pw - 3, base), pw * .2, fill=cc)
                    d.rectangle((x + pw * .33, top, x + pw * .60, base - ph * .7), fill=cc)
                    d.rectangle((x + pw * .31, top, x + pw * .62, base - ph * .94), fill=(225, 225, 225))
                    d.rectangle((x, base - ph * .5, x + pw - 3, base - ph * .24), fill=pale)
                else:
                    d.rounded_rectangle((x, top, x + pw - 3, base), pw * (.12 if kind != "box" else .02), fill=cc)
                    d.ellipse((x + pw * .12, base - ph * .78, x + pw * .86, base - ph * .4), fill=pale)
                    d.rectangle((x + pw * .2, base - ph * .3, x + pw * .78, base - ph * .22), fill=tuple(int(q * .5) for q in cc))
                    d.text((x + pw * .48, base - ph * .59), r.choice(("ZIP", "MESA", "CRUNCH", "JAX", "SOL", "TUFF", "OK!", "DUKE")), font=font(max(int(pw * .2), 8)), fill=tuple(int(q * .45) for q in c), anchor="mm")
                    d.rectangle((x, top + 3, x + pw * .07, base), fill=tuple(min(255, int(q * 1.25 + 14)) for q in cc))
                d.rectangle((x + pw * .88, top + 4, x + pw - 3, base), fill=tuple(int(q * .55) for q in cc))
                x += pw
        d.rectangle((0, base, w, base + rh * .10), fill=(205, 206, 200) if not cold else (225, 232, 236))
        for p in range(int(w / 90)):
            d.rectangle((20 + p * 90, base + rh * .015, 62 + p * 90, base + rh * .085), fill=r.choice(((250, 250, 244), (250, 220, 60))))
        if not cold:                                                                # shadow under the shelf above
            a = np.asarray(im).astype(np.float32).copy()
            y0, k = int(j * rh), int(rh * .33)
            a[y0:y0 + k] *= np.linspace(.35, 1, k)[:, None, None]
            im = Image.fromarray(a.clip(0, 255).astype(np.uint8))
            d = ImageDraw.Draw(im)
    return im


def shop_art():
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    sh = Image.new("RGB", (4096, 4096), (40, 40, 40))
    R = random.Random(31)

    def new(name, bg):
        a = CELL[name]
        im = Image.new("RGB", (a[2] - a[0], a[3] - a[1]), bg)
        return im, ImageDraw.Draw(im)

    def paste(name, im):
        a = CELL[name]
        sh.paste(im.resize((a[2] - a[0], a[3] - a[1]), Image.LANCZOS), a[:2])
    # menu boards: items, prices and a plate of food
    items = (("BREAKFAST ALL DAY", (("Two Eggs Any Style", "6.95"), ("Short Stack", "5.75"), ("Huevos Rancheros", "8.50"), ("Biscuits & Gravy", "7.25"), ("Steak & Eggs", "12.95"), ("Side Bacon", "3.25"))),
             ("BURGERS & MELTS", (("Rosalie Burger", "9.25"), ("Patty Melt", "9.75"), ("Green Chile Melt", "10.50"), ("Club Sandwich", "8.95"), ("Chicken Fried Steak", "11.50"), ("Fries / Rings", "3.50"))),
             ("PIE  COFFEE  SHAKES", (("Apple Pie", "4.25"), ("Pecan Pie", "4.75"), ("Bottomless Coffee", "2.10"), ("Malted Shake", "5.25"), ("Iced Tea", "2.25"), ("Soft Drinks", "2.25"))))
    for k, (t, rows) in enumerate(items):
        im, d = new(f"menu{k}", (238, 226, 200))
        d.rectangle((0, 0, 1024, 92), fill=(150, 24, 22))
        d.text((28, 46), t, font=font(58, BLK), fill=(250, 240, 220), anchor="lm")
        for i, (a, b) in enumerate(rows):
            d.text((30, 132 + i * 62), a, font=font(40), fill=(44, 30, 24), anchor="lm")
            d.text((660, 132 + i * 62), b, font=font(40), fill=(140, 22, 20), anchor="rm")
        cx, cy = 850, 300
        d.ellipse((cx - 150, cy - 100, cx + 150, cy + 100), fill=(250, 248, 240), outline=(200, 190, 170), width=4)
        for j in range(90):
            a, r_, s = R.uniform(0, 6.28), R.uniform(0, 1) ** .5, R.uniform(8, 30)
            x, y = cx + math.cos(a) * r_ * 105, cy + math.sin(a) * r_ * 62
            d.ellipse((x - s, y - s * .7, x + s, y + s * .7), fill=((190, 110, 40), (120, 62, 26), (216, 160, 60), (90, 120, 40), (180, 50, 30))[(j * 7 + k) % 5])
        paste(f"menu{k}", im)
    im, d = new("open", (5, 5, 7))                                                   # neon
    d.rounded_rectangle((60, 60, 964, 452), 90, outline=(60, 90, 255), width=12)
    d.text((512, 262), "OPEN", font=font(250, ("bahnschrift.ttf", "arialbd.ttf")), fill=(5, 5, 7), stroke_width=9, stroke_fill=(255, 46, 30), anchor="mm")
    paste("open", Image.fromarray(np.maximum(np.asarray(im), (np.asarray(im.filter(ImageFilter.GaussianBlur(16))) * .55).astype(np.uint8))))
    paste("shelf", goods(2048, 1024, 5, 3))
    paste("shelf2", goods(1536, 512, 3, 9))
    im = goods(2048, 1024, 5, 12, True)
    d = ImageDraw.Draw(im)
    for k in range(5):                                                              # cooler doors
        x = k * 512
        d.rectangle((x - 16, 0, x + 16, 1024), fill=(40, 42, 44))
        d.rectangle((x - 60, 420, x - 46, 640), fill=(160, 164, 166))
        d.rectangle((x + 17, 0, x + 26, 1024), fill=(245, 250, 252))
    paste("cooler", im)
    im, d = new("pass", (120, 118, 110))                                             # kitchen pass: hood, tickets, plates
    d.rectangle((0, 0, 1024, 130), fill=(150, 152, 150))
    d.rectangle((0, 120, 1024, 136), fill=(60, 60, 58))
    for k in range(9):
        d.rectangle((60 + k * 105, 128, 118 + k * 105, 128 + R.randint(60, 120)), fill=(240, 236, 220))
        for q in range(4):
            d.line((66 + k * 105, 146 + q * 13, 66 + k * 105 + R.randint(20, 44), 146 + q * 13), fill=(70, 70, 90), width=3)
    d.rectangle((80, 270, 420, 450), fill=(176, 178, 174))
    d.rectangle((100, 290, 400, 360), fill=(50, 50, 48))
    d.rectangle((560, 230, 900, 450), fill=(96, 98, 98))
    d.ellipse((600, 250, 700, 330), fill=(30, 30, 30))
    d.ellipse((740, 250, 850, 330), fill=(40, 36, 34))
    d.rectangle((0, 450, 1024, 512), fill=(196, 198, 194))
    for k in range(4):
        d.ellipse((120 + k * 220, 430, 270 + k * 220, 476), fill=(246, 244, 236), outline=(170, 168, 160), width=3)
    paste("pass", im.filter(ImageFilter.GaussianBlur(1.6)))
    a = np.zeros((1024, 1024, 3), np.float32)                                        # checker floor, 8 x 8 worn tiles
    for j in range(8):
        for i in range(8):
            a[j * 128:j * 128 + 128, i * 128:i * 128 + 128] = np.array((196, 190, 176) if (i + j) % 2 else (40, 14, 14), np.float32) * R.uniform(.88, 1.06)
    for j in range(8):
        a[j * 128:j * 128 + 2] = 60
        a[:, j * 128:j * 128 + 2] = 60
    paste("floor", Image.fromarray((a * (.62 + .6 * fbm(1024, 1024, 6, 6, 4)[..., None])).clip(0, 255).astype(np.uint8)))
    im, d = new("bar", (206, 200, 186))                                              # back bar against a tiled wall
    for y in range(0, 520, 52):
        d.line((0, y, 2048, y), fill=(160, 152, 138), width=3)
        for x in range((y // 52 % 2) * 52, 2048, 104):
            d.line((x, y, x, y + 52), fill=(160, 152, 138), width=3)
    d.rectangle((0, 520, 2048, 560), fill=(188, 190, 188))
    d.rectangle((0, 560, 2048, 768), fill=(96, 98, 98))
    for x in range(0, 2048, 256):
        d.rectangle((x + 8, 580, x + 248, 752), fill=(128, 130, 130), outline=(70, 72, 72), width=4)
        d.rectangle((x + 90, 596, x + 166, 606), fill=(60, 60, 60))
    for x in (120, 290):
        d.rectangle((x, 300, x + 140, 520), fill=(38, 38, 40))
        d.rectangle((x + 10, 320, x + 130, 360), fill=(170, 172, 172))
        d.ellipse((x + 24, 410, x + 116, 510), fill=(58, 30, 16), outline=(200, 200, 200), width=3)
        d.ellipse((x + 100, 330, x + 112, 342), fill=(255, 60, 30))
    d.rectangle((520, 250, 900, 520), fill=(226, 232, 232), outline=(150, 152, 152), width=10)
    for j in range(3):
        d.rectangle((530, 330 + j * 88, 890, 336 + j * 88), fill=(150, 154, 154))
        for i in range(3):
            d.pieslice((548 + i * 115, 292 + j * 88, 640 + i * 115, 372 + j * 88), 180, 360, fill=((176, 106, 40), (110, 56, 24), (210, 176, 120), (150, 30, 40))[(i + j) % 4])
    for j in range(2):
        d.rectangle((1000, 210 + j * 130, 1600, 218 + j * 130), fill=(140, 142, 142))
        for i in range(14):
            d.rounded_rectangle((1010 + i * 42, 166 + j * 130, 1042 + i * 42, 210 + j * 130), 6, fill=((240, 238, 230), (232, 228, 214))[i % 2], outline=(150, 146, 136), width=2)
    for i in range(4):
        d.rectangle((1080 + i * 120, 400, 1150 + i * 120, 520), fill=((170, 30, 28), (222, 222, 218), (60, 140, 120), (200, 170, 60))[i])
        d.rectangle((1086 + i * 120, 380, 1144 + i * 120, 402), fill=(180, 182, 182))
    d.rectangle((1700, 180, 1960, 520), fill=(160, 24, 26))
    d.rectangle((1716, 196, 1944, 300), fill=(244, 240, 230))
    d.text((1830, 248), "SODA", font=font(70, BLK), fill=(160, 24, 26), anchor="mm")
    for i in range(5):
        d.rectangle((1722 + i * 46, 330, 1752 + i * 46, 400), fill=(220, 222, 222))
    paste("bar", im)
    P = (((226, 190, 30), "2 FOR $5", "HOT DOGS", (150, 20, 18)), ((24, 70, 140), "ICE", "10 LB  2.99", (240, 246, 250)), ((232, 230, 220), "ATM", "INSIDE", (20, 100, 60)), ((170, 26, 24), "COLD", "BEER  12 PK", (250, 236, 200)))
    for k, (bg, a1, b1, ink) in enumerate(P):                                        # window posters
        im, d = new(f"post{k}", bg)
        d.rectangle((16, 16, 496, 752), outline=ink, width=8)
        f = 250
        while font(f, BLK).getlength(a1) > 440:
            f -= 6
        d.text((256, 230), a1, font=font(f, BLK), fill=ink, anchor="mm")
        f = 110
        while font(f).getlength(b1) > 440:
            f -= 4
        d.text((256, 440), b1, font=font(f), fill=ink, anchor="mm")
        d.ellipse((170, 540, 342, 712), fill=ink)
        d.text((256, 626), ("!", "*", "$", "21+")[k], font=font(84, BLK), fill=bg, anchor="mm")
        paste(f"post{k}", im)
    im, d = new("hours", (236, 234, 226))
    d.text((256, 60), "ROSALIE'S", font=font(64, BLK), fill=(150, 22, 20), anchor="mm")
    for i, s in enumerate(("OPEN 24 HOURS", "7 DAYS", "NO SHOES", "NO SHIRT", "NO SERVICE", "Cash  Debit  Visa")):
        d.text((256, 140 + i * 62), s, font=font(44), fill=(30, 30, 34), anchor="mm")
    paste("hours", im)
    yy, xx = np.mgrid[0:512, 0:1024].astype(np.float32)                              # lay-in light panel, brighter over its tubes
    v = 190 + 60 * (np.exp(-((yy - 150) / 60) ** 2) + np.exp(-((yy - 362) / 60) ** 2)) - 12 * ((xx // 16 + yy // 16) % 2)
    v = np.where(np.minimum(np.minimum(xx, 1023 - xx), np.minimum(yy, 511 - yy)) < 14, 120, v)
    paste("panel", Image.fromarray(np.stack([v, v, v * .97], -1).clip(0, 255).astype(np.uint8)))
    im, d = new("pump", (214, 214, 206))                                             # pump face, 70 x 140 cm
    d.rectangle((0, 0, 1024, 210), fill=(150, 26, 22))
    d.text((512, 108), "DUNMORE", font=font(150, BLK), fill=(245, 240, 226), anchor="mm")
    d.rounded_rectangle((90, 270, 934, 800), 26, fill=(34, 36, 38))
    for y, t, v_ in ((300, "THIS SALE  $", "00.00"), (520, "GALLONS", "0.000")):
        d.rectangle((130, y, 894, y + 180), fill=(132, 146, 122))
        d.text((870, y + 100), v_, font=font(170, ("consolab.ttf", "courbd.ttf")), fill=(18, 24, 18), anchor="rm")
        d.text((140, y + 24), t, font=font(34), fill=(18, 24, 18), anchor="lm")
    d.text((512, 762), "PREPAY AFTER DARK   NO SMOKING", font=font(34), fill=(230, 226, 210), anchor="mm")
    for i, (n_, o, p) in enumerate((("REGULAR", "87", "3.29"), ("PLUS", "89", "3.49"), ("SUPER", "91", "3.69"))):
        x = 90 + i * 290
        d.rounded_rectangle((x, 850, x + 262, 1190), 16, fill=((190, 30, 26), (32, 66, 140), (30, 30, 32))[i])
        d.text((x + 131, 905), n_, font=font(48), fill=(250, 248, 240), anchor="mm")
        d.rectangle((x + 60, 950, x + 202, 1060), fill=(246, 206, 30))
        d.text((x + 131, 1006), o, font=font(96, BLK), fill=(16, 16, 16), anchor="mm")
        d.text((x + 131, 1126), p, font=font(76), fill=(250, 248, 240), anchor="mm")
    d.rounded_rectangle((90, 1240, 470, 1640), 14, fill=(52, 54, 56))                # card reader
    d.rectangle((120, 1270, 440, 1370), fill=(120, 140, 120))
    d.text((280, 1320), "INSERT CARD", font=font(40), fill=(16, 22, 16), anchor="mm")
    for j in range(4):
        for i in range(3):
            d.rounded_rectangle((130 + i * 66, 1400 + j * 56, 186 + i * 66, 1446 + j * 56), 6, fill=(176, 178, 176))
            d.text((158 + i * 66, 1423 + j * 56), "123456789*0#"[j * 3 + i], font=font(34), fill=(24, 24, 24), anchor="mm")
    d.rectangle((350, 1400, 440, 1420), fill=(6, 6, 6))
    d.rectangle((350, 1500, 440, 1600), fill=(8, 8, 8))
    d.rectangle((560, 1240, 934, 1640), fill=(244, 240, 226))
    for i, s in enumerate(("WARNING", "Turn engine off", "Do not leave", "pump unattended", "No smoking", "Static spark", "fire hazard")):
        d.text((747, 1280 + i * 52), s, font=font(48 if not i else 36), fill=(170, 20, 16) if not i else (24, 24, 24), anchor="mm")
    d.rectangle((0, 1700, 1024, 1712), fill=(90, 90, 86))
    d.rectangle((300, 1760, 724, 1980), outline=(120, 120, 116), width=6)
    d.ellipse((498, 1780, 526, 1808), fill=(70, 70, 70))
    n = fbm(1024, 2048, 5, 6, 21)
    yv = np.linspace(0, 1, 2048)[:, None]
    dirt = (.80 + .34 * n) * (1 - .45 * np.clip((yv - .72) / .28, 0, 1) ** 1.5 * (.5 + n))
    paste("pump", Image.fromarray((np.asarray(im) * dirt[..., None] * np.array((1, .985, .95))).clip(0, 255).astype(np.uint8)))
    for nm, bg, band, txt, fnt, ink in (("fasciaG", (222, 222, 214), (150, 26, 22), "DUNMORE FUEL", BLK, (246, 242, 230)), ("fasciaD", (188, 182, 168), (120, 20, 20), "Rosalie's Diner", SCR, (250, 226, 170))):
        im, d = new(nm, bg)
        d.rectangle((0, 46, 4096, 210), fill=band)
        for x in (700, 2048, 3396):
            d.text((x, 124), txt, font=font(130, fnt), fill=ink, anchor="mm")
        for x in range(0, 4096, 512):
            d.line((x, 0, x, 256), fill=tuple(int(q * .5) for q in bg), width=4)
        paste(nm, Image.fromarray((np.asarray(im) * (.74 + .42 * fbm(4096, 256, 60, 4, 8))[..., None]).clip(0, 255).astype(np.uint8)))
    os.makedirs(SRC, exist_ok=True)
    sh.save(os.path.join(SRC, "T_R3_Shops.png"))


# ---------------------------------------------------------------------------------------------------------------
# Shop fronts. Front at Y = 0 facing +Y, building back along -Y, floor at Z = 12 with an apron in front.
# ---------------------------------------------------------------------------------------------------------------
Z0 = 12.0
PARTS = ("Shell", "Inner", "Glass", "Frame", "Art", "Lit", "Vinyl", "Chrome", "Dark", "Top", "Apron", "Lamp", "Neon")


def shop(W, D, H, bays, door, kick, head, deep):
    """Walls with a real glazed front; the room behind it is `deep` cm. Returns the parts, the bays' (x0, x1) and the door's."""
    P = {k: TMesh() for k in PARTS}
    s, w2, ew = P["Shell"], W / 2, 45.0
    s.box((0, -D / 2 - deep / 2, H / 2), (W, D - deep, H), 2)                        # everything behind the room
    for x in (-w2 + 10, w2 - 10):
        s.box((x, -deep / 2 - 7, H / 2), (20, deep - 14, H), 1)
    s.box((0, -deep / 2 - 7, H - 25), (W - 40, deep - 14, 50), 0)                     # roof slab
    for x in (-w2 + ew / 2, w2 - ew / 2):
        s.box((x, -12, H / 2), (ew, 24, H), 1.5)
    s.box((0, -12, (head + H + 45) / 2), (W, 24, H + 45 - head), 1.5)                 # lintel and parapet
    s.box((0, -13, H + 48), (W + 8, 34, 6), 1)
    s.box((0, -D + 8, H + 22), (W, 16, 45), 1)
    for x in (-w2 + 8, w2 - 8):
        s.box((x, -D / 2, H + 22), (16, D - 30, 45), 1)
    gw = (W - 2 * ew) / bays
    xs = [(-w2 + ew + gw * b, -w2 + ew + gw * (b + 1)) for b in range(bays)]
    f, g = P["Frame"], P["Glass"]
    leaf = None
    for b, (x0, x1) in enumerate(xs):
        c = (x0 + x1) / 2
        if b == door:
            for x in (x0 + 4, x1 - 4):
                f.box((x, -10, (Z0 + head) / 2), (8, 12, head - Z0), .6)
            f.box((c, -10, 225), (x1 - x0, 12, 8), .6)
            g.box((c, -10, (229 + head) / 2), (x1 - x0 - 14, .8, head - 229), 0)
            dx0, dx1 = x0 + 10, x0 + 106
            if x1 - dx1 > 25:
                f.box((dx1 + 4, -10, (Z0 + 225) / 2), (7, 12, 225 - Z0), .6)
                g.box(((dx1 + x1) / 2, -10, (Z0 + 225) / 2), (x1 - dx1 - 14, .8, 225 - Z0), 0)
                f.box(((dx1 + x1) / 2, -10, Z0 + 8), (x1 - dx1 - 8, 8, 16), .5)
            for x in (dx0 + 3.5, dx1 - 3.5):                                          # the door leaf
                f.box((x, -8, (Z0 + 222) / 2), (7, 4.5, 222 - Z0 - 4), .5)
            for z, h in ((Z0 + 14, 24), (217, 8)):
                f.box(((dx0 + dx1) / 2, -8, z), (96, 4.5, h), .5)
            g.box(((dx0 + dx1) / 2, -8, (Z0 + 222) / 2), (84, .8, 222 - Z0 - 30), 0)
            P["Chrome"].tube([(dx1 - 12, -5, 78), (dx1 - 12, -1, 80), (dx1 - 12, -1, 124), (dx1 - 12, -5, 126)], 1.3, 8)
            P["Chrome"].box(((dx0 + dx1) / 2, -12, 104), (80, 2, 5), .5)
            leaf = (dx0, dx1)
        else:
            s.box((c, -11, kick / 2), (x1 - x0, 22, kick), 0)
            f.box((c, -9, kick + 2.5), (x1 - x0, 20, 5), .8)
            f.box((c, -10, head - 3), (x1 - x0, 10, 6), .6)
            for x in (x0 + 2.5, x1 - 2.5):
                f.box((x, -10, (kick + head) / 2), (5, 10, head - kick), .6)
            g.box((c, -10, (kick + head) / 2), (x1 - x0 - 8, .8, head - kick - 8), 0)
    a, yb, fl, n = w2 - 20, -deep, C("floor"), int(round(W / 160))                    # the room: floor, ceiling, walls
    for i in range(n):
        for j in range(int(math.ceil(deep / 160))):
            x0, x1, y0, y1 = -a + i * 2 * a / n, -a + (i + 1) * 2 * a / n, -22 - j * 160, max(-22 - (j + 1) * 160, yb)
            if y1 < y0:
                P["Art"].quad([(x0, y1, Z0), (x1, y1, Z0), (x1, y0, Z0), (x0, y0, Z0)], (fl[0], fl[1], fl[2], fl[1] + (fl[3] - fl[1]) * (y0 - y1) / 160), True)
    q = P["Inner"]
    q.box((0, (yb - 24) / 2, head + 17), (2 * a, -yb - 24, 2), 0)
    q.box((0, yb + 1, (Z0 + head + 16) / 2), (2 * a, 2, head + 16 - Z0), 0)
    for x in (-a + 1, a - 1):
        q.box((x, yb / 2 - 11, (Z0 + head + 16) / 2), (2, -yb - 24, head + 16 - Z0), 0)
    for i in range(int(2 * a / 122)):
        q.box((-a + 61 + i * 122, yb / 2 - 11, head + 15.7), (2.4, -yb - 24, .8), 0)
    P["Apron"].box((0, 78, 2), (W + 60, 200, 20), 2)
    P["Apron"].box((0, -10, 6), (W - 10, 30, 12), 0)
    return P, xs, leaf


def roof_plant(m, W, D, H, seed):
    r = random.Random(seed)
    for _ in range(3):
        x, y = r.uniform(-.35, .35) * W, -r.uniform(.45, .75) * D
        m.box((x, y, H + 48), (r.uniform(90, 170), 120, 84), 3)
        m.cyl((x, y, H + 90), (x, y, H + 98), 40, 16)
    m.tube([(W * .3, -D * .5, H), (W * .3, -D * .5, H + 330)], 3, 6)
    m.tube([(-W * .2, -D * .3, H), (-W * .2, -D * .3, H + 90), (-W * .2, -D * .3 + 10, H + 105)], 7, 10)


def can(m, x, y, z, r, h):
    m.tube([(x, y, z), (x, y, z + h * .92), (x, y, z + h)], [r, r, r * .9], 12)


def face(m, x0, x1, y, z0, z1, r):
    """A picture facing +Y (towards the motel)."""
    m.quad([(x1, y, z1), (x0, y, z1), (x0, y, z0), (x1, y, z0)], r)


def diner():
    W, D, H, deep, kick, head = 1500, 800, 400, 560, 78, 285
    P, xs, (dx0, dx1) = shop(W, D, H, 8, 5, kick, head, deep)
    art, lit, top, vin, chrome, dark, frame, lamp = (P[k] for k in ("Art", "Lit", "Top", "Vinyl", "Chrome", "Dark", "Frame", "Lamp"))
    for b, (x0, x1) in enumerate(xs):                                                  # ribbed steel skirt and neon lines
        if b != 5:
            for k in range(5):
                chrome.box(((x0 + x1) / 2, 1.2, 16 + k * 12), (x1 - x0, 3.2, 9), 1.4)
    for z in (H + 30, H + 14):
        P["Neon"].tube([(-W / 2 + 6, 5, z), (W / 2 - 6, 5, z)], 1.5, 8)
        for k in range(16):
            frame.box((-W / 2 + 20 + k * 97, 2, z), (2, 5, 5), .3)
    face(art, -W / 2 + 60, W / 2 - 60, .6, H - 84, H - 14, C("fasciaD"))
    for b, (x0, x1) in enumerate(xs):                                                  # booths at the windows
        if b in (5, 6):
            continue
        c = (x0 + x1) / 2
        for sx in (-1, 1):
            vin.box((c + sx * 78, -105, Z0 + 23), (22, 130, 44), 5)
            vin.box((c + sx * 62, -105, Z0 + 40), (46, 130, 13), 5)
            vin.box((c + sx * 82, -105, Z0 + 78), (13, 130, 66), 5)
            for k in range(6):
                vin.box((c + sx * 75, -50 - 22 * k, Z0 + 80), (4, 20, 56), 1.9)
            dark.box((c + sx * 62, -105, Z0 + 9), (44, 126, 18), 1)
        top.box((c, -100, Z0 + 74), (66, 122, 4), 1)
        chrome.box((c, -100, Z0 + 74), (67.4, 123.4, 2.4), .5)
        chrome.cyl((c, -100, Z0), (c, -100, Z0 + 72), 4, 12)
        chrome.cyl((c, -100, Z0), (c, -100, Z0 + 2), 26, 16)
        chrome.box((c - 14, -50, Z0 + 83), (11, 8, 14), 1)                              # napkins, ketchup, shakers
        can(vin, c, -50, Z0 + 76, 3, 17)
        can(lamp, c + 8, -50, Z0 + 76, 2.6, 16)
        can(top, c + 15, -50, Z0 + 76, 2, 9)
        can(dark, c + 20, -50, Z0 + 76, 2, 9)
        if b in (2, 7):                                                                 # left plates and mugs
            for k in range(2):
                top.cyl((c + (-1) ** k * 17, -95 - k * 30, Z0 + 76), (c + (-1) ** k * 17, -95 - k * 30, Z0 + 78), 12, 18, .8)
                can(top, c + (-1) ** k * 3, -112 - k * 25, Z0 + 76, 4, 9)
        chrome.tube([(c, -100, head + 16), (c, -100, 232)], .6, 6)                      # the pendant over it
        vin.tube([(c, -100, 236), (c, -100, 230), (c, -100, 212)], [4, 7, 19], 18, False)
        lamp.cyl((c, -100, 214), (c, -100, 226), 6, 12, 2)
    cx0, cx1 = -620, 300                                                               # counter, stools, back bar, menus, pass
    cc, cw = (cx0 + cx1) / 2, cx1 - cx0
    for k in range(9):
        chrome.box((cc, -330, Z0 + 12 + k * 9.6), (cw, 3, 7), 1.2)
    dark.box((cc, -355, Z0 + 47), (cw, 46, 94), 1)
    top.box((cc, -352, Z0 + 97), (cw + 10, 64, 5), 1.5)
    chrome.box((cc, -352, Z0 + 97), (cw + 11.5, 65.5, 3), .6)
    for k in range(10):
        x = cx0 + 45 + k * 92
        chrome.cyl((x, -290, Z0), (x, -290, Z0 + 2.5), 19, 18)
        chrome.cyl((x, -290, Z0), (x, -290, Z0 + 62), 3.2, 12)
        chrome.cyl((x, -290, Z0 + 62), (x, -290, Z0 + 69), 18.4, 20, 1)
        vin.cyl((x, -290, Z0 + 66), (x, -290, Z0 + 76), 18, 20, 3.5)
        if k % 2:
            chrome.box((x + 22, -345, Z0 + 106), (11, 8, 13), 1)
            can(vin, x + 34, -345, Z0 + 99, 3, 17)
            can(top, x - 14, -340, Z0 + 99, 4, 9)
    vin.box((215, -350, Z0 + 115), (44, 40, 30), 4)                                    # till
    dark.box((215, -328, Z0 + 122), (34, 2, 12), .5)
    yb, bar = -deep + 2.4, C("bar")
    split = bar[1] + (bar[3] - bar[1]) * .70
    for k in range(2):
        x0, x1 = -640 + k * 470, -170 + k * 470
        face(art, x0, x1, yb + 40, Z0, Z0 + 92, (bar[0], split, bar[2], bar[3]))
        face(art, x0, x1, yb, Z0 + 92, Z0 + 190, (bar[0], bar[1], bar[2], split))
    chrome.box((-170, yb + 20, Z0 + 93), (940, 42, 3), .5)
    for k in range(5):
        x = -560 + k * 170
        dark.box((x, yb + 20, Z0 + 115), (34, 28, 40), 3)
        chrome.box((x, yb + 35, Z0 + 126), (28, 2, 10), .5)
        can(lamp, x + 40, yb + 22, Z0 + 95, 7, 20)
        can(top, x + 62, yb + 20, Z0 + 95, 5, 16)
    face(lit, -330, -60, yb + .6, 130, 205, C("pass"))
    chrome.box((-195, yb + 4, 128), (290, 14, 4), .5)
    chrome.box((-195, yb + 3, 208), (290, 8, 5), .5)
    for k in range(3):
        x = 110 - k * 190
        r = C(f"menu{k}")
        lit.quad([(x + 92, yb + 12, 278), (x - 92, yb + 12, 278), (x - 92, yb + 4, 218), (x + 92, yb + 4, 218)], r)
        frame.box((x, yb + 6, 280), (190, 10, 4), .5)
    for px, pn in ((430, "post1"), (560, "hours")):
        face(art, px - 35, px + 35, yb + 1, 120, 215, C(pn))
    dark.box((650, yb + 3, Z0 + 105), (84, 4, 210), .5)
    for k in range(5):
        x = -560 + k * 275
        lit.quad([(x - 58, -300, head + 14), (x + 58, -300, head + 14), (x + 58, -420, head + 14), (x - 58, -420, head + 14)], C("panel"), True)
    face(lit, xs[6][0] + 26, xs[6][1] - 26, -14, 168, 235, C("open"))
    dm = (dx0 + dx1) / 2
    face(art, dm - 22, dm + 22, -5.4, 134, 178, C("hours"))
    dark.box((dm, 45, 12.6), (110, 70, 1.4), .4)                                        # mat, bin, news box, wall lamps, downpipes
    x = dx1 + 130
    dark.tube([(x, 40, 12), (x, 40, 96), (x, 40, 104), (x, 40, 118)], [27, 28, 29, 17], 18)
    dark.box((x, 66, 100), (26, 4, 12), 1)
    vin.box((x + 75, 30, 72), (46, 40, 62), 2)
    dark.box((x + 75, 30, 26), (30, 26, 28), 1)
    chrome.box((x + 75, 51, 84), (36, 1, 30), .3)
    for sx in (-1, 1):
        frame.box((sx * (W / 2 - 22), 8, 300), (14, 16, 26), 1)
        lamp.box((sx * (W / 2 - 22), 9, 285), (11, 13, 5), 1)
        frame.tube([(sx * (W / 2 - 8), 5, H + 20), (sx * (W / 2 - 8), 5, 20), (sx * (W / 2 - 8), 14, 14)], 4, 8)
    roof_plant(P["Shell"], W, D, H, 3)
    return "Diner", P


def gas():
    W, D, H, deep, kick, head = 1100, 700, 360, 520, 55, 268
    P, xs, (dx0, dx1) = shop(W, D, H, 6, 3, kick, head, deep)
    art, lit, top, vin, chrome, dark, frame, yel = (P[k] for k in ("Art", "Lit", "Top", "Vinyl", "Chrome", "Dark", "Frame", "Neon"))
    fg = C("fasciaG")
    face(art, -W / 2 + 4, W / 2 - 4, .6, H - 36, H + 30, fg)
    yb = -deep + 2.4
    for k in range(2):                                                                  # cooler wall, aisles, the till by the door
        face(lit, -500 + k * 400, -100 + k * 400, yb + 30, 26, 222, C("cooler"))
    frame.box((-100, yb + 15, 234), (812, 34, 24), 1)
    frame.box((-100, yb + 15, 19), (812, 34, 14), 1)
    for k in range(3):
        y = -150 - 105 * k
        for x0, x1 in ((-480, -300), (-290, -110)):
            cell = C("shelf" if (k + (x0 < -290)) % 2 else "shelf2")
            face(art, x0, x1, y + 24, 18, 152, cell)
            for z in (18, 45, 72, 99, 126, 153):
                frame.box(((x0 + x1) / 2, y, z), (180, 54, 2), .4)
            for x in (x0, x1):
                frame.box((x, y, 85), (2, 46, 140), .4)
            for q in range(7):
                (dark if q % 3 else vin).box((x0 + 14 + q * 25, y + 8 * (-1) ** q, 162), (18, 16, 14 + 5 * (q % 3)), 1)
    top.box((300, -210, Z0 + 98), (170, 64, 5), 1)
    dark.box((300, -210, Z0 + 47), (164, 56, 94), 1)
    face(art, 220, 380, -181, Z0 + 8, Z0 + 92, C("shelf2"))
    dark.box((330, -212, Z0 + 115), (40, 34, 24), 2)
    frame.box((330, -200, Z0 + 138), (30, 4, 22), 1)
    for q in range(5):
        vin.box((236 + q * 13, -195, Z0 + 107), (10, 18, 14), 1)
    for k in range(2):
        face(art, 190 + k * 150, 340 + k * 150, yb + 60, 110, 240, C("shelf"))
    frame.box((340, yb + 30, 172), (308, 58, 4), .5)
    frame.box((340, yb + 30, 108), (308, 58, 4), .5)
    dark.box((340, yb + 30, 60), (300, 50, 92), 1)
    for k in range(4):
        x = -390 + k * 250
        for y in (-190, -380):
            lit.quad([(x - 58, y + 30, head + 14), (x + 58, y + 30, head + 14), (x + 58, y - 30, head + 14), (x - 58, y - 30, head + 14)], C("panel"), True)
    for b, pn, z in ((0, "post0", 190), (1, "post3", 200), (2, "post1", 150), (4, "post2", 150), (5, "post0", 130)):
        x = (xs[b][0] + xs[b][1]) / 2 + (-1) ** b * 24
        face(art, x - 27, x + 27, -13, z - 41, z + 40, C(pn))
    face(lit, xs[4][0] + 30, xs[4][1] - 30, -14, 206, 258, C("open"))
    dark.box(((dx0 + dx1) / 2, 50, 12.6), (120, 80, 1.4), .4)
    top.box((-440, 45, 82), (150, 70, 130), 4)                                          # ice chest, propane cage, bollards
    p1 = C("post1")
    face(lit, -508, -372, 80.6, 92, 138, (p1[0], p1[1] + .022, p1[2], p1[1] + .09))
    for x in (-475, -405):
        dark.box((x, 80.5, 62), (60, 1.5, 50), .4)
    for k in range(5):
        chrome.cyl((420, 25 + k * 17.5, 12), (420, 25 + k * 17.5, 150), .5, 6)
    for k in range(13):
        chrome.cyl((420 + k * 8, 95, 12), (420 + k * 8, 95, 150), .5, 6)
    for z in (13, 80, 150):
        frame.box((468, 58, z), (104, 78, 3), .5)
    for j in range(2):
        for k in range(3):
            for m in range(2):
                x, y, z = 438 + k * 31, 42 + m * 32, 15 + j * 67
                top.tube([(x, y, z), (x, y, z + 6), (x, y, z + 29), (x, y, z + 37), (x, y, z + 45)], [9, 14, 14, 8, 6], 14)
    for x in (-250, -60, 220):
        yel.cyl((x, 150, 0), (x, 150, 104), 7, 14, 3)
    roof_plant(P["Shell"], W, D, H, 8)
    CX0, CX1, CY0, CY1, CZ = -560, 560, 250, 640, 470                                   # canopy on two columns over an island
    cy, ym = CY1 - CY0, (CY0 + CY1) / 2
    top.box((0, ym, CZ + 35), (CX1 - CX0 - 4, cy - 4, 66), 1)
    for p0, p1 in (((CX1, CY1), (CX0, CY1)), ((CX0, CY0), (CX1, CY0)), ((CX0, CY1), (CX0, CY0)), ((CX1, CY0), (CX1, CY1))):
        L = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        art.quad([(*p0, CZ + 76), (*p1, CZ + 76), (*p1, CZ), (*p0, CZ)], (fg[0], fg[1], fg[0] + (fg[2] - fg[0]) * L / 1216, fg[3]))
    for k in range(9):
        frame.box((CX0 + 62 + k * 124, ym, CZ + 1.4), (1.6, cy - 10, 1.6), 0)
    for x in (-330, 0, 330):
        for y in (ym - 95, ym + 95):
            frame.box((x, y, CZ - 1), (62, 62, 5), 1)
            lit.quad([(x - 26, y + 26, CZ - 4), (x + 26, y + 26, CZ - 4), (x + 26, y - 26, CZ - 4), (x - 26, y - 26, CZ - 4)], C("panel"), True)
    P["Apron"].box((0, ym, 4), (760, 120, 22), 4)
    for x in (-330, 330):
        top.box((x, ym, CZ / 2), (26, 26, CZ), 1)
        yel.box((x, ym, 60), (27, 27, 90), 1)
    pc = C("pump")
    for x in (-150, 150):
        top.box((x, ym, 85), (74, 50, 140), 2)
        top.box((x, ym, 205), (84, 54, 44), 2)
        dark.box((x, ym, 169), (70, 40, 30), 1)
        for sx in (-1, 1):
            chrome.box((x + sx * 38, ym, 105), (3, 46, 168), .6)
        for sy in (1, -1):
            R4 = lambda hw, y, z0, z1: [(x + sy * hw, y, z1), (x - sy * hw, y, z1), (x - sy * hw, y, z0), (x + sy * hw, y, z0)]
            art.quad(R4(35, ym + sy * 25.5, 17, 153), (pc[0], pc[1] + (pc[3] - pc[1]) * .11, pc[2], pc[3]))
            lit.quad(R4(40, ym + sy * 27.6, 190, 224), (pc[0], pc[1], pc[2], pc[1] + (pc[3] - pc[1]) * .103))
            for sx in (-1, 1):                                                          # nozzle in its boot, hose looping up to the crown
                hx = x + sx * 45
                dark.box((hx, ym + sy * 10, 112), (12, 16, 30), 2)
                chrome.tube([(hx + sx * 4, ym + sy * 10, 122), (hx + sx * 5, ym + sy * 12, 112), (hx + sx * 7, ym + sy * 18, 92)], [2.2, 1.6, 1.1], 8)
                vin.box((hx + sx * 5, ym + sy * 9, 124), (7, 13, 9), 2)
                hose = []
                for k in range(19):
                    t = k / 18
                    hose.append((hx + sx * (6 + 16 * math.sin(t * math.pi)), ym + sy * (10 - 2 * t), 124 + 76 * t - 92 * math.sin(t * math.pi) * (1 - t) ** .6))
                dark.tube(hose, 1.5, 8)
    dark.tube([(0, ym, 15), (0, ym, 95), (0, ym, 104), (0, ym, 116)], [24, 25, 26, 15], 18)
    vin.box((0, ym + 25, 70), (26, 6, 40), 1)
    for x in (-395, 395):
        yel.tube([(x, ym - 45, 8), (x, ym - 45, 90), (x, ym - 35, 100), (x, ym + 35, 100), (x, ym + 45, 90), (x, ym + 45, 8)], 5.5, 12)
    return "Gas", P


# ---------------------------------------------------------------------------------------------------------------
# E3-04: the outside stair, open precast treads on steel channels. World axes, origin at the foot (-400, -90, 0).
# ---------------------------------------------------------------------------------------------------------------
N_STEPS, RISE, RUN = 18, 300 / 18, 400 / 18


def tread(seed, con, chip, grit):
    """134 (Y) x 28 (X) x 6, top at Z = 0, nose at X = 0. The nose is broken off in sharp flat facets."""
    r = random.Random(seed)
    W = 67.0
    ys = [-W + 2 * W * k / 150 for k in range(151)]
    breaks = []
    for _ in range(r.randint(5, 9)):
        c = r.gauss(0, 34) if r.random() < .6 else r.choice((-1, 1)) * r.uniform(50, 66)
        breaks.append((c, r.uniform(1.0, 5.5), r.uniform(.5, 2.6), r.uniform(-.7, .7), r.uniform(.5, 1.6)))
    for _ in range(26):
        breaks.append((r.uniform(-W, W), r.uniform(.5, 1.4), r.uniform(.15, .6), r.uniform(-.5, .5), r.uniform(.6, 1.4)))

    def depth(y):
        d, a = 0.12, 1.0
        for c, w, k, sk, asp in breaks:
            t = (y - c - sk * w) / (w * (1 - sk if y > c + sk * w else 1 + sk))
            q = k * (1 - abs(t)) * (1.25 if abs(t) < .55 else 1)
            if abs(t) < 1 and q > d:
                d, a = q, asp
        return d, a
    nz = value_noise(seed + 70)
    dz = [depth(y) for y in ys]
    P = []
    for y, (d, a) in zip(ys, dz):
        wear = .35 * math.exp(-((y - 4) / 26.0) ** 2)
        P.append(((28, y, 0), (9, y, -wear * .5), (d * a + .4, y, -wear), (d * .25 * a, y, -d * .55 - wear), (0, y, -d - .25), (0.15, y, -6), (28, y, -6)))
    for k in range(150):
        A, B, broken = P[k], P[k + 1], max(dz[k][0], dz[k + 1][0]) > .3
        for j in range(6):
            (chip if broken and j in (2, 3) else con).add([A[j], A[j + 1], B[j + 1], B[j]], [(0, 1, 2, 3)])
    for k, rev in ((0, False), (150, True)):
        f = tuple(range(7))
        con.add(list(P[k]), [f if rev else tuple(reversed(f))])
    for x in (5.2, 8.0):                                                                # cast-in grit strips, worn through in the middle
        for k in range(0, 150, 3):
            y = (ys[k] + ys[k + 3]) / 2
            if nz(y * .09, x) + .4 * math.exp(-((y - 4) / 22.0) ** 2) < .78:
                w = .35 * math.exp(-((y - 4) / 26.0) ** 2) * .75
                grit.box((x, y, .02 - w), (1.5, 2 * W / 50 + .02, .22), 0)


def stair():
    con, chip, grit, steel = TMesh(), TMesh(), TMesh(), TMesh()
    r = random.Random(4)
    kinds = []
    for s in range(6):
        m = (TMesh(), TMesh(), TMesh())
        tread(s + 1, *m)
        kinds.append(m)
    for i in range(N_STEPS):
        k, flip = kinds[r.randrange(6)], r.random() < .5
        x0, z = i * RUN - 3, RISE * (i + 1)
        yaw = r.uniform(-.25, .25)
        for src, dst in zip(k, (con, chip, grit)):
            xf = lambda p: (p[0] + x0 + p[1] * math.radians(yaw), p[1], p[2] + z)
            if flip:
                dst.add([(p[0], -p[1], p[2]) for p in src.v], [tuple(reversed(f)) for f in src.f], xf)
            else:
                dst.add(src.v, src.f, xf)
        for sy in (-1, 1):                                                              # shelf angle and two bolts under each end
            steel.box((x0 + 14, sy * 64.4, z - 6.4), (24, 5.2, .8), .15)
            steel.box((x0 + 14, sy * 66.7, z - 8.6), (24, .7, 5), .15)
            for q in (6, 22):
                steel.cyl((x0 + q, sy * 64.3, z - 8), (x0 + q, sy * 64.3, z - 6.8), .9, 6)
                steel.cyl((x0 + q, sy * 66.4, z - 8.8), (x0 + q, sy * 65.4, z - 8.8), .9, 6)
    s = RISE / RUN
    top, bot = lambda x: s * x + RISE + 4, lambda x: s * x + RISE - 25
    x_b = -(RISE - 25) / s
    poly = [(0, -7), (top(-7), -7), (top(396), 396), (bot(396), 396), (0, x_b)]           # (z, x), as prism's axis 1 wants it
    for sy in (-1, 1):
        steel.prism(poly, 1, sy * 67.6 - .5, sy * 67.6 + .5)
        for f in (top, bot):                                                            # channel flanges
            xa, xb = (-7, 396) if f is top else (x_b, 396)
            o = sy * 2.4
            za, zb = f(xa), f(xb)
            ys = sorted((sy * 67.6, sy * 67.6 + o * 2))
            steel.prism([(za - .9, xa), (za, xa), (zb, xb), (zb - .9, xb)], 1, *ys)
        steel.box((6, sy * 67.6, 16.8), (26, 16, 1.6), .2)
        steel.box((352, sy * 60, 118), (8, 8, 236), .5)                                  # post to the ground near the top
        steel.box((352, sy * 60, 16.8), (20, 20, 1.6), .2)
        for a in (-1, 1):
            for b in (-1, 1):
                steel.cyl((352 + a * 7, sy * 60 + b * 7, 17), (352 + a * 7, sy * 60 + b * 7, 20), 1, 6)
    steel.box((352, 0, 237), (10, 136, 8), .5)
    return "Stair", {"Tread": con, "Chip": chip, "Grit": grit, "Steel": steel}


def stair_col():
    m = TMesh()
    for i in range(N_STEPS):
        m.box((i * RUN + 11, 0, RISE * (i + 1) - 3), (28, 134, 6), 0)
    return "Stair", {"Col": m}


# ---------------------------------------------------------------------------------------------------------------
# E3-24 and E3-07: overhead baffles (plywood on steel, local axes of the old board) and the trap's shot-up plate
# ---------------------------------------------------------------------------------------------------------------
def baffle():
    ply, steel, bolt, hang = TMesh(), TMesh(), TMesh(), TMesh()
    r = random.Random(12)
    n, L = 7, 880.0
    w = L / n
    steel.box((0, 0, 1.2), (109, L, 1.2), .2)                                            # armour plate behind the boards
    for k in range(n):
        y0, y1 = -L / 2 + k * w + .25, -L / 2 + (k + 1) * w - .25
        e = [r.uniform(-.25, .25) for _ in range(4)]
        u = (k % 7) / 8
        z0, z1 = -1.6, .5
        # face down (the side the shooters see), then the edges
        ply.quad([(-55 + e[0], y1, z0), (-55 + e[1], y0, z0), (55 + e[2], y0, z0), (55 + e[3], y1, z0)], (u, 0, u + .124, .875), False)
        ply.box((0, (y0 + y1) / 2, (z0 + z1) / 2 + .03), (110, y1 - y0, z1 - z0), 0)
        for x in (-48, -16, 16, 48):
            for y in (y0 + 7, (y0 + y1) / 2, y1 - 7):
                bolt.cyl((x, y + r.uniform(-.6, .6), z0 - .35), (x, y, z0 + .1), 2.1, 16)
                bolt.cyl((x, y, z0 - 1.1), (x, y, z0 - .2), 1.15, 6)
    c35, s35 = math.cos(math.radians(35)), math.sin(math.radians(35))
    for x in (-50, 50):                                                                 # threaded rods up to the ceiling (world axes)
        for k in range(4):
            y, wx, wz = -330 + k * 220, x * c35, -x * s35
            hang.cyl((wx, y, wz - 2), (wx, y, 55), .8, 8)
            hang.box((wx, y, wz + 5), (5, 7, 5), .3)
            hang.box((wx, y, 54.4), (9, 9, .8), .1)
    for x in (-56, 56):                                                                 # angle iron along both long edges
        steel.box((x, 0, -.2), (.8, L + 2, 6.4), .15)
        steel.box((x * .95, 0, -2.1 if x < 0 else 2.9), (6.5, L + 2, .7), .15)
    for k in range(4):
        steel.box((0, -330 + k * 220, 5), (108, 5, 6), .4)                               # stiffeners on the back
    return "Baffle", {"Ply": ply, "Steel": steel, "Bolt": bolt, "Hang": hang}


def trap():
    """The plate's face as a sheet over the old deflector (local axes: X up the slope -220..220, Y across), and the rubber in front of it."""
    plate, seam, berm, crumb = TMesh(), TMesh(), TMesh(), TMesh()
    nz = value_noise(3)
    dent = lambda x, y: -1.3 * max(nz(x * .03, y * .03) - .55, 0) * (1 if abs(x) < 190 else .2)
    plate.sheet(64, 128, lambda u, v: (220 - 440 * v, 447 - 894 * u, 2.2 + dent(220 - 440 * v, 447 - 894 * u)), flip=False)
    for y in (-298, -149, 0, 149, 298):
        seam.box((0, y, 2.5), (438, 5, 1.2), .3)
        for k in range(15):
            seam.cyl((-205 + k * 29, y, 2.6), (-205 + k * 29, y, 4.0), 1.6, 6)
    for x in (-60, 110):
        seam.box((x, 0, 2.4), (4, 892, .9), .3)
    fn = lambda u, v: (u * 150 - 75, v * 892 - 446, max(.1, (34 + 22 * nz(v * 7, u * 2)) * math.sin(min(u * 1.12, 1) * math.pi / 2) ** 2 * (1 - .25 * max(u - .9, 0) * 10) + 3.4 * nz(u * 30, v * 170) + 1.6 * nz(u * 80, v * 470)) - 1.5)
    berm.grid(70, 320, fn)
    r = random.Random(77)
    for _ in range(2600):                                                               # shredded tyre: flat crooked bits thrown out on the floor
        x, y = -75 - abs(r.gauss(0, 60)), r.uniform(-444, 444)
        a, s, h = r.uniform(0, 6.28), r.uniform(.5, 2.1), r.uniform(.2, .8)
        c = [(x + math.cos(a + q) * s * r.uniform(.5, 1.2), y + math.sin(a + q) * s * r.uniform(.5, 1.2)) for q in (0, 1.6, 3.2, 4.7)]
        z = r.uniform(0, .5)
        crumb.add([(*q, -.1) for q in c] + [(q[0], q[1], h + z * r.random()) for q in c], [(4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
    return "Trap", {"Plate": plate, "Seam": seam, "Berm": berm, "Crumb": crumb}


def range_art():
    import cv2
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    os.makedirs(SRC, exist_ok=True)
    # --- eight plywood boards side by side: rotary-cut grain, patches, edge splinters, strikes, powder haze. 110 x 125 cm each
    H, W = 2048, 4096
    g = np.random.default_rng(5)
    out, hgt = np.zeros((H, W, 3), np.float32), np.zeros((H, W), np.float32)
    bw = W // 8
    yy, xx = np.mgrid[0:H, 0:bw].astype(np.float32)
    for k in range(8):
        st = cv2.resize(fbm(bw, H // 8, 2, 3, 100 + k), (bw, H), interpolation=cv2.INTER_CUBIC)         # figure drawn out 8 times along the sheet
        wob = st * 2.6 + cv2.resize(fbm(bw, H // 14, 9, 3, 200 + k), (bw, H), interpolation=cv2.INTER_CUBIC) * .35
        ring = (wob + xx / bw * 1.2) * 5.5
        cath = np.abs((ring % 1) - .5) * 2                                              # cathedral grain
        fib = cv2.resize(g.random((40, bw)).astype(np.float32), (bw, H), interpolation=cv2.INTER_CUBIC)
        fib2 = cv2.resize(g.random((200, bw * 2)).astype(np.float32), (bw, H), interpolation=cv2.INTER_AREA)
        v = .84 + .08 * cath ** 1.5 + .12 * (fib - .5) + .14 * (fib2 - .5)
        c = np.stack([v * 172, v * 134, v * 88], -1) * (.82 + .05 * (k * 3 % 4))
        im = Image.fromarray(c.clip(0, 255).astype(np.uint8))
        d = ImageDraw.Draw(im)
        for _ in range(1 + k % 2):                                                      # football patches
            x, y = int(g.integers(60, bw - 60)), int(g.integers(120, H - 120))
            d.ellipse((x - 24, y - 70, x + 24, y + 70), fill=(150, 112, 70), outline=(70, 48, 28), width=2)
        c = np.asarray(im).astype(np.float32)
        haze = fbm(bw, H, 2, 4, 300 + k)
        c *= (1 - .55 * np.clip(haze * 1.5 - .25, 0, 1) * (.4 + .6 * yy / H))[..., None]   # powder smoke, darker to the lower edge
        e = np.minimum(np.minimum(xx, bw - 1 - xx), np.minimum(yy, H - 1 - yy))
        c *= (1 - .6 * np.exp(-e / 9))[..., None]
        out[:, k * bw:(k + 1) * bw] = c
    im = Image.fromarray(out.clip(0, 255).astype(np.uint8))
    d, hd = ImageDraw.Draw(im), Image.new("L", (W, H), 128)
    h = ImageDraw.Draw(hd)
    r = random.Random(8)
    for _ in range(230):                                                                # strikes: long shallow gouges and round holes with raised splinters
        k = r.randrange(8)
        x, y = k * bw + r.randrange(20, bw - 20), int(H * r.betavariate(2.2, 1.2))
        if r.random() < .45:
            L, w = r.uniform(30, 150), r.uniform(5, 10)
            for q in range(7):
                o = r.uniform(-w, w)
                d.line((x + o, y - L * r.uniform(.3, .6), x + o * .4, y + L * r.uniform(.3, .6)), fill=((206, 166, 112), (96, 66, 38), (176, 134, 84), (60, 42, 26))[q % 4], width=r.randint(2, 4))
            d.polygon([(x - w * .5, y - L * .3), (x + w * .5, y - L * .25), (x + w * .3, y + L * .3), (x - w * .3, y + L * .35)], fill=(48, 34, 24))
            h.polygon([(x - w, y - L * .5), (x + w, y - L * .4), (x + w * .5, y + L * .5), (x - w * .5, y + L * .5)], fill=40)
        else:
            s = r.uniform(7, 10)
            for q in range(16):
                a, l = r.uniform(0, 6.28), r.uniform(1.2, 2.6)
                d.line((x, y, x + math.cos(a) * s * l * .6, y + math.sin(a) * s * l * 1.5), fill=((198, 156, 102), (92, 62, 36))[q % 2], width=2)
            d.ellipse((x - s, y - s, x + s, y + s), fill=(14, 11, 9))
            h.ellipse((x - s * 1.3, y - s * 1.3, x + s * 1.3, y + s * 1.3), fill=10)
    im.save(os.path.join(SRC, "T_R3_Ply.png"))
    hh = np.asarray(hd.filter(ImageFilter.GaussianBlur(2))).astype(np.float32) / 255 + .12 * np.asarray(im.convert("L").filter(ImageFilter.GaussianBlur(1))).astype(np.float32) / 255
    normal_map(hh, 5.0).save(os.path.join(SRC, "T_R3_Ply_N.png"))
    # --- the trap's plate, 894 x 440 cm: scaled grey steel, lead smears by the thousand, denser where lanes end
    W, H = 4096, 2048
    n1, n2, n3 = fbm(W, H, 5, 6, 1), fbm(W, H, 40, 5, 2), fbm(W, H, 260, 3, 3)
    base = 92 + 60 * (n1 - .5) + 46 * (n2 - .5) + 22 * (n3 - .5)
    c = np.stack([base, base * 1.0, base * 1.01], -1)
    rust = np.clip((fbm(W, H, 9, 6, 4) - .56) * 5, 0, 1) * np.clip(fbm(W, H, 120, 3, 5) * 1.6 - .3, 0, 1)
    c = c * (1 - rust[..., None] * .7) + np.array((96, 52, 28), np.float32) * rust[..., None] * .7
    lead, hgt = np.zeros((H, W), np.float32), np.zeros((H, W), np.float32)
    for q in range(5200):
        lane = (r.randrange(6) + .5) / 6
        x = int(W * min(max(r.gauss(lane, .035) if r.random() < .75 else r.random(), .003), .997))
        y = int(H * min(max(r.gauss(.52, .17), .01), .99))
        s = r.uniform(3, 9)
        a0 = r.uniform(0, 6.28)
        L = Image.new("L", (64, 64), 0)
        dl = ImageDraw.Draw(L)
        for k in range(r.randint(6, 14)):                                               # the splash: rays, longer up the slope
            a = a0 + k * .7 + r.uniform(-.3, .3)
            l = s * r.uniform(1.2, 2.8)
            dl.line((32, 32, 32 + math.cos(a) * l, 32 + math.sin(a) * l * (1.25 if math.sin(a) < 0 else .8)), fill=r.randint(70, 170), width=r.randint(1, 3))
        dl.ellipse((32 - s * .8, 32 - s * .8, 32 + s * .8, 32 + s * .8), fill=r.randint(150, 235))
        dl.ellipse((32 - s * .35, 32 - s * .35, 32 + s * .35, 32 + s * .35), fill=60)
        t = np.asarray(L).astype(np.float32) / 255
        x0, y0 = max(x - 32, 0), max(y - 32, 0)
        x1, y1 = min(x + 32, W), min(y + 32, H)
        t = t[y0 - y + 32:y1 - y + 32, x0 - x + 32:x1 - x + 32]
        lead[y0:y1, x0:x1] = np.maximum(lead[y0:y1, x0:x1] * .93, t)
    c = c * (1 - .8 * lead[..., None]) + np.array((186, 188, 190), np.float32) * .8 * lead[..., None] * (.75 + .4 * n2[..., None])
    yv = np.linspace(0, 1, H)[:, None]
    c *= (1 - .45 * np.clip((yv - .78) / .22, 0, 1) * (.5 + n2))[..., None]               # black rubber dust at the foot
    run = np.clip(cv2.resize(g.random((6, 700)).astype(np.float32), (W, H), interpolation=cv2.INTER_CUBIC) - .62, 0, 1)
    c *= (1 - .8 * run)[..., None]
    Image.fromarray(c.clip(0, 255).astype(np.uint8)).save(os.path.join(SRC, "T_R3_Trap.png"))
    normal_map(lead * .5 + n3 * .10 + n2 * .25, 5.0).save(os.path.join(SRC, "T_R3_Trap_N.png"))


def normal_map(h, k):
    """Height (0-1) to a DirectX normal map; k in pixels of height."""
    import numpy as np
    from PIL import Image
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * .5 * k
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * .5 * k
    n = np.stack([-gx, -gy, np.ones_like(h)], -1)                                        # v runs down the picture: DirectX green
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    d = np.random.default_rng(5).random(n.shape)                                          # dithered: shallow dents stepped into pale blocks under the beam
    return Image.fromarray(((n * .5 + .5) * 255 + d).clip(0, 255).astype(np.uint8))


# ---------------------------------------------------------------------------------------------------------------
# E3-08: the lot lamp, a shoebox head on a real arm
# ---------------------------------------------------------------------------------------------------------------
def lamp_post():
    m, lens, rim = TMesh(), TMesh(), TMesh()
    m.tube([(0, 0, 38), (0, 0, 300), (0, 0, 600), (0, 0, 792), (0, 0, 800)], [10, 9.2, 8.2, 7.4, 6.0], 16)
    m.box((0, 0, 41), (32, 32, 3), .5)
    for s in (-1, 1):
        for t in (-1, 1):
            m.cyl((s * 12, t * 12, 42), (s * 12, t * 12, 48), 1.7, 6)
    m.box((0, -10.2, 78), (10, 1.4, 16), .4)
    m.tube([(0, 0, 742), (0, 12, 770), (0, 40, 800), (0, 74, 812), (0, 100, 814)], [5.4, 5.2, 5.0, 4.8, 4.8], 14)   # the arm
    m.cyl((0, 0, 730), (0, 0, 756), 9.6, 16, 1)
    m.tube([(0, 2, 700), (0, 30, 742), (0, 62, 806)], 1.7, 8)                             # brace
    # housing: an open-bottomed box with sloped shoulders, the lamp 4 cm up inside it
    y0, y1, w, zt, zb = 94, 172, 21, 832, 806
    for s in (-1, 1):
        m.box((s * w, (y0 + y1) / 2, (zt + zb) / 2), (1.4, y1 - y0, zt - zb), .3)
    for y in (y0, y1):
        m.box((0, y, (zt + zb) / 2), (2 * w + 1.4, 1.4, zt - zb), .3)
    m.prism([(y0 - .5, zt), (y0 + 14, zt + 8), (y1 - 14, zt + 8), (y1 + .5, zt)], 0, -w - .7, w + .7)
    m.box((0, (y0 + y1) / 2, zt - 1), (2 * w, y1 - y0, 2), 0)
    for s in (-1, 1):                                                                    # door frame round the glass, two latches
        m.box((s * (w - 3), (y0 + y1) / 2, zb + .6), (6.5, y1 - y0, 1.6), .3)
        m.box((0, (y0 + y1) / 2 + s * ((y1 - y0) / 2 - 4), zb + .6), (2 * w, 8, 1.6), .3)
        m.box((s * 12, y1 + 1.4, zb + 5), (3, 2, 7), .3)
    m.cyl((0, 112, zt + 7), (0, 112, zt + 16), 4.2, 14, .6)                               # photocell
    rim.grid(8, 8, lambda u, v: ((u - .5) * 2 * (w - 1), y0 + 2 + (y1 - y0 - 4) * v, zb + 5 + 16 * (1 - max(abs(u - .5), abs(v - .5)) * 2) ** .5), flip=True)
    lens.tube([(0, 112, zb + 9), (0, 120, zb + 9), (0, 146, zb + 9), (0, 154, zb + 9)], [2, 4.6, 4.6, 2], 12)
    return "LotLamp", {"Pole": m, "Lens": lens, "Reflector": rim}


# ---------------------------------------------------------------------------------------------------------------
# E3-09: the soda machine's front. Faces +Y, X across (-40..40), Z 0..184, the cabinet's front face at Y = 0.
# ---------------------------------------------------------------------------------------------------------------
SODA = (0.0, 0.0, 0.62, 1.0)                                                            # the lit panel's part of the sheet
BTN = (0.64, 0.0, 1.0, 0.62)


def soda():
    body, lit, btn, dark, chrome, glass = (TMesh() for _ in range(6))
    H, Yf = 184.0, 6.0
    # the door: a frame round the lit panel (x -36..16, z 46..176) and a steel column to its right with the works
    for c, s in (((-38, 3, H / 2), (4, 6, H)), ((38, 3, H / 2), (4, 6, H)), ((0, 3, H - 4), (72, 6, 8)), ((-10, 3, 41), (52, 6, 10)), ((0, 3, 5), (72, 6, 10)), ((17.5, 3, 110), (3, 6, 132))):
        body.box(c, s, .9)
    nz = value_noise(6)
    body.sheet(24, 12, lambda u, v: (16 - 52 * u, 4.4 - 1.8 * max(nz(u * 3, v * 2.5) - .5, 0) * math.sin(u * math.pi) * math.sin(v * math.pi) * 2, 36 - 26 * v), (0, 0, .5, .25))   # kicked lower panel
    lit.sheet(20, 8, lambda u, v: (16 - 52 * u, 4.2 + 1.6 * math.sin(u * math.pi), 176 - 130 * v), SODA)          # bowed, back-lit acrylic
    for x in (-36.2, 16.2):
        chrome.box((x, 5.2, 111), (1.0, 2.4, 131), .3)
    for z in (45.8, 176.2):
        chrome.box((-10, 5.2, z), (53, 2.4, 1.0), .3)
    body.box((27.5, 2.2, 110), (17, 4, 132), .4)
    btn.quad([(35.5, 4.3, 175), (19.5, 4.3, 175), (19.5, 4.3, 98), (35.5, 4.3, 98)], BTN)                       # selections
    for k in range(8):
        z = 170.4 - k * 9.6
        for a, b in (((27.5, 4.9, z + 4.1), (15.4, 1.4, .5)), ((27.5, 4.9, z - 4.1), (15.4, 1.4, .5)), ((35.0, 4.9, z), (.5, 1.4, 8.4)), ((20.0, 4.9, z), (.5, 1.4, 8.4))):
            chrome.box(a, b, .1)
    chrome.box((27.5, 4.6, 80), (13, 1.2, 26), .4)                                       # coin plate: slot, return lever, bill reader, lock
    dark.box((30.5, 5.3, 88), (.7, .4, 3.4), 0)
    chrome.cyl((24, 5, 88), (24, 7.4, 88), 1.7, 14, .3)
    chrome.box((24, 7.2, 85.6), (1.2, .8, 5), .2)
    dark.box((27.5, 5.6, 75), (9.4, 1.6, 8), .4)
    dark.box((27.5, 7.0, 73.6), (7.2, 2.2, 2.4), .6)
    glass.box((27.5, 6.5, 77.3), (6.6, .3, 1.2), 0)
    chrome.cyl((27.5, 4, 58), (27.5, 5.6, 58), 2.1, 16, .3)
    dark.box((27.5, 5.8, 58), (.5, .5, 1.8), 0)
    dark.box((27.5, 4.6, 48), (8, .8, 7), .3)                                            # coin return cup
    chrome.box((27.5, 5.6, 52), (9, 2.4, .8), .2)
    dark.box((-10, -1, 23), (40, 2, 17), 0)                                              # delivery port: a hole with a hinged flap
    for c, s in (((-10, 5.0, 33), (44, 2.2, 2.2)), ((-10, 5.0, 13), (44, 2.2, 2.2)), ((-31, 5.0, 23), (2.2, 2.2, 20)), ((11, 5.0, 23), (2.2, 2.2, 20))):
        chrome.box(c, s, .5)
    dark.sheet(1, 1, lambda u, v: (9 - 38 * u, 5.2 - 3.4 * v, 31.8 - 14 * v))
    for k in range(5):
        dark.box((27.5, 4.4, 14 + k * 4), (14, .8, 1.6), .2)
    for z in (30, 92, 154):
        chrome.cyl((-40.4, 3, z - 4), (-40.4, 3, z + 4), .9, 8)
    for x in (-34, 34):
        dark.cyl((x, -6, -3), (x, -6, 1), 3, 10)
    return "Soda", {"Body": body, "Lit": lit, "Btn": btn, "Dark": dark, "Chrome": chrome}


def soda_art():
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    W, H = 4096, 4096
    w = int(W * .62)
    sh = Image.new("RGB", (W, H), (30, 30, 32))
    # the lit panel, 52 x 130 cm, 2540 x 4096 px, its own drawing: a wave, a glass pouring, the script across it
    im = Image.new("RGB", (w, H), (168, 14, 20))
    a = np.asarray(im).astype(np.float32).copy()
    yy, xx = np.mgrid[0:H, 0:w].astype(np.float32)
    a *= (1.08 - .45 * ((xx / w - .5) ** 2 + (yy / H - .45) ** 2))[..., None]
    for off, col in ((0, (236, 232, 224)), (150, (206, 30, 30)), (230, (240, 206, 120)), (270, (120, 8, 14))):
        y = H * .66 + 330 * np.sin(xx / w * 4.2 + .5) + off
        m = np.clip((yy - y) / 3, 0, 1)[..., None]
        a = a * (1 - m) + np.array(col, np.float32) * m
    im = Image.fromarray(a.clip(0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    r = random.Random(3)
    for _ in range(420):                                                                # bubbles and drops
        x, y, s = r.randrange(w), int(H * r.betavariate(2.4, 1.6)), r.choice((6, 9, 14, 22, 34))
        d.ellipse((x - s, y - s, x + s, y + s), outline=(250, 190, 170), width=max(2, s // 6))
        d.arc((x - s * .6, y - s * .6, x + s * .6, y + s * .6), 190, 270, fill=(255, 244, 236), width=max(2, s // 5))
    t = Image.new("L", (3100, 1200), 0)
    td = ImageDraw.Draw(t)
    td.text((1550, 590), "Zippy Cola", font=font(540, SCR), fill=255, anchor="mm")
    t = t.rotate(62, expand=True, resample=Image.BICUBIC)
    px, py = w // 2 - t.width // 2, int(H * .50) - t.height // 2
    im.paste(Image.new("RGB", t.size, (96, 6, 10)), (px + 16, py + 18), t)
    im.paste(Image.new("RGB", t.size, (252, 248, 240)), (px, py), t)
    d = ImageDraw.Draw(im)
    d.text((w // 2, 250), "ICE COLD", font=font(360, BLK), fill=(250, 244, 234), anchor="mm")
    d.text((w // 2, H - 220), "12 FL OZ CANS   $1.25", font=font(150), fill=(250, 238, 210), anchor="mm")
    a = np.asarray(im).astype(np.float32)
    tube = .62 + .48 * (np.exp(-((xx / w - .26) / .13) ** 2) + np.exp(-((xx / w - .74) / .13) ** 2))     # two tubes behind it
    a = a * tube[..., None] * (.9 + .2 * fbm(w, H, 3, 4, 2))[..., None]
    n = fbm(w, H, 7, 6, 7)
    a *= (1 - .30 * np.clip((yy / H - .80) / .20, 0, 1) * (.4 + n))[..., None]
    im = Image.fromarray(a.clip(0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for _ in range(170):                                                                # scratches in the acrylic catch the light
        x, y, ang, l = r.randrange(w), r.randrange(H), r.gauss(1.2, .7), r.uniform(40, 420)
        d.line((x, y, x + math.cos(ang) * l, y + math.sin(ang) * l), fill=r.choice(((228, 120, 110), (90, 10, 12), (240, 170, 150))), width=r.choice((1, 1, 2, 3)))
    sh.paste(im, (0, 0))
    # eight selections, 16 x 77 cm, one sold out
    x0, bw, bh = int(W * .64), int(W * .36), int(H * .62)
    d = ImageDraw.Draw(sh)
    for k, (t1, c, ink) in enumerate((("Zippy Cola", (176, 16, 22), (252, 246, 238)), ("Zippy Cola", (176, 16, 22), (252, 246, 238)), ("Zippy Diet", (206, 208, 210), (176, 16, 22)), ("Lime Jax", (24, 116, 48), (244, 240, 90)),
                                      ("Orange Sol", (226, 116, 14), (255, 250, 240)), ("Root 49", (74, 36, 16), (240, 206, 140)), ("Grape Duke", (74, 26, 104), (240, 230, 250)), ("Spring Water", (40, 110, 170), (244, 250, 255)))):
        y0 = int(k * bh / 8)
        d.rectangle((x0, y0 + 10, W, y0 + bh // 8 - 10), fill=c)
        f = 190
        while font(f, SCR).getlength(t1) > bw - 420:
            f -= 6
        d.text((x0 + 60, y0 + bh // 16), t1, font=font(f, SCR), fill=ink, anchor="lm")
        d.rounded_rectangle((W - 320, y0 + 70, W - 70, y0 + bh // 8 - 70), 24, fill=(238, 236, 226))
        d.text((W - 195, y0 + bh // 16), "1.25", font=font(96), fill=(30, 30, 30), anchor="mm")
        if k == 4:
            d.rectangle((W - 320, y0 + 70, W - 70, y0 + bh // 8 - 70), fill=(250, 40, 20))
            d.text((W - 195, y0 + bh // 16), "SOLD OUT", font=font(46), fill=(255, 240, 220), anchor="mm")
    os.makedirs(SRC, exist_ok=True)
    sh.save(os.path.join(SRC, "T_R3_Soda.png"))


# ---------------------------------------------------------------------------------------------------------------
# E3-10: the dumpster's body: dented sheet with its own painting for each side. Same size and place as the old one.
# ---------------------------------------------------------------------------------------------------------------
DW, DD, DZ = 200.0, 150.0, 16.0
DHT = lambda y: 112.0 + (y + DD / 2) / DD * 22.0
DCELL = {"F": (0, 0, 1, .33), "B": (0, .335, 1, .665), "L": (0, .67, .5, 1), "R": (.5, .67, 1, 1)}


def dumpster_body():
    body, wheel, inner = TMesh(), TMesh(), TMesh()
    nz = value_noise(19)
    r = random.Random(2)
    w2, d2 = DW / 2, DD / 2
    hits = {k: [(r.uniform(.08, .92), r.uniform(.12, .85), r.uniform(.05, .13), r.uniform(2.0, 5.5)) for _ in range(n)] for k, n in (("F", 7), ("B", 4), ("L", 4), ("R", 5))}

    def side(k, p0, p1, n, nu):
        L = math.hypot(p1[0] - p0[0], p1[1] - p0[1])

        def fn(u, v):                                                                   # u from the left as seen from outside, v down
            x, y = p0[0] + (p1[0] - p0[0]) * u, p0[1] + (p1[1] - p0[1]) * u
            z = DHT(y) + (DZ - DHT(y)) * v
            e = min(u, 1 - u, v, 1 - v)
            d = 0.0
            if e > .01:
                d = 2.2 * max(nz(x * .03 + 3, z * .035, y * .03) - .5, 0)
                for cu, cv, s, dep in hits[k]:
                    q = ((u - cu) * L / 100) ** 2 + ((v - cv) * 1.1) ** 2
                    d += dep * math.exp(-q / (s * s * 2.5)) * (1 + .25 * math.sin(14 * (u - cu) + 9 * (v - cv)))
                d *= min(e / .06, 1)
            return (x - n[0] * d, y - n[1] * d, z)
        body.sheet(nu, 40, fn, DCELL[k])
        inner.sheet(1, 1, lambda u, v: tuple(a - b for a, b in zip(fn(1 - u, v), (n[0] * 7, n[1] * 7, 0))))
    side("F", (-w2, -d2), (w2, -d2), (0, -1), 72)
    side("R", (w2, -d2), (w2, d2), (1, 0), 54)
    side("B", (w2, d2), (-w2, d2), (0, 1), 72)
    side("L", (-w2, d2), (-w2, -d2), (-1, 0), 54)
    inner.box((0, 0, DZ), (DW, DD, 2), 0)

    def uv_box(c, s, b, cell, axis_u, flip):                                            # trim takes its colours from the side it sits on
        n0 = len(body.f)
        body.box(c, s, b)
        a = DCELL[cell]
        for fi in range(n0, len(body.f)):
            m = {}
            for i in body.f[fi]:
                p = body.v[i]
                h = (p[axis_u] + (w2 if axis_u == 0 else d2)) / (DW if axis_u == 0 else DD)
                h = min(max(h if flip else 1 - h, .005), .995)
                v = min(max((DHT(p[1]) - p[2]) / (DHT(p[1]) - DZ), .004), .996)
                m[i] = (a[0] + (a[2] - a[0]) * h, a[1] + (a[3] - a[1]) * v)
            body.uv[fi] = m
    for x in (-72, -36, 0, 36, 72):
        uv_box((x + r.uniform(-.8, .8), -d2 - 1.8, 64), (7, 4, 92), 1.3, "F", 0, False)
        uv_box((x, d2 + 1.8, 74), (7, 4, 112), 1.3, "B", 0, True)
    for s, k in ((-1, "L"), (1, "R")):
        fl = k == "L"
        for y in (-66, 66):
            uv_box((s * (w2 + 1.8), y, 64), (4, 7, 92), 1.2, k, 1, fl)
        for z, h in ((79, 2), (63, 2)):
            uv_box((s * (w2 + 7), 0, z), (13, 112, h), .4, k, 1, fl)
        uv_box((s * (w2 + 13.4), 0, 71), (1.2, 112, 18), .3, k, 1, fl)
        for y in (-56, 56):
            uv_box((s * (w2 + 7), y, 71), (13, 1, 16), .2, k, 1, fl)
    uv_box((0, -d2 - 1, 110), (DW + 7, 7, 5), 1, "F", 0, False)
    uv_box((0, -d2 - 1, 18.5), (DW + 4, 6, 5), 1, "F", 0, False)
    uv_box((0, d2 + 1, 132), (DW + 7, 7, 5), 1, "B", 0, True)
    uv_box((0, d2 + 1, 18.5), (DW + 4, 6, 5), 1, "B", 0, True)
    for s, k in ((-1, "L"), (1, "R")):
        n0 = len(body.v)
        uv_box((s * (w2 + 1), 0, 121), (7, DD + 6, 5), 1, k, 1, k == "L")
        for i in range(n0, len(body.v)):                                                # the top rail follows the slope
            x, y, z = body.v[i]
            body.v[i] = (x, y, z - 121 + DHT(max(min(y, d2), -d2)) - 2)
        uv_box((s * (w2 + 1), 0, 18.5), (6, DD + 4, 5), 1, k, 1, k == "L")
    n0 = len(body.f)
    for x in (-82, 82):                                                                 # casters: fork, plate, tyre, hub
        for y in (-60, 60):
            an = r.uniform(-40, 40)
            c, s = math.cos(math.radians(an)), math.sin(math.radians(an))
            xf = lambda p: (x + p[0] * c - p[1] * s, y + p[0] * s + p[1] * c, p[2])
            body.box((0, 0, 16.4), (13, 13, 1.4), .2, xf)
            for q in (-3.6, 3.6):
                body.box((q, 2, 10.5), (.8, 8, 12), .2, xf)
            body.cyl((-4.6, 4, 7.6), (4.6, 4, 7.6), 1.1, 8, 0, xf)
            wheel.cyl((-2.4, 4, 7.6), (2.4, 4, 7.6), 7.6, 22, 1.1, xf)
    for fi in range(n0, len(body.f)):
        body.uv[fi] = {i: (.02 + (body.v[i][0] % 9) / 900, .31) for i in body.f[fi]}
    return "Dumpster", {"Body": body, "Wheel": wheel, "Inner": inner}


def dumpster_art():
    import cv2
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    W = H = 4096
    r = random.Random(40)
    sheet = np.zeros((H, W, 3), np.float32)
    nrm = np.full((H, W), .5, np.float32)
    rgh = np.full((H, W), .5, np.float32)
    ribs = {"F": [(x + 100) / 200 for x in (-72, -36, 0, 36, 72)], "B": [(x + 100) / 200 for x in (-72, -36, 0, 36, 72)], "L": [.06, .94], "R": [.06, .94]}
    for si, (k, a) in enumerate(DCELL.items()):
        x0, y0, x1, y1 = int(a[0] * W), int(a[1] * H), int(a[2] * W), int(a[3] * H)
        w, h = x1 - x0, y1 - y0
        cm = w / (DW if k in "FB" else DD)                                              # px per cm
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
        N = lambda cmsize, o, s: fbm(w, h, max(int(w / cm / cmsize), 2), o, s + si * 50)
        big, mid, fine = N(60, 5, 1), N(12, 5, 2), N(1.5, 3, 3)
        c = np.stack([24 + 10 * big, 70 + 20 * big, 44 + 14 * big], -1) * (.86 + .28 * mid[..., None])
        faded = np.clip((N(45, 5, 4) - .5) * 3, 0, 1)[..., None]
        c = c * (1 - .35 * faded) + np.array((86, 112, 92), np.float32) * .35 * faded     # chalked paint
        # where paint goes first: the bottom hem, the top rail, the ribs' edges and the welds
        e = np.exp(-(h - yy) / (9 * cm)) + .55 * np.exp(-yy / (4 * cm))
        for q in ribs[k]:
            t = np.abs(np.abs(xx - q * w) - 3.9 * cm)
            e = np.maximum(e, .75 * np.exp(-t / (1.3 * cm)) * (.35 + .9 * np.clip(yy / h, 0, 1)))
        e = np.maximum(e, .7 * np.exp(-np.minimum(xx, w - xx) / (2.2 * cm)))
        score = e * 1.05 + (mid - .5) * 1.5 + (fine - .5) * .75 + (big - .5) * .7
        bare = np.clip((score - .70) * 9, 0, 1)                                          # rusted through the paint
        halo = np.clip((score - .50) * 4, 0, 1)
        scr = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(scr)
        for _ in range(150 if k in "FB" else 110):                                       # scrapes: truck forks, carts, bumpers
            zc = r.choice((.35, .5, .62, .8)) + r.gauss(0, .07)
            x, y, l, an = r.uniform(0, w), zc * h, r.expovariate(1 / 16) * cm, r.gauss(0, .12)
            for q in range(r.randint(1, 5)):
                o = r.uniform(-2, 2) * cm
                d.line((x, y + o, x + l * r.uniform(.5, 1), y + o + l * math.sin(an)), fill=r.randint(90, 255), width=r.choice((2, 2, 3, 5, 8)))
        scr = np.asarray(scr.filter(ImageFilter.GaussianBlur(.8))).astype(np.float32) / 255 * np.clip((N(4, 4, 6) - .30) * 4, 0, 1)
        prim = np.array((120, 116, 108), np.float32) * (.8 + .4 * fine[..., None])
        c = c * (1 - .9 * scr[..., None]) + prim * .9 * scr[..., None]
        old = scr * np.clip((N(9, 4, 7) - .42) * 5, 0, 1)                                # older scrapes have rusted
        rust = np.stack([70 + 60 * (mid - .3), 37 + 30 * (mid - .3), 21 + 14 * (mid - .3)], -1) * (.55 + .9 * fine[..., None])
        c = c * (1 - .45 * halo[..., None]) + np.array((74, 46, 24), np.float32) * .45 * halo[..., None] * (c.mean(-1, keepdims=True) / 60 + .4)
        m = np.maximum(bare, .85 * old)[..., None]
        c = c * (1 - m) + rust * m
        im = Image.fromarray(c.clip(0, 255).astype(np.uint8))
        lay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(lay)
        if k == "F":
            s = cm
            d.text((.27 * w, .20 * h), "MESA VERDE DISPOSAL", font=font(int(6.2 * s), BLK), fill=(226, 224, 206, 225), anchor="mm")
            d.text((.27 * w, .285 * h), "555-0142", font=font(int(6 * s)), fill=(226, 224, 206, 215), anchor="mm")
            d.rectangle((.735 * w, .20 * h, .835 * w, .45 * h), fill=(232, 198, 40, 240))
            for i, t in enumerate(("CAUTION", "DO NOT PLAY", "ON OR AROUND", "THIS CONTAINER")):
                d.text((.785 * w, .235 * h + i * 3.6 * s), t, font=font(int(2.1 * s if i else 3.0 * s)), fill=(20, 18, 14, 255), anchor="mm")
            d.text((.89 * w, .62 * h), "4 YD", font=font(int(7 * s), BLK), fill=(226, 224, 206, 190), anchor="mm")
        elif k in "LR":
            d.text((.5 * w, .17 * h), "0417" if k == "L" else "M V D", font=font(int(11 * cm), BLK), fill=(226, 224, 206, 205), anchor="mm")
        else:
            d.text((.5 * w, .25 * h), "NO HOT ASHES", font=font(int(9 * cm), BLK), fill=(226, 224, 206, 190), anchor="mm")
        L = np.asarray(lay.filter(ImageFilter.GaussianBlur(.7))).astype(np.float32)
        al = L[..., 3:] / 255 * (1 - np.clip(m * 1.3, 0, 1)) * (1 - .8 * scr[..., None]) * np.clip((N(3, 4, 8)[..., None] - .22) * 5, 0, 1)
        c = np.asarray(im).astype(np.float32) * (1 - al) + L[..., :3] * al * (.75 + .3 * mid[..., None])
        g = np.random.default_rng(si)                                                    # runs of filth from the rim and of rust from every hole
        col = .6 * cv2.resize(g.random((3, int(w / cm / 5))).astype(np.float32), (w, h), interpolation=cv2.INTER_CUBIC) + .4 * cv2.resize(g.random((4, int(w / cm / .9))).astype(np.float32), (w, h), interpolation=cv2.INTER_CUBIC)
        run = np.clip((col - .46) * 1.5, 0, .62) * np.clip(1.15 - yy / h * .9, 0, 1) * (.5 + .7 * mid)
        c = c * (1 - .72 * run[..., None]) + np.array((20, 16, 11), np.float32) * .72 * run[..., None]
        drop = cv2.blur(bare, (3, 1))
        kern = np.zeros((int(26 * cm) | 1, 1), np.float32)
        kern[: len(kern) // 2 + 1, 0] = 0
        kern[len(kern) // 2:, 0] = np.linspace(0, 1, len(kern) - len(kern) // 2)[::1] * 0 + np.linspace(1, 0, len(kern) - len(kern) // 2)
        kern /= kern.sum()
        weep = np.clip(cv2.filter2D(drop, -1, kern[::-1], borderType=cv2.BORDER_CONSTANT) * 1.5, 0, 1) * (1 - m[..., 0]) * np.clip((cv2.resize(g.random((2, int(w / cm / .7))).astype(np.float32), (w, h), interpolation=cv2.INTER_LINEAR) - .35) * 2, 0, 1)
        c = c * (1 - .55 * weep[..., None]) + np.array((62, 34, 17), np.float32) * .55 * weep[..., None]
        mud = np.clip(np.exp(-(h - yy) / (7 * cm)) * (.6 + 1.2 * big) - .1, 0, 1) * .75
        c = c * (1 - mud[..., None]) + np.array((44, 36, 27), np.float32) * mud[..., None]
        sheet[y0:y1, x0:x1] = c
        nrm[y0:y1, x0:x1] = .5 - .28 * m[..., 0] + .22 * (fine - .5) * m[..., 0] - .10 * scr + .03 * (fine - .5)
    Image.fromarray(sheet.clip(0, 255).astype(np.uint8)).save(os.path.join(SRC, "T_R3_Dumpster.png"))
    normal_map(nrm, 4.0).save(os.path.join(SRC, "T_R3_Dumpster_N.png"))


def wet_box():
    """A moving box left in the rain by the dumpster: sides bowed, top flaps hanging, one corner gone soft. Cardboard 5 mm thick."""
    m = TMesh()
    nz = value_noise(33)
    w, d, h = 46.0, 38.0, 34.0
    sag = lambda t: 1 - .16 * max(nz(t * 1.3, 2) - .3, 0)

    def wall(p0, p1, n, seed):
        def fn(u, v, back=0.0):
            x, y = p0[0] + (p1[0] - p0[0]) * u, p0[1] + (p1[1] - p0[1]) * u
            b = 3.2 * math.sin(u * math.pi) * math.sin(min(v * 1.1, 1) * math.pi) * (nz(seed, 1) - .25) + 1.1 * (nz(u * 6 + seed, v * 5) - .5)
            c = 4.5 * max(0, 1 - abs(x - w / 2) / 14 - abs(y + d / 2) / 14) * (1 - v)
            return (x + n[0] * (b - back) - c, y + n[1] * (b - back) + c, max(h * (1 - v) * sag(x * .05 + y * .03 + 5) - c, 0))
        m.sheet(16, 12, fn)
        m.sheet(16, 12, lambda u, v: fn(1 - u, v, .6))
        ang, L = {1: 118, 2: 40, 3: 150, 4: 12}[seed], (d if seed % 2 else w) * .48

        def flap(u, v, back=0.0):                                                       # v from its free edge to the hinge
            q = fn(u, 0)
            t = (1 - v) * L
            a = math.radians(ang) + .35 * (1 - v) ** 2 + .25 * (nz(u * 3 + seed, v * 3) - .5)
            return (q[0] + n[0] * (t * math.sin(a) - back), q[1] + n[1] * (t * math.sin(a) - back), max(q[2] + t * math.cos(a) + back * .4, .4))
        m.sheet(10, 8, flap)
        m.sheet(10, 8, lambda u, v: flap(1 - u, v, .6))
    a, b = w / 2, d / 2
    wall((-a, -b), (a, -b), (0, -1), 1)
    wall((a, -b), (a, b), (1, 0), 2)
    wall((a, b), (-a, b), (0, 1), 3)
    wall((-a, b), (-a, -b), (-1, 0), 4)
    m.box((0, 0, .5), (w - 1, d - 1, .6), 0)
    return "WetBox", {"Card": m}


GROUPS = {"shops": (diner, gas), "stair": (stair, stair_col), "range": (baffle, trap), "lamp": (lamp_post,), "soda": (soda,), "dumpster": (dumpster_body, wet_box)}
ART = {"shops": shop_art, "range": range_art, "soda": soda_art, "dumpster": dumpster_art}


def main(what):
    """what: group names; 'noart' leaves the pictures alone."""
    tris = 0
    for g in [k for k in GROUPS if k in what] or GROUPS:
        if g in ART and "noart" not in what:
            ART[g]()
        for fn in GROUPS[g]:
            name, P = fn()
            for k, m in P.items():
                if m.f:
                    tris += write(m, f"SM_R3_{name}_{k}", 22.0 if k in ("Tread", "Chip") else 40.0)
        print(g, "triangles so far", tris)


if __name__ == "__main__" and "unreal" not in sys.modules:
    main(sys.argv[1:])
