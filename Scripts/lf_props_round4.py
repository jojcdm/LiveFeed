# LIVE FEED - meshes and art for the second half of round 3's environment findings (cars, trees, room 205, bathroom, range).
# Plain Python (numpy, Pillow, OpenCV, scipy):   python Scripts/lf_props_round4.py [builder ...]
# Writes Saved/Round4/src/*.glb (several materials a mesh, with vertex colours: R crevice, G dirt, B edge wear) and *.png.
# Scripts/place_round4.py imports them into /Game/LiveFeed/Round4 and puts them in the maps. Uses lf_props_interior's mesh kit and lf_cloth's solver.
import math
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lf_cloth  # noqa: E402
import lf_props_interior as pi  # noqa: E402
from lf_props_interior import Mesh, Noise3, ell, norm, rotm, rrect, smooth, spline  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Saved", "Round4", "src")
BUILD, ART = {}, {}


def prop(fn):
    BUILD[fn.__name__] = fn
    return fn


def art(fn):
    ART[fn.__name__] = fn
    return fn


def font(sz, names=("arialbd.ttf",)):
    for n in names:
        try:
            return ImageFont.truetype(n, sz)
        except OSError:
            pass
    return ImageFont.load_default()


def fbm(w, h, base=4, octaves=5, seed=0):
    import lf_props_round3 as r3
    return r3.fbm(w, h, base, octaves, seed)


def save(name, a):
    os.makedirs(SRC, exist_ok=True)
    a = np.asarray(a)
    if a.dtype != np.uint8:
        a = (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)
    Image.fromarray(a).save(os.path.join(SRC, name + ".png"))


# ---------------------------------------------------------------------------------------------------------------
# E3-31: the bed. Room frame as in lf_room205_models.py: mattress x 214..366, y 172..372, top at z 57.
# ---------------------------------------------------------------------------------------------------------------
BED, TOP = (214.0, 366.0, 172.0, 372.0), 57.0


class Cover(lf_cloth.Cloth):
    """lf_cloth's sheet with a second, longer bending spring: thick covers fold in long soft rolls, not in ripples."""
    def __init__(self, P, d, thick, stiff=.25, **kw):
        super().__init__(P, d, d, thick, **kw)
        self.stiff = stiff

    def _solve(self):
        super()._solve()
        n = 5
        nv, nu = self.p.shape[:2]
        for o in range(2 * n):
            a = np.arange(o, nu - n, 2 * n)
            if len(a):
                self._pairs(np.ix_(range(nv), a), np.ix_(range(nv), a + n), n * self.ru, self.stiff)
            a = np.arange(o, nv - n, 2 * n)
            if len(a):
                self._pairs(np.ix_(a, range(nu)), np.ix_(a + n, range(nu)), n * self.rv, self.stiff)


def on_bed(extra=0.0, mu=.35, top=TOP):
    """Pushes a cloth out of the mattress (rounded box), off the box spring and the floor."""
    box = pi.box_col((BED[0] - 4, BED[2] - 6, 14), (BED[1] + 4, BED[3] + 2, top + extra), 7.0)       # (the mattress lies a little out of line)
    fl = lf_cloth.floor(0.3, .8)

    def f(c):
        Q, hit = box(c.p, c.th * .5)
        c.p[:] = np.where(hit[..., None] & (c.w[..., None] > 0), Q, c.p)
        c.q[hit] += (c.p[hit] - c.q[hit]) * mu
        fl(c)
    return f


def sheet_mesh(m, P, t, slot, dirt, d, hem=0.0):
    """A closed sheet: both faces and a rolled edge, crevices darkened, UVs in metres of the flat cloth."""
    n = norm(np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)))
    nv, nu = P.shape[:2]
    uv = np.stack(np.meshgrid(np.arange(nu) * d / 100, np.arange(nv) * d / 100), -1)
    soft = cv2.GaussianBlur(P.astype(np.float32), (0, 0), 3.5)
    cav = ((soft - P) * n).sum(-1)
    for s in (1, -1):
        C = np.zeros((nv, nu, 3))
        C[..., 0] = np.clip(s * cav * .55, 0, .45)
        C[..., 1] = dirt(P)
        Q = P + n * (s * t / 2)
        m.grid(Q, slot, uv=uv, flip=False, C=C)
        p = m.parts[-1]
        if (p[1] * (n * s).reshape(-1, 3)).sum() < 0:
            p[1], p[4] = -p[1], p[4][:, ::-1]
    ring = np.concatenate([P[0], P[1:, -1], P[-1, -2::-1], P[-2:0:-1, 0]])
    ring = np.concatenate([ring[k:k + 1] for k in range(0, len(ring), 2)])
    m.tube(ring, t * .5 * (1.25 + hem), slot, 6, closed=True, C=[0, .25, 0])


def creases(P, d, seed, count, froms, amp=.8, wide=1.6, reach=90):
    """Long soft creases pressed out along the normal: each runs from a point the cloth was pulled by, bends, and dies away. froms: (u, v) in cm."""
    r = np.random.default_rng(seed)
    nv, nu = P.shape[:2]
    U, V = np.meshgrid(np.arange(nu) * d, np.arange(nv) * d)
    ns, h = Noise3(seed + 1), np.zeros((nv, nu))
    U = U + 5 * (ns(np.stack([U / 22, V / 22, 0 * U], -1)) - .5)
    V = V + 5 * (ns(np.stack([U / 22, V / 22, 0 * U + 9], -1)) - .5)
    for k in range(count):
        u0, v0, a0, spread = froms[k % len(froms)]
        a = math.radians(a0 + r.uniform(-spread, spread))
        s = (U - u0) * math.cos(a) + (V - v0) * math.sin(a)
        L = reach * r.uniform(.45, 1.1)
        t = -(U - u0) * math.sin(a) + (V - v0) * math.cos(a) + r.uniform(-.006, .006) * s * s + r.uniform(-9, 9)
        w = wide * r.uniform(.6, 1.5) * (1 + np.clip(s, 0, None) / 60)
        h += amp * r.uniform(.4, 1.2) * (np.exp(-(t / w) ** 2) - .45 * np.exp(-((t - 2.1 * w) / (1.4 * w)) ** 2)) * smooth(-6, 12, s) * (1 - smooth(L * .6, L, s))
    h += amp * .8 * (ns.fbm(np.stack([U / 34, V / 34, 0 * U + 3], -1), 3) - .5)
    n = norm(np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)))
    n = np.where(n[..., 2:].mean() < 0, -n, n)
    return P + n * (h - min(h.min() * .5, 0))[..., None]


def drag(c, pts, path, steps, push, dt=1 / 120, iters=10, hitself=True):
    """Holds grid points (j, i) and takes them along a path of offsets, then lets go."""
    start = {p: c.p[p].copy() for p in pts}
    for p in pts:
        c.w[p] = 0
    path = np.asarray(path, float)
    for s in range(steps):
        t = s / (steps - 1) * (len(path) - 1)
        k = min(int(t), len(path) - 2)
        f = t - k
        o = path[k] * (1 - f) + path[k + 1] * f
        for p in pts:
            c.p[p] = c.q[p] = start[p] + o
        c.step(dt, iters, hitself and s % 3 == 0, push=push)
    for p in pts:
        c.w[p] = 1


def rest(c, steps, push, dt=1 / 120, iters=10, calm=.4):
    d0 = c.damp
    for s in range(steps):
        if s > steps * (1 - calm):
            c.damp = .14
        c.step(dt, iters, s % 3 == 0, push=push)
    c.damp = d0


@prop
def BedQuilt():
    """The spread, kicked down the bed: lies over the foot half, one corner thrown over, hangs to the floor at the foot and the window side."""
    d, nu, nv = 2.6, 96, 76
    g = np.random.default_rng(3)
    a = math.radians(4)
    X, Y = np.meshgrid((np.arange(nu) - nu / 2) * d, (np.arange(nv) - nv / 2) * d)
    P = np.stack([276 + X * math.cos(a) - Y * math.sin(a), 214 + X * math.sin(a) + Y * math.cos(a), np.full(X.shape, TOP + 3.5)], -1)
    ns = Noise3(8)
    P[..., 2] += 2.5 * ns.fbm(np.stack([X / 60, Y / 60, 0 * X], -1), 2) + g.normal(0, .03, X.shape)
    c = Cover(P, d, 1.9, stiff=.010, bend=.05, shear=.16, damp=.02)
    push, hold = on_bed(2.2, .30), on_bed(2.2, .85)                                      # (the top sheet is under it)
    rest(c, 170, push, calm=0)
    drag(c, [(nv - 1, i) for i in range(58, 66)], [(0, 0, 0), (-6, -14, 22), (-16, -42, 26), (-24, -62, 12)], 110, push)
    drag(c, [(nv - 1, i) for i in range(22, 27)], [(0, 0, 0), (5, -9, 9), (9, -20, 5)], 60, push)
    rest(c, 200, hold)
    P = lf_cloth.fine(lf_cloth.smooth(c.p, 2), 2)
    P = creases(P, d / 2, 21, 11, ((160, 195, 235, 38), (64, 195, 280, 30), (30, 90, 10, 30)), .8, 3.4, 130)
    m = Mesh("SM_R4_BedQuilt")
    nz = Noise3(41)
    sheet_mesh(m, P, 1.0, "Bedspread", lambda P: np.clip(.5 * np.exp(-np.maximum(P[..., 2] - 2, 0) / 8) + .35 * smooth(.60, .8, nz.fbm(P / 30)), 0, 1), d / 2, .25)
    return m


@prop
def BedSheet():
    """The top sheet, pushed back off one side: flat over the mattress with a few long creases from where it was dragged."""
    d, nu, nv = 2.4, 92, 64
    g = np.random.default_rng(5)
    a = math.radians(-5)
    X, Y = np.meshgrid((np.arange(nu) - nu / 2) * d, (np.arange(nv) - nv / 2) * d)
    P = np.stack([300 + X * math.cos(a) - Y * math.sin(a), 268 + X * math.sin(a) + Y * math.cos(a), np.full(X.shape, TOP + 2.5)], -1)
    P[..., 2] += 2.0 * Noise3(12).fbm(np.stack([X / 50, Y / 50, 0 * X], -1), 2) + g.normal(0, .03, X.shape)
    c = Cover(P, d, 1.0, stiff=.004, bend=.03, shear=.12, damp=.02)
    push, hold = on_bed(0, .25), on_bed(0, .85)
    rest(c, 150, push, calm=0)
    drag(c, [(nv - 1, i) for i in range(30, 40)], [(0, 0, 0), (4, -12, 16), (14, -34, 20), (20, -50, 8)], 110, push)
    drag(c, [(nv - 2, i) for i in range(70, 74)], [(0, 0, 0), (-8, -4, 8), (-15, -9, 3)], 60, push)
    rest(c, 200, hold)
    P = lf_cloth.fine(lf_cloth.smooth(c.p, 1), 2)
    P = creases(P, d / 2, 33, 17, ((84, 150, 250, 45), (172, 150, 235, 35), (30, 60, 15, 25)), .75, 1.5, 120)
    m = Mesh("SM_R4_BedSheet")
    nz = Noise3(77)
    sheet_mesh(m, P, .28, "Sheet", lambda P: np.clip(.12 + .5 * smooth(.6, .8, nz.fbm(P / 26)), 0, 1), d / 2, .6)
    return m


def pillow(name, seed, W, D, H, dent, slump):
    """A flat, slept-on motel pillow in its case: soft crown, drawn corners, seam puckers and a few long creases out of the head's dent."""
    r, ns, m = np.random.default_rng(seed), Noise3(seed), Mesh(name)
    nu, nv = 120, 84
    u, v = np.meshgrid(np.sin(np.linspace(-1, 1, nu) * math.pi / 2), np.sin(np.linspace(-1, 1, nv) * math.pi / 2))
    eu, ev = 1 - u * u, 1 - v * v
    x = W / 2 * u * (1 - .075 * ev * np.abs(u) ** 3) * (1 - .02 * v)                  # the sides draw in between the corners
    y = D / 2 * v * (1 - .10 * eu * np.abs(v) ** 3)
    h = H * np.clip(eu, 0, 1) ** .42 * np.clip(ev, 0, 1) ** .42
    (dx, dy, dr, dd) = dent
    q = np.hypot((x - dx) / 1.25, y - dy)
    soft = dd * np.exp(-(q / dr) ** 2)
    lump = 1.8 * (ns.fbm(np.stack([x / 16, y / 16, 0 * x], -1), 3) - .5) * np.clip(h / 4, 0, 1)
    cr = np.zeros_like(x)
    for _ in range(9):                                                                  # creases: from the dent outwards, long and bent
        a0 = r.uniform(0, 2 * math.pi)
        s = (x - dx) * math.cos(a0) + (y - dy) * math.sin(a0)
        t = -(x - dx) * math.sin(a0) + (y - dy) * math.cos(a0) + r.uniform(-.012, .012) * s * s + r.uniform(-4, 4)
        wd = r.uniform(.8, 1.7) * (1 + np.clip(s, 0, 60) / 40)
        cr += r.uniform(.35, .9) * np.exp(-(t / wd) ** 2) * smooth(dr * .45, dr, s) * (1 - smooth(dr + 8, dr + 24, s))
    eb = np.minimum((1 - np.abs(u)) * W / 2, (1 - np.abs(v)) * D / 2)
    along = np.where((1 - np.abs(u)) * W < (1 - np.abs(v)) * D, y, x)
    puck = .55 * np.sin(along * 1.25 + 5 * ns(np.stack([along / 9, np.sign(u) + np.sign(v), 0 * x], -1))) * np.exp(-((eb - 2.4) / 2.2) ** 2) * (.4 + 1.2 * ns(np.stack([x / 7, y / 7, 0 * x + 5], -1)))
    top = np.maximum(h - soft + lump + cr + puck, .25)
    bot = -.25 * h
    z0 = slump * (x / W) + bot.min() * -1
    nz = Noise3(seed + 50)
    seam = 1.0
    for sgn, z in ((1, top + seam), (-1, np.maximum(seam + bot, .1))):
        P = np.stack([x, y, z + np.maximum(z0 * 0, 0)], -1)
        C = np.zeros(P.shape)
        C[..., 1] = np.clip(.10 + .5 * smooth(.55, .78, nz.fbm(P / 13)) + .25 * np.exp(-(q / dr) ** 2), 0, 1)
        C[..., 0] = np.clip(.35 * np.exp(-eb / 1.2), 0, .5)
        m.grid(P, "Pillow", uv=np.stack([x / 100, y / 100], -1), C=C)
        p = m.parts[-1]
        if p[1][:, 2].mean() * sgn < 0:
            p[1], p[4] = -p[1], p[4][:, ::-1]
    edge = np.stack([x, y, np.full_like(x, seam)], -1)
    m.tube(np.concatenate([edge[0], edge[1:, -1], edge[-1, -2::-1], edge[-2:0:-1, 0]]), .42, "Pillow", 6, closed=True)
    return m


@prop
def PillowA():
    return pillow("SM_R4_PillowA", 5, 68, 46, 10.0, (6, 2, 12.5, 4.2), 0)


@prop
def PillowB():
    return pillow("SM_R4_PillowB", 9, 65, 45, 8.5, (-9, -2, 11.0, 3.6), 0)


# ---------------------------------------------------------------------------------------------------------------
# E3-20: trees and brush. The vertex colour of these meshes is the colour itself (M_R4_Vertex), slots "Bark" and "Leaf".
# ---------------------------------------------------------------------------------------------------------------
def frame(d):
    d = norm(np.asarray(d, float))
    up = np.array([0, 0, 1.0]) if abs(d[2]) < .9 else np.array([1.0, 0, 0])
    a = norm(np.cross(d, up))
    return d, a, np.cross(d, a)


def strips(m, slot, paths, widths, cols, seed=0, fold=.0):
    """Many thin blades at once: paths (n, k, 3), widths (n, k), colours (n, k, 3); each a ribbon facing its own way."""
    paths, widths, cols = (np.asarray(a, float) for a in (paths, widths, cols))
    n, k = paths.shape[:2]
    r = np.random.default_rng(seed)
    T = norm(np.gradient(paths, axis=1))
    s = norm(np.cross(T, norm(r.normal(size=(n, 1, 3)))))
    L, R = paths - s * widths[..., None] / 2, paths + s * widths[..., None] / 2
    N = norm(np.cross(T, s))
    N = norm(N * np.where(N[..., 2:] < 0, -1, 1) + np.array([0, 0, .7]))                # (lit from above like the mass of a plant, not like a mirror)
    P = np.stack([L, R], 2).reshape(-1, 3)
    i = np.arange(n * k * 2).reshape(n, k, 2)
    a, b, c, d = i[:, :-1, 0].ravel(), i[:, :-1, 1].ravel(), i[:, 1:, 1].ravel(), i[:, 1:, 0].ravel()
    F = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
    m.add(P, F, np.repeat(N.reshape(-1, 3), 2, 0), np.zeros((len(P), 2)), slot, np.repeat(cols.reshape(-1, 3), 2, 0))


BARK, DEADWOOD = np.array((.050, .041, .032)), np.array((.115, .100, .082))


def tree(name, seed, H, clumps, stems, leafy, dead=0.0):
    """A desert tree (mesquite, palo verde): leaning stems that fork low, an open uneven crown grown towards scattered points, bare twigs, a broken limb."""
    r, m = np.random.default_rng(seed), Mesh(name)
    A = []
    for _ in range(clumps):                                                              # the crown: separate masses with air between them
        c = np.array([r.normal(0, H * .26), r.normal(0, H * .26), H * r.uniform(.52, .90)])
        sz = H * np.array([r.uniform(.13, .24), r.uniform(.13, .24), r.uniform(.07, .13)])
        q = norm(r.normal(size=(int(75 * r.uniform(.6, 1.3)), 3))) * r.random((1, 1)) ** 0
        A.append(c + q * sz * r.random((len(q), 1)) ** .4)
    A = np.concatenate(A)
    P, par = [], []
    for k in range(stems):
        a = 2 * math.pi * (k + r.uniform(-.3, .3)) / stems
        lean, p, last = r.uniform(.18, .5), np.array([math.cos(a) * 7, math.sin(a) * 7, -12.0]), -1
        d = norm(np.array([math.cos(a) * lean, math.sin(a) * lean, 1]))
        for _ in range(int(H * r.uniform(.22, .34) / 14)):
            P.append(p.copy())
            par.append(last)
            last = len(P) - 1
            d = norm(d + r.normal(0, .13, 3) + np.array([0, 0, .03]))
            p = p + d * 14
    live = np.ones(len(A), bool)
    for _ in range(90):                                                                   # space colonisation
        Q = np.array(P)
        if not live.any():
            break
        D = np.linalg.norm(A[live][:, None] - Q[None], axis=2)
        near = D.argmin(1)
        grow = {}
        for a, j, dd in zip(A[live], near, D.min(1)):
            if dd < H * .75:
                grow.setdefault(j, []).append(norm(a - Q[j]))
        if not grow:
            break
        kids = np.bincount([q for q in par if q >= 0], minlength=len(P))
        for j, v in grow.items():
            if kids[j] > 2:
                continue
            back = norm(Q[j] - Q[par[j]]) if par[j] >= 0 else np.array([0, 0, 1.0])
            d = norm(np.mean(v, 0) + .45 * back + r.normal(0, .24, 3))
            P.append(Q[j] + d * 13)
            par.append(j)
        D = np.linalg.norm(A[:, None] - np.array(P)[None, -len(grow):], axis=2).min(1)
        live &= D > 17
        if len(P) > 1500:
            break
    P, par = np.array(P), np.array(par)
    n = len(P)
    tips = np.zeros(n)
    for j in range(n - 1, -1, -1):
        if tips[j] == 0:
            tips[j] = 1
        if par[j] >= 0:
            tips[par[j]] += tips[j]
    rad = .55 * tips ** .46
    base = P[:, 2] < H * .2
    rad[base] *= 1 + .5 * np.exp(-np.maximum(P[base, 2], 0) / 18)
    kids = [[] for _ in range(n)]
    for j in range(n):
        if par[j] >= 0:
            kids[par[j]].append(j)
    ns = Noise3(seed)
    todo, ends = [(j, j) for j in range(n) if par[j] < 0], []
    while todo:                                                                             # limbs as tubes, the thickest child carries on
        j0, j = todo.pop()
        line = [par[j0]] if par[j0] >= 0 else []
        while True:
            line.append(j)
            if not kids[j]:
                ends.append(j)
                break
            ks = sorted(kids[j], key=lambda q: -rad[q])
            todo += [(q, q) for q in ks[1:]]
            j = ks[0]
        if len(line) < 2:
            continue
        path, rr = P[line], rad[line].copy()
        rr[0] = min(rr[0], rr[1] * 1.15)
        if len(path) > 2:
            path = spline(path, 2)
            rr = np.interp(np.linspace(0, len(rr) - 1, len(path)), np.arange(len(rr)), rr)
        rr = rr * (1 + .22 * (ns(path / 11) - .5))
        sides = 9 if rr[0] > 4 else (6 if rr[0] > 1.4 else 4)
        tone = (.75 + .5 * ns.fbm(path / 24))[:, None] * BARK * (1 + .5 * np.clip(1 - rr / 5, 0, 1))[:, None]
        m.tube(path, rr, "Bark", sides, caps=False, C=np.repeat(tone[:, None], sides, 1) * (.75 + .5 * r.random((1, sides, 1))))
    for _ in range(3):                                                                      # snapped stubs on the big limbs
        j = r.choice(np.flatnonzero((rad > 2.4) & (P[:, 2] > H * .2)))
        d = norm(r.normal(size=3) + np.array([0, 0, .4]))
        q = np.stack([P[j] + d * s for s in (0, 9, 19, r.uniform(25, 45))])
        m.tube(q, [rad[j] * .55, rad[j] * .5, rad[j] * .42, .4], "Bark", 6, C=DEADWOOD * r.uniform(.7, 1.1))
    outer = np.flatnonzero(rad < 1.25)
    tw, twc, lf, lfw, lfc = [], [], [], [], []
    dens = ns.fbm(P / (H * .16), 3)
    for j in outer:
        out = norm(P[j] - P[par[j]]) if par[j] >= 0 else np.array([0, 0, 1.0])
        bare = r.random() < dead or dens[j] < .40
        for _ in range(int(r.integers(1, 4))):
            d, L = norm(out + r.normal(0, .65, 3) + np.array([0, 0, .1])), r.uniform(18, 48)
            t = np.linspace(0, 1, 6)[:, None]
            q = P[j] + d * t * L + np.array([0, 0, -1.0]) * t ** 2 * L * r.uniform(.05, .45) + np.cumsum(r.normal(0, .5, (6, 3)), 0) * t
            tw.append(q)
            twc.append((DEADWOOD if bare else BARK * 1.5) * r.uniform(.7, 1.2))
            if bare:
                continue
            g = np.array((.058, .078, .026)) * r.uniform(.65, 1.25) * np.array([r.uniform(.9, 1.5), 1, r.uniform(.8, 1.1)])
            for s in np.sort(r.random(int(leafy * r.uniform(.4, 1.3)))):
                c0 = np.array([np.interp(s, t[:, 0], q[:, k]) for k in range(3)])
                e = norm(d * .6 + r.normal(0, .8, 3) + np.array([0, 0, -.25]))
                l = r.uniform(4.5, 9.5)
                lf.append(np.stack([c0, c0 + e * l * .5, c0 + e * l + np.array([0, 0, -l * .22])]))
                w = r.uniform(1.1, 2.3)
                lfw.append((w * .35, w, .05))
                lfc.append(g * r.uniform(.7, 1.35))
    strips(m, "Bark", np.array(tw), np.linspace(.75, .22, 6)[None].repeat(len(tw), 0), np.array(twc)[:, None].repeat(6, 1), seed)
    if lf:
        strips(m, "Leaf", np.array(lf), np.array(lfw), np.array(lfc)[:, None].repeat(3, 1), seed + 1)
    return m


for _k, _a in enumerate(((11, 420, 9, 3, 12), (23, 520, 11, 2, 9), (37, 350, 7, 4, 14), (41, 460, 8, 2, 7, .35), (59, 390, 6, 3, 0, 1.0))):
    BUILD["Tree%d" % _k] = (lambda k=_k, a=_a: tree("SM_R4_Tree%d" % k, *a))


def blades(m, r, x, y, n, h, spread, hue, droop=1.0):
    """One bunch of grass: short young blades in the middle, long bent ones round it, some snapped and lying."""
    a, q = r.uniform(0, 2 * math.pi, n), r.random(n) ** .6
    L = h * (1.1 - .45 * q * r.random(n)) * r.uniform(.45, 1.15, n)
    lean = (.12 + .95 * q * spread) * r.uniform(.5, 1.3, n)
    t = np.linspace(0, 1, 6)[None]
    root = np.stack([x + np.cos(a) * q * h * .10, y + np.sin(a) * q * h * .10], 1)
    over = r.random(n) < .16 * droop
    bend = lean[:, None] * t + (np.where(over, 1.5, .75) * lean)[:, None] * t ** 2.4
    out = np.cumsum(np.sin(np.minimum(bend, 2.1)), 1) / 6 * L[:, None]
    z = np.maximum(np.cumsum(np.cos(np.minimum(bend, 2.1)), 1) / 6 * L[:, None] - L[:, None] / 6, r.uniform(.2, 1.6, (n, 1)) * t)
    tw = a[:, None] + r.normal(0, .25, (n, 1)) * t
    P = np.stack([root[:, :1] + np.cos(tw) * out, root[:, 1:] + np.sin(tw) * out, z - .5], -1)
    straw, green = np.array((.21, .165, .085)), np.array((.060, .080, .030))
    k = np.clip(hue + r.normal(0, .22, n) + .35 * q, 0, 1)[:, None, None]
    c = (green * (1 - k) + straw * k) * (.30 + .85 * t[..., None] ** .8) * r.uniform(.7, 1.25, (n, 1, 1))
    strips(m, "Leaf", P, r.uniform(.28, .62, (n, 1)) * np.array([1, 1, .9, .7, .42, .08])[None], c, int(r.integers(1 << 30)))


def twiggy(m, r, x, y, h, leafy):
    """A low woody bush: bare below, sparse small leaves at the ends."""
    n = int(16 + h * .35)
    pts, cols, lp, lw, lc = [], [], [], [], []
    for _ in range(n):
        a, el = r.uniform(0, 6.28), r.uniform(.45, 1.35)
        d = np.array([math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)])
        L = h * r.uniform(.6, 1.15)
        for fork in range(3):
            s0 = 0 if fork == 0 else r.uniform(.35, .7)
            dd = norm(d + r.normal(0, .45 * (fork > 0), 3))
            t = np.linspace(0, 1, 6)[:, None]
            q = np.array([x, y, -1.0]) + d * s0 * L + dd * t * L * (1 - s0) + np.cumsum(r.normal(0, h * .014, (6, 3)), 0)
            q[:, 2] = np.maximum(q[:, 2], 0)
            pts.append(q)
            cols.append(DEADWOOD * r.uniform(.5, 1.0))
            for s in r.uniform(.45, 1.0, int(leafy * r.random() * 2)):
                c0 = np.array([np.interp(s, t[:, 0], q[:, k]) for k in range(3)])
                e, l = norm(r.normal(size=3) + np.array([0, 0, .5])), r.uniform(1.6, 3.6)
                lp.append(np.stack([c0, c0 + e * l * .5, c0 + e * l]))
                lw.append((.4, r.uniform(.7, 1.3), .05))
                lc.append(np.array((.070, .080, .038)) * r.uniform(.6, 1.3))
    strips(m, "Bark", np.array(pts), np.linspace(1.0, .25, 6)[None].repeat(len(pts), 0), np.array(cols)[:, None].repeat(6, 1), 3)
    if lp:
        strips(m, "Leaf", np.array(lp), np.array(lw), np.array(lc)[:, None].repeat(3, 1), 4)


def brush(name, seed, W, D, grass, bushes, litter):
    """A patch of desert edge, W x D cm: bunches of mixed age in drifts, seedlings between them, fallen stems, stones, windblown rubbish."""
    r, m, ns = np.random.default_rng(seed), Mesh(name), Noise3(seed)
    ok = lambda x, y: ns.fbm(np.array([x / 95, y / 95, 0.0]), 2) + .10 - .55 * max(abs(x) / (W / 2), abs(y) / (D / 2)) ** 3
    put = lambda: next((x, y) for x, y in ((r.uniform(-W / 2, W / 2), r.uniform(-D / 2, D / 2)) for _ in range(400)) if ok(x, y) > .40 or r.random() < .02)
    for k in range(grass):
        x, y = put()
        big = r.random()
        h = 9 + 46 * big ** 2.2
        blades(m, r, x, y, int(16 + 120 * big ** 2), h, r.uniform(.5, 1.1), r.choice((.15, .45, .8, 1.0), p=(.2, .3, .3, .2)))
    for k in range(bushes):
        x, y = put()
        twiggy(m, r, x, y, r.uniform(18, 58), r.choice((0, 2, 4)))
    n = int(grass * 9)                                                                       # stems and leaves lying about
    c = np.array([put() for _ in range(n)]) + r.normal(0, 14, (n, 2))
    a, L, t = r.uniform(0, 6.28, n), r.uniform(4, 26, n), np.linspace(-.5, .5, 4)[None]
    P = np.stack([c[:, :1] + np.cos(a)[:, None] * L[:, None] * t, c[:, 1:] + np.sin(a)[:, None] * L[:, None] * t + (t ** 2) * r.normal(0, 8, (n, 1)), r.uniform(.2, .9, (n, 1)) + 0 * t], -1)
    strips(m, "Leaf", P, r.uniform(.2, .55, (n, 1)) * np.array([.6, 1, 1, .5])[None], (np.array((.17, .13, .075)) * r.uniform(.4, 1.1, (n, 1)))[:, None].repeat(4, 1), 9)
    for k in range(int(W * D / 2600)):                                                       # stones half sunk
        x, y, s = r.uniform(-W / 2, W / 2), r.uniform(-D / 2, D / 2), 1.0 + 5.5 * r.random() ** 3
        t, ph = np.meshgrid(np.linspace(0, 2 * math.pi, 9)[:-1], np.linspace(.15, math.pi * .62, 5))
        q = np.stack([np.sin(ph) * np.cos(t), np.sin(ph) * np.sin(t), np.cos(ph)], -1)
        q = q * (1 + .55 * (ns(q * 1.7 + k * 3.1) - .5))[..., None] * s * np.array([1, r.uniform(.6, 1), r.uniform(.35, .7)])
        m.grid(q, "Bark", wrap=True, out=(0, 0, -s), C=np.ones(q.shape) * np.array((.135, .105, .080)) * r.uniform(.5, 1.15) * (.6 + .6 * ns(q * 3 + k))[..., None], pos=(x, y, -s * .12))
    for k in range(litter):                                                                   # paper, wrappers, a flattened cup
        x, y, w, h = *put(), r.uniform(4, 11), r.uniform(3, 8)
        u, v = np.meshgrid(np.linspace(-.5, .5, 9), np.linspace(-.5, .5, 7))
        q = np.stack([u * w, v * h, .5 + 1.9 * ns(np.stack([u * 5 + k, v * 5, 0 * u], -1))], -1)
        col = np.array(((.42, .40, .35), (.36, .05, .04), (.30, .24, .15), (.10, .16, .28), (.40, .39, .36))[k % 5]) * r.uniform(.5, .9)
        m.grid(q, "Leaf", both=True, C=np.ones(q.shape) * col * (.6 + .5 * ns(q / 2.5 + k))[..., None], pos=(x, y, 0), rot=rotm(r.uniform(0, 360)))
    return m


@prop
def BrushA():
    return brush("SM_R4_BrushA", 3, 520, 300, 26, 5, 4)


@prop
def BrushB():
    return brush("SM_R4_BrushB", 8, 420, 340, 18, 8, 3)


@prop
def BrushC():
    return brush("SM_R4_BrushC", 15, 620, 220, 34, 2, 6)



def main(what):
    os.makedirs(SRC, exist_ok=True)
    for n, f in {**ART, **BUILD}.items():
        if what and not any(n.startswith(w) for w in what):
            continue
        r = f()
        if n in BUILD:
            t = pi.write_glb(r, os.path.join(SRC, r.name + ".glb"))
            P = np.concatenate([d[1] for d in r.data()])
            print("%-24s %7d tris  %s .. %s  %s" % (r.name, t, P.min(0).round(1), P.max(0).round(1), [d[0] for d in r.data()]), flush=True)


if __name__ == "__main__":
    import lf_props_round4 as me
    import lf_props_round4_range  # noqa: F401  (registers its builders)
    import lf_props_round4_room, lf_props_round4_car  # noqa: F401, E401
    me.main(sys.argv[1:])
