# LIVE FEED - the navy wagon's parts of lf_props_round4.py: plate and holder (E3-11), belts, screen and clutter (E3-22).
# Car frame = SM_vehCar_vehicle02: nose to +X, driver at -Y; heights measured on the mesh (seat tops z 75, tunnel 67, dash 118).
import math

import numpy as np

from lf_props_interior import Mesh, norm, rrect, smooth
from lf_props_round4 import prop


def strap(m, path, side, w=4.7, col=(.020, .020, .022), slot="Strap"):
    """A webbing strip along a path, its width along `side` (per point or one vector), edges a touch lighter from wear."""
    path = np.asarray(path, float)
    t = np.linspace(0, 1, len(path))
    tt = np.linspace(0, 1, len(path) * 8)
    P = np.stack([np.interp(tt, t, path[:, i]) for i in range(3)], -1)
    k = np.ones(9) / 9
    P[4:-4] = np.stack([np.convolve(P[:, i], k, "valid") for i in range(3)], -1)
    s = np.broadcast_to(np.asarray(side, float), path.shape)
    S = norm(np.stack([np.interp(tt, t, s[:, i]) for i in range(3)], -1))
    T = norm(np.gradient(P, axis=0))
    S = norm(S - T * (S * T).sum(1, keepdims=True))
    q = np.linspace(-.5, .5, 7)
    G = P[:, None] + S[:, None] * (q * w)[None, :, None]
    C = np.zeros(G.shape) + np.array(col)
    C *= (1 + .9 * (np.abs(q) > .4))[None, :, None]
    m.grid(G, slot, both=True, C=C)


def sheet(m, c, yaw, w, d, col, seed, lift=1.0, slot="Paper"):
    """A loose sheet of paper lying at c, its corners lifting."""
    r = np.random.default_rng(seed)
    a, b = np.meshgrid(np.linspace(-.5, .5, 11), np.linspace(-.5, .5, 13))
    z = lift * (np.abs(a * 2) ** 3 * r.uniform(.1, .9) + np.abs(b * 2) ** 3 * r.uniform(.1, 1)) + .25 * np.sin(a * 7 + seed) * np.cos(b * 5 + seed) + .3
    ca, sa = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    X, Y = a * w, b * d
    P = np.stack([c[0] + X * ca - Y * sa, c[1] + X * sa + Y * ca, c[2] + z], -1)
    C = np.zeros(P.shape) + np.array(col)
    rows = (np.abs((b * 13) % 1 - .5) < .22) & (np.abs(a) < .38) & (np.abs(b) < .42)                     # print, as grey lines
    C[rows] *= .55
    m.grid(P, slot, both=True, C=C)


@prop
def CarPlate():
    """A 12 x 6 inch plate in a black dealer frame with a bent bracket; origin at the plate's middle, facing +X."""
    m = Mesh("SM_R4_Plate")
    y, z = np.meshgrid(np.linspace(-15.2, 15.2, 13), np.linspace(-7.6, 7.6, 7))
    bend = .55 * smooth(6, 15, y) * smooth(2, -7.6, z) + .12 * np.sin(y / 4)                               # one corner pushed in
    # (+Y is on the left of someone looking at the nose, so U runs from +Y to -Y)
    m.grid(np.stack([1.0 - bend, y, z], -1), "Plate", uv=np.stack([.5 - y / 30.4, (.5 - z / 15.2) * .462], -1), out=(-90, 0, 0), C=[0, 0, 0])
    for a, b, c, d in ((0, 7.9, 33.0, 1.5), (0, -7.9, 33.0, 2.1), (15.9, 0, 1.3, 16.5), (-15.9, 0, 1.3, 16.5)):
        m.rbox((2.0, c, d), .35, "Holder", (.75, a, b), C0=None)
    m.rbox((1.0, 31, 15.5), .3, "Holder", (-.25, 0, 0))
    for a in (-9.5, 9.5):
        for b in (6.2,):
            m.lathe([(0, 0), (.75, 0), (.75, .18), (.45, .42), (0, .46)], "Bolt", n=12)
            p = m.parts[-1]
            k = [q for q in m.parts if q[5] == "Bolt"]
            for q in k[-3:]:
                if np.abs(q[0][:, 2]).max() < .6 and not getattr(q, "done", False) and np.abs(q[0][:, 0]).max() < .9:
                    X = q[0].copy()
                    q[0][:] = np.stack([X[:, 2] + 1.0, X[:, 0] + a, X[:, 1] + b], -1)
                    N = q[1].copy()
                    q[1][:] = np.stack([N[:, 2], N[:, 0], N[:, 1]], -1)
    for P, N, UV, C, F, s in m.parts:
        C[:] = {"Holder": (.016, .016, .017), "Bolt": (.30, .27, .22), "Plate": (0, 0, 0)}[s]
    return m


def nose_x(y, z):
    """The wagon's nose behind its grille (measured on the mesh): how far forward it reaches at (y, z)."""
    return 235.1 - .0052 * y * y - .44 * (z - 67.0) + .0032 * np.abs(y) * (z - 67.0)


@prop
def CarGrille():
    """A grille over the wagon's own crude one: rounded surround, even upright bars on a deep black panel, a plain oval badge."""
    m = Mesh("SM_R4_CarGrille")
    half = np.array([(0, 66.4), (12, 66.6), (21, 67.4), (30, 69.6), (37, 72.6), (41.5, 77.6), (43.6, 82.6), (42.6, 86.4), (39.6, 88.8), (30, 89.5), (15, 89.7), (0, 89.8)], float)
    ring = np.concatenate([half, (half * (-1, 1))[::-1][1:-1]])
    pts = np.concatenate([ring] * 3)
    for _ in range(3):                                                                                     # corner cutting: smooth, same outline
        n = np.roll(pts, -1, 0)
        pts = np.stack([pts * .75 + n * .25, pts * .25 + n * .75], 1).reshape(-1, 2)
    e = pts[len(pts) // 3: 2 * len(pts) // 3 + 1]
    e[-1] = e[0]
    c = np.array([0, 78.5])
    q = np.linspace(0, 1, 13)
    # surround: a rolled strip 2.3 cm wide whose middle stands 1.5 cm proud
    Nn = norm(np.stack([np.gradient(e[:, 1]), -np.gradient(e[:, 0])], -1))
    Nn *= np.sign(((e - c) * Nn).sum(1, keepdims=True).mean() or 1)
    YZ = e[:, None] + Nn[:, None] * ((q - .62) * 2.3)[None, :, None]
    X = nose_x(YZ[..., 0], YZ[..., 1]) + .3 + 1.5 * np.sin(q * np.pi)[None] ** .6
    m.grid(np.concatenate([X[..., None], YZ], -1), "Chrome", both=True)
    # panel behind the bars
    w = np.linspace(0, 1, 9)
    YZ = c + (e - c)[:, None] * w[None, :, None]
    m.grid(np.concatenate([(nose_x(YZ[..., 0], YZ[..., 1]) + .25)[..., None], YZ], -1), "Panel", both=True)
    top = lambda y: np.interp(abs(y), half[::-1][:4][:, 0], half[::-1][:4][:, 1])
    bot = lambda y: np.interp(abs(y), half[:7][:, 0], half[:7][:, 1])
    for y in np.arange(-39, 39.1, 3.0):
        z = np.linspace(bot(y) + .2, top(y) - .2, 12)
        a = np.linspace(0, 1, 9)
        Y = y + (a - .5) * .75
        YY, ZZ = np.meshgrid(Y, z)
        X = nose_x(YY, ZZ) + .2 + 1.15 * np.sin(a * np.pi)[None] ** .45
        m.grid(np.stack([X, YY, ZZ], -1), "Chrome", both=True)
    # badge: a dark oval in a bright rim
    t = np.linspace(0, 2 * np.pi, 49)
    for r0, r1, lift, slot in ((0, .84, 1.9, "Panel"), (.80, 1.0, 2.2, "Chrome")):
        a = np.linspace(r0, r1, 9)
        A, TT = np.meshgrid(a, t)
        Y, Z = 6.2 * A * np.cos(TT), 78.2 + 3.7 * A * np.sin(TT)
        dome = .35 * (1 - A ** 2) if slot == "Panel" else .5 * np.sin((A - r0) / (r1 - r0) * np.pi) ** .7 - .5 * (A > .985)
        m.grid(np.stack([nose_x(0 * Y, 0 * Z + 78.2) - .44 * (Z - 78.2) + lift + dome, Y, Z], -1), slot, both=True)
    for P, N, UV, C, F, s in m.parts:
        C[:] = {"Chrome": (.55, .55, .55), "Panel": (.010, .010, .011)}[s]
    return m


@prop
def CarInside():
    m = Mesh("SM_R4_CarInside")
    blk, red = (.018, .018, .020), (.16, .016, .012)
    for s in (-1, 1):                                                                                      # front belts: hanging off the pillar, one caught on the seat
        out = np.array([0, s * 1.0, 0])
        strap(m, [(-33, s * 68, 137), (-31, s * 66.5, 120), (-29, s * 65.5, 98), (-30, s * 66, 76), (-33, s * 67, 54)], (1, 0, 0))
        strap(m, [(-32.4, s * 67.2, 136), (-25, s * 64, 116), (-20.5, s * 62.5, 104), (-24, s * 64, 84), (-31, s * 66, 60)], (.94, 0, .34) if s > 0 else (1, 0, 0))
        m.rbox((6.4, 1.2, 6.0), .4, "Strap", (-32.6, s * 68.2, 137.5))                                     # the loop on the pillar
        m.rbox((4.6, .5, 6.5), .2, "Bolt", (-21, s * 62.6, 102))                                           # tongue
        m.rbox((4.2, 2.6, 11), .6, "Strap", (4, s * 14.5, 78))                                             # buckle by the tunnel
        m.rbox((2.0, 2.7, 2.4), .3, "Red", (4, s * 14.5, 83.2))
    for s in (-1, 0, 1):                                                                                   # rear belts over the bench
        strap(m, [(-106, s * 44 + 6, 112), (-100, s * 43 + 4, 100), (-95.5, s * 42, 86), (-84, s * 40, 77.8), (-70, s * 37, 79)], (0, 1, 0))
    # centre screen, vents and knobs on the dash face; a phone on a vent clip
    m.rbox((2.4, 22.5, 13.0), .7, "Strap", (70.5, 0, 106.5))
    m.quad([(69.2, 10.2, 100.9), (69.2, -10.2, 100.9), (69.2, -10.2, 112.2), (69.2, 10.2, 112.2)], "Gloss", normal=(-1, 0, 0))
    for y in (-8, 0, 8):
        m.rbox((2.2, 3.4, 3.4), .8, "Strap", (69.4, y, 94.5))
    m.rbox((1.0, 7.3, 14.6), .45, "Gloss", (66.0, -17.5, 110))
    # tunnel: paper cup with a lid, a second crushed one, coins, a charger lead
    cup = [(3.1, 0), (3.2, .2), (4.2, 11.6), (4.5, 11.8), (4.5, 12.4), (4.1, 12.6), (4.0, 13.1), (0, 13.1)]
    m.lathe(cup, "Paper", n=28, centre=(22, 5, 66))
    m.tube([(22.8, 5.2, 79), (23.6, 5.6, 87), (25.6, 6.8, 90.6), (28, 8, 91.6)], .32, "Red", n=8)
    m.tube([(62, -3, 82), (56, -1, 69.5), (48, 4, 68), (40, -4, 68), (33, -7, 68.4), (40, -13, 77), (64, -17.5, 103)], .18, "Paper", n=6)
    r = np.random.default_rng(22)
    for i in range(7):
        a, b = r.uniform(34, 46), r.uniform(1, 8)
        m.lathe([(0, 0), (1.05, 0), (1.05, .17), (0, .17)], "Bolt", n=12, centre=(a, b, 67.3 + i * .02))
    # passenger seat: a folder, loose forms, a crushed paper bag, a cap; dash: slips against the glass
    m.rbox((31, 24, .7), .25, "Card", (16, 40, 76.1))
    sheet(m, (17, 37, 76.6), 12, 21.5, 28, (.60, .59, .55), 1)
    sheet(m, (10, 45, 77.0), -24, 21.5, 28, (.62, .61, .56), 2, 1.8)
    sheet(m, (100, 22, 118.6), 78, 15, 21, (.62, .60, .52), 3, .6)
    sheet(m, (103, 41, 118.0), 100, 9, 20, (.66, .58, .30), 4, .9)
    sheet(m, (107, -4, 117.6), 66, 10.5, 15, (.58, .58, .56), 5, .5)
    sheet(m, (54, 40, 47.5), 25, 21.5, 28, (.50, .49, .45), 6, 2.5)
    rings = []
    for k, z in enumerate(np.linspace(0, 17, 14)):                                                         # the bag
        q = rrect(0, 0, z, 15 - .25 * z, 10 - .3 * z, 1.2)
        a = np.linspace(0, 2 * math.pi, len(q), endpoint=False)
        q = q + np.stack([np.sin(a * 5 + z) * .55, np.cos(a * 4 + z * 1.7) * .55, np.sin(a * 3) * .05 * z], -1)
        rings.append(q + (.02 * z * z, .01 * z * z, 0))
    bag = Mesh("bag")
    bag.loft(rings, "Card")
    m.merge(bag, (7, 24, 76.0))
    m.lathe([(3.2, 0), (3.2, 15), (2.9, 16.5), (1.25, 19), (1.25, 21), (0, 21)], "Gloss", n=20, centre=(60, 55, 47.5))
    box = Mesh("box")                                                                                      # carton and a coat on the back seat
    box.rbox((30, 41, 22), .5, "Card", (0, 0, 11))
    box.rbox((30.2, 5, 22.1), .4, "Paper", (0, 0, 11))
    m.merge(box, (-84, 33, 77.5))
    x, y = np.meshgrid(np.linspace(-1, 1, 34), np.linspace(-1, 1, 44))
    e = 1 - smooth(.72, 1.0, np.hypot(x, y * .92) + .12 * np.sin(5 * np.arctan2(y, x)))
    z = 77.2 + e * (4.5 + 2.4 * np.sin(x * 6 + y * 3) * np.cos(y * 5 - x) + 1.6 * np.sin(x * 11 - y * 8))
    keep = np.stack([-82 + x * 17, -22 + y * 25, z], -1)
    m.grid(keep, "Coat", out=(-82, -22, 0), C=[0, 0, 0])
    for P, N, UV, C, F, s in m.parts:
        if s in ("Strap", "Paper") and C[:, :2].max() > .001:                                                 # already coloured (straps, sheets)
            continue
        C[:] = {"Strap": blk, "Red": red, "Gloss": (.012, .013, .015), "Bolt": (.32, .31, .29), "Card": (.30, .205, .115), "Paper": (.56, .55, .50), "Coat": (.035, .050, .040)}[s]
    return m
