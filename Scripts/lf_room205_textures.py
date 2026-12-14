# LIVE FEED - textures for motel room 205, drawn in numpy (plus Jack's own art pack and CC0 Poly Haven sets on disk).
# Run outside Unreal:  python Scripts/lf_room205_textures.py   -> Saved/Room205Build/tex/T_R205_*.png
# _D colour (sRGB), _N DirectX normal map, _M linear masks. Scripts/import_room205.py brings them in.
import math
import os

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Saved", "Room205Build", "tex")
ART = os.path.join(ROOT, "ArtRef", "textures_and_ui")
PH = os.path.join(ROOT, "Incoming", "Textures")
os.makedirs(OUT, exist_ok=True)
Image.MAX_IMAGE_PIXELS = None


def noise(h, w, cell, seed, octaves=4, fy=1.0):
    """Tileable smooth noise 0..1; cell = first octave's size in pixels, fy stretches it vertically."""
    r, out, amp = np.random.RandomState(seed), np.zeros((h, w), np.float32), 1.0
    tot = 0
    for o in range(octaves):
        gw, gh = max(int(round(w / cell * 2 ** o)), 1), max(int(round(h / (cell * fy) * 2 ** o)), 1)
        g = r.rand(gh, gw).astype(np.float32)
        g = np.pad(g, ((2, 3), (2, 3)), mode="wrap")
        X, Y = np.meshgrid((np.arange(w) + 0.5) * gw / w + 1.5, (np.arange(h) + 0.5) * gh / h + 1.5)
        out += amp * cv2.remap(g, X.astype(np.float32), Y.astype(np.float32), cv2.INTER_CUBIC)
        tot += amp
        amp *= 0.5
    return np.clip(out / tot, 0, 1)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def save(name, a, kind="D"):
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, f"T_R205_{name}_{kind}.png"))


def normal(name, h, k):
    """A DirectX normal map from a height map (tileable), k = strength in pixels of height."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k / 2
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k / 2
    n = np.stack([-dx, -dy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    save(name, n * 0.5 + 0.5, "N")


def lin(c):
    return np.array(c, np.float32)


def load(path, size):
    return np.asarray(Image.open(path).convert("RGB").resize((size, size), Image.LANCZOS), np.float32) / 255


def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return a * (1 - t) + b * t


def bumps(n, seed, size, rmin, rmax):
    r = np.random.RandomState(seed)
    return [(r.rand() * size, r.rand() * size, r.uniform(rmin, rmax), r.rand()) for _ in range(n)]


S = 1024
# General noise: R soft clouds, G vertical runs, B fine speckle.
save("Noise", np.stack([noise(512, 512, 170, 1, 5), noise(512, 512, 22, 2, 4, 14), noise(512, 512, 20, 3, 4)], -1), "M")

# Wallpaper: 53 cm drops, two to the tile (106 cm). Faded green-cream stripes with a small sprig.
y, x = np.mgrid[0:S, 0:S].astype(np.float32) / S
st = 0.5 + 0.5 * np.sin(x * 2 * math.pi * 14)
wp = mix(lin([0.70, 0.66, 0.52]), lin([0.60, 0.585, 0.45]), step(0.35, 0.65, st))
wp = mix(wp, lin([0.47, 0.45, 0.33]), step(0.985, 1.0, st) * 0.6)
im = Image.new("L", (S, S), 0)
d = ImageDraw.Draw(im)
for i in range(7):
    for j in range(8):
        cx, cy = (i * 2 + 1) * S / 14 + 0, (j + (0.5 if i % 2 else 0)) * S / 8 + 30
        for dy in (0, -S):
            c = cy + dy
            d.line([(cx, c + 34), (cx - 3, c), (cx + 2, c - 22)], fill=150, width=3)
            for k in range(5):
                a = k * 2 * math.pi / 5
                px, py = cx + 2 + 9 * math.cos(a), c - 28 + 9 * math.sin(a)
                d.ellipse([px - 6, py - 6, px + 6, py + 6], fill=220)
            for sgn, oy in ((-1, 8), (1, 18)):
                d.ellipse([cx + sgn * 12 - 9, c + oy - 4, cx + sgn * 12 + 9, c + oy + 4], fill=170)
sp = cv2.GaussianBlur(np.asarray(im, np.float32) / 255, (0, 0), 1.2)
wp = mix(wp, lin([0.48, 0.40, 0.29]), sp * 0.75)
seam = np.minimum(np.abs((x * 2) % 1.0), 1 - np.abs((x * 2) % 1.0)) * S / 2
wp *= (1 - 0.35 * np.exp(-seam / 1.6))[..., None]
wp *= (0.93 + 0.14 * noise(S, S, 60, 5, 4))[..., None]
save("Wallpaper", wp)
normal("Wallpaper", 0.25 * sp + 0.5 * noise(S, S, 7, 6, 2) + 1.6 * np.exp(-seam / 2.5), 1.1)

# Marks round the bedroom walls (22.8 m x 2.8 m, unrolled): R peeled plaster, G damp, B grease and smoke.
# Redone for E3-33 (dark contour lines like a map): damp is now a soft wash that fades upwards out of sight, with a few broken,
# finger-wide tide edges of uneven strength and runs below them; paper lets go in upright strips at the 53 cm seams.
H, W = 1024, 8192
y, x = np.mgrid[0:H, 0:W].astype(np.float32)
v = y / H * 2.8
damp, peel = np.zeros((H, W), np.float32), np.zeros((H, W), np.float32)
n1, n2, n3 = noise(H, W, 520, 7, 6), noise(H, W, 150, 8, 5), noise(H, W, 300, 10, 3)
runs = np.repeat(noise(H, W, 40, 11, 3)[:1], H, 0)
fine = noise(H, W, 14, 12, 3)
xm = x / W * 22.8
# (metres along the wall, depth it reaches down, half width, peel strength)
for cx, depth, hw, pl in ((0.35, 0.9, 0.5, 0.2), (1.35, 1.15, 0.45, 1.0), (4.35, 0.8, 0.35, 0.8), (7.15, 1.5, 0.75, 1.0), (8.6, 0.6, 0.8, 0.3), (10.9, 1.2, 0.5, 0.5),
                          (12.3, 1.1, 0.45, 1.0), (13.85, 0.7, 0.3, 0.7), (16.8, 1.0, 0.4, 0.8), (18.6, 1.3, 0.35, 0.4), (21.6, 0.5, 0.6, 0.2)):
    e = np.hypot((xm - cx) / hw, v / depth)
    f = e + (n1 - 0.5) * 1.5 + (n2 - 0.5) * 0.22 - (runs - 0.5) * 0.55 * step(0.1, 0.8, v)
    wash = step(1.12, 0.25, f) * (0.30 + 0.45 * n1)
    tide = 0.34 * np.exp(-(np.maximum(f - 0.93, 0) / 0.035 + np.maximum(0.93 - f, 0) / 0.16) ** 1.4) * step(0.42, 0.62, n3)
    old = 0.14 * np.exp(-(np.abs(f - 0.62) / 0.07) ** 1.5) * step(0.5, 0.65, 1 - n3)
    damp = np.maximum(damp, wash + tide + old)
    # strips: one or two seams near the spot, opened from the top or the middle, the tear ragged on one side only
    k = np.round(cx / 0.53)
    for s_, w0, up in ((k, 0.055, 0.55), (k + 1, 0.030, 0.30)):
        d_ = (xm - s_ * 0.53) / w0
        side = np.where(d_ > 0, d_ - (n2 - 0.5) * 2.6 - (fine - 0.5) * 0.8, -d_ * 7)
        ends = np.abs((v - depth * up) / (depth * 0.36)) + (n2 - 0.5) * 0.9
        peel = np.maximum(peel, pl * step(1.0, 0.82, np.maximum(side, ends)))
damp = cv2.GaussianBlur(damp, (0, 0), 1.6) * (0.9 + 0.2 * fine)
grease = 0.40 * step(0.5, 0.85, noise(H, W, 400, 9, 5)) + 0.30 * np.exp(-((v - 1.55) / 0.30) ** 2) * n2 * 1.4 + 0.30 * step(0.45, 0.0, v) * n1
save("WallMarks", np.stack([peel, np.clip(damp, 0, 1), np.clip(grease, 0, 1)], -1), "M")

# Panelling: Jack's art-pack boards, with a height map from their grooves.
p = load(os.path.join(ART, "tex_tile_wood_paneling.jpg"), S)
g = p.mean(-1)
save("Panel", mix(p.mean(-1, keepdims=True) * lin([1.15, 0.95, 0.72]), p, np.full((S, S), 0.55)) * 0.82)
normal("Panel", cv2.GaussianBlur(np.minimum(g, 0.35), (0, 0), 1.5), 14)

# Furniture veneer: the dark wood scan pulled off its red.
f = os.path.join(PH, "04_Wood_Plywood_Motel", "dark_wood", "dark_wood_diffuse_4k.jpg")
w = load(f, S) if os.path.exists(f) else p
g = w.mean(-1, keepdims=True)
save("Wood", np.clip((g / g.mean()) * lin([0.30, 0.185, 0.115]) * 1.0 * (0.75 + 0.5 * noise(S, S, 300, 12, 3)[..., None]), 0, 1))
normal("Wood", g[..., 0], 2.0)

# Bathroom wall tile: 4 1/4 in (10.8 cm), 16 x 16 to the sheet (172.8 cm, so TileU 0.5787). Redone for E3-36: a narrow pale grout
# line, its dirt and the odd missing bit uneven; every tile has its own tone and lean; three are cracked, a few have been replaced.
T16 = 4096
R = np.random.RandomState(21)
y, x = np.mgrid[0:T16, 0:T16].astype(np.float32) / T16 * 16
ix, iy = x.astype(int) % 16, y.astype(int) % 16
fx, fy = x % 1, y % 1
wv = (noise(T16, T16, 240, 26, 3) - 0.5) * 0.04                                         # hand-set: the lines are not quite straight
e = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy)) * 10.8 + wv
grout = step(0.125, 0.085, e)
tone = R.normal(0.985, 0.016, (16, 16))
tone[R.rand(16, 16) < 0.035] = 1.05
hue = np.stack([1 + R.normal(0, 0.004, (16, 16)), np.ones((16, 16)), 1 + R.normal(-0.01, 0.009, (16, 16))], -1)
glaze = noise(T16, T16, 700, 28, 5)
t = lin([0.72, 0.725, 0.67]) * (tone[..., None] * hue)[iy, ix] * (0.95 + 0.10 * glaze)[..., None]
crz = np.abs(noise(T16, T16, 100, 22, 3) - 0.5)
craze = step(0.005, 0.0, crz) * (R.rand(16, 16) < 0.10)[iy, ix]
t = mix(t, lin([0.50, 0.46, 0.37]), craze * 0.45)
crack = np.zeros((T16, T16), np.float32)
for (i, j), (a0, b0, a1, b1) in (((3, 5), (0.0, 0.31, 1.0, 0.74)), ((3, 5), (0.46, 0.5, 0.7, 1.0)), ((11, 2), (0.22, 0.0, 0.58, 1.0)), ((7, 12), (0.0, 0.8, 0.72, 0.0))):
    q_ = np.array([[a0 + (a1 - a0) * u + (R.normal(0, 0.018) if 0 < k < 9 else 0), b0 + (b1 - b0) * u + (R.normal(0, 0.018) if 0 < k < 9 else 0)] for k, u in enumerate(np.linspace(0, 1, 10))])
    cv2.polylines(crack, [np.int32((q_ + [i, j]) * 256 * 16)], False, 1.0, 2, cv2.LINE_AA, 4)
t = mix(t, lin([0.20, 0.17, 0.13]), crack * 0.85)
gn = noise(T16, T16, 260, 24, 5)
t = mix(t, lin([0.74, 0.72, 0.65]) * (0.66 + 0.55 * gn)[..., None], grout)                # pale cement, greyed unevenly
t = mix(t, t * lin([0.62, 0.55, 0.40]), grout * step(0.60, 0.80, gn) * 0.8)
t = mix(t, t * lin([0.86, 0.82, 0.70]), np.exp(-e / 0.5) * 0.45 * step(0.45, 0.75, gn))
save("BathTile", t)
tilt = (R.uniform(-1, 1, (16, 16))[iy, ix] * (fx - 0.5) + R.uniform(-1, 1, (16, 16))[iy, ix] * (fy - 0.5)) * 2.6 * (1 - grout)
normal("BathTile", 4.0 * step(0.08, 0.42, e) + tilt - 2.0 * crack + 0.5 * noise(T16, T16, 200, 25, 2), 1.2)

# Bathroom floor: worn sheet vinyl, 15 cm squares in two tired greys with a little key square.
y, x = np.mgrid[0:S, 0:S].astype(np.float32) / S * 6
u, w_ = (x + y) % 2, (x - y) % 2
fx, fy = x % 1, y % 1
chk = ((x.astype(int) + y.astype(int)) % 2).astype(np.float32)
e = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy)) * 15
t = mix(lin([0.46, 0.44, 0.36]), lin([0.36, 0.355, 0.30]), chk)
key = step(2.3, 2.1, np.abs(np.minimum(fx, 1 - fx) * 15) + np.abs(np.minimum(fy, 1 - fy) * 15))
t = mix(t, lin([0.22, 0.25, 0.23]), np.maximum(step(0.22, 0.12, e) * 0.8, key))
wear = step(0.5, 0.75, noise(S, S, 350, 31, 5))
t = mix(t, lin([0.40, 0.375, 0.31]), wear * 0.55)
t *= (0.82 + 0.36 * noise(S, S, 120, 32, 5))[..., None]
save("BathFloor", t)
normal("BathFloor", -1.2 * step(0.3, 0.1, e) + 1.2 * noise(S, S, 12, 33, 3) + 4 * noise(S, S, 200, 34, 3), 0.8)

# Lay-in ceiling tiles, 4 x 4 cells of 512: 0-9 clean (pinholes and fissures), 10-13 stained.
C = 512
at, hm = np.zeros((4 * C, 4 * C, 3), np.float32), np.zeros((4 * C, 4 * C), np.float32)
for c in range(16):
    R = np.random.RandomState(100 + c)
    im = Image.new("L", (C, C), 255)
    d = ImageDraw.Draw(im)
    for _ in range(700):
        a, b, r = R.rand() * C, R.rand() * C, R.uniform(0.6, 1.7)
        d.ellipse([a - r, b - r, a + r, b + r], fill=int(R.uniform(40, 130)))
    for _ in range(130):
        a, b, ang = R.rand() * C, R.rand() * C, R.normal(0, 0.5)
        q = [(a, b)]
        for _ in range(R.randint(3, 8)):
            ang += R.normal(0, 0.5)
            q.append((q[-1][0] + 5 * math.cos(ang), q[-1][1] + 5 * math.sin(ang)))
        d.line(q, fill=int(R.uniform(40, 110)), width=R.randint(1, 4))
    pit = cv2.GaussianBlur(np.asarray(im, np.float32) / 255, (0, 0), 0.8)
    base = lin([0.66, 0.635, 0.555]) * R.uniform(0.94, 1.03)
    col = base * (0.5 + 0.5 * pit)[..., None] * (0.95 + 0.1 * noise(C, C, 200, 130 + c, 3))[..., None]
    if c in (10, 11, 12, 13):
        yy, xx = np.mgrid[0:C, 0:C].astype(np.float32) / C
        cx, cy, rr = {10: (0.95, 0.55, 0.62), 11: (0.45, 0.5, 0.52), 12: (0.1, 0.15, 0.4), 13: (0.7, 0.95, 0.35)}[c]
        e = np.hypot(xx - cx, yy - cy) / rr + (noise(C, C, 170, 150 + c, 4) - 0.5) * 0.9
        for lvl, k in ((1.0, 0.8), (0.72, 0.55), (0.45, 0.45)):
            col = mix(col, lin([0.36, 0.23, 0.10]), 0.28 * step(lvl, lvl - 0.1, e) * k + k * 0.75 * np.exp(-((e - lvl + 0.02) / 0.022) ** 2))
    r0, c0 = (c // 4) * C, (c % 4) * C
    at[r0:r0 + C, c0:c0 + C], hm[r0:r0 + C, c0:c0 + C] = col, pit
save("CeilingTile", at)
normal("CeilingTile", hm, 2.0)

# Bedspread (redone 2026-12-13, E2-10: its lens-shaped quilting read as blisters): a faded 80s floral print on thin polyester,
# 90 cm repeat, 2048 px. The print is bent and bled like a worn screen print; the quilting is one thin stitched diamond line, 15 cm,
# and the normal map holds only that line's shallow channel, the weave and the pilling.
Q = 2048
y, x = np.mgrid[0:Q, 0:Q].astype(np.float32) / Q
bs = mix(lin([0.215, 0.215, 0.160]), lin([0.265, 0.250, 0.190]), noise(Q, Q, 400, 41, 4))
R = np.random.RandomState(42)
im = Image.new("RGBA", (3 * S, 3 * S), (60, 58, 42, 0))
d = ImageDraw.Draw(im)
pal = [(142, 96, 88), (122, 76, 76), (158, 136, 108), (98, 104, 118), (146, 116, 96)]
leaf = [(92, 100, 74), (74, 84, 64), (108, 108, 82)]
for k in range(64):
    cx, cy, a0, sc, pc, lc = R.rand() * S, R.rand() * S, R.uniform(0, 6.28), R.uniform(0.35, 1.0), R.randint(0, 5), R.randint(0, 3)
    petals = [(a0 + j * 2 * math.pi / (7 - g) + g * 0.6 + R.normal(0, 0.12), g, R.uniform(0.85, 1.15), R.uniform(0.82, 1.12)) for g in range(4) for j in range(7 - g)]
    stems = [(a0 + j * 1.6 + R.uniform(-0.4, 0.4), R.uniform(70, 120), (lc + j) % 3) for j in range(4)]
    for ox in range(3):
        for oy in range(3):
            X, Y = cx + ox * S, cy + oy * S
            for a, L, c in stems:
                L, Wd = L * sc, 15 * sc
                nx, ny = -math.sin(a) * Wd, math.cos(a) * Wd
                pt = lambda t, w: (X + t * L * math.cos(a) + nx * w, Y + t * L * math.sin(a) + ny * w)
                d.polygon([pt(0, 0), pt(0.35, 0.8), pt(0.6, 1), pt(0.85, 0.6), pt(1.05, 0), pt(0.85, -0.6), pt(0.6, -1), pt(0.35, -0.8)], fill=leaf[c] + (255,))
                d.line([pt(0, 0), pt(0.95, 0)], fill=tuple(int(v_ * 0.8) for v_ in leaf[c]) + (255,), width=2)
            for a, g, f_, rr in petals:
                rad = (46, 33, 20, 9)[g]
                px, py, pr = X + rad * 0.72 * sc * math.cos(a), Y + rad * 0.72 * sc * math.sin(a), rad * 0.6 * sc * rr
                d.ellipse([px - pr, py - pr, px + pr, py + pr], fill=tuple(int(v_ * (0.74 + 0.12 * g) * f_) for v_ in pal[pc]) + (255,), outline=tuple(int(v_ * 0.62) for v_ in pal[pc]) + (255,))
fl = cv2.resize(np.asarray(im.crop((S, S, 2 * S, 2 * S)), np.float32) / 255, (Q, Q), interpolation=cv2.INTER_CUBIC)
gx, gy = np.meshgrid(np.arange(Q, dtype=np.float32), np.arange(Q, dtype=np.float32))     # bend the drawn circles out of shape
gx += (noise(Q, Q, 90, 47, 3) - 0.5) * 60
gy += (noise(Q, Q, 90, 48, 3) - 0.5) * 60
fl = cv2.GaussianBlur(cv2.remap(fl, gx, gy, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP), (0, 0), 2.2)
fade = 0.78 - 0.30 * noise(Q, Q, 240, 49, 4)
bs = mix(bs, fl[..., :3] * (0.82 + 0.36 * noise(Q, Q, 26, 50, 3))[..., None], np.clip(fl[..., 3], 0, 1) * fade)
wob = 0.012 * (noise(Q, Q, 300, 55, 2) - 0.5)
a_, b_ = ((x + y + wob) * 6) % 1, ((x - y + wob) * 6) % 1
line = np.minimum(np.minimum(a_, 1 - a_), np.minimum(b_, 1 - b_)) / 6 * Q / math.sqrt(2)  # px from the nearest stitch line
run = ((x - y) * 6 * 34 % 1 < 0.62) | (np.minimum(a_, 1 - a_) > np.minimum(b_, 1 - b_))
# (E3-31: the lines read as an even grid, so most of the stitching is sunk in the pile, and the cloth puckers across it)
show = 0.35 + 0.65 * step(0.35, 0.65, noise(Q, Q, 300, 58, 3))
bs *= (1 - 0.09 * show * np.exp(-(line / 4.0) ** 2) - 0.05 * np.exp(-(line / 30.0) ** 2))[..., None]
thread = np.sin(gx * math.pi / 2) * np.sin(gy * math.pi / 2)
pill = step(0.70, 0.82, noise(Q, Q, 13, 56, 2))
bs *= (0.95 + 0.04 * thread + 0.10 * (noise(Q, Q, 6, 57, 2) - 0.5) + 0.10 * pill)[..., None] * (0.86 + 0.28 * noise(Q, Q, 180, 44, 4))[..., None]
save("Bedspread", np.clip(bs * 1.12, 0, 1))
puck = (noise(Q, Q, 26, 59, 2) - 0.5) * np.exp(-(line / 34.0) ** 2)
normal("Bedspread", -2.4 * show * np.exp(-(line / 22.0) ** 2) + 3.0 * puck - 0.5 * np.exp(-(line / 3.0) ** 2) * run + 0.18 * thread + 0.9 * pill + 2.0 * noise(Q, Q, 60, 46, 2), 0.8)

# Plain weave for sheets, curtains, towels and clothes (normal only), and a creased version of it.
y, x = np.mgrid[0:512, 0:512].astype(np.float32)
wv = np.sin(x * math.pi / 4) * np.sin(y * math.pi / 4)
normal("Weave", wv * 0.5 + 0.6 * noise(512, 512, 9, 51, 2), 0.6)
cr = np.abs(noise(S, S, 210, 52, 3) - 0.5) * 2
cr2 = np.abs(noise(S, S, 120, 53, 3) - 0.5) * 2
normal("Creases", 10 * np.minimum(cr, 0.25) + 5 * np.minimum(cr2, 0.2) + 0.4 * noise(S, S, 5, 54, 1), 2.2)

# Carpet: olive-brown lattice loop pile, 120 cm to the tile, worn low contrast.
y, x = np.mgrid[0:2 * S, 0:2 * S].astype(np.float32) / (2 * S)
a, b = (x + y) * 12, (x - y) * 12
lat = np.minimum(np.abs(a % 1 - 0.5), np.abs(b % 1 - 0.5)) * 2
dot = np.hypot(a % 1 - 0.5, b % 1 - 0.5)
pile = noise(2 * S, 2 * S, 5, 61, 2)
cp = mix(lin([0.17, 0.145, 0.092]), lin([0.085, 0.078, 0.055]), step(0.28, 0.16, lat))
cp = mix(cp, lin([0.23, 0.175, 0.095]), step(0.46, 0.5, np.abs(a % 1 - 0.5)) * step(0.3, 0.1, np.abs(b % 1 - 0.5)) * 0.8)
cp = mix(cp, lin([0.15, 0.055, 0.04]), step(0.16, 0.1, dot) * 0.8)
cp *= (0.45 + 1.1 * pile)[..., None] * (0.8 + 0.4 * noise(2 * S, 2 * S, 500, 62, 4))[..., None]
save("Carpet", cp)
normal("Carpet", pile, 6)

# Painting: a tired lake-and-hills print.
W, H = 640, 432
y, x = np.mgrid[0:H, 0:W].astype(np.float32)
v, u = y / H, x / W
sky = mix(lin([0.42, 0.46, 0.44]), lin([0.66, 0.58, 0.44]), step(0.0, 0.5, v))
pt = sky + (noise(H, W, 90, 71, 4) - 0.5)[..., None] * 0.22
for k, (base, amp, col) in enumerate(((0.45, 0.16, (0.34, 0.38, 0.38)), (0.52, 0.12, (0.24, 0.30, 0.25)), (0.60, 0.07, (0.16, 0.21, 0.14)))):
    ridge = base - amp * (noise(H, W, 220 / (k + 1), 72 + k, 4)[10] - 0.3)
    pt = mix(pt, lin(col) * (0.8 + 0.4 * noise(H, W, 30, 80 + k, 3))[..., None], step(-0.004, 0.004, v - ridge[None, :]))
wat = step(0.66, 0.67, v)
pt = mix(pt, mix(sky[::-1], lin([0.22, 0.27, 0.27]), np.full((H, W), 0.5)) * (0.75 + 0.5 * noise(H, W, 60, 85, 4, 0.12))[..., None], wat)
pt = mix(pt, lin([0.13, 0.14, 0.07]) * (0.6 + 0.9 * noise(H, W, 14, 86, 3))[..., None], step(0.0, 0.03, v - 0.86 + 0.25 * u * u))
pt = mix(pt, lin([0.6, 0.56, 0.44]), np.full((H, W), 0.18))
mat_ = np.minimum(np.minimum(x, W - x), np.minimum(y, H - y)) < 34
pt[mat_] = lin([0.60, 0.565, 0.46]) * (0.9 + 0.15 * noise(H, W, 120, 87, 3))[mat_][:, None]
save("Painting", pt)

# Labels: 4 x 4 cells of 512. Invented brands only.
C = 512
im = Image.new("RGB", (4 * C, 4 * C), (200, 195, 180))
d = ImageDraw.Draw(im)


def font(s, bold=True):
    for f_ in (("arialbd.ttf", "impact.ttf") if bold else ("arial.ttf",)):
        try:
            return ImageFont.truetype(f_, s)
        except OSError:
            pass
    return ImageFont.load_default()


def txt(k, xy, s, size, fill, bold=True, anchor="mm"):
    d.text(((k % 4) * C + xy[0], (k // 4) * C + xy[1]), s, font=font(size, bold), fill=fill, anchor=anchor)


def rect(k, b, fill, **kw):
    d.rectangle([(k % 4) * C + b[0], (k // 4) * C + b[1], (k % 4) * C + b[2], (k // 4) * C + b[3]], fill=fill, **kw)


def oval(k, b, fill, **kw):
    d.ellipse([(k % 4) * C + b[0], (k // 4) * C + b[1], (k % 4) * C + b[2], (k // 4) * C + b[3]], fill=fill, **kw)


rect(0, (0, 0, 511, 511), (140, 26, 24)); rect(0, (0, 190, 511, 330), (214, 206, 188))                                   # cola can
for q_ in (128, 384):
    txt(0, (q_, 260), "ROJO", 92, (140, 26, 24)); txt(0, (q_, 360), "COLA", 44, (214, 206, 188))
rect(1, (0, 0, 511, 511), (186, 182, 168)); rect(1, (0, 60, 511, 90), (30, 60, 110)); rect(1, (0, 420, 511, 450), (30, 60, 110))     # beer can
for q_ in (128, 384):
    txt(1, (q_, 230), "Dry Fork", 56, (30, 60, 110)); txt(1, (q_, 310), "LAGER BEER", 30, (120, 30, 30))
rect(2, (0, 0, 511, 511), (206, 190, 150)); oval(2, (40, 90, 471, 400), (110, 28, 22)); txt(2, (256, 225), "Dry Fork", 84, (224, 208, 160)); txt(2, (256, 320), "LAGER", 48, (224, 208, 160))
rect(3, (0, 0, 511, 511), (24, 20, 18)); txt(3, (256, 150), "OLD", 70, (200, 176, 110)); txt(3, (256, 240), "SEXTON", 90, (200, 176, 110)); txt(3, (256, 350), "Straight Bourbon", 40, (200, 190, 160), False)
rect(4, (0, 0, 511, 511), (60, 110, 150)); txt(4, (256, 256), "CLEAR CREEK", 66, (225, 232, 236))
rect(5, (0, 0, 511, 511), (206, 202, 190)); rect(5, (0, 300, 511, 420), (168, 60, 30)); rect(5, (0, 440, 511, 460), (200, 140, 40))                                           # cup
for q_ in (128, 384):
    txt(5, (q_, 200), "BURGER", 50, (168, 60, 30)); txt(5, (q_, 250), "DEPOT", 50, (168, 60, 30))
rect(6, (0, 0, 511, 511), (186, 168, 136)); oval(6, (56, 56, 455, 455), None, outline=(150, 34, 26), width=10); txt(6, (256, 190), "MARIO'S", 84, (150, 34, 26)); txt(6, (256, 290), "PIZZA & SUB", 44, (150, 34, 26))
rng = np.random.RandomState(6)
rect(7, (0, 0, 511, 511), (150, 118, 80)); txt(7, (256, 200), "BURGER", 90, (120, 46, 26)); txt(7, (256, 300), "DEPOT", 90, (120, 46, 26))
rect(8, (0, 0, 511, 511), (186, 182, 168)); txt(8, (256, 42), "THE COUNTY LEDGER", 42, (30, 30, 30)); rect(8, (20, 70, 490, 73), (40, 40, 40)); txt(8, (256, 104), "STORM CLOSES ROUTE 9", 36, (30, 30, 30))   # newspaper
rect(8, (176, 140, 336, 250), (110, 108, 102))
for col_ in range(3):
    for k in range(27):
        yy_ = 140 + k * 13
        if not (col_ == 1 and yy_ < 258):
            rect(8, (20 + col_ * 160, yy_, 20 + col_ * 160 + int(rng.uniform(120, 148)), yy_ + 5), (120, 118, 110))
rect(9, (0, 0, 511, 511), (176, 166, 140))                                                                               # telephone keypad
for k, s_ in enumerate("123456789*0#"):
    a_, b_ = 60 + (k % 3) * 135, 20 + (k // 3) * 122
    rect(9, (a_, b_, a_ + 110, b_ + 96), (206, 200, 180)); txt(9, (a_ + 55, b_ + 48), s_, 56, (50, 48, 44))
rect(10, (0, 0, 511, 511), (22, 22, 22)); rect(10, (60, 30, 450, 110), (10, 24, 14))                                     # microwave pad
for k in range(12):
    a_, b_ = 60 + (k % 3) * 135, 140 + (k // 3) * 88
    rect(10, (a_, b_, a_ + 118, b_ + 70), (52, 52, 50)); txt(10, (a_ + 59, b_ + 35), "123456789C0S"[k], 40, (170, 170, 160))
rect(11, (0, 0, 511, 511), (196, 190, 176)); rect(11, (0, 0, 511, 230), (126, 24, 24)); txt(11, (256, 120), "BRONCO", 96, (206, 200, 180)); txt(11, (256, 330), "FILTER", 60, (126, 24, 24))
rect(12, (0, 0, 511, 511), (20, 20, 21))                                                                                 # remote
for k in range(24):
    a_, b_ = 60 + (k % 4) * 105, 40 + (k // 4) * 74
    rect(12, (a_, b_, a_ + 76, b_ + 42), (150, 40, 36) if k == 0 else (84, 84, 80))
rect(13, (0, 0, 511, 511), (168, 156, 126)); txt(13, (256, 256), "POLAR-TEMP", 80, (70, 64, 52))
rect(14, (0, 0, 511, 511), (16, 15, 14)); txt(14, (256, 256), "VISTRON", 110, (150, 150, 146))
lb = np.asarray(im, np.float32) / 255
lb *= (0.86 + 0.24 * noise(4 * C, 4 * C, 160, 91, 5))[..., None]
# Pizza box (E3-34): fat that has come through the card from inside - dark, warm, see-through, no two alike, joined up where the
# slices lay - plus a thumb-smeared corner, a sauce drip and the white cracks of a lid that has been leaned on.
yy_, xx_ = np.mgrid[0:C, 0:C].astype(np.float32)
g1, g2 = noise(C, C, 120, 93, 5), noise(C, C, 34, 94, 4)
disc = np.hypot(xx_ - 262, yy_ - 270) / 190 + (g1 - 0.5) * 1.5 + (g2 - 0.5) * 0.35
fat = step(0.86, 0.70, disc) * (0.55 + 0.45 * g2) + 0.35 * np.exp(-(np.abs(disc - 0.84) / 0.05) ** 2)
for a_, b_, r_ in ((440, 92, 30), (76, 398, 17), (402, 430, 12), (120, 74, 9), (452, 300, 14)):
    fat = np.maximum(fat, step(1.0, 0.72, np.hypot(xx_ - a_, (yy_ - b_) * rng.uniform(0.7, 1.3)) / r_ + (g2 - 0.5) * 0.9) * rng.uniform(0.5, 0.9))
cr_ = np.zeros((C, C), np.float32)
for q_ in ([(0, 130), (90, 150), (210, 118), (300, 160)], [(330, 511), (352, 400), (420, 330), (511, 300)], [(60, 300), (140, 330), (190, 420)]):
    cv2.polylines(cr_, [np.int32(np.array(q_) + rng.uniform(-8, 8, (len(q_), 2)))], False, 1.0, 2, cv2.LINE_AA)
pz = lb[C:2 * C, 2 * C:3 * C] * (1 - 0.045 * (np.sin(yy_ * 2 * math.pi / 8) > 0.5))[..., None]                                  # the flutes show through
pz = mix(pz, pz * np.array([0.50, 0.40, 0.27], np.float32), np.clip(fat, 0, 1) * 0.9)
pz = mix(pz, np.array([0.80, 0.75, 0.64], np.float32), cv2.GaussianBlur(cr_, (0, 0), 0.9) * 0.6)
sauce = step(1.0, 0.8, np.hypot((xx_ - 356) / 22, (yy_ - 92) / 9) + (g2 - 0.5) * 1.2)
lb[C:2 * C, 2 * C:3 * C] = mix(pz, np.array([0.30, 0.07, 0.03], np.float32), sauce * 0.85)
# cup, bag, cigarette pack, newspaper: handled, not fresh from the printer
for k_, am in ((5, 0.5), (7, 0.7), (11, 0.4), (8, 0.35)):
    q_ = lb[(k_ // 4) * C:(k_ // 4 + 1) * C, (k_ % 4) * C:(k_ % 4 + 1) * C]
    q_ *= 1 - am * (step(0.50, 0.80, noise(C, C, 90, 95 + k_, 5)) * 0.55 + step(0.62, 0.8, noise(C, C, 20, 115 + k_, 3)) * 0.3)[..., None] * np.array([0.7, 0.9, 1.2], np.float32)
save("Labels", cv2.resize(lb, (2048, 2048), interpolation=cv2.INTER_AREA))

im = Image.new("L", (512, 160), 0)                                                                                       # flashing 12:00
d = ImageDraw.Draw(im)


def seg(ch, x0):
    on = {"0": "abcdef", "1": "bc", "2": "abged"}[ch]
    for s_, (p0, p1) in {"a": ((8, 10), (62, 10)), "b": ((66, 14), (66, 74)), "c": ((66, 84), (66, 146)), "d": ((8, 150), (62, 150)), "e": ((4, 84), (4, 146)), "f": ((4, 14), (4, 74)), "g": ((8, 79), (62, 79))}.items():
        if s_ in on:
            d.line([(x0 + p0[0], p0[1]), (x0 + p1[0], p1[1])], fill=255, width=13)


for ch, x0 in zip("1200", (50, 155, 285, 390)):
    seg(ch, x0)
d.ellipse([250, 48, 264, 62], fill=255)
d.ellipse([250, 98, 264, 112], fill=255)
g = cv2.GaussianBlur(np.asarray(im, np.float32) / 255, (0, 0), 1.6)
save("Clock", np.stack([g, g * 0.06, g * 0.02], -1))
print("textures:", len(os.listdir(OUT)))
