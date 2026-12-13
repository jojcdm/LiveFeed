# LIVE FEED - small things that make the two maps look used (Jack, 2026-12-12: "find different things to add to the maps for realism").
#   python Scripts/lf_props_extra.py [name ...]        (numpy, opencv, Pillow) -> Saved/ExtraProps/{mesh/SM_X_*.glb, tex/T_X_Labels_D.png}
#   Scripts/lf_tool.sh py Scripts/place_extra_props.py  imports them into /Game/LiveFeed/Props and puts them in both maps.
# Built with lf_props_interior.Mesh: centimetres, Z up, stands on z = 0, wall things have the wall at y = 0 and face +Y.
import json, math, os, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import lf_props_interior as base
from lf_props_interior import Mesh, Noise3, RNG, norm, rotm, smooth, spline
from lf_room205_models import cell
from lf_room205_smalls import _crumple, _heap, _sheet

OUT = os.path.join(os.path.dirname(HERE), "Saved", "ExtraProps")
BUILD = {}
PI2 = 2 * math.pi
WALL = (0, 0, -90) if (rotm(0, 0, -90) @ np.array([0, 0, 1.0]))[1] > 0 else (0, 0, 90)    # a lathe's axis turned to point out of the wall


def prop(collision="none", **kw):
    def deco(fn):
        BUILD[fn.__name__] = (fn, collision, kw)
        return fn
    return deco


def top(m, x0, x1, y0, y1, z, k):
    m.quad([(x1, y1, z), (x0, y1, z), (x0, y0, z), (x1, y0, z)], "XLabels", uv=cell(k), normal=(0, 0, 1))


def front(m, x0, x1, z0, z1, y, k):
    m.quad([(x1, y, z0), (x0, y, z0), (x0, y, z1), (x1, y, z1)], "XLabels", uv=cell(k), normal=(0, 1, 0))


class Pile:
    """Drops things one by one on a height field, so a heap rests on itself instead of hovering."""
    def __init__(self, r, step=0.25):
        self.r, self.s = r, step
        self.n = int(2 * r / step) + 1
        self.h = np.zeros((self.n, self.n))

    def z(self, x, y):
        i, j = ((np.asarray(v) + self.r) / self.s for v in (x, y))
        return self.h[np.clip(i, 0, self.n - 1).astype(int), np.clip(j, 0, self.n - 1).astype(int)]

    def drop(self, x, y, yaw, half, rad):
        """A rod lying at x, y: returns its centre height and pitch, and raises the field."""
        c, s = math.cos(yaw), math.sin(yaw)
        t = np.linspace(-half, half, 9)
        w = np.linspace(-rad, rad, 5)
        X, Y = x + t[:, None] * c - w * s, y + t[:, None] * s + w * c
        H = self.z(X, Y).max(1)
        a, b = H[:5].max(), H[4:].max()
        pitch = math.atan2(b - a, 2 * half) if abs(b - a) < 1.6 * half else 0.0
        mid = max((a + b) / 2, H[4]) + rad
        i, j = ((v + self.r) / self.s for v in (X, Y))
        ok = (i >= 0) & (j >= 0) & (i < self.n) & (j < self.n)
        zz = np.broadcast_to((mid + t * math.sin(pitch) + rad * 0.75)[:, None], X.shape)
        ii, jj = i[ok].astype(int), j[ok].astype(int)
        for dx in (0, 1, -1):
            for dy in (0, 1, -1):
                np.maximum.at(self.h, (np.clip(ii + dx, 0, self.n - 1), np.clip(jj + dy, 0, self.n - 1)), zz[ok])
        return mid, pitch


# ---------------------------------------------------------------------------------------------------- brass
def casing(n=12):
    """One fired 9 mm case, hollow: rim, extractor groove, tapered wall, dark inside, struck primer."""
    m = Mesh("c")
    m.lathe([(0, 0), (0.21, 0), (0.22, 0.02), (0.24, 0), (0.46, 0), (0.498, 0.03), (0.498, 0.12), (0.43, 0.16), (0.43, 0.22), (0.495, 0.30), (0.483, 1.915), (0.45, 1.915)], "Brass", n, sharp=50)
    m.lathe([(0.45, 1.915), (0.44, 0.35), (0, 0.33)], "BrassDark", n)
    return m


def brass(m, count, r, seed, pile=None, edge=1.0, tries=1, n=12):
    """tries: how many spots each case looks at before it takes the lowest, as things roll down a heap."""
    g, one = RNG(seed), casing(n)
    pl = pile or Pile(r + 2)
    for _ in range(count):
        spots = []
        for _ in range(tries):
            a, q, yaw = g.rand() * PI2, r * g.rand() ** (0.5 * edge), g.rand() * PI2
            t = np.linspace(-0.95, 0.95, 5)
            x, y = q * math.cos(a), q * math.sin(a)
            spots.append((pl.z(x + t * math.cos(yaw), y + t * math.sin(yaw)).max(), x, y, yaw))
        _, x, y, yaw = min(spots)
        z, pitch = pl.drop(x, y, yaw, 0.95, 0.5)
        R = rotm(math.degrees(yaw), math.degrees(pitch), 0) @ rotm(0, -90, 0)
        m.merge(one, pos=np.array([x, y, z]) - R @ np.array([0, 0, 0.957]), rot=R)


@prop()
def BrassA(m):
    brass(m, 46, 62, 1, edge=1.5)


@prop()
def BrassB(m):
    brass(m, 30, 48, 2, edge=1.3)


@prop()
def BrassC(m):
    brass(m, 17, 36, 3)


@prop()
def BrassFill(m):
    """The top of a bucket of spent brass (the bucket's own false bottom is 5 cm under its rim): highest in the middle."""
    m.lathe([(13.7, 0.0), (0, 0.4)], "BrassDark", 24)
    pl = Pile(14)
    brass(m, 200, 12.8, 4, pl, tries=14, n=8)
    brass(m, 45, 8.0, 5, pl, tries=12, n=8)
    brass(m, 8, 4.5, 6, pl, tries=8, n=8)


@prop()
def BinFill(m):
    """Used paper targets screwed up, torn and pushed down; origin at the liner's bottom, which is 18 cm under the bin's rim."""
    g = RNG(9)
    m.lathe([(23.5, 0), (0, 0)], "BinBag", 32)
    pl = Pile(24, 0.6)
    for k in range(24):
        r = g.uniform(5.0, 7.5) * (0.8 if k > 16 else 1)
        spots = []
        for _ in range(16):
            a, q = g.rand() * PI2, (21.5 - r) * g.rand() ** 0.5
            x, y = q * math.cos(a), q * math.sin(a)
            spots.append((pl.z(x + np.array([0, 3, -3, 0, 0]), y + np.array([0, 0, 0, 3, -3])).max(), x, y, a))
        _, x, y, a = min(spots)
        z, _ = pl.drop(x, y, a, r * 0.5, r * 0.4)
        b = Mesh("b")
        _crumple(b, r, 100 + k, "PaperWhite" if k % 5 else "TargetInk", g.uniform(0.6, 0.9), g.uniform(0.5, 0.7), 22)
        m.merge(b, pos=(x, y, z - r * 0.5), rot=(g.uniform(0, 360), g.uniform(-40, 40), g.uniform(-40, 40)))
    for k in range(3):
        s = Mesh("s")
        _sheet(s, 17, 21, 40 + k, "XLabels", (0.255, 0.255, 0.495, 0.495), 6.0, 2.0)
        a = g.rand() * PI2
        x, y = 6 * math.cos(a), 6 * math.sin(a)
        m.merge(s, pos=(x, y, pl.z(x, y) - 0.5), rot=(g.uniform(0, 360), g.uniform(-28, 28), g.uniform(-28, 28)))


# ---------------------------------------------------------------------------------------------------- the range's line
@prop("box")
def AmmoBox(m):
    """A closed carton of fifty, 13 x 6.5 x 3.2."""
    m.rbox((13, 6.5, 3.2), 0.08, "CartonDark", (0, 0, 1.6))
    top(m, -6.45, 6.45, -3.2, 3.2, 3.23, 0)
    front(m, -6.4, 6.4, 0.1, 3.1, 3.28, 1)
    m.quad([(-6.4, -3.28, 0.1), (6.4, -3.28, 0.1), (6.4, -3.28, 3.1), (-6.4, -3.28, 3.1)], "XLabels", uv=cell(1), normal=(0, -1, 0))


@prop("box")
def AmmoTray(m):
    """The carton's plastic tray pulled out, about half of it fired."""
    m.rbox((12.6, 6.2, 0.5), 0.1, "Dark", (0, 0, 0.25))
    m.rbox((12.6, 6.2, 0.35), 0.1, "Dark", (0, 0, 1.6))
    for s in (-1, 1):
        m.rbox((12.6, 0.2, 1.8), 0.05, "Dark", (0, s * 3.0, 0.9))
    g = RNG(3)
    for i in range(10):
        for j in range(5):
            x, y = -5.65 + 1.256 * i, -2.4 + 1.2 * j
            if i + g.rand() * 2.2 < 5:
                m.lathe([(0.46, 1.7), (0.498, 1.74), (0.498, 2.0), (0.24, 2.0), (0.22, 1.97), (0, 1.97)], "Brass", 14, (x, y, 0), sharp=50)
            else:
                m.lathe([(0.5, 1.79), (0, 1.79)], "Rubber", 10, (x, y, 0))


@prop("box")
def StapleGun(m):
    """A chromed squeeze stapler lying on its side."""
    k = Mesh("k")
    k.rbox((15.5, 2.3, 2.2), 0.45, "Chrome", (0, 0, 1.4))
    k.rbox((3.4, 2.5, 6.2), 0.5, "Chrome", (7.2, 0, 2.7))
    k.rbox((14.0, 2.1, 1.3), 0.5, "Chrome", (-0.5, 0, 0), rot=(0, -11, 0), pos=(-0.3, 0, 5.7))
    k.rbox((9.5, 2.5, 1.9), 0.7, "RedRubber", (0, 0, 0), rot=(0, -11, 0), pos=(-3.1, 0, 5.2))
    k.rod((5.6, -1.3, 4.6), (5.6, 1.3, 4.6), 0.45, "ChromeOld")
    k.rbox((5.0, 2.36, 1.0), 0.1, "DarkSteel", (-1.5, 0, 1.4))
    m.merge(k, pos=(0, -2, 1.25), rot=(0, 0, 90))


@prop("box")
def TapeRoll(m):
    """Masking tape, used for patching holes."""
    m.lathe([(3.9, 0), (5.3, 0), (5.35, 0.05), (5.35, 2.35), (5.3, 2.4), (3.9, 2.4)], "Tape", 40, sharp=50)
    m.lathe([(3.9, 2.4), (3.8, 2.4), (3.8, 0), (3.9, 0)], "Cardboard", 40, sharp=50)
    t = np.linspace(0, 3.2, 8)
    m.grid(np.stack([np.stack([5.36 + 0.02 * t * t, -t, np.full_like(t, z)], -1) for z in (0.1, 2.3)]), "Tape", both=True)


@prop("box")
def EarMuffs(m):
    """Passive muffs standing on their cups, band up."""
    for s in (-1, 1):
        m.lathe([(3.6, 0), (3.8, 0.4), (3.7, 1.8), (3.2, 2.7), (2.4, 3.0), (0, 3.0)], "MuffShell", 30, scale=(1.0, 1.28), rot=(0, 0, WALL[2] * s), pos=(0, s * 6.4, 4.9))
        t = np.linspace(0, PI2, 34, endpoint=False)
        m.tube(np.stack([3.1 * np.cos(t), 0 * t + s * 5.9, 4.9 + 4.1 * np.sin(t)], -1), 0.85, "Rubber", 12, closed=True)
        m.lathe([(2.8, 0), (0, 0)], "Foam", 20, scale=(1, 1.3), rot=(0, 0, -WALL[2] * s), pos=(0, s * 6.2, 4.9))
    a = np.linspace(-0.06, math.pi + 0.06, 40)
    B = np.stack([0 * a, np.cos(a) * 8.6, 8.2 + np.sin(a) * 8.0], -1)
    m.grid(np.stack([B + [x, 0, z] for x, z in ((-1.1, 0), (-0.9, 0.25), (0.9, 0.25), (1.1, 0))]), "Rubber", both=True, out=(0, 0, 6))


@prop("box")
def SafetyGlasses(m):
    for s in (-1, 1):
        u, v = np.meshgrid(np.linspace(0.12, 1, 12), np.linspace(-1, 1, 7))
        m.grid(np.stack([2.2 - 3.0 * u ** 2.2, s * u * 6.9, 2.4 + v * 2.1 * (1 - 0.25 * u ** 4) + 0.3 * u], -1), "ClearPlastic", both=True, out=(-9, 0, 2))
        m.tube(spline([(-0.8, s * 6.9, 3.8), (-5, s * 7.2, 3.6), (-9.5, s * 6.8, 3.0), (-13, s * 6.0, 1.0)], 6), 0.28, "Dark", 6)
    m.tube(spline([(-0.8, -6.9, 4.4), (1.4, -3.6, 4.7), (2.25, 0, 4.4), (1.4, 3.6, 4.7), (-0.8, 6.9, 4.4)], 8), 0.3, "Dark", 6)


@prop()
def Rag(m):
    _heap(m, "RagCloth", 1.0, 26, 28, lambda X, Y: np.ones(X.shape, bool), 0.62, 0.55, 6, 81, 0.35, lambda P, ns: np.clip(1.2 * smooth(0.45, 0.65, ns.fbm(P / 9)), 0, 1), (6, 9), 0, 0.5)


@prop()
def TargetScraps(m):
    """Torn corners of targets and patches of tape, as they lie under the target line."""
    g, n = RNG(12), 9
    for k in range(15):
        t = np.linspace(0, PI2, n, endpoint=False) + g.uniform(-0.2, 0.2, n)
        r = g.uniform(0.5, 1, n) * g.uniform(1.5, 6.5)
        P = np.stack([r * np.cos(t), r * np.sin(t), 0.15 + g.rand(n) * g.uniform(0.1, 1.4)], -1)
        P = np.concatenate([P, [[0, 0, 0.12]]])
        cu, cv = ((0.268, 0.30), (0.268, 0.42), (0.315, 0.28), (0.45, 0.275), (0.372, 0.44))[k % 5]    # mostly the sheet's bare margin, some print
        uv = np.stack([np.clip(cu + P[:, 0] / 420, 0.2515, 0.4985), np.clip(cv + P[:, 1] / 420, 0.2515, 0.4985)], -1)
        q, a = 75 * g.rand() ** 0.6, g.rand() * PI2
        m.add(P, [[i, (i + 1) % n, n] for i in range(n)], np.tile([0, 0, 1.0], (n + 1, 1)), uv, "XLabels", pos=(q * math.cos(a), q * math.sin(a), 0.1), rot=(g.uniform(0, 360), 0, 0), both=True)


@prop()
def EarPlugs(m):
    g = RNG(5)
    for k in range(5):
        m.lathe([(0, 0), (0.58, 0), (0.62, 0.1), (0.52, 1.5), (0.3, 2.1), (0, 2.25)], "PlugFoam", 12, rot=(g.uniform(0, 360), 88, 0), pos=(g.uniform(-9, 9), g.uniform(-9, 9), 0.6))


@prop("box")
def FloorFan(m):
    """A drum fan on its stand, blowing along +Y."""
    t = np.linspace(0, PI2, 48, endpoint=False)
    ring = lambda r, y: np.stack([r * np.cos(t), 0 * t + y, 32 + r * np.sin(t)], -1)
    for y in (-8, 8):
        m.tube(ring(28, y), 0.7, "DarkSteel", 8, closed=True)
        for r in np.linspace(5, 25.5, 9):
            m.tube(ring(r, y * 1.15), 0.16, "Chrome", 5, closed=True)
        for a in np.linspace(0, PI2, 12, endpoint=False):
            m.rod((4 * math.cos(a), y * 1.15, 32 + 4 * math.sin(a)), (28 * math.cos(a), y, 32 + 28 * math.sin(a)), 0.22, "Chrome", 5)
    ys = (-8, -7.4, 7.4, 8)
    m.grid(np.stack([ring(28.6, y) for y in ys]), "FanShell", wrap=True, both=True, out=np.array([(0, y, 32) for y in ys]))
    m.lathe([(0, -9), (5.2, -8.6), (6, -7), (6, 1), (4.5, 3.4), (0, 3.6)], "DarkSteel", 24, rot=WALL, pos=(0, 0, 32))
    for k in range(3):
        u, v = np.meshgrid(np.linspace(0, 1, 10), np.linspace(-1, 1, 7))
        r, a = 5 + 19.5 * u, k * PI2 / 3 + v * (0.55 - 0.1 * u) + 0.35 * u
        m.grid(np.stack([r * np.cos(a), 1 + v * (4.6 - 2.2 * u), 32 + r * np.sin(a)], -1), "Aluminium", both=True)
    for s in (-1, 1):
        m.tube(spline([(s * 30, 0, 33), (s * 30.5, 0, 12), (s * 29, 0, 2), (s * 29, 10, 1.2), (s * 29, 16, 1.2)], 6), 1.1, "DarkSteel", 10)
        m.rod((s * 29, 2, 1.2), (s * 29, -16, 1.2), 1.1, "DarkSteel", 10)
        m.rod((s * 28, 0, 32), (s * 32, 0, 32), 1.6, "Rubber", 12)


@prop("box")
def Clipboard(m):
    m.rbox((23, 32, 0.4), 0.12, "Wood", (0, 0, 0.2))
    top(m, -10.5, 10.5, -14.5, 13.2, 0.46, 6)
    m.rbox((11, 2.4, 0.9), 0.3, "Chrome", (0, -14.2, 0.8))
    m.rod((6, 4, 1.0), (9.5, 17, 1.0), 0.4, "BlueCap", 8)


@prop()
def PushBroom(m):
    """Leaning on a wall: the head on the floor 34 cm out, the handle's end against it."""
    m.rbox((60, 6.5, 4.2), 0.8, "Wood", (0, 34, 9.5))
    g = RNG(8)
    for i in range(30):
        for j in range(4):
            x, y, d = -28.5 + 1.96 * i, 31.6 + 1.6 * j, g.uniform(-1.2, 1.2, 2)
            P = np.array([[x - 0.9, y, 7.6], [x + 0.9, y, 7.6], [x + 1.1 + d[0], y + d[1], 0.1], [x - 1.1 + d[0], y + d[1], 0.1]])
            m.add(P, [[0, 1, 2], [0, 2, 3]], np.tile([0, 1.0, 0.2], (4, 1)), np.array([[0, 0], [0.02, 0], [0.02, 0.1], [0, 0.1]]), "Bristle", both=True)
    m.rod((0, 34, 11), (6, 1.8, 150), 1.25, "Plywood", 14)


# ---------------------------------------------------------------------------------------------------- the lot and the walkways
@prop()
def Butts(m):
    """Cigarette ends trodden flat, spread as they are outside a door."""
    g = RNG(21)
    for k in range(22):
        q, a = 46 * g.rand() ** 0.8, g.rand() * PI2
        L, f = g.uniform(0.4, 2.8), g.uniform(0.45, 0.95)
        b = Mesh("b")
        b.lathe([(0, 0), (0.39, 0), (0.39, 2.1)], "Filter", 10, scale=(1, f))
        b.lathe([(0.385, 2.1), (0.37, 2.1 + L)], "PaperWhite", 10, scale=(1, f), C=[0.1, 0.5, 0])
        b.lathe([(0.37, 2.1 + L), (0.25, 2.5 + L), (0, 2.55 + L)], "Ash", 10, scale=(1, f))
        m.merge(b, pos=(q * math.cos(a), q * math.sin(a), 0.39), rot=(g.uniform(0, 360), 88, 0))


def leaves(m, count, r, seed):
    g = RNG(seed)
    for k in range(count):
        L, W = g.uniform(3.5, 8.5), g.uniform(1.5, 3.6)
        u, v = np.meshgrid(np.linspace(0, 1, 8), np.linspace(-1, 1, 5))
        w = W * np.sin(np.pi * np.clip(u, 0.001, 0.999) ** 0.8) ** 0.8 * (0.96 + 0.1 * np.sin(u * 31 + k))
        z = 0.12 + g.uniform(0.0, 1.0) * np.abs(v) * np.sin(np.pi * u) + g.uniform(0, 1.1) * (u - 0.5) ** 2 * 2
        cc = np.stack([0.25 * (np.abs(v) < 0.1), 0.3 + 0 * u, 0 * u], -1)
        q, a = r * g.rand() ** 0.7, g.rand() * PI2
        x, y = q * math.cos(a), q * math.sin(a)
        m.grid(np.stack([(u - 0.5) * L, v * w / 2 + 0.6 * np.sin(u * 3 + k), z], -1), ("LeafBrown", "LeafOchre", "LeafDark")[g.randint(0, 3)], both=True, out=(0, 0, -50), C=cc,
               pos=(x, y, 0.05), rot=(g.uniform(0, 360), g.uniform(-4, 4), g.uniform(-4, 4)))
        if k % 3 == 0:
            m.rod((x, y, 0.15), (x + 2, y + 1, 0.2), 0.07, "LeafDark", 4)


@prop()
def LeavesA(m):
    leaves(m, 46, 85, 31)


@prop()
def LeavesB(m):
    leaves(m, 22, 48, 32)


@prop()
def CupFlat(m):
    """A paper cup a car has driven over, and its lid."""
    ns = Noise3(6)
    u, v = np.meshgrid(np.linspace(0, 1, 40), np.linspace(0, 1, 12))
    a, r = u * PI2, 3.1 + 1.5 * v
    P = np.stack([(v - 0.5) * 13, np.cos(a) * r * 1.25, 0.35 + 0.28 * np.sin(a) + 0.5 * np.abs(ns(np.stack([v * 5, np.cos(a) * 2, 0 * a], -1)) - 0.5) * (np.sin(a) > 0)], -1)
    m.grid(P, "XLabels", uv=np.stack([0.754 + 0.242 * ((u * 2) % 1), 0.496 - 0.24 * v], -1), both=True, out=(0, 0, -5))
    m.lathe([(4.9, 0.2), (5.1, 0.5), (4.6, 0.7), (4.4, 0.4), (1, 0.35), (0, 0.35)], "PlasticWhite", 28, pos=(12, 5, 0), rot=(0, 2, 3))


@prop()
def HoseBib(m):
    """An outside tap on its pipe."""
    m.lathe([(0, 0), (2.6, 0), (2.6, 0.3), (1.2, 0.5)], "Brass", 20, rot=WALL, pos=(0, 0, 45))
    m.rod((0, 0, 45), (0, 7, 45), 1.15, "Brass", 12)
    m.tube(spline([(0, 5.6, 45.2), (0, 8.6, 44.4), (0, 9.8, 41.6), (0, 9.9, 38.5)], 6), 1.15, "Brass", 12)
    m.lathe([(1.2, 38.4), (1.55, 38.4), (1.55, 40.2), (1.2, 40.2)], "Brass", 16, (0, 9.9, 0))
    m.rod((0, 6.4, 45), (0, 6.4, 49.2), 0.5, "Brass", 10)
    t = np.linspace(0, PI2, 30, endpoint=False)
    R = 2.7 + 0.25 * np.cos(6 * t)
    m.tube(np.stack([R * np.cos(t), 6.4 + R * np.sin(t), 0 * t + 49.2], -1), 0.36, "ValveRed", 8, closed=True)
    for a in (0, 1.57):
        c, s = 2.6 * math.cos(a), 2.6 * math.sin(a)
        m.rod((-c, 6.4 - s, 49.2), (c, 6.4 + s, 49.2), 0.3, "ValveRed", 6)


@prop()
def HoseCoil(m):
    """A garden hose thrown down in loops under the tap."""
    g = RNG(7)
    pts = [(0, 10, 38.4), (2, 11, 30), (6, 14, 14), (14, 18, 3)]
    for k in range(50):
        a, r = -0.6 + k * PI2 / 10, 24 + 5 * math.sin(k * 0.9) + g.uniform(-1.5, 1.5)
        pts.append((r * math.cos(a) + 3 * math.sin(k * 0.17), 34 + 0.75 * r * math.sin(a), 1.1 + 0.42 * (k // 10) + 0.9 * (k % 10 in (3, 7)) * (k >= 10)))
    pts += [(30, 52, 1.1), (44, 60, 1.1), (52, 57, 1.1)]
    m.tube(spline(pts, 5), 0.95, "HoseGreen", 10)
    m.rod((52, 57, 1.1), (56, 55.6, 1.1), 1.35, "Brass", 12)


@prop("complex")
def Meters(m):
    """Four electric meters on their cans, a wireway over them and the risers up the wall."""
    for k in range(4):
        x = (k - 1.5) * 30
        m.rbox((24, 10, 42), 0.6, "MeterGrey", (x, 5, 0), sub=2)
        m.rbox((22, 0.6, 14), 0.2, "MeterGrey", (x, 10.2, -13))
        m.lathe([(8.6, 0), (8.9, 0.4), (8.9, 1.4), (8.3, 1.7)], "ChromeOld", 32, rot=WALL, pos=(x, 10, 7))
        m.lathe([(8.2, 0), (8.2, 7.5), (7.6, 9.4), (5.5, 10.3), (0, 10.6)], "ClearPlastic", 32, rot=WALL, pos=(x, 11, 7))
        m.lathe([(7.6, 0), (0, 0)], "Dark", 28, rot=WALL, pos=(x, 11.4, 7))
        m.rod((x, 11.2, 7), (x, 14.4, 7), 6.6, "MeterGrey", 24)
        front(m, x - 4.6, x + 4.6, 2.4, 11.6, 14.5, 3)
        m.rod((x, 5, 20), (x, 5, 34), 2.2, "Galv", 14)
        m.rbox((1.1, 0.5, 2.2), 0.1, "StrawRed", (x + 8, 10.6, -18))
    m.rbox((124, 9, 11), 0.5, "MeterGrey", (0, 4.5, 39), sub=3)
    for x in (-48, -41):
        m.rod((x, 4, 44), (x, 4, 330), 2.3, "Galv", 14)
        for z in (90, 180, 270):
            m.rbox((7, 3.2, 1.8), 0.3, "ChromeOld", (x, 2.2, z))
    m.rod((52, 4, -21), (52, 4, -150), 1.7, "Galv", 12)
    front(m, 64, 92, -14, 0, 0.4, 4)


@prop()
def CableRun(m):
    """Phone and TV cable stapled along a wall for 4 m: it sags between the clips, a splitter, and a loose loop hanging down."""
    x = np.linspace(-200, 200, 81)
    for c, (dz, r, slot) in enumerate(((0, 0.35, "Rubber"), (-1.1, 0.3, "Dark"), (-2.0, 0.26, "PlasticWhite"))):
        sag = -1.8 * np.abs(np.sin(np.pi * (x + 200) / (57.0 + 6 * c))) ** 1.4
        m.tube(np.stack([x, 0 * x + 0.6 + 0.5 * np.abs(np.sin(x / 31 + c)), dz + sag], -1), r, slot, 6)
    for q in np.arange(-200, 201, 57.0):
        m.rbox((1.4, 1.0, 3.4), 0.2, "PlasticWhite", (q, 0.6, -0.8))
    m.rbox((7, 2.4, 4.6), 0.3, "ChromeOld", (62, 1.3, -6))
    for q in (59.6, 62, 64.4):
        m.rod((q, 1.5, -8.2), (q, 1.5, -10.4), 0.45, "Brass", 8)
    m.tube(spline([(59.6, 1.5, -10), (58, 2.5, -30), (52, 3.5, -62), (44, 4.5, -78), (36, 3.8, -66), (35, 2.5, -40), (40, 2.2, -28), (47, 3.4, -44), (44, 4.2, -70), (38, 4, -88)], 8), 0.32, "Rubber", 6)


@prop()
def FireSign(m):
    """The plate over the extinguisher's box."""
    m.rbox((20, 0.3, 20), 0.1, "StrawRed", (0, 0.2, 0))
    front(m, -9.8, 9.8, -9.8, 9.8, 0.4, 2)


@prop("complex")
def MealTray(m):
    """A tray put out on the walkway: two plates, bones and napkins, a cup, a fork."""
    m.rbox((44, 31, 1.2), 0.5, "TrayBrown", (0, 0, 0.6), sub=2)
    for s in (-1, 1):
        m.rbox((44, 1.2, 1.8), 0.5, "TrayBrown", (0, s * 15, 1.6))
        m.rbox((1.2, 31, 1.8), 0.5, "TrayBrown", (s * 21.6, 0, 1.6))
    plate = [(0, 0.3), (6.5, 0.3), (7.5, 0.5), (11.6, 1.9), (12, 2.1), (11.5, 2.3), (7.4, 1.0), (0, 0.8)]
    m.lathe(plate, "Porcelain", 40, (-7.5, 0.5, 1.2))
    m.lathe([(r * 0.7, z * 0.8) for r, z in plate], "Porcelain", 36, (12, -6, 1.2))
    m.lathe([(6.4, 0.95), (4, 1.15), (0, 1.2)], "Sauce", 22, (-9, 0, 1.25), scale=(1, 0.75))
    for k, (x, y) in enumerate(((-10, 2), (-4, -2), (-7, 4))):
        b = Mesh("b")
        path = spline([(-3.5, 0, 0), (-1, 0.5, 0.2), (2, 0.2, 0.1), (3.6, 0.6, 0)], 5)
        b.tube(path, np.interp(np.linspace(0, 1, len(path)), [0, 0.3, 0.8, 1], [0.85, 0.4, 0.5, 0.9]), "Food", 9)
        m.merge(b, pos=(x, y, 2.9), rot=(k * 67, 0, 0))
    m.lathe([(0, 0), (2.8, 0), (3.2, 0.5), (4.0, 8.4), (4.15, 8.6), (3.8, 8.6), (3.0, 1), (0, 0.8)], "Porcelain", 30, (14, 7.5, 1.2))
    m.lathe([(3.4, 4.0), (0, 4.0)], "Coffee", 24, (14, 7.5, 1.2))
    m.tube(spline([(18.0, 7.5, 8), (20.3, 7.5, 7.6), (20.2, 7.5, 4.6), (17.6, 7.5, 3.6)], 6), 0.5, "Porcelain", 8)
    for y, w in ((-13, 0.5), (-11.4, 0.9)):
        m.rbox((17, w, 0.35), 0.15, "Chrome", (-9, y, 1.5))
    n = Mesh("n")
    _crumple(n, 4.6, 77, "PaperWhite", 0.5, 0.9, 20)
    m.merge(n, pos=(4, 10, 1.2))


def shoe(m, mirror, pos, yaw):
    """A worn low work shoe, toe along +X."""
    s = Mesh("s")
    x = np.linspace(-14.2, 14.6, 30)
    u = (x + 14.2) / 28.8
    w = np.interp(u, [0, 0.05, 0.2, 0.42, 0.68, 0.86, 0.96, 1], [0.6, 2.7, 3.35, 3.15, 4.75, 4.2, 2.6, 0.6])
    c = np.interp(u, [0, 0.4, 0.7, 1], [0, 0.35, -0.25, -1.3]) * mirror
    h = np.interp(u, [0, 0.04, 0.12, 0.30, 0.42, 0.62, 0.80, 0.93, 1], [6.2, 8.8, 9.5, 8.6, 9.2, 7.1, 5.4, 4.4, 2.6])
    toe = 1.5 * smooth(0.75, 1.0, u)
    a = np.linspace(0, PI2, 26, endpoint=False)
    ca, sa = np.cos(a), np.sin(a)
    edge = np.concatenate([np.stack([x, c + w + 0.35], -1), np.stack([x, c - w - 0.35], -1)[::-1]])
    lift = np.concatenate([toe, toe[::-1]])
    s.loft([np.concatenate([edge, (z + lift)[:, None]], -1) for z in (0.0, 0.4, 2.5, 2.65)], "Rubber", cap0=True, cap1=True)
    rings = []
    for k in range(len(x)):
        rise = np.clip(np.abs(sa) ** 0.8 * np.sign(sa), 0, 1)
        y = c[k] + w[k] * np.sign(ca) * np.abs(ca) ** 0.75 * (1 - 0.30 * np.clip(sa, 0, 1))
        rings.append(np.stack([np.full_like(a, x[k]), y, 2.4 + toe[k] + rise * (h[k] - 2.4)], -1))
    P = np.array(rings)
    P[..., 2] += 0.22 * np.sin(x * 2.3)[:, None] * np.exp(-((u - 0.62) / 0.12) ** 2)[:, None] * np.clip(sa, 0, 1)
    s.grid(P, "ShoeLeather", wrap=True, out=np.stack([x, c, 0 * x + 3.5], -1))
    t = np.linspace(0, PI2, 28, endpoint=False)
    col = np.stack([-6.4 + 6.0 * np.cos(t), 0.2 * mirror + 2.5 * np.sin(t), 9.2 + 0.9 * np.cos(t) ** 2], -1)
    s.tube(col, 0.55, "ShoeLeather", 8, closed=True)
    s.add(np.concatenate([col + [0, 0, 0.12], [[-6.4, 0, 9.3]]]), [[k, (k + 1) % 28, 28] for k in range(28)], np.tile([0, 0, 1.0], (29, 1)), np.zeros((29, 2)), "Rubber")
    for k in range(4):
        xx = 1.2 + 1.7 * k
        zz = np.interp(xx, x, h) + 0.25
        s.tube(spline([(xx, -2.1, zz - 0.8), (xx + 0.5, 0, zz + 0.15), (xx, 2.1, zz - 0.8)], 5), 0.23, "BrownCord", 6)
    s.tube(spline([(1.2, 1.4, 9.4), (0.5, 4.5, 7.0), (2.5, 6.0, 2.0), (5.5, 6.5, 0.4), (8, 8, 0.3)], 5), 0.18, "BrownCord", 5)
    m.merge(s, pos=pos, rot=(yaw, 0, 0))


@prop("box")
def ShoesPair(m):
    shoe(m, 1, (0, -6.2, 0), 4)
    shoe(m, -1, (-4, 7.5, 0), -13)


@prop("complex")
def ButtCan(m):
    """A coffee tin of sand that serves as the ashtray."""
    m.lathe([(0, 0), (7.4, 0), (7.6, 0.4), (7.4, 0.8), (7.4, 4.5), (7.2, 4.8), (7.4, 5.1), (7.4, 11.4), (7.2, 11.7), (7.4, 12.0), (7.4, 15.8), (7.75, 16.1), (7.6, 16.4), (7.2, 16.2), (7.1, 13)], "Enamel", 40)
    t = np.linspace(0, PI2, 40)
    m.grid(np.stack([np.stack([7.46 * np.cos(t), 7.46 * np.sin(t), 0 * t + z], -1) for z in (11.2, 5.3)]), "XLabels", uv=np.stack(np.meshgrid(np.linspace(0.498, 0.256, 40), [0.505, 0.745]), -1), out=(0, 0, 8))
    m.lathe([(7.15, 13.0), (5, 13.5), (2, 13.2), (0, 13.4)], "Ash", 30)
    g = RNG(44)
    for k in range(14):
        a, q = g.rand() * PI2, 5.6 * g.rand() ** 0.5
        p = np.array([q * math.cos(a), q * math.sin(a), 13.2])
        d = norm(np.array([g.uniform(-1, 1), g.uniform(-1, 1), g.uniform(0.2, 1.4)]))
        m.rod(p, p + d * g.uniform(1.6, 2.4), 0.39, "Filter" if k % 4 else "PaperWhite", 9)


# ---------------------------------------------------------------------------------------------------- room 205
@prop("box")
def Suitcase(m):
    """A scuffed hard-shell trolley case, standing, 44 x 26 x 64."""
    def ribs(P):
        Q = P.copy()
        on = (np.abs(P[:, 1]) > 11.0) & (np.abs(P[:, 0]) < 19) & (P[:, 2] > 9) & (P[:, 2] < 63)
        Q[:, 1] += np.sign(P[:, 1]) * 0.45 * on * np.cos(P[:, 0] * PI2 / 5.4)
        return Q
    m.rbox((44, 25, 60), 4.5, "CaseShell", (0, 0, 35), seg=6, sub=26, fn=ribs)
    loop = np.array([(-22.2, 33), (-22.2, 60.6), (-18, 65.1), (18, 65.1), (22.2, 60.6), (22.2, 9.5), (18, 4.9), (-18, 4.9), (-22.2, 9.5)])
    for s in (-1, 1):
        m.tube(np.stack([loop[:, 0], 0 * loop[:, 0] + s * 1.1, loop[:, 1]], -1), 0.45, "Rubber", 6, closed=True)
        for y in (-9, 9):
            m.lathe([(0, 0), (1.9, 0), (2.4, 0.5), (2.4, 1.9), (1.9, 2.4), (0, 2.4)], "Rubber", 18, rot=WALL, pos=(s * 17, y - 1.2, 2.4))
            m.rbox((3.2, 4.4, 3.4), 0.8, "Dark", (s * 17, y, 4.4))
    m.tube(spline([(-7, 2, 65), (-6, 2, 67.6), (6, 2, 67.6), (7, 2, 65)], 6), 0.9, "Rubber", 8)
    m.rbox((17, 2.6, 1.6), 0.6, "Dark", (0, -10, 65.4))
    m.tube([(-6, -10, 66), (-5, -10.3, 60), (-3, -13.6, 52), (-2, -13.8, 46)], 0.15, "BrownCord", 4)
    m.quad([(-4.5, -13.9, 37), (1.5, -13.9, 38), (1, -13.9, 48), (-5, -13.9, 47)], "PaperWhite", normal=(0, -1, 0))


@prop("box")
def IceBucket(m):
    m.lathe([(0, 0), (8.2, 0), (8.6, 0.5), (10.2, 17.5), (10.7, 18), (10.4, 18.6), (9.8, 18.2), (8.0, 2), (0, 1.6)], "IceBrown", 40)
    ns = Noise3(4)
    u, v = np.meshgrid(np.linspace(0, PI2, 60, endpoint=False), np.linspace(0, 1, 9))
    r = 9.7 + 1.5 * np.sin(v * 2.6) + 0.8 * v * (ns(np.stack([np.cos(u) * 3, np.sin(u) * 3, v * 2], -1)) - 0.5) * 2
    m.grid(np.stack([r * np.cos(u), r * np.sin(u), 18.4 + 1.4 * np.sin(v * 3.6) - 3.6 * v ** 2], -1), "ClearPlastic", wrap=True, both=True, out=(0, 0, 14))


@prop()
def ChargerPhone(m):
    """A phone face up on its charging cable; the cable runs off to -X."""
    m.rbox((7.2, 14.8, 0.8), 0.35, "Dark", (0, 0, 0.45))
    top(m, -3.3, 3.3, -7.0, 7.0, 0.87, 12)
    m.tube(spline([(0, 7.4, 0.45), (0, 10, 0.4), (-6, 17, 0.35), (-18, 15, 0.35), (-22, 4, 0.35), (-32, -2, 0.35), (-44, 6, 0.35), (-58, 8, 0.35)], 8), 0.19, "PlasticWhite", 6)
    m.rbox((0.9, 1.6, 0.6), 0.2, "PlasticWhite", (0, 8.0, 0.45))


@prop("box")
def RoomKeys(m):
    """The room key on its plastic diamond."""
    m.add(np.array([(5.4, 0, 0.35), (0, 2.6, 0.35), (-5.4, 0, 0.35), (0, -2.6, 0.35)]), [[0, 1, 2], [0, 2, 3]], np.tile([0, 0, 1.0], (4, 1)),
          np.array([(0.746, 0.625), (0.625, 0.746), (0.504, 0.625), (0.625, 0.504)]), "XLabels", both=True)
    t = np.linspace(0, PI2, 20, endpoint=False)
    m.tube(np.stack([-6.4 + 1.5 * np.cos(t), 1.5 * np.sin(t), 0 * t + 0.4], -1), 0.1, "Chrome", 6, closed=True)
    for j0, yaw in enumerate((150, 205)):
        k = Mesh("k")
        k.rbox((2.4, 2.3, 0.22), 0.08, "Brass", (2.0, 0, 0))
        k.rbox((3.2, 0.8, 0.2), 0.05, "Brass", (4.6, 0, 0))
        for j in range(4):
            k.rbox((0.4, 0.35, 0.2), 0.03, "Brass", (3.6 + 0.7 * j, 0.5, 0))
        m.merge(k, pos=(-7.4, 0, 0.2 + 0.24 * j0), rot=(yaw, 0, 0))


@prop("box")
def NoodleBox(m):
    """A folded takeaway carton with chopsticks in it."""
    ring = lambda r, z: [(-r * 1.15, -r, z), (r * 1.15, -r, z), (r * 1.15, r, z), (-r * 1.15, r, z)]
    A, B = ring(3.6, 0), ring(5.0, 9.5)
    for k, n in enumerate(((0, -1, 0), (1, 0, 0), (0, 1, 0), (-1, 0, 0))):
        j = (k + 1) % 4
        a, b, c, d = cell(8)          # lower right, lower left, upper left, upper right for a reader outside
        if k % 2 == 0:                # going round anticlockwise seen from above, the next corner is on the reader's right
            m.quad([A[k], A[j], B[j], B[k]], "XLabels", uv=(b, a, d, c), normal=n, both=True)
        else:
            m.quad([A[k], A[j], B[j], B[k]], "PaperWhite", normal=n, both=True)
    m.quad(A, "PaperWhite", normal=(0, 0, -1))
    m.quad(ring(4.6, 7.2), "Food", normal=(0, 0, 1))
    for k, n in enumerate(((0, 1), (0, -1), (1, 0), (-1, 0))):
        c = np.array([n[0] * 5.75, n[1] * 5.0, 9.5])
        e = np.array([-n[1], n[0], 0]) * (5.6 if n[1] else 5.0)
        o = np.array([n[0] * 4.2, n[1] * 4.2, 2.6 - 1.6 * (k % 3)])
        m.quad([c - e, c + e, c + 0.8 * e + o, c - 0.8 * e + o], "PaperWhite", both=True)
    m.rod((1, 0.5, 5), (9.5, 7.5, 20.5), 0.3, "Plywood", 8)
    m.rod((0, 0.5, 5), (6.5, 9.5, 20.5), 0.3, "Plywood", 8)


@prop("box")
def Toothbrush(m):
    """A glass with a toothbrush, and a half-used tube of paste beside it."""
    m.lathe([(0, 0), (2.9, 0), (3.1, 0.4), (3.5, 9.5), (3.3, 9.5), (2.9, 0.9), (0, 0.8)], "ClearPlastic", 28)
    m.tube(spline([(-2.2, 0, 1), (-0.5, 0.3, 8), (2.0, 0.5, 14), (3.0, 0.6, 17.4)], 5), 0.42, "BlueCap", 8)
    m.rbox((1.0, 1.1, 2.4), 0.2, "PlasticWhite", (0.6, 0, 0), pos=(3.2, 0.6, 16.6), rot=(0, 20, 0))
    q = np.linspace(0, 1, 18)
    u, v = np.meshgrid(q, np.linspace(0, PI2, 22), indexing="ij")
    flat = 1.7 * (1 - u) ** 0.6 + 0.12
    P = np.stack([7 + u * 12.5, 1 - np.cos(v) * (1.5 + 1.0 * u), 0.2 + flat * (1 + np.sin(v))], -1)
    m.grid(P, "XLabels", uv=np.stack([0.254 + 0.242 * u, 0.996 - 0.242 * ((v / math.pi) % 1)], -1), out=np.stack([7 + q * 12.5, 0 * q + 1.0, 0.2 + 1.7 * (1 - q) ** 0.6 + 0.12], -1))
    m.rod((4.9, 1, 1.9), (7.0, 1, 1.9), 1.1, "PlasticWhite", 14)


@prop("box")
def SoapPump(m):
    m.lathe([(0, 0), (3.2, 0), (3.5, 0.5), (3.5, 11), (2.6, 12.6), (1.4, 13), (1.4, 14.2), (0, 14.2)], "SoapGreen", 28, scale=(1, 0.72))
    m.rod((0, 0, 14.2), (0, 0, 17.4), 0.45, "PlasticWhite", 8)
    m.rbox((1.8, 5.2, 1.1), 0.4, "PlasticWhite", (0, 1.4, 17.6))
    t = np.linspace(0.75, math.pi - 0.75, 16)
    m.grid(np.stack([np.stack([3.54 * np.cos(t), 2.56 * np.sin(t), 0 * t + z], -1) for z in (9.8, 2.2)]), "XLabels", uv=np.stack(np.meshgrid(np.linspace(0.996, 0.754, 16), [0.754, 0.996]), -1), out=(0, 0, 6))


@prop("box")
def PillBottle(m):
    m.lathe([(0, 0), (1.7, 0), (1.75, 0.1), (1.75, 6.0), (1.4, 6.3), (0, 6.3)], "PillOrange", 24)
    m.lathe([(1.95, 6.0), (2.0, 6.1), (2.0, 7.6), (1.9, 7.7), (0, 7.7)], "PlasticWhite", 24, sharp=40)
    t = np.linspace(0.3, 5.2, 24)
    m.grid(np.stack([np.stack([1.78 * np.cos(t), 1.78 * np.sin(t), 0 * t + z], -1) for z in (5.4, 0.9)]), "XLabels", uv=np.stack(np.meshgrid(np.linspace(0.746, 0.504, 24), [0.754, 0.996]), -1), out=(0, 0, 3))


@prop()
def ShirtPale(m):
    """A checked shirt thrown down flat."""
    def cut(X, Y):
        body = (np.abs(X) < 26) & (np.abs(Y) < 36)
        sleeves = (np.abs(X) < 46) & (Y > 14) & (Y < 33)
        return (body | sleeves) & (np.hypot(X, Y - 38) > 9)
    _heap(m, "ShirtPlaid", 1.9, 44, 50, cut, 0.74, 0.70, 9, 91, 0.14, lambda P, ns: 0 * P[..., 0] + 0.1, (9, 13))


@prop()
def Moths(m):
    """Nine moths round a lamp: two wings each; vertex colour carries each one's phase, M_X_Moth flies them."""
    g = RNG(2)
    for k in range(9):
        c = g.rand(3)
        for s in (-1, 1):
            P = np.array([(-0.5, 0, 0), (0.9, 0, 0), (0.7, s * 1.5, 0), (-0.8, s * 1.3, 0)]) + [0, 0, 0.02 * k]
            m.add(P, [[0, 1, 2], [0, 2, 3]], np.tile([0, 0, 1.0], (4, 1)), np.array([(0, 0.5), (0, 0.5), (1, 0.5), (1, 0.5)]), "Moth", np.tile(c, (4, 1)))


# ---------------------------------------------------------------------------------------------------- print (invented names only)
def labels():
    import cv2
    from PIL import Image, ImageDraw, ImageFont
    K = 512
    im = Image.new("RGB", (4 * K, 4 * K), (190, 186, 172))
    d = ImageDraw.Draw(im)

    def T(k, x, y, s, size, fill, f="arialbd.ttf", anchor="mm"):
        d.text(((k % 4) * K + x, (k // 4) * K + y), s, font=ImageFont.truetype(f, size), fill=fill, anchor=anchor)

    def B(k, x0, y0, x1, y1, fill, **kw):
        d.rectangle([(k % 4) * K + x0, (k // 4) * K + y0, (k % 4) * K + x1, (k // 4) * K + y1], fill=fill, **kw)

    W, I, GOLD, UI = (222, 216, 200), (28, 28, 28), (190, 150, 60), "segoeui.ttf"
    # 0 ammunition carton top, 1 its side
    B(0, 0, 0, 511, 511, (34, 52, 46)); B(0, 0, 330, 511, 400, GOLD); T(0, 256, 120, "PRAIRIE", 104, W); T(0, 256, 215, "RANGE & TARGET", 50, GOLD)
    T(0, 256, 366, "9 mm LUGER  115 GR FMJ", 38, I); T(0, 256, 452, "50 CARTRIDGES", 44, W)
    B(1, 0, 0, 511, 511, (34, 52, 46)); B(1, 0, 0, 120, 511, GOLD); T(1, 315, 170, "PRAIRIE", 92, W); T(1, 315, 290, "9 mm", 110, GOLD); T(1, 315, 410, "115 GR FMJ", 54, W)
    # 2 the fire box's plate, 3 electric meter, 4 its warning
    B(2, 0, 0, 511, 511, (160, 26, 22)); T(2, 256, 140, "FIRE", 150, W); T(2, 256, 270, "EXTINGUISHER", 64, W); d.polygon([(2 * K + 196, 340), (2 * K + 316, 340), (2 * K + 256, 450)], fill=W)
    B(3, 0, 0, 511, 511, (206, 204, 196)); B(3, 70, 120, 440, 210, (30, 32, 30))
    for j, c in enumerate("40618"):
        B(3, 82 + 72 * j, 128, 146 + 72 * j, 202, (20, 20, 20), outline=(90, 90, 90)); T(3, 114 + 72 * j, 166, c, 62, (225, 225, 215))
    T(3, 256, 70, "KILOWATTHOURS", 38, I); T(3, 256, 262, "CL200  240V  3W  TYPE R7", 26, I, "arial.ttf"); T(3, 256, 300, "60Hz  TA 30   Kh 7.2", 26, I, "arial.ttf")
    for x in range(120, 400, 6):
        B(3, x, 350, x + (2 if x % 12 else 4), 420, I)
    T(3, 256, 450, "84 771 203", 30, I)
    B(4, 0, 0, 511, 511, (206, 160, 24)); B(4, 0, 0, 511, 150, I); T(4, 256, 76, "WARNING", 100, (206, 160, 24)); T(4, 256, 240, "ELECTRICAL", 74, I); T(4, 256, 320, "EQUIPMENT", 74, I)
    T(4, 256, 430, "AUTHORIZED PERSONNEL ONLY", 32, I)
    # 5 a used target, its print full of holes
    B(5, 0, 0, 511, 511, (212, 206, 190))
    d.ellipse([K + 176, K + 30, K + 336, K + 210], fill=(30, 30, 32)); d.rounded_rectangle([K + 70, K + 190, K + 442, K + 511], 90, fill=(30, 30, 32))
    g = np.random.RandomState(3)
    for r in (60, 120, 180):
        d.ellipse([K + 256 - r, K + 350 - r, K + 256 + r, K + 350 + r], outline=(190, 186, 172), width=3)
    for _ in range(46):
        x, y = K + np.clip(256 + g.normal(0, 60), 12, 500), K + np.clip(340 + g.normal(0, 66), 12, 500)
        d.ellipse([x - 9, y - 9, x + 9, y + 9], fill=(120, 112, 96)); d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=(4, 4, 4))
    # 6 the clipboard's lane log
    B(6, 0, 0, 511, 511, (214, 210, 196)); T(6, 256, 34, "RANGE LOG - LANES 1-6", 34, I)
    rows = (("Date", "Name", "Lane", "Rds"), ("12/01", "R. Oakes", "2", "100"), ("12/01", "T. Vance", "5", "50"), ("12/02", "M. Ruiz", "1", "150"), ("12/02", "J. Pell", "3", "50"),
            ("12/03", "R. Oakes", "2", "200"), ("12/04", "D. Kim", "4", "100"), ("12/04", "A. Brandt", "6", "50"), ("12/05", "M. Ruiz", "1", "100"))
    for r, row in enumerate(rows):
        y = 84 + 46 * r
        B(6, 14, y + 22, 498, y + 23, (120, 120, 120))
        for x, s in zip((24, 130, 340, 420), row):
            T(6, x, y, s, 26, I if r == 0 else (30, 40, 110), "arialbd.ttf" if r == 0 else "segoesc.ttf", "lm")
    # 7 paper cup, 8 takeaway carton, 9 coffee tin, 10 key tag
    B(7, 0, 0, 511, 511, (206, 200, 186)); B(7, 0, 330, 511, 430, (30, 96, 92)); T(7, 256, 150, "GAS-N-GO", 92, (30, 96, 92)); T(7, 256, 240, "FRESH COFFEE", 46, (140, 60, 26)); T(7, 256, 380, "CAUTION  HOT", 48, W)
    B(8, 0, 0, 511, 511, (218, 212, 196)); B(8, 60, 90, 450, 102, (170, 30, 24)); T(8, 256, 200, "GOLDEN", 96, (170, 30, 24)); T(8, 256, 300, "WOK", 130, (170, 30, 24)); T(8, 256, 410, "THANK YOU", 48, (170, 30, 24))
    B(9, 0, 0, 511, 511, (176, 60, 24)); T(9, 256, 170, "DESERT SUN", 76, W); T(9, 256, 270, "COFFEE", 110, W); T(9, 256, 380, "GROUND  33 OZ", 46, (230, 190, 90))
    B(10, 0, 0, 511, 511, (14, 78, 74)); T(10, 256, 180, "BLUEBIRD", 58, W); T(10, 256, 270, "205", 130, W); T(10, 256, 350, "MOTOR INN", 40, W)
    # 12 phone lock screen, 13 toothpaste, 14 pills, 15 hand soap
    B(12, 0, 0, 511, 511, (10, 12, 18)); T(12, 256, 170, "2:14", 150, (200, 205, 215), UI); T(12, 256, 280, "Saturday, December 5", 34, (170, 175, 185), UI); B(12, 40, 350, 470, 450, (34, 38, 48))
    T(12, 60, 378, "Missed call (3)", 34, (220, 220, 225), UI, "lm"); T(12, 60, 420, "Unknown", 28, (160, 165, 175), UI, "lm")
    B(13, 0, 0, 511, 511, (224, 226, 224)); B(13, 0, 300, 511, 511, (20, 84, 160)); T(13, 250, 170, "FrostMint", 100, (20, 84, 160)); T(13, 250, 400, "FLUORIDE TOOTHPASTE", 40, W)
    B(14, 0, 0, 511, 511, (220, 220, 214)); T(14, 256, 60, "CITY DRUG", 62, (30, 60, 110)); T(14, 256, 140, "Rx 7714-02", 44, I)
    for j, s in enumerate(("TAKE 1 TABLET BY", "MOUTH EVERY 6 HOURS", "AS NEEDED", "QTY 30   REFILLS 0")):
        T(14, 256, 230 + 62 * j, s, 38, I)
    B(15, 0, 0, 511, 511, (206, 222, 190)); T(15, 256, 160, "SPRING", 96, (40, 100, 50)); T(15, 256, 270, "HAND SOAP", 64, (40, 100, 50)); T(15, 256, 400, "7.5 FL OZ", 46, (40, 100, 50))
    a = np.asarray(im, np.float32) / 255
    n = cv2.resize(np.random.RandomState(1).rand(64, 64).astype(np.float32), (4 * K, 4 * K), interpolation=cv2.INTER_CUBIC)
    os.makedirs(OUT + "/tex", exist_ok=True)
    Image.fromarray((np.clip(a * (0.92 + 0.14 * n)[..., None], 0, 1) * 255).astype(np.uint8)).save(OUT + "/tex/T_X_Labels_D.png")
    # A flannel check, 25 cm across: threads of three colours crossing, so the colours mix where they cross.
    u = (np.arange(1024) + 0.5) / 1024
    band = np.full((1024, 3), (0.26, 0.23, 0.18))
    for c, w, col in ((0.25, 0.16, (0.16, 0.022, 0.018)), (0.25, 0.012, (0.40, 0.34, 0.24)), (0.72, 0.15, (0.018, 0.026, 0.05)), (0.50, 0.012, (0.04, 0.06, 0.12)), (0.94, 0.012, (0.30, 0.05, 0.04))):
        band[np.abs(u - c) < w] = col
    tw = ((np.add.outer(np.arange(1024), np.arange(1024)) // 2) % 2)[..., None]
    plaid = np.where(tw, band[None], band[:, None]) * (0.85 + 0.3 * np.random.RandomState(5).rand(1024, 1024, 1))
    Image.fromarray((np.clip(plaid, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(OUT + "/tex/T_X_Plaid_D.png")


if __name__ == "__main__":
    os.makedirs(OUT + "/mesh", exist_ok=True)
    want, info, ip = sys.argv[1:], {}, OUT + "/mesh/meshes.json"
    if os.path.exists(ip):
        info = json.load(open(ip))
    labels()
    for n, (fn, col, kw) in BUILD.items():
        if want and n not in want:
            continue
        m = Mesh("SM_X_" + n, col, **kw)
        fn(m)
        tris = base.write_glb(m, f"{OUT}/mesh/{m.name}.glb")
        P = np.concatenate([q[1] for q in m.data()])
        info[m.name] = dict(collision=col, tris=tris, slots=[q[0] for q in m.data()])
        print("%-14s %6d %s %s %s" % (n, tris, P.min(0).round(1), P.max(0).round(1), info[m.name]["slots"]))
    json.dump(info, open(ip, "w"), indent=1)
