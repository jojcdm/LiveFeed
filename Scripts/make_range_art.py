"""Draws the range's own pictures (realism loop round 1): signs, divider wear and the bullet-mark atlas.

Plain Python with numpy, scipy and Pillow (not the editor's Python). Everything is invented: no real department, maker
or range. Output: Import/Range/*.png, imported by Scripts/range_set_dressing.py.
Run: python Scripts/make_range_art.py
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy import ndimage as nd

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Import", "Range")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(71)


def font(size, bold=True, name=None):
    return ImageFont.truetype("C:/Windows/Fonts/" + (name or ("arialbd.ttf" if bold else "arial.ttf")), size)


def noise(n, scale, seed, octaves=4, ay=1.0):
    """Tile-free fractal noise, 0-1, n x n px, feature size ~scale px (ay stretches it vertically)."""
    r = np.random.default_rng(seed)
    out, amp, tot = np.zeros((n, n)), 1.0, 0.0
    for _ in range(octaves):
        g = r.random((int(n / (scale * ay)) + 5, int(n / scale) + 5))
        z = nd.zoom(g, (n / (g.shape[0] - 4), n / (g.shape[1] - 4)), order=3)[:n, :n]
        out += amp * z
        tot += amp
        amp *= 0.5
        scale = max(scale / 2.0, 1.5)
    out /= tot
    return np.clip((out - 0.5) * 1.6 + 0.5, 0, 1)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------------------------------------------------------
# Signs: one 2048 atlas. Cells in px (x, y, w, h); range_set_dressing.py reads the same table.
CELLS = {
    "rules": (0, 0, 900, 1200), "exit": (920, 0, 560, 220), "ears": (920, 240, 560, 400), "ext": (920, 660, 240, 480),
    "clock": (1500, 0, 540, 540), "lane1": (0, 1220, 256, 256), "lane2": (266, 1220, 256, 256), "lane3": (532, 1220, 256, 256),
    "lane4": (798, 1220, 256, 256), "lane5": (1064, 1220, 256, 256), "lane6": (1330, 1220, 256, 256),
    "note1": (1500, 560, 260, 340), "note2": (1780, 560, 260, 340), "note3": (1180, 660, 300, 390), "door": (1500, 920, 540, 180),
    "label": (1620, 1220, 420, 120), "box": (0, 1500, 600, 400), "panel": (1620, 1360, 420, 200), "target": (640, 1500, 300, 450),
}


def dirty(im, seed, amount=0.10, edge=0.12):
    """Handling, dust and yellowing over a printed sheet."""
    a = np.asarray(im.convert("RGB")).astype(float) / 255.0
    h, w = a.shape[:2]
    n = noise(max(h, w), 130, seed)[:h, :w, None]
    f = noise(max(h, w), 6, seed + 1, 2)[:h, :w, None]
    yy, xx = np.mgrid[0:h, 0:w]
    d = np.minimum(np.minimum(xx, w - 1 - xx) / w, np.minimum(yy, h - 1 - yy) / h)[..., None]
    a = a * (1 - amount * n - 0.05 * f) * (1 - edge * np.exp(-d / 0.02))
    a *= np.array([1.0, 0.985, 0.95])
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))


def signs():
    at = Image.new("RGB", (2048, 2048), (150, 150, 148))

    def put(name, im, seed, **k):
        x, y, w, h = CELLS[name]
        at.paste(dirty(im.resize((w, h), Image.LANCZOS), seed, **k), (x, y))

    def sheet(name, col):
        _, _, w, h = CELLS[name]
        im = Image.new("RGB", (w, h), col)
        return im, ImageDraw.Draw(im), w, h

    def centre(d, w, y, text, f, col):
        d.text(((w - d.textlength(text, font=f)) / 2, y), text, font=f, fill=col)

    im, d, w, h = sheet("rules", (226, 226, 220))
    d.rectangle((0, 0, w, 150), fill=(24, 40, 66))
    centre(d, w, 38, "RANGE RULES", font(80), (236, 236, 232))
    rules = ["Obey the range officer at all times.", "Eyes and ears on before the line goes hot.",
             "Treat every firearm as loaded.", "Muzzle downrange. Always.",
             "Finger off the trigger until sights\nare on target.", "No one forward of the firing line\nuntil the line is called cold.",
             "Holster or bench your weapon\nbefore stepping back.", "Call out CEASE FIRE if you see\nanything unsafe.",
             "Pick up your brass. Bag your trash.", "Wash hands before eating or drinking."]
    y = 180
    for i, r in enumerate(rules):
        d.text((46, y), "%d" % (i + 1), font=font(46), fill=(150, 24, 20))
        for ln in r.split("\n"):
            d.text((120, y + 2), ln, font=font(40, False), fill=(26, 26, 28))
            y += 48
        y += 24
    d.rectangle((0, h - 74, w, h), fill=(150, 24, 20))
    centre(d, w, h - 62, "LEAD HAZARD  -  NO FOOD OR DRINK", font(40), (236, 232, 226))
    d.rectangle((6, 6, w - 7, h - 7), outline=(60, 62, 66), width=6)
    put("rules", im, 1)

    im, d, w, h = sheet("exit", (12, 4, 4))
    f = font(196)
    centre(d, w, 2, "EXIT", f, (255, 34, 18))
    x, y0, cw, ch = CELLS["exit"]
    at.paste(im, (x, y0))

    im, d, w, h = sheet("ears", (226, 180, 30))
    d.rectangle((0, 0, w, 118), fill=(20, 20, 20))
    centre(d, w, 14, "CAUTION", font(88), (232, 186, 36))
    for i, t in enumerate(("EYE AND EAR", "PROTECTION REQUIRED", "BEYOND THIS POINT")):
        centre(d, w, 142 + i * 78, t, font(44), (18, 18, 18))
    put("ears", im, 2)

    im, d, w, h = sheet("ext", (176, 22, 18))
    for i, t in enumerate(("FIRE", "EXTIN-", "GUISHER")):
        centre(d, w, 26 + i * 60, t, font(48), (238, 236, 232))
    d.polygon([(w // 2, h - 40), (w // 2 - 70, h - 150), (w // 2 + 70, h - 150)], fill=(238, 236, 232))
    d.rectangle((w // 2 - 26, h - 240, w // 2 + 26, h - 150), fill=(238, 236, 232))
    put("ext", im, 3)

    im, d, w, h = sheet("clock", (232, 232, 226))
    c = w / 2
    for i in range(60):
        a = np.radians(i * 6)
        r0 = 236 if i % 5 else 214
        d.line([c + r0 * np.sin(a), c - r0 * np.cos(a), c + 252 * np.sin(a), c - 252 * np.cos(a)], fill=(20, 20, 20), width=4 if i % 5 else 11)
    for i in range(1, 13):
        a = np.radians(i * 30)
        t = str(i)
        f = font(56)
        d.text((c + 172 * np.sin(a) - d.textlength(t, font=f) / 2, c - 172 * np.cos(a) - 32), t, font=f, fill=(18, 18, 18))
    for ang, ln, wd in ((2.25 * 30, 120, 17), (15 * 6, 190, 11), (43 * 6, 205, 4)):   # 02:15, as the overlay
        a = np.radians(ang)
        d.line([c - 26 * np.sin(a), c + 26 * np.cos(a), c + ln * np.sin(a), c - ln * np.cos(a)],
               fill=(160, 24, 20) if wd == 4 else (16, 16, 16), width=wd)
    put("clock", im, 4, amount=0.05, edge=0.0)

    for i in range(1, 7):
        im, d, w, h = sheet("lane%d" % i, (222, 222, 216))
        f = font(226)
        d.text(((w - d.textlength(str(i), font=f)) / 2, -6), str(i), font=f, fill=(20, 22, 26))
        d.rectangle((5, 5, w - 6, h - 6), outline=(20, 22, 26), width=6)
        put("lane%d" % i, im, 10 + i, amount=0.2)

    texts = {"note1": ("QUALIFICATION\nSCHEDULE", 26, 11), "note2": ("CLEANING ROTA", 26, 13), "note3": ("NOTICE\nLANE 2 TARGET\nCARRIER OUT\nOF ORDER", 34, 3)}
    for name, (t, size, lines) in texts.items():
        im, d, w, h = sheet(name, (232, 231, 224) if name != "note1" else (224, 218, 176))
        y = 22
        for ln in t.split("\n"):
            centre(d, w, y, ln, font(size), (28, 28, 34))
            y += size + 8
        for k in range(lines):   # rows of small type: lines of words, unreadable at this size on a real photo too
            x = 24
            yy = y + 20 + k * ((h - y - 40) / lines)
            while x < w - 50:
                ww = int(rng.integers(8, 34))
                d.rectangle((x, yy, x + ww, yy + 6), fill=(90, 90, 100))
                x += ww + 7
        put(name, im, 30 + size + lines)

    im, d, w, h = sheet("door", (30, 60, 104))
    centre(d, w, 24, "RANGE CONTROL", font(58), (234, 234, 230))
    centre(d, w, 100, "KEEP DOOR CLOSED", font(42, False), (234, 234, 230))
    put("door", im, 41)
    im, d, w, h = sheet("label", (214, 170, 34))
    centre(d, w, 8, "BRASS ONLY", font(64), (18, 18, 18))
    centre(d, w, 78, "no live rounds", font(30, False), (18, 18, 18))
    put("label", im, 42)
    im, d, w, h = sheet("panel", (228, 226, 220))
    d.rectangle((0, 0, w, 56), fill=(170, 24, 20))
    centre(d, w, 6, "DANGER", font(42), (238, 236, 232))
    centre(d, w, 76, "208 VOLTS", font(46), (20, 20, 20))
    centre(d, w, 136, "KEEP AREA CLEAR", font(34), (20, 20, 20))
    put("panel", im, 43)
    im, d, w, h = sheet("box", (158, 124, 82))
    centre(d, w, 90, "PAPER TARGETS", font(54), (54, 40, 28))
    centre(d, w, 160, "TYPE B   QTY 250", font(40, False), (54, 40, 28))
    d.line((40, 330, 250, 330), fill=(54, 40, 28), width=5)
    put("box", im, 44, amount=0.22)
    im, d, w, h = sheet("target", (212, 208, 196))
    d.ellipse((w * .36, h * .1, w * .64, h * .32), fill=(30, 32, 38))
    d.rounded_rectangle((w * .16, h * .33, w * .84, h * .97), 40, fill=(30, 32, 38))
    put("target", im, 45)
    at.save(os.path.join(OUT, "T_Range_Signs.png"))


# ---------------------------------------------------------------------------------------------------------------
def divider_wear():
    """RGBA, one 150 x 180 cm divider face: rows of staples, torn paper corners, tape, scuffs at hip height."""
    W, H = 1280, 1536
    s = W / 150.0   # px per cm
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for _ in range(260):   # rubs and scratches, mostly where hips, elbows and gear bags pass
        y = rng.normal(0.52, 0.14) * H
        x = rng.random() * W
        a = rng.normal(0, 0.35)
        ln = rng.exponential(7) * s
        g = int(rng.integers(95, 165))
        d.line((x, y, x + ln * np.cos(a), y + ln * np.sin(a)), fill=(g, g, g - 4, int(rng.integers(60, 190))), width=int(rng.choice([1, 2, 2, 4])))
    im = im.filter(ImageFilter.GaussianBlur(0.7))
    d = ImageDraw.Draw(im)
    for cx, cy in ((36, 42), (88, 36), (118, 60)):   # where notices were stapled and torn off
        for _ in range(int(rng.integers(9, 16))):
            x, y, a = (cx + rng.normal(0, 8)) * s, (cy + rng.normal(0, 9)) * s, rng.choice([0, 1.57, 0.6, 2.4]) + rng.normal(0, 0.15)
            L = 0.55 * s
            d.line((x - L * np.cos(a), y - L * np.sin(a) + 2, x + L * np.cos(a), y + L * np.sin(a) + 2), fill=(8, 8, 8, 150), width=3)
            d.line((x - L * np.cos(a), y - L * np.sin(a), x + L * np.cos(a), y + L * np.sin(a)), fill=(196, 194, 188, 255), width=2)
        for _ in range(2):
            x, y = (cx + rng.normal(0, 9)) * s, (cy + rng.normal(0, 9)) * s
            p = [(x + r * np.cos(t), y + r * np.sin(t)) for t, r in zip(np.linspace(0, 6.28, 9)[:-1], rng.uniform(0.6, 2.0, 8) * s)]
            d.polygon(p, fill=(206, 200, 184, 235))
    for cx, cy, a in ((62, 66, 0.05), (110, 30, -0.1)):   # grey cloth tape
        x, y = cx * s, cy * s
        c_, s_ = np.cos(a), np.sin(a)
        q = [(-5.5, -2.4), (5.2, -2.4), (5.6, 2.3), (-5.2, 2.5)]
        d.polygon([(x + (u * c_ - v * s_) * s, y + (u * s_ + v * c_) * s) for u, v in q], fill=(126, 128, 130, 240))
    a = np.asarray(im).astype(float)
    n = noise(1536, 60, 5)[:H, :W]
    a[..., 3] *= 0.45 + 0.7 * n
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "T_Range_DividerWear.png"))


# ---------------------------------------------------------------------------------------------------------------
# Bullet marks: 4 variants (columns) x 8 kinds (rows), 512 px a cell. Alpha 0 at every cell's border.
N = 512
yy, xx = np.mgrid[0:N, 0:N]
X, Y = (xx + 0.5) / N * 2 - 1, (yy + 0.5) / N * 2 - 1
RR, TH = np.hypot(X, Y), np.arctan2(Y, X)


def ragged(seed, amount, sharp=1.0):
    """1 +/- amount: an irregular outline by angle, with a few sharp chips rather than a wobbly circle."""
    r = np.random.default_rng(seed)
    v = np.zeros_like(TH)
    for k, a in ((1, .5), (2, .45), (3, .4), (5, .35), (8, .28), (13, .2), (21, .13)):
        v += a * np.sin(k * TH + r.random() * 6.28) * r.uniform(0.5, 1.2)
    return 1 + amount * v / 1.1 + amount * sharp * (noise(N, 26, seed + 7, 3) - 0.5) * 1.6


def cell(kind, v):
    """(rgb linear, alpha, height) of one mark."""
    sd = 100 * kind + 11 * v + 5
    r = np.random.default_rng(sd)
    n1, n2, n3 = noise(N, 40, sd), noise(N, 9, sd + 1, 3), noise(N, 120, sd + 2)
    ox, oy = r.normal(0, 0.03, 2)
    rr = np.hypot(X - ox, Y - oy)
    rgb = np.zeros((N, N, 3))
    border = 1 - smooth(0.80, 0.97, np.maximum(abs(X), abs(Y)))

    def mix(col, m):
        nonlocal rgb
        rgb = rgb * (1 - m[..., None]) + np.asarray(col) * m[..., None]

    if kind in (0, 1):   # drywall: entry / exit
        big = kind == 1
        hole = rr / ((0.30 if big else 0.115) * ragged(sd, 0.45 if big else 0.22))
        tear = rr / ((0.56 if big else 0.31) * ragged(sd + 3, 0.6))
        tm, hm = 1 - smooth(0.92, 1.04, tear), 1 - smooth(0.85, 1.05, hole)
        rgb[:] = (0.62, 0.61, 0.58)
        mix((0.70, 0.69, 0.65), tm)
        rgb *= (0.72 + 0.5 * n2 * 0.9)[..., None]
        mix((0.40, 0.34, 0.26), tm * smooth(0.6, 0.95, tear) * smooth(0.45, 0.7, n1) * 0.8)      # the paper's brown core
        mix((0.10, 0.10, 0.10), (1 - smooth(1.0, 1.7, hole)) * (0.75 if not big else 0.4))        # bullet wipe
        mix((0.008, 0.008, 0.007), hm)
        dust = 0.34 * np.exp(-(rr / 0.42) ** 2) * (0.3 + 1.1 * n3)
        al = np.maximum.reduce([dust, tm * 0.97, hm])
        ht = -0.5 * tm * (1 - tear.clip(0, 1) * 0.5) - 1.2 * hm + 0.35 * np.exp(-((tear - 1.02) / 0.07) ** 2) + 0.08 * n2 * tm
    elif kind == 2:   # painted block: a chipped crater down to raw concrete, lead in the middle
        crater = rr / (0.42 * ragged(sd, 0.34, 0.7))
        inner = rr / (0.15 * ragged(sd + 3, 0.4))
        cm = 1 - smooth(0.95, 1.02, crater)
        rgb[:] = (0.46, 0.45, 0.43)   # fresh broken stone is paler than any old face
        rgb *= (0.6 + 0.7 * n2)[..., None]
        mix((0.60, 0.59, 0.56), cm * smooth(0.5, 0.7, n1) * 0.7)
        mix((0.10, 0.10, 0.10), (1 - smooth(0.4, 1.3, inner)) * 0.85)
        crack = np.zeros_like(rr)
        for _ in range(3):
            a = r.random() * 6.28
            off = abs(((TH - a + 3.14159) % 6.28318) - 3.14159) * rr + 0.05 * (n1 - 0.5) * rr
            crack = np.maximum(crack, np.exp(-(off / 0.006) ** 2) * (1 - smooth(0.45, r.uniform(0.6, 0.85), rr)) * (crater > 0.9))
        mix((0.06, 0.06, 0.06), crack * (1 - cm))
        dust = 0.22 * np.exp(-(rr / 0.5) ** 2) * (0.3 + 1.1 * n3)
        al = np.maximum.reduce([dust, cm * 0.98, crack * 0.75])
        ht = -1.0 * cm * (1 - crater.clip(0, 1) ** 2 * 0.75) + 0.3 * cm * n2 - 0.25 * crack
    elif kind == 3:   # wood: a small dark hole, a dented dark rim, a few pale splinters standing out along the grain (local X)
        hole = np.hypot(X - ox, (Y - oy) * 1.1) / (0.115 * ragged(sd, 0.22))
        hm = 1 - smooth(0.85, 1.05, hole)
        spl, shade = np.zeros_like(rr), np.zeros_like(rr)
        for _ in range(int(r.integers(7, 13))):
            side = r.choice([-1, 1])
            L, wd, y0, tilt = r.uniform(0.12, 0.62), r.uniform(0.010, 0.032), r.normal(0, 0.075), r.normal(0, 0.10)
            u = (X - ox) * side - 0.05
            t = np.clip(u / L, 0, 1)
            off = (Y - oy) - y0 - tilt * u + 0.03 * (n1 - 0.5)
            m = (1 - smooth(0.6, 1.1, abs(off) / (wd * (1 - t) ** 0.7 * smooth(-0.03, 0.10, u) + 1e-4))) * (u > 0) * (u < L)
            spl = np.maximum(spl, m * r.uniform(0.55, 1.0))
            shade = np.maximum(shade, np.exp(-((off - wd * 1.3) / 0.018) ** 2) * (u > 0) * (u < L) * (1 - t))
        rim = np.exp(-((hole - 1.25) / 0.4) ** 2)
        rgb[:] = (0.05, 0.034, 0.022)
        mix((0.40, 0.27, 0.15), spl)
        rgb *= (0.7 + 0.6 * n2)[..., None]
        mix((0.004, 0.0035, 0.003), hm)
        al = np.maximum.reduce([hm, 0.65 * rim, 0.5 * shade, spl * 0.95])
        ht = -1.2 * hm - 0.25 * rim + 0.45 * spl
    elif kind == 4:   # painted sheet metal: clean hole, a thin bright ring of bare metal, a shallow dent round it
        hole = rr / (0.17 * ragged(sd, 0.07, 0.3))
        ring = rr / (0.245 * ragged(sd + 3, 0.16, 0.8))
        hm, fm = 1 - smooth(0.94, 1.03, hole), 1 - smooth(0.97, 1.03, ring)
        rgb[:] = (0.02, 0.02, 0.022)   # the dent's shade: only its bent reflection should tell
        mix((0.34, 0.34, 0.35), fm)
        mix((0.62, 0.62, 0.63), fm * np.exp(-((hole - 1.12) / 0.07) ** 2))
        mix((0.004, 0.004, 0.004), hm)
        dent = np.exp(-(rr / 0.40) ** 2) * (1 - smooth(0.6, 0.8, rr))
        al = np.maximum.reduce([fm * 0.97, hm, dent * 0.45])
        ht = -2.2 * np.exp(-(rr / 0.36) ** 2) - 0.7 * hm
    elif kind == 5:   # rubber: closes behind the bullet to a small dark pucker with short slits
        hm = 1 - smooth(0.7, 1.15, rr / (0.17 * ragged(sd, 0.35)))
        a0 = r.random() * 6.28
        sl = np.zeros_like(rr)
        for k in range(int(r.integers(3, 5))):
            a = a0 + k * 1.7 + r.normal(0, 0.3)
            along = (X - ox) * np.cos(a) + (Y - oy) * np.sin(a)
            across = -(X - ox) * np.sin(a) + (Y - oy) * np.cos(a) + 0.06 * (n1 - 0.5)
            L = r.uniform(0.25, 0.5)
            wd = 0.05 * np.clip(1 - along / L, 0, 1) * (along > -0.05)
            sl = np.maximum(sl, 1 - smooth(0.6, 1.2, abs(across) / (wd + 1e-4)))
        pk = np.exp(-((rr - 0.34) / 0.14) ** 2)
        rgb[:] = (0.05, 0.05, 0.049)
        mix((0.003, 0.003, 0.003), np.maximum(hm, sl))
        al = np.maximum.reduce([hm, sl * 0.9, 0.4 * pk * (0.5 + 0.6 * n2)])
        ht = -0.9 * np.maximum(hm, sl) + 0.5 * pk
    elif kind == 6:   # steel plate: a lead splash, grey on grey, rays thrown outwards
        rays = np.zeros_like(rr)
        for _ in range(26):
            a = r.random() * 6.28
            off = abs(((TH - a + 3.14159) % 6.28318) - 3.14159)
            L = r.uniform(0.3, 0.85)
            rays = np.maximum(rays, np.exp(-(off / r.uniform(0.02, 0.07)) ** 2) * (1 - smooth(L * 0.6, L, rr)))
        core = 1 - smooth(0.8, 1.15, rr / (0.24 * ragged(sd, 0.5)))
        rgb[:] = (0.20, 0.20, 0.21)
        rgb *= (0.6 + 0.7 * n2)[..., None]
        mix((0.055, 0.055, 0.06), (1 - smooth(0.05, 0.22, rr)) * 0.9)
        al = np.maximum(core * 0.85, rays * 0.5 * (0.4 + 0.9 * n1))
        ht = -0.35 * (1 - smooth(0.0, 0.2, rr)) + 0.1 * core * n2
    else:   # 7: dust run down the wall below a hit (the hit is at the cell's top centre; white, tinted by the material)
        dn = (Y + 0.82) / 1.6
        w = 0.10 + 0.20 * np.clip(dn, 0, 1) + 0.05 * (n1 - 0.5)
        st = nd.zoom(noise(N, 10, sd + 5, 3)[::16, :], (16, 1), order=1)[:N, :N]   # streaks along Y
        al = np.exp(-(X / w) ** 2) * smooth(-0.06, 0.04, dn) * (1 - smooth(0.25, r.uniform(0.75, 1.0), dn)) * (0.15 + 1.1 * st) * (0.5 + 0.6 * n2)
        rgb[:] = 1.0
        ht = np.zeros_like(rr)
    return np.clip(rgb, 0, 1), np.clip(al, 0, 1) * border, ht * border


def impacts():
    D = np.zeros((8 * N, 4 * N, 4))
    Nm = np.zeros((8 * N, 4 * N, 3))
    for k in range(8):
        for v in range(4):
            rgb, al, ht = cell(k, v)
            ht = nd.gaussian_filter(ht, 1.5)
            gy, gx = np.gradient(ht * 26.0)
            n = np.dstack([-gx, -gy, np.ones_like(gx)])
            n /= np.linalg.norm(n, axis=2, keepdims=True)
            s = np.s_[k * N:(k + 1) * N, v * N:(v + 1) * N]
            D[s] = np.dstack([np.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * np.maximum(rgb, 1e-6) ** (1 / 2.4) - 0.055), al])
            Nm[s] = n * 0.5 + 0.5
    Image.fromarray((D * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "T_Impact_Marks_D.png"))
    Image.fromarray((Nm * 255).astype(np.uint8)).save(os.path.join(OUT, "T_Impact_Marks_N.png"))


if __name__ == "__main__":
    if "marks" not in sys.argv:   # "marks": only the bullet marks
        signs()
        divider_wear()
    impacts()
    print("range art written to", os.path.abspath(OUT))
