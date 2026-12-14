# LIVE FEED - room 205's part of lf_props_round4.py: doors (E3-35), bathroom ceiling (E3-44), toilet water (E3-38), curled paper (E3-33),
# crumbs and drips (E3-34), tub caulk (E3-36). Room frame = lf_room205_models.py (origin of the room actors). Built by lf_props_round4.py.
# The room's tiled sheets (wall marks, tile, labels, bedspread) are drawn in lf_room205_textures.py.
import math

import cv2
import numpy as np

from lf_props_interior import Mesh, norm, smooth
from lf_props_round4 import art, fbm, prop, save

RX, RY, RZ, BX, BY, TUBX, TUBY = 760.0, 380.0, 276.0, 485.0, 215.0, 684.0, 155.0


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (np.asarray(b, np.float32) - a) * t[..., None]


def bump(h, k):
    """Height in pixels -> normal map (DirectX: green down)."""
    gx, gy = cv2.Sobel(h, cv2.CV_32F, 1, 0, ksize=3) / 8 * k, cv2.Sobel(h, cv2.CV_32F, 0, 1, ksize=3) / 8 * k
    n = norm(np.stack([-gx, -gy, np.ones_like(h)], -1))
    return n * .5 + .5


@art
def Doors():
    """Four steel doors, 98 x 207 cm, 1024 x 2160 each, side by side (sRGB, mid teal; the material tints them). Chips show grey primer and
    a thin rust edge, mostly round the lock side, the foot and the corners; kick scuffs, hand grime by the knob, runs from the top."""
    W, H = 1024, 2160
    out, nrm = [], []
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    u, v = x / W, y / H
    for k in range(4):
        r = np.random.default_rng(350 + k)
        a, b, c = fbm(W, H, 5, 6, 10 + k), fbm(W, H, 40, 4, 20 + k), fbm(W, H, 150, 3, 30 + k)
        a, b, c = [(q - q.min()) / (q.max() - q.min()) for q in (a, b, c)]
        col = np.zeros((H, W, 3), np.float32) + np.array((.150, .400, .385), np.float32)
        col *= (.86 + .20 * a + .06 * (c - .5))[..., None]
        col = mix(col, (.235, .425, .405), .45 * step(.55, .85, a) * (1 - v * .4))                  # chalked by the sun
        brush = cv2.GaussianBlur(r.normal(0, 1, (H // 2, W)).astype(np.float32), (0, 0), sigmaX=.8, sigmaY=26)
        brush = cv2.resize(brush / brush.std(), (W, H))
        h = 1.0 * brush * .16 + (c - .5) * .5
        # chips: where knocks land - lock side, foot, edges, a few anywhere
        chip = np.full((H, W), 9.0, np.float32)
        n = [34, 46, 26, 60][k]
        for i in range(n):
            t = r.random()
            if t < .35:
                px, py, R = .06 + abs(r.normal(0, .05)), r.normal(.53, .07), r.uniform(2, 11)
            elif t < .70:
                px, py, R = r.random(), 1 - abs(r.normal(0, .045)), r.uniform(2, 16)
            elif t < .88:
                px, py, R = r.choice([.004, .996]), r.random(), r.uniform(3, 12)
            else:
                px, py, R = r.random(), r.random(), r.uniform(1.5, 6)
            cx, cy, e = px * W, py * H, r.uniform(.55, 1.6)
            x0, x1, y0, y1 = max(int(cx - 40), 0), min(int(cx + 40), W), max(int(cy - 40), 0), min(int(cy + 40), H)
            if x1 <= x0 or y1 <= y0:
                continue
            X, Y = x[y0:y1, x0:x1] - cx, y[y0:y1, x0:x1] - cy
            d = np.hypot(X * e, Y / e) / R + (c[y0:y1, x0:x1] - .5) * 1.5 + (b[y0:y1, x0:x1] - .5) * 1.1
            chip[y0:y1, x0:x1] = np.minimum(chip[y0:y1, x0:x1], d)
        bare = step(1.02, .90, chip)
        deep = step(.62, .48, chip)
        edge = np.exp(-((chip - .98) / .10) ** 2) * step(.45, .65, b)
        col = mix(col, (.43, .43, .40), bare * .95)
        col = mix(col, (.20, .115, .065), deep * .9)
        col = mix(col, (.23, .13, .07), edge * .55)
        bleed = cv2.GaussianBlur(cv2.warpAffine(deep, np.float32([[1, 0, 0], [0, 1, 22]]), (W, H)), (0, 0), sigmaX=1.6, sigmaY=24)
        col = mix(col, (.24, .15, .08), np.clip(bleed * 1.6, 0, .45))
        # scratches by the lock, boot scuffs, hand grease, dirt from the top ledge and the wet foot
        sc = np.zeros((H, W), np.float32)
        for i in range(22):
            p = np.array([r.normal(.10, .05) * W, r.normal(.52, .04) * H])
            q = p + r.normal(0, 1, 2) * (40, 16)
            cv2.line(sc, tuple(int(i_) for i_ in p), tuple(int(i_) for i_ in q), float(r.uniform(.2, .8)), 1, cv2.LINE_AA)
        col = mix(col, (.48, .50, .47), sc * .6)
        sf = np.zeros((H, W), np.float32)
        for i in range(16):
            p = np.array([r.uniform(.1, .95) * W, r.uniform(.84, .975) * H])
            cv2.ellipse(sf, tuple(int(i_) for i_ in p), (int(r.uniform(20, 80)), int(r.uniform(2, 7))), r.uniform(-25, 25), 0, 360, float(r.uniform(.2, .7)), -1, cv2.LINE_AA)
        col = mix(col, (.045, .05, .05), cv2.GaussianBlur(sf, (0, 0), 2.2) * .7 * b)
        hand = np.exp(-(((u - .12) / .12) ** 2 + ((v - .50) / .10) ** 2)) * (.4 + .6 * a)
        foot = step(.80, 1.0, v + (a - .5) * .12)
        run = np.repeat(cv2.GaussianBlur(r.normal(0, 1, (1, W)).astype(np.float32), (0, 0), 5), H, 0)
        run = step(.6, 2.2, run / run.std()) * step(.9, .0, v) * (.5 + .5 * a)
        col = mix(col, (.085, .082, .068), np.clip(.55 * hand + .50 * foot + .40 * run + .10 * step(.45, .9, b), 0, .8))
        h -= 2.2 * bare + 1.6 * deep - 1.0 * deep * b * 2
        out.append(col)
        nrm.append(bump(cv2.GaussianBlur(h, (0, 0), .7), 1.6))
    save("T_R4_Doors", np.hstack(out))
    save("T_R4_Doors_N", np.hstack(nrm))


@prop
def ToiletWater():
    m = Mesh("SM_R4_Water")
    # E3-38: the toilet's water (toilet frame: bowl centre 0, 42; the old flat disc is at z 21.4). The throat is painted where the trap is,
    # towards the wall; pale where the glaze shows through, a brown ring where the level stands.
    nr, na = 22, 64
    s, t = np.meshgrid(np.linspace(0, 1, nr), np.linspace(0, 2 * math.pi, na + 1), indexing="ij")
    X, Y = s * 10.9 * np.cos(t), np.where(np.sin(t) > 0, 14.4, 11.6) * s * np.sin(t)
    d = np.hypot(X / 4.0, (Y + 2.6) / 3.4)
    thr = step(1.55, .55, d)
    C = np.zeros(s.shape + (3,)) + np.array((.335, .360, .300))
    C *= (1 - .35 * step(.9, .3, s))[..., None]
    C = C + (np.array((.020, .022, .016)) - C) * thr[..., None]
    ring = np.exp(-((s - .96) / .05) ** 2) * (.6 + .4 * np.sin(t * 3 + 1))
    C = C + (np.array((.17, .10, .04)) - C) * (ring * .75)[..., None]
    m.grid(np.stack([X, 42 + Y, 0 * X + 25.2], -1), "Water", out=(0, 42, -900), C=C)
    return m


# ---------------------------------------------------------------------------------------------------------------
# E3-44: the bathroom ceiling
# ---------------------------------------------------------------------------------------------------------------
FLAPS = ((636, 96, 9, 20), (668, 40, 6, 80), (604, 168, 5, 200), (716, 120, 11, 140), (742, 26, 7, 310), (700, 66, 5, 250))      # x, y, size, turn


@art
def BathCeiling():
    """275 x 215 cm, 7.4 px a cm: rolled paint, hairline cracks from the vent and corners, mould over the tub, peel down to old white."""
    W, H = 2048, 1601
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    X, Y = BX + x / W * (RX - BX), y / H * BY
    a, b, c = [(q - q.min()) / (q.max() - q.min()) for q in (fbm(W, H, 4, 6, 1), fbm(W, H, 30, 5, 2), fbm(W, H, 420, 2, 3))]
    col = np.zeros((H, W, 3), np.float32) + np.array((.70, .72, .655), np.float32)
    col *= (.92 + .12 * a)[..., None]
    lane = .5 + .5 * np.sin((X + 3 * np.sin(Y / 40)) / 22 * 2 * math.pi)                         # roller lanes
    col *= (1 - .022 * lane)[..., None]
    h = 1.6 * (c - .5) + .5 * lane
    wet = step(95, 0, np.hypot(np.maximum(TUBX - X, 0) * 1.2, np.maximum(Y - TUBY, 0)) + (a - .5) * 120)
    col = mix(col, (.60, .56, .42), .55 * wet * (.5 + .5 * a))
    edge = np.minimum(np.minimum(X - BX, RX - X), np.minimum(Y, BY - Y))
    spots = fbm(W, H, 210, 4, 5)
    spots = (spots - spots.min()) / (spots.max() - spots.min())
    damp = np.clip(wet * .75 + .55 * np.exp(-edge / 10), 0, 1)
    mould = step(.80 - .30 * damp, .90 - .30 * damp, spots * .8 + b * .2) * damp
    col = mix(col, (.085, .095, .075), np.clip(mould * .62, 0, 1))
    col = mix(col, (.33, .34, .27), .35 * damp * step(.4, .8, b))
    r = np.random.default_rng(44)
    crk = np.zeros((H, W), np.float32)
    for p, q in (((592, 133), (520, 215)), ((605, 120), (690, 92)), ((592, 107), (575, 0)), ((485, 30), (548, 62)), ((760, 190), (690, 160)), ((690, 92), (760, 60))):
        n = 34
        pts = np.linspace(p, q, n) + np.cumsum(r.normal(0, .9, (n, 2)), 0) * np.sin(np.linspace(0, math.pi, n))[:, None]
        pts = (pts - (BX, 0)) / (RX - BX, BY) * (W, H)
        cv2.polylines(crk, [np.int32(pts * 16)], False, 1.0, 1, cv2.LINE_AA, 4)
    col = mix(col, (.20, .19, .15), crk * .75)
    col = mix(col, (.62, .57, .45), np.clip(cv2.GaussianBlur(crk, (0, 0), 5) * 3, 0, .35))
    peel = np.full((H, W), 9.0, np.float32)
    for fx, fy, sz, _ in FLAPS:
        peel = np.minimum(peel, np.hypot(X - fx, (Y - fy) * 1.25) / sz + (b - .5) * 1.7 + (a - .5) * .6)
    bare = step(1.02, .94, peel)
    rim = np.exp(-((peel - 1.0) / .05) ** 2)
    col = mix(col, np.array((.66, .63, .55)) * .9, bare)
    col = mix(col, (.36, .27, .16), bare * step(.5, .9, a) * .15)
    col = mix(col, (.30, .29, .23), rim * .5)
    # soot round the vent (room 592, 120; 26 cm wide)
    vd = np.maximum(np.abs(X - 592), np.abs(Y - 120)) - 13
    col = mix(col, (.16, .15, .125), .55 * np.exp(-np.maximum(vd, 0) / 4.5) * (.4 + .6 * b))
    h += -2.4 * bare + 1.0 * rim - 1.4 * crk
    save("T_R4_BathCeiling", col)
    save("T_R4_BathCeiling_N", bump(h, 1.0))


@prop
def Ceiling():
    """The sheet itself, 2 mm below the old one, and the paint flakes that hang from the torn edges."""
    m = Mesh("SM_R4_BathCeiling")
    X, Y = np.meshgrid(np.linspace(BX, RX, 8), np.linspace(0, BY, 7))
    m.grid(np.stack([X, Y, 0 * X + RZ - .22], -1), "Ceiling", uv=np.stack([(X - BX) / (RX - BX), Y / BY], -1), out=(600, 100, 900), C=[1, 1, 1])
    r = np.random.default_rng(7)
    for fx, fy, sz, turn in FLAPS:
        for i in range(3):
            a = math.radians(turn + i * 115 + r.uniform(-20, 20))
            L, w = sz * r.uniform(.5, .95), sz * r.uniform(.45, .9)
            t, s = np.meshgrid(np.linspace(0, 1, 12), np.linspace(-.5, .5, 9))
            ww = w * (1 - .75 * t ** 2) * (1 + .12 * np.sin(s * 9 + i))
            ang = 1.1 * t + 1.9 * t ** 2
            along, down = np.sin(ang) / 1.6 * L * (1 - .25 * t), (1 - np.cos(ang)) / 2.2 * L * .55
            base = np.array([fx, fy]) + sz * .85 * np.array([math.cos(a), math.sin(a)])
            dx, dy = -math.cos(a), -math.sin(a)
            P = np.stack([base[0] + dx * along - dy * s * ww, base[1] + dy * along + dx * s * ww, RZ - .3 - down - .25 * np.abs(s) * t], -1)
            m.grid(P, "Flake", both=True, C=[.48, .47, .40])
    return m


# ---------------------------------------------------------------------------------------------------------------
# E3-33: wallpaper that has let go at its seams; E3-36: caulk; E3-34: crumbs
# ---------------------------------------------------------------------------------------------------------------
WALLS = (((0, RY), (RX, RY), (0, -1), 0.0), ((RX, RY), (RX, 225), (-1, 0), 760.0), ((RX, 225), (475, 225), (0, 1), 915.0), ((475, 225), (475, 0), (-1, 0), 1200.0),
         ((475, 0), (0, 0), (0, 1), 1425.0), ((0, 0), (0, RY), (1, 0), 1900.0))
SPOTS = ((0.35, 0.9, 0.2), (1.35, 1.15, 1.0), (4.35, 0.8, 0.8), (7.15, 1.5, 1.0), (10.9, 1.2, 0.5), (12.3, 1.1, 1.0), (13.85, 0.7, 0.7), (16.8, 1.0, 0.8), (18.6, 1.3, 0.4))


@prop
def PaperCurls():
    """One curled strip for every bare strip in T_R205_WallMarks (same seams): hinged on its ragged side, rolled back over itself."""
    m = Mesh("SM_R4_PaperCurls")
    r = np.random.default_rng(33)
    for cx, depth, pl in SPOTS:
        k = round(cx / .53)
        for s_, w0, up in ((k, 5.5, .55), (k + 1, 3.0, .30)):
            if pl < .45:
                continue
            u, zc, half = s_ * 53.0, RZ - depth * up * 100, depth * 36.0
            w = next((q for q in WALLS if q[3] <= u < q[3] + math.dist(q[0], q[1]) - 4), None)
            if w is None or zc - half * .8 < 102:
                continue
            a, b, n = np.array(w[0], float), np.array(w[1], float), np.array([*w[2], 0.0])
            d = (b - a) / np.linalg.norm(b - a)
            p0, side = a + d * (u - w[3]), np.array([*d, 0.0])
            nz, nc = 30, 12
            z = np.linspace(-.80, .80, nz)
            wd = w0 * 1.15 * (1 - np.abs(z) ** 3) ** .6 + cv2.GaussianBlur(r.normal(0, 1.0, (nz, 1)), (1, 5), 0)[:, 0] * .8
            open_ = (1 - np.abs(z) ** 2.2) * r.uniform(.75, 1.1)                                       # lifts most in the middle
            P = np.zeros((nz, nc, 3))
            for i in range(nz):
                t = np.linspace(0, 1, nc)
                ang = t * math.pi * 1.35 * open_[i]                                                   # rolls out from the wall and back over
                stepw = max(wd[i], .6) / (nc - 1)
                al = np.concatenate([[0], np.cumsum(-np.cos(ang))[:-1]]) * stepw
                ou = np.concatenate([[0], np.cumsum(np.sin(ang))[:-1]]) * stepw
                P[i] = np.array([*p0, zc + z[i] * half]) + side * (max(wd[i], .6) + al)[:, None] + n * (.75 + ou)[:, None]
            C = np.zeros((nz, nc, 3)) + np.array((.40, .345, .245))
            C *= (r.uniform(.8, 1.05) * (1 - .35 * np.linspace(1, 0, nc)))[None, :, None]
            m.grid(P, "Paper", both=True, C=C)
    return m


@prop
def Caulk():
    """Silicone where the tub meets the tile, yellowed, gapped and black-spotted, and a dirt line along the bathroom floor's edge."""
    m = Mesh("SM_R4_Caulk")
    r = np.random.default_rng(36)
    z = 301 - 300 + 39.0
    for p, q, n in (((TUBX, .9), (RX - .9, .9), (0, 1)), ((RX - .9, .9), (RX - .9, TUBY - .9), (-1, 0)), ((RX - .9, TUBY - .9), (TUBX, TUBY - .9), (0, -1))):
        L = math.dist(p, q)
        k = int(L / 1.2)
        t = np.linspace(0, 1, k)
        rad = .42 + .16 * np.sin(t * L / 7) * np.sin(t * L / 3.1 + 1) + r.normal(0, .04, k)
        path = np.stack([p[0] + (q[0] - p[0]) * t + n[0] * .1, p[1] + (q[1] - p[1]) * t + n[1] * .1, 0 * t + z + .05], -1)
        mould = cv2.GaussianBlur((r.random((k, 1)) < .16).astype(float), (1, 5), 0)[:, 0]
        C = np.array((.50, .46, .34)) * (1 - .88 * np.clip(mould * 1.6, 0, 1))[:, None]
        k0 = len(m.parts)
        m.tube(path, rad, "Caulk", n=8)
        for part in m.parts[k0:]:                                                # colour by the nearest point of the path
            part[3][:] = C[np.argmin(np.linalg.norm(part[0][:, None] - path[None], axis=-1), 1)]
    return m


@prop
def Crumbs():
    """Table frame (top z 75 at 0, 0): crust, sauce drops, salt round the pizza box; a wider scatter for the carpet below."""
    m = Mesh("SM_R4_Crumbs")
    r = np.random.default_rng(34)
    for zone, n, sc in (("table", 150, 1.0), ("floor", 190, 1.5)):
        for i in range(n):
            if zone == "table":
                a = r.uniform(0, 2 * math.pi)
                q = np.array([math.cos(a), math.sin(a)]) * (21 + abs(r.normal(0, 6)))
                if np.hypot(*q) > 42:
                    continue
                z = 0.0
            else:
                q, z = r.normal(0, 1, 2) * (38, 34), -74.2
            s = float(np.clip(r.lognormal(-1.9, .6), .05, .9)) * sc * .5
            col = np.array([(.36, .22, .10), (.22, .11, .045), (.50, .40, .26), (.20, .035, .015)][r.choice(4, p=[.45, .25, .25, .05])]) * r.uniform(.7, 1.2)
            t, f = np.meshgrid(np.linspace(0, 2 * math.pi, 7), np.linspace(0, math.pi, 5), indexing="ij")
            rr = s * (1 + .45 * np.sin(t * 2 + i) * np.sin(f * 2 + i))
            P = np.stack([q[0] + rr * np.cos(t) * np.sin(f), q[1] + rr * np.sin(t) * np.sin(f), z + s * .45 + rr * .6 * np.cos(f)], -1)
            m.grid(P, "Crumb", out=(q[0], q[1], z + s * .45), C=col)
    return m


@art
def DripStain():
    """E3-39: what runs out of a heater unit and down the stucco: 130 x 34 cm, colour and coverage."""
    W, H = 1300, 340
    r = np.random.default_rng(39)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    a, b = fbm(W, H, 8, 5, 1), fbm(W, H, 60, 3, 2)
    a, b = (a - a.min()) / (a.max() - a.min()), (b - b.min()) / (b.max() - b.min())
    al, rust = np.zeros((H, W), np.float32), np.zeros((H, W), np.float32)
    for i in range(46):
        cx, w, L = float(np.clip(r.normal(.5, .20), .03, .97) * W), r.uniform(3, 22), r.uniform(.25, 1.0) * H
        s = np.exp(-((x - cx - 5 * np.sin(y / 60 + i)) / w) ** 2) * step(L, L * .35, y) * r.uniform(.10, .42)
        al = 1 - (1 - al) * (1 - s)
        if i % 4 == 0:
            rust = np.maximum(rust, s * 1.8)
    al = np.maximum(al, .45 * step(.5, .0, y / H) * step(0, 60, x) * step(W, W - 60, x) * a)
    al *= (.55 + .7 * b) * step(0, 5, y)
    col = np.zeros((H, W, 3), np.float32) + np.array((.14, .125, .095), np.float32)
    col = mix(col, (.30, .165, .075), np.clip(rust, 0, 1))
    save("T_R4_DripStain", np.concatenate([col, np.clip(al, 0, .85)[..., None]], -1))


@prop
def Joints():
    """E3-41: control joints across the walks, world coordinates: worn grooves every 140 to 150 cm with dirt in them, and a hairline crack here and there."""
    m = Mesh("SM_R4_Joints")
    r = np.random.default_rng(41)

    def line(p, q, w, z, wob=.0, col=(.012, .012, .011)):
        n = max(int(math.dist(p, q) / 5), 3)
        t = np.linspace(0, 1, n)
        d = norm(np.array([q[0] - p[0], q[1] - p[1]], float))
        s = np.array([-d[1], d[0]])
        off = np.cumsum(r.normal(0, wob, n)) * np.sin(t * math.pi) if wob else 0 * t
        c = np.array(p)[None] * (1 - t[:, None]) + np.array(q)[None] * t[:, None] + s * off[:, None]
        ww = w * np.clip(1 + .35 * np.sin(t * 13 + p[0]) + r.normal(0, .12, n), .25, 2)
        P = np.stack([np.concatenate([c + s * (k * ww / 2)[:, None], np.full((n, 1), z)], 1) for k in (-1, 1)])
        m.grid(P, "Dirt", out=(*c.mean(0), z - 500), C=np.array(col) * r.uniform(.8, 1.6))
    for x in np.arange(-280, 1420, 146.0):
        if x > 10:
            line((x, -179), (x, -1), .8, 301.72)
        line((x, -199), (x, -1), 1.0, 15.12)
    for y in np.arange(-780, -190, 146.0):
        line((1421, y), (1599, y), .8, 301.72)
        line((1421, y), (1599, y), 1.0, 15.12)
    for p, q, z in (((355, -178), (470, -2), 301.71), ((905, -60), (1012, -175), 301.71), ((1425, -420), (1597, -505), 301.71), ((120, -198), (205, -3), 15.11), ((1260, -150), (1390, -8), 15.11)):
        line(p, q, .28, z, .55)
    return m
