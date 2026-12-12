# LIVE FEED - what lf_props_interior.py builds for room 205, part 2: small things, wall fittings and the bathroom.
# Frame and conventions: see lf_props_interior.py (wall at y = 0, facing +Y).
import math

import numpy as np

from lf_props_interior import Cloth, Mesh, Noise3, RNG, bez, cloth_mesh, ell, floor_col, norm, prop, rotm, rrect, smooth, spline
from lf_room205_models import cell


def face_to(m, p, start=0):
    """Turns every part added since `start` so its normals look towards point p (the inside of a bowl or tray)."""
    for part in m.parts[start:]:
        if (part[1] * (np.asarray(p, float) - part[0])).sum() < 0:
            part[1], part[4] = -part[1], part[4][:, ::-1]


def to_cell(uv, k):
    (u0, v1), _, (u1, v0), _ = cell(k)
    return np.stack([u0 + uv[..., 0] * (u1 - u0), v0 + uv[..., 1] * (v1 - v0)], -1)


def band(m, r0, z0, r1, z1, k, n=30, a0=0.0, a1=2 * math.pi):
    """A label wrapped round a (conical) body between heights z0 (low) and z1."""
    t = np.linspace(a0, a1, n)
    P = np.stack([np.stack([r * np.cos(t), r * np.sin(t), np.full(n, float(z))], -1) for r, z in ((r1, z1), (r0, z0))])
    uv = np.stack(np.meshgrid(np.linspace(0, 1, n), [0, 1]), -1)
    m.grid(P, "Labels", uv=to_cell(uv, k), out=(0, 0, (z0 + z1) / 2))


# ---------------------------------------------------------------------------------------------------------------
# On the furniture
# ---------------------------------------------------------------------------------------------------------------
@prop("complex")
def LampBase(m):
    """Brass urn lamp: foot, turned body, neck, socket, harp and finial."""
    m.lathe([(0, 0), (7.6, 0), (8.0, 0.5), (8.0, 1.4), (7.2, 2.0), (5.2, 2.6), (3.2, 3.6), (2.4, 5), (2.2, 6.5), (3.0, 7.4), (3.0, 8.0), (2.4, 8.6),
             (3.6, 10.5), (5.2, 13.5), (6.0, 17), (5.8, 20.5), (4.6, 24), (3.0, 27), (2.1, 29.5), (1.9, 31), (2.7, 31.8), (2.7, 32.4), (1.6, 33), (1.3, 35), (1.3, 37)], "Brass", 40, sharp=60)
    m.lathe([(1.7, 37), (1.9, 37.5), (1.9, 42), (1.4, 42.4)], "Brass", 20)
    m.rod((1.8, 0, 40), (4.2, 0, 40), 0.35, "Dark", 8)
    t = np.linspace(0, 1, 12)
    w = np.interp(t, [0, .25, .7, 1], [2, 5.6, 5.2, 0.2])
    z = np.linspace(38, 62.5, 12)
    m.tube(np.concatenate([np.stack([w, 0 * w, z], -1), np.stack([-w, 0 * w, z], -1)[::-1]]), 0.16, "Brass", 6)
    m.lathe([(0.5, 62.6), (0.9, 63.4), (0.4, 64.4), (0.8, 65.2), (0, 66)], "Brass", 12)


@prop()
def LampShade(m):
    """A pleated empire shade, 18 / 33 cm across and 23 high, open at both ends. UV v = 0 at the top (the glow's fall-off)."""
    n = 220
    t, v = np.linspace(0, 2 * math.pi, n, endpoint=False), np.linspace(0, 1, 12)
    pl = 0.28 * np.abs(np.sin(t * 55))
    UV = np.stack(np.meshgrid(np.linspace(0, 1, n + 1), v), -1)
    for inner in (0, 1):
        P = np.stack([np.stack([(9.2 + 7.6 * x ** 1.12 + pl - 0.18 * inner) * np.cos(t), (9.2 + 7.6 * x ** 1.12 + pl - 0.18 * inner) * np.sin(t), np.full(n, 23 * (1 - x))], -1) for x in v])
        k = len(m.parts)
        m.grid(P, "LampShadeIn" if inner else "LampShade", uv=UV, wrap=True, out=(0, 0, 11))
        if inner:
            face_to(m, (0, 0, 11), k)
    for z, r in ((23, 9.3), (0, 16.9)):
        m.tube(np.stack([r * np.cos(t[::4]), r * np.sin(t[::4]), np.full(55, float(z))], -1), 0.38, "ShadeTrim", 7, closed=True)
    for k in range(3):
        a = k * 2 * math.pi / 3
        m.rod((0, 0, 21.5), (9.2 * math.cos(a), 9.2 * math.sin(a), 22.6), 0.14, "Brass", 5)


@prop()
def Bulb(m):
    m.lathe([(1.2, 0), (1.3, 1.5), (2.6, 4.2), (3.0, 6.4), (2.5, 8.4), (1.2, 9.6), (0, 9.9)], "Bulb", 24, sharp=80)


@prop("complex")
def CrtTv(m):
    """A 20 inch tube television: bezel, bulging screen, tapering back, speaker slots, knobs, rabbit ears."""
    W, H, f = 58.0, 46.0, 46.0            # f: the front plane's y
    up = dict(pos=(0, f, H / 2 + 1.2), rot=rotm(0, 0, 90))          # ring plane -> upright, ring +z -> into the set
    if (rotm(0, 0, 90) @ np.array([0, 0, 1.0]))[1] > 0:
        up["rot"] = rotm(0, 0, -90)
    m.loft([rrect(0, 0, 0, W, H, 2.5), rrect(0, 0, 3, W + 0.6, H + 0.6, 2.8), rrect(0, 0, 9, W, H, 2.5)], "TvPlastic", **up)
    m.loft([rrect(0, 0, 9, W - 1, H - 1, 2.5), rrect(0, 0, 18, W - 5, H - 5, 4), rrect(0, 0, 34, W - 22, H - 18, 6), rrect(0, 0, 45, W - 28, H - 24, 6)], "TvPlastic", cap1=True, **up)
    # Bezel: from the outer edge in to the tube's rounded opening (cx, cz from the middle of the front).
    cx, cz, zc = -3.5, 1.5, H / 2 + 1.2
    def ring(w, h, r, y, ox=0.0, oz=0.0):
        q = rrect(ox, oz, 0, w, h, r)
        return np.stack([q[:, 0], np.full(len(q), y), zc + q[:, 1]], -1)
    k = len(m.parts)
    b = ring(45, 34.5, 3.2, f, cx, cz)
    m.loft([ring(W, H, 2.5, f), b, b, ring(43.6, 33.0, 3.4, f - 1.5, cx, cz)], "TvPlastic", out="auto")
    face_to(m, (cx, f + 200, zc + cz), k)
    s, t = np.meshgrid(np.linspace(-1, 1, 25), np.linspace(-1, 1, 19))     # the tube's face: a shallow dome, UV 0..1
    P = np.stack([cx + 22.3 * s * (1 - 0.045 * t ** 2), f - 2.6 + 2.0 * (1 - 0.5 * (s ** 2 + t ** 2)), zc + cz - 17.0 * t * (1 - 0.05 * s ** 2)], -1)
    m.grid(P, "CrtScreen", uv=np.stack([0.5 - s / 2, 0.5 + t / 2], -1), out=(0, 0, 25))
    for j in range(12):
        m.rbox((4.2, 0.4, 0.7), 0.15, "Dark", (W / 2 - 4.3, f + 0.1, 10 + j * 1.5), wear=0)
    for z in (41, 35):
        m.lathe([(1.9, 0), (1.9, 1.2), (1.6, 1.7), (0, 1.7)], "Dark", 20, pos=(W / 2 - 4.3, f, z), rot=(0, 0, -90))
    m.quad([(1, f + 0.06, 3.4), (-7, f + 0.06, 3.4), (-7, f + 0.06, 5.2), (1, f + 0.06, 5.2)], "Labels", uv=cell(14), normal=(0, 1, 0))
    for x in (-18, 18):
        m.rbox((5, 30, 1.4), 0.4, "Rubber", (x, 28, 0.6))
    m.lathe([(5.5, 0), (5.2, 1.6), (3.5, 2.6), (0, 2.8)], "TvPlastic", 24, (6, 26, H + 0.8))
    for s_ in (-1, 1):
        m.tube(np.linspace((6, 26, H + 3), (6 + s_ * 26, 24, H + 42 - 12 * (s_ > 0)), 4), [0.3, 0.26, 0.2, 0.15], "Chrome", 6)


@prop("box")
def Phone(m):
    """A beige desk telephone with its handset and coiled cord."""
    def wedge(P):
        q = P.copy()
        q[:, 2] -= np.where(P[:, 2] > 3, (P[:, 1] + 10) * 0.14, 0)
        return q
    m.rbox((19, 21, 7), 1.6, "Beige", (0, 0, 3.6), sub=4, fn=wedge)
    m.quad([(7.5, 7.5, 4.85), (-3.5, 7.5, 4.85), (-3.5, -6, 6.75), (7.5, -6, 6.75)], "Labels", uv=cell(9), normal=(0, 0, 1))
    h = spline([(-6.6, -10.5, 7.8), (-6.6, -6, 9.8), (-6.6, 2, 9.6), (-6.6, 9.5, 5.8)], 6)
    m.tube(h, 1.5, "Beige", 14)
    for p in (h[0], h[-1]):
        m.lathe([(0, -1.8), (2.7, -1.6), (3.1, 0), (2.8, 1.5), (0, 1.8)], "Beige", 20, (p[0], p[1], p[2] - 0.6))
    t = np.linspace(0, 1, 260)
    coil = bez((-6.6, 10.5, 4), (-16, 18, 0), (-20, -4, 1), (-9.6, -8, 2.0), n=260) + np.stack([0.55 * np.cos(t * 190), 0 * t, 0.55 * np.sin(t * 190) + 0.6], -1)
    m.tube(coil, 0.16, "Beige", 5)


@prop("box")
def ClockRadio(m):
    m.rbox((19, 11, 6), 0.9, "Dark", (0, 0, 3.1), sub=2)
    m.quad([(5.4, 5.56, 1.6), (-7.2, 5.56, 1.6), (-7.2, 5.56, 5.0), (5.4, 5.56, 5.0)], "ClockFace", uv=((0, 1), (1, 1), (1, 0), (0, 0)), normal=(0, 1, 0))
    for x in (-5, -1, 3):
        m.rbox((2.6, 1.2, 0.5), 0.2, "Beige", (x, 1, 6.3))


@prop("box")
def Ashtray(m):
    """A thick moulded glass ashtray, full."""
    R = RNG(4)
    m.lathe([(0, 0), (6.0, 0), (6.8, 0.6), (7.4, 3.0), (7.1, 3.6), (6.3, 3.5), (5.4, 1.6), (4.6, 1.0), (0, 0.9)], "AmberGlass", 40, sharp=60)
    m.lathe([(5.0, 1.35), (3, 1.8), (0, 2.0)], "Ash", 20, sharp=80)
    for k in range(11):
        a, r = R.uniform(0, 6.28), R.uniform(0.5, 4.3)
        p = np.array([r * math.cos(a), r * math.sin(a), 2.3 + R.uniform(0, 0.9)])
        d = norm(np.array([R.normal(), R.normal(), R.uniform(-0.25, 0.35)]))
        m.rod(p - d * 1.2, p + d * 0.3, 0.38, "PaperWhite", 8)
        m.rod(p + d * 0.3, p + d * 1.7, 0.39, "Filter", 8)


def _can(m, label=0, crush=0.0, seed=0):
    mm = Mesh("can")
    mm.lathe([(0, 0.9), (2.0, 0.7), (2.4, 0.1), (2.6, 0), (3.3, 1.1)], "Alu", 28)
    z = np.linspace(1.1, 10.6, 18)
    mm.lathe(np.stack([np.full(18, 3.3), z], -1), "Labels", 28, uv01=True)
    mm.parts[-1][2] = to_cell(mm.parts[-1][2], label)
    mm.lathe([(3.3, 10.6), (2.75, 11.7), (2.7, 12.1), (2.5, 12.2), (2.4, 11.8), (0, 11.8)], "Alu", 28)
    mm.rbox((1.2, 2.2, 0.2), 0.08, "Alu", (0, 0.7, 12.0))
    if crush:
        ns = Noise3(seed)
        for p in mm.parts:
            P = p[0]
            w = np.sin(np.clip(P[:, 2] / 12, 0, 1) * math.pi)
            fold = np.sin(P[:, 2] * 1.5 + 2 * np.arctan2(P[:, 1], P[:, 0]))
            nz = (ns(P * 1.3) - 0.5) * crush * w
            P[:, 0] *= 1 - crush * w * (0.75 + 0.2 * fold)
            P[:, 1] *= 1 + 0.25 * crush * w
            P[:, 2] *= 1 - 0.35 * crush
            P += nz[:, None]
    m.merge(mm)


@prop("box")
def CanA(m):
    _can(m, 0)


@prop("box")
def CanB(m):
    _can(m, 1)


@prop("box")
def CanCrushed(m):
    _can(m, 0, 0.55, 4)


@prop("box")
def BeerBottle(m):
    m.lathe([(0, 0.6), (2.2, 0.4), (2.8, 0), (3.05, 0.6), (3.05, 12.8), (2.8, 14.4), (1.9, 16.6), (1.45, 18.4), (1.35, 21.6), (1.5, 21.8), (1.5, 22.6), (1.25, 22.9),
             (0.95, 22.9), (0.9, 20)], "BrownGlass", 32, sharp=70)
    band(m, 3.12, 4.5, 3.12, 11.5, 2, 24, -1.5, 1.5)


@prop("box")
def Whiskey(m):
    m.loft([rrect(0, 0, z, w, d, r) for z, w, d, r in ((0, 9.0, 5.4, 1.2), (0.6, 9.6, 5.8, 1.4), (14.5, 9.6, 5.8, 1.4), (17, 7.5, 5.0, 2.0), (18.6, 3.2, 3.2, 1.55), (23.5, 2.8, 2.8, 1.39))], "AmberGlass", cap0=True)
    m.lathe([(1.75, 23), (1.75, 25.6), (1.5, 26), (0, 26)], "Dark", 18)
    m.quad([(4.2, 2.96, 3), (-4.2, 2.96, 3), (-4.2, 2.96, 13), (4.2, 2.96, 13)], "Labels", uv=cell(3), normal=(0, 1, 0))


@prop("box")
def WaterBottle(m):
    prof = [(0, 0.5), (2.2, 0.0), (3.0, 0.8)]
    for k in range(5):
        prof += [(3.15, 2 + k * 1.6), (2.95, 2.8 + k * 1.6)]
    m.lathe(prof + [(3.15, 10.5), (3.15, 13.5), (2.9, 15.5), (1.7, 18.6), (1.3, 19.2), (1.3, 20.4)], "ClearPlastic", 28, sharp=80)
    m.lathe([(1.5, 19.6), (1.5, 21.1), (1.3, 21.3), (0, 21.3)], "BlueCap", 18)
    band(m, 3.2, 10.4, 3.2, 13.4, 4)


@prop("box")
def SodaCup(m):
    """Takeaway cup with its lid and a bent straw."""
    band(m, 3.2, 0.3, 4.6, 15, 5)
    m.lathe([(0, 0.6), (3.0, 0.4), (3.25, 0)], "PaperWhite", 24)
    m.lathe([(4.6, 14.6), (4.95, 14.9), (4.95, 15.6), (4.5, 15.9), (4.3, 15.5), (0, 15.5)], "PlasticWhite", 30)
    m.tube(spline([(0.5, 0, 12), (0.8, 0, 19), (1.1, 0, 22), (3.2, 0.4, 24.6)], 5), 0.32, "StrawRed", 8)


@prop("box")
def Clamshell(m):
    """A foam takeaway box, lid flipped back, the remains of a meal in it."""
    tray = Mesh("tray")
    tray.loft([rrect(0, 0, 0, 16.5, 16, 2.0), rrect(0, 0, 0.6, 17.5, 17, 2.2), rrect(0, 0, 3.6, 20, 19.5, 2.4), rrect(0, 0, 3.9, 21.6, 21.0, 2.6)], "Foam", cap0=True)
    k = len(tray.parts)
    tray.loft([rrect(0, 0, 3.9, 21.6, 21.0, 2.6), rrect(0, 0, 3.8, 19.8, 19.2, 2.3), rrect(0, 0, 0.7, 17.0, 16.5, 2.0)], "Foam", out="auto", cap1=True)
    face_to(tray, (0, 0, 40), k)
    m.merge(tray)
    m.merge(tray, (0, -14.5, 12.6), (0, 0, 108))
    if m.parts[-1][0][:, 1].mean() > -10:
        raise RuntimeError("clamshell lid")
    ns = Noise3(31)
    s, t = np.meshgrid(np.linspace(-1, 1, 18), np.linspace(-1, 1, 18))
    h = np.clip(ns.fbm(np.stack([s * 3, t * 3, 0 * s], -1)) * 1.6 - 0.45, 0, 1) * (1 - np.maximum(abs(s), abs(t)) ** 4)
    m.grid(np.stack([7.5 * s, 7.2 * t, 0.9 + 3.2 * h], -1), "Food", out=(0, 0, -50))


@prop("box")
def PizzaBox(m):
    """A 14 inch pizza box, its lid not quite down, grease on the card."""
    m.rbox((36, 36, 0.35), 0.12, "Cardboard", (0, 0, 0.3))
    for s in (-1, 1):
        m.rbox((36, 0.35, 4.2), 0.12, "Cardboard", (0, s * 17.8, 2.3))
        m.rbox((0.35, 36, 4.2), 0.12, "Cardboard", (s * 17.8, 0, 2.3))
    lid = Mesh("lid")
    lid.rbox((36.6, 36.6, 0.35), 0.12, "Cardboard", (0, 18.3, 0))
    lid.quad([(18, 36.3, 0.2), (-18, 36.3, 0.2), (-18, 0.3, 0.2), (18, 0.3, 0.2)], "Labels", uv=cell(6), normal=(0, 0, 1))
    lid.rbox((36.6, 0.35, 4), 0.12, "Cardboard", (0, 36.5, -2))
    r = rotm(0, 0, 9)
    if (r @ np.array([0, 1.0, 0]))[2] < 0:
        r = rotm(0, 0, -9)
    m.merge(lid, (0, -18.1, 4.5), r)


@prop("box")
def PaperBag(m):
    """A creased kraft bag, its top open and crushed."""
    ns, rings = Noise3(15), []
    for z in np.linspace(0, 1, 16):
        ring = rrect(0, 0, z * 27, 19 * (1 - 0.12 * math.sin(z * 3)), 11.5 * (1 - 0.25 * z), 0.9)
        q = []
        for i in range(24):                      # denser sides for the creases
            a, b = ring[i], ring[(i + 1) % 24]
            q.append(np.linspace(a, b, 6)[:-1] if i % 6 == 5 else a[None])
        ring = np.concatenate(q)
        d = np.abs(ns.fbm(np.stack([ring[:, 0] / 5, ring[:, 1] / 5, ring[:, 2] / 4], -1), 3) - 0.5) * 5 * min(1, z * 4 + 0.1)
        ring[:, :2] *= (1 - d / 14)[:, None]
        ring[:, 2] += (ns(ring / 6) - 0.5) * 3 * z
        rings.append(ring)
    m.loft(rings, "Kraft", cap0=True)
    k = len(m.parts)
    m.loft([r * [0.985, 0.975, 1] for r in rings], "Kraft", out="auto")
    face_to(m, (0, 0, 14), k)
    m.quad([(6, 5.75, 9), (-6, 5.75, 9), (-6, 5.2, 20), (6, 5.2, 20)], "Labels", uv=cell(7), normal=(0, 1, 0))


def _crumple(m, r, seed, slot, flat=1.0, sharp=0.5, n=26, z=0.0):
    """A crushed ball: nested ridged noise on a sphere."""
    ns = Noise3(seed)
    u, v = np.meshgrid(np.linspace(0, 2 * math.pi, n * 2, endpoint=False), np.linspace(0.001, math.pi - 0.001, n))
    D = np.stack([np.sin(v) * np.cos(u), np.sin(v) * np.sin(u), np.cos(v)], -1)
    k = 1.0 - sum(a * sharp * np.abs(ns(D * f + f) - 0.5) * 2 for f, a in ((1.4, 0.6), (2.9, 0.42), (6.1, 0.22)))
    P = D * (r * k)[..., None]
    P[..., 2] = P[..., 2] * flat - P[..., 2].min() * flat + z
    C = np.zeros(P.shape)
    C[..., 0] = np.clip((k.mean() - k) * 2.2, 0, 0.6)
    m.grid(P, slot, wrap=True, out=(0, 0, P[..., 2].mean()), C=C)


@prop()
def PaperBallA(m):
    _crumple(m, 3.6, 3, "PaperWhite", 0.8, 0.9)


@prop()
def PaperBallB(m):
    _crumple(m, 4.6, 8, "Kraft", 0.65, 0.95)


@prop("box")
def TrashBag(m):
    """A full black bag, tied at the neck."""
    ns = Noise3(19)
    u, v = np.meshgrid(np.linspace(0, 2 * math.pi, 72, endpoint=False), np.linspace(0, 1, 44))
    key = [0, 0.05, 0.25, 0.5, 0.72, 0.84, 0.88, 0.93, 1]
    rad = np.interp(v, key, [0.1, 19, 27, 26, 17, 5, 2.4, 5, 8])
    z = np.interp(v, key, [0, 0, 8, 26, 41, 48, 51, 54, 58])
    D = np.stack([np.cos(u), np.sin(u), z / 22], -1)
    pl = (np.abs(ns.fbm(D * [3, 3, 1.0] + 4) - 0.5) * 11 + np.sin(u * 13 + 3 * ns(D * 2)) * smooth(0.45, 0.85, v) * 1.3) * smooth(0, 0.1, v)
    lump = (ns(D * 1.3) - 0.5) * 9 * smooth(0, 0.15, v) * (1 - smooth(0.6, 0.9, v))
    R_ = np.maximum(rad + lump - pl, 0.2)
    m.grid(np.stack([R_ * np.cos(u), R_ * np.sin(u) * 0.9, z + (ns(D * 4) - 0.5) * 2 * smooth(0, 0.2, v)], -1), "BinBag", wrap=True, out=(0, 0, 24))


def _sheet(m, w, h, seed, slot="PaperWhite", uvbox=None, curl=2.0, s=1.5, pos=(0, 0, 0), rot=None):
    """A sheet of paper lying on the floor with a few creases and lifted corners."""
    ns = Noise3(seed)
    X, Y = np.meshgrid(np.linspace(-w / 2, w / 2, int(w / s) + 1), np.linspace(-h / 2, h / 2, int(h / s) + 1))
    p = np.stack([X, Y, 0 * X], -1)
    e = np.maximum(np.abs(X) / w, np.abs(Y) / h) * 2
    z = 0.25 + curl * np.abs(ns.fbm(p / 9, 3) - 0.5) * 1.6 + curl * smooth(0.7, 1.0, e) * ns(p / 14) * 0.9
    UV = np.stack([0.5 - X / w, Y / h + 0.5], -1)
    if uvbox is not None:
        u0, v0, u1, v1 = uvbox
        UV = np.stack([u0 + UV[..., 0] * (u1 - u0), v0 + UV[..., 1] * (v1 - v0)], -1)
    m.grid(np.stack([X, Y, z], -1), slot, uv=UV, both=True, out=(0, 0, -90), pos=pos, rot=rot)


@prop()
def FlyerA(m):
    _sheet(m, 21, 28, 7, "Posters", (0.005, 0.515, 0.335, 0.99), 1.6)


@prop()
def Newspaper(m):
    _sheet(m, 38, 29, 17, "Labels", (0.002, 0.502, 0.248, 0.748), 1.9)
    _sheet(m, 34, 28, 18, "Labels", (0.002, 0.502, 0.248, 0.748), 1.6, pos=(17, 9, 0.8), rot=(38, 0, 0))


@prop()
def Napkin(m):
    _sheet(m, 24, 22, 27, curl=4.5)


@prop("box")
def CigPack(m):
    m.rbox((5.6, 8.6, 2.3), 0.15, "PaperWhite", (0, 0, 1.2))
    m.quad([(2.8, 4.3, 2.37), (-2.8, 4.3, 2.37), (-2.8, -4.3, 2.37), (2.8, -4.3, 2.37)], "Labels", uv=cell(11), normal=(0, 0, 1))


@prop("box")
def Remote(m):
    m.rbox((5, 17, 2.2), 0.7, "Dark", (0, 0, 1.2))
    m.quad([(2.1, 7.6, 2.34), (-2.1, 7.6, 2.34), (-2.1, -7.6, 2.34), (2.1, -7.6, 2.34)], "Labels", uv=cell(12), normal=(0, 0, 1))


@prop("box")
def Duffel(m):
    """A canvas holdall, half full: slumped barrel, end panels, zip, webbing handles."""
    ns, n, k = Noise3(23), 46, 64
    u = np.linspace(-1, 1, n)
    U, T = np.meshgrid(u, np.linspace(0, 2 * math.pi, k, endpoint=False), indexing="ij")
    prof = (1 - np.abs(U) ** 9 * 0.999) ** 0.35
    st = np.clip(np.sin(T), 0, 1)
    y, z = np.cos(T) * 15.5, np.sin(T) * 13.5
    z = np.where(z > 0, z * (0.72 + 0.28 * np.abs(U) ** 1.5) - 2.5 * np.exp(-((U - 0.15) / 0.35) ** 2) * st, np.maximum(z, -11.0))
    p = np.stack([U * 28, y, z], -1)
    fold = (np.abs(ns.fbm(p / [9, 7, 5], 3) - 0.5) * 2) ** 0.8
    crease = np.sin(U * 17 + 2.5 * ns(p / 12)) * np.clip(np.sin(T) + 0.35, 0, 1) * 0.55
    q = prof - 0.11 * fold * (z > -10.5)
    P = np.stack([U * 28 * (1 - 0.015 * fold), y * q, (z + crease) * np.where(z > -10.5, q, 1.0) + 11.2], -1)
    C = np.zeros(P.shape)
    C[..., 0] = np.clip(fold * 0.7 - 0.12, 0, 0.6)
    m.grid(P, "Canvas", wrap=True, out=np.stack([u * 28, 0 * u, 0 * u + 10], -1), C=C)
    for r in (1, n - 2):
        m.tube(P[r], 0.45, "Canvas", 6, closed=True)
    m.sweep([(-0.9, 0), (0.9, 0), (0.6, 0.35), (-0.6, 0.35)], (P[:, k // 4] + [0, 0, 0.3])[4:-4:3], "Dark", sharp=50)
    for s, lean in ((-1, 0.3), (1, 1.0)):
        x = 9.5
        arch = spline([(-x, s * 13.5, 15), (-x, s * 9, 20), (-x * 0.6, s * (5 + 9 * lean), 27 - 9 * lean), (x * 0.5, s * (5.5 + 10 * lean), 27.5 - 9 * lean), (x, s * 9, 20), (x, s * 13.5, 15)], 6)
        for o in (-0.8, 0, 0.8):
            m.tube(arch + [o, 0, 0], 0.5, "Canvas", 6)


def _heap(m, slot, s, h, w, mask, gx, gy, lift, seed, bend, dirt, freq, warp=0.0, thick=0.5):
    """A garment cut from a sheet, gathered up, dropped, and left where it fell."""
    X, Y = np.meshgrid((np.arange(w) - w / 2) * s, (np.arange(h) - h / 2) * s)
    ns = Noise3(seed)
    P = np.stack([X * gx + warp * np.sin(Y / 24), Y * gy, 0 * X], -1)
    P[..., 2] = 6 + lift * ns.fbm(np.stack([X / 15, Y / 15, 0 * X], -1)) + 9 * np.abs(np.sin(X / freq[0] + Y / freq[1]))
    cl = Cloth(P, s, mask(X, Y), bend=bend, shear=0.6)
    cl.solve([floor_col(0)], 330, 10, damp=0.965, friction=0.72, thick=thick)
    cloth_mesh(m, cl, slot, s=s, dirt=lambda P: dirt(P, ns))


@prop()
def CrumpledShirt(m):
    def cut(X, Y):
        body = (np.abs(X) < 25) & (np.abs(Y) < 36)
        sleeves = (np.abs(X) < 44) & (Y > 13) & (Y < 34 - (np.abs(X) - 25) * 0.35)
        return (body | sleeves) & (np.hypot(X, Y - 38) > 9)
    _heap(m, "ClothDark", 1.9, 44, 48, cut, 0.50, 0.46, 15, 51, 0.12, lambda P, ns: 0 * P[..., 0] + 0.1, (7, 11))


@prop()
def CrumpledJeans(m):
    def cut(X, Y):
        return ((np.abs(np.abs(X) - 14.5) < 11.5) & (Y < 22)) | ((np.abs(X) < 25 - (Y - 20) * 0.15) & (Y >= 20))
    _heap(m, "Denim", 2.0, 56, 30, cut, 0.72, 0.5, 12, 61, 0.4, lambda P, ns: 0 * P[..., 0] + 0.25, (30, 8), 9, 0.7)


@prop()
def FloorTowel(m):
    _heap(m, "Towel", 2.0, 34, 52, lambda X, Y: np.ones(X.shape, bool), 0.55, 0.62, 12, 71, 0.5,
          lambda P, ns: np.clip(0.75 * smooth(0.5, 0.7, ns.fbm(P / 15)) + 0.2, 0, 1), (9, 17), 0, 0.8)


# ---------------------------------------------------------------------------------------------------------------
# Wall fittings
# ---------------------------------------------------------------------------------------------------------------
OUT = (0, 0, -90)      # a lathe's axis turned to point out of the wall (+Y); checked below
if (rotm(*OUT) @ np.array([0, 0, 1.0]))[1] < 0:
    OUT = (0, 0, 90)


@prop("box")
def Outlet(m):
    m.rbox((7, 0.7, 11.4), 0.3, "Ivory", (0, 0.35, 0))
    for z in (-2, 2):
        m.lathe([(1.75, 0), (1.75, 0.2), (1.6, 0.3), (0, 0.3)], "Ivory", 24, pos=(0, 0.65, z), rot=OUT, scale=(1, 0.82))
        for x in (-0.6, 0.6):
            m.rbox((0.22, 0.1, 0.8), 0.03, "Dark", (x, 0.96, z + 0.25))
    m.lathe([(0.3, 0), (0.25, 0.12), (0, 0.12)], "Brass", 10, pos=(0, 0.7, 0), rot=OUT)


@prop("box")
def Switch(m):
    m.rbox((7, 0.7, 11.4), 0.3, "Ivory", (0, 0.35, 0))
    m.rbox((1.0, 1.6, 2.2), 0.2, "Ivory", pos=(0, 1.0, 0.2), rot=(0, 0, 22))
    for z in (-3, 3):
        m.lathe([(0.3, 0), (0.25, 0.12), (0, 0.12)], "Brass", 10, pos=(0, 0.7, z), rot=OUT)


@prop("box")
def Thermostat(m):
    m.rbox((7.4, 2.6, 11.5), 0.6, "Beige", (0, 1.3, 0))
    m.rbox((5.6, 0.5, 1.6), 0.15, "Dark", (0, 2.6, 2.6))
    m.rbox((0.5, 0.9, 1.4), 0.15, "Beige", (0.9, 2.9, -5.4))


@prop("box")
def SmokeDetector(m):
    """Ceiling mounted: the ceiling is at z = 0."""
    m.lathe([(0, -4.8), (1.8, -4.8), (2.0, -4.1), (3.4, -4.1), (3.6, -4.6), (5.2, -4.4), (6.2, -3.4), (6.4, -1.4), (6.8, -1.0), (6.8, 0)], "Ivory", 40)
    for k in range(16):
        a = k * math.pi / 8
        m.rbox((1.4, 0.25, 1.1), 0.08, "Dark", pos=(6.28 * math.cos(a), 6.28 * math.sin(a), -2.4), rot=(math.degrees(a) + 90, 0, 0))
    m.lathe([(0, -5.0), (0.2, -4.95), (0.25, -4.6)], "LedRed", 8, (4.3, 0, 0.2))


@prop("box")
def Picture(m):
    """A framed motel print, 72 x 52."""
    W, H = 72.0, 52.0
    prof = [(0, 0), (2.2, 0), (2.6, 0.8), (2.4, 2.0), (1.2, 4.2), (0.9, 5.0)]
    for s in (-1, 1):
        for horiz in (True, False):
            for (d0, w0), (d1, w1) in zip(prof[:-1], prof[1:]):
                q = []
                for d, w, e in ((d0, w0, -1), (d0, w0, 1), (d1, w1, 1), (d1, w1, -1)):
                    a, b = W / 2 - w, H / 2 - w
                    q.append((e * a, d, s * b) if horiz else (s * a, d, e * b))
                q = np.array(q)
                c = np.array([0, 0.6, s * (H / 2 - 2.5)]) if horiz else np.array([s * (W / 2 - 2.5), 0.6, 0])
                ref = q.mean(0) - c
                ref[0 if horiz else 2] = 0
                m.quad(q, "Wood", uv=((0, w0 / 100), (0.7, w0 / 100), (0.7, w1 / 100), (0, w1 / 100)), normal=ref, C=[0, 0, 0.5], n=(4, 1))
    a, b = W / 2 - 4.8, H / 2 - 4.8
    m.quad([(a, 0.95, -b), (-a, 0.95, -b), (-a, 0.95, b), (a, 0.95, b)], "Painting", uv=((0, 1), (1, 1), (1, 0), (0, 0)), normal=(0, 1, 0))


def _card(m, w, h, uvbox):
    u0, v0, u1, v1 = uvbox
    m.rbox((w, 0.35, h), 0.15, "PlasticWhite", (0, 0.18, 0))
    a, b = w / 2 - 0.4, h / 2 - 0.4
    m.quad([(a, 0.4, -b), (-a, 0.4, -b), (-a, 0.4, b), (a, 0.4, b)], "Posters", uv=((u0, v1), (u1, v1), (u1, v0), (u0, v0)), normal=(0, 1, 0))


@prop()
def Notice(m):
    """The fire exit plan in a plastic holder."""
    _card(m, 17, 23, (0.68, 0.535, 0.97, 0.97))


@prop()
def NoSmoking(m):
    _card(m, 14, 19, (0.03, 0.05, 0.325, 0.475))


@prop()
def DoorCloser(m):
    """A surface door closer (door face at y = 0)."""
    m.rbox((25, 5.4, 6), 0.8, "Aluminium", (0, 2.9, 0))
    m.lathe([(1.8, 0), (1.8, 1.4), (1.2, 1.6), (0, 1.6)], "Aluminium", 18, (4, 2.9, 3))
    m.rbox((24, 1.8, 0.6), 0.2, "Aluminium", pos=(-5, 3.4, 4.7), rot=(6, 0, 0))


@prop()
def Room_Cables(m):
    """Leads, in the room's frame: the lamp's, the TV's power and aerial, a charger by the bed, the fridge's."""
    z = 1.6
    def c(pts, r=0.3, s="Rubber"):
        m.tube(spline(pts, 8), r, s, 7)
    c([(402, 350, 59), (404, 372, 57), (405, 375, 40), (400, 374, 18), (396, 375.5, 28)], 0.28, "BrownCord")
    c([(330, 12, 92), (345, 5, 80), (352, 5, 40), (350, 6, 6), (372, 6, z), (412, 8, z), (426, 5, 10), (430, 4.0, 27)])
    c([(322, 10, 100), (296, 5, 86), (250, 5, 40), (236, 8, 5), (210, 9, z), (196, 6, 4), (190, 4.2, 22)], 0.34)
    c([(386, 375, 30), (384, 366, 14), (380, 352, z), (374, 330, z + .3), (383, 306, z), (376, 288, z), (384, 279, z + .2)], 0.16, "PlasticWhite")
    c([(742, 236, 20), (752, 229, 6), (748, 240, z), (752, 262, 6), (755.4, 268, 27)])


# ---------------------------------------------------------------------------------------------------------------
# The bathroom
# ---------------------------------------------------------------------------------------------------------------
@prop("complex")
def Toilet(m):
    """Two-piece round-front toilet: 70 deep, 39 to the rim, 76 to the tank's lid."""
    cy = 42.0       # the bowl's centre from the wall
    def R_(z, a, f, b, p=2.15, dy=0.0):
        return ell(0, cy + dy, z, a, f, 56, p, b)
    outer = [R_(0, 12.5, 18, 27, 2.6, -2), R_(1.2, 12.8, 18.4, 27.4, 2.6, -2), R_(2.2, 11.6, 17, 26.2, 2.5, -2), R_(8, 10.6, 14.5, 24.5, 2.4, -2), R_(15, 10.8, 14.2, 23.5, 2.3, -1.5),
             R_(22, 12.6, 17.0, 23, 2.25, -0.5), R_(29, 15.8, 21.2, 23), R_(34, 17.8, 23.6, 23), R_(36.4, 18.6, 24.4, 23.2), R_(38.2, 18.7, 24.5, 23.2), R_(39.2, 18.2, 24.0, 22.8)]
    C = np.zeros((len(outer), 56, 3))
    C[:3, :, 1] = [[0.9], [0.7], [0.5]]
    m.loft(outer, "Porcelain", C=C)
    inner = [R_(39.2, 18.2, 24.0, 22.8), R_(39.4, 16.6, 22.4, 20), R_(38.4, 14.4, 20.2, 15), R_(36.5, 14.6, 20.4, 15), R_(33, 14.0, 19.4, 14), R_(27, 11.6, 15.4, 12), R_(21, 8.0, 9.6, 9), R_(17, 5.2, 5.4, 6), R_(14, 4, 4, 4)]
    C = np.zeros((len(inner), 56, 3))
    C[2:, :, 1] = np.array([0.5, 0.35, 0.3, 0.45, 0.85, 1, 1])[:, None]
    k = len(m.parts)
    m.loft(inner, "Porcelain", out="auto", C=C)
    face_to(m, (0, cy, 60), k)
    w = R_(21.4, 8.2, 9.9, 9.2)
    m.add(np.concatenate([w, w.mean(0)[None]]), [[j, (j + 1) % 56, 56] for j in range(56)], np.tile([0, 0, 1.0], (57, 1)), np.zeros((57, 2)), "Water")
    # The shelf behind the bowl that carries the tank, and the tank itself.
    m.loft([rrect(0, 17, 20, 18, 22, 5), rrect(0, 17, 33, 24, 26, 6), rrect(0, 17, 39, 28, 27, 6), rrect(0, 17, 39.6, 27, 26, 6)], "Porcelain", cap1=True)
    m.loft([rrect(0, 11.5, 39.5, 38, 15, 4), rrect(0, 11.5, 41, 41, 17, 4.5), rrect(0, 11.8, 56, 44, 18.4, 4.5), rrect(0, 12, 71.5, 46, 19, 4.5)], "Porcelain", cap1=True)
    m.loft([rrect(0, 12, 71.5, 47.0, 20.0, 4.8), rrect(0, 12, 71.9, 48.2, 21.2, 5), rrect(0, 12, 74.2, 48.2, 21.2, 5), rrect(0, 12, 75.4, 47.0, 20, 4.8), rrect(0, 12, 75.9, 42, 15.5, 4)], "Porcelain", cap0=True, cap1=True)
    # Seat (down) and lid (up, leaning on the tank).
    path = ell(0, cy - 0.6, 41.0, 15.6, 21.4, 56, 2.1, 17.5)
    side = np.cross(norm(np.roll(path, -1, 0) - np.roll(path, 1, 0)), [0, 0, 1.0])
    prof = [(-3.4, -0.9), (3.2, -0.9), (3.7, -0.3), (3.4, 0.6), (2.0, 1.2), (-1.8, 1.0), (-3.2, 0.3), (-3.6, -0.4)]
    ring = np.stack([path + side * a + np.array([0, 0, b]) for a, b in prof], 1)
    m.grid(np.concatenate([ring, ring[:1]]), "SeatPlastic", wrap=True, out=np.concatenate([path, path[:1]]), C=[0, 0.12, 0.1])
    lid = Mesh("lid")       # built lying with its hinge edge at y = 0, then stood up
    lid.loft([ell(0, 21, z, a, b, 48, 2.15, b * 0.86) for z, a, b in ((0, 17.4, 22.8), (0.5, 18.6, 24), (1.2, 18.8, 24.2), (1.9, 18.0, 23.4), (2.3, 13, 17))], "SeatPlastic", cap0=True, cap1=True)
    r = rotm(0, 0, 97)
    if (r @ np.array([0, 1.0, 0]))[2] < 0:
        r = rotm(0, 0, -97)
    m.merge(lid, (0, 26.2, 42.5), r)
    for x in (-7, 7):
        m.rod((x - 1.6, 24.4, 41.8), (x + 1.6, 24.4, 41.8), 1.1, "SeatPlastic", 12)
        m.lathe([(1.5, 0), (1.4, 1.3), (0.6, 1.9), (0, 2.0)], "PlasticWhite", 14, (x * 1.85, 36, 0.8))
    # Flush lever, supply stop and braided hose.
    m.lathe([(1.5, 0), (1.5, 0.6), (0.9, 1.1), (0, 1.2)], "Chrome", 16, pos=(16.5, 21.2, 64), rot=OUT)
    m.tube(spline([(16.5, 22.4, 64), (13.5, 23.0, 63.7), (9.4, 23.2, 62.6)], 5), np.linspace(0.45, 0.75, 11), "Chrome", 10)
    m.rod((24, 0, 14), (24, 4.6, 14), 0.8, "Chrome", 10)
    m.lathe([(2.6, 0), (2.4, 0.5), (1.0, 0.8)], "Chrome", 20, pos=(24, 0.1, 14), rot=OUT)
    m.lathe([(1.6, 0), (1.7, 0.5), (1.6, 1.0), (0, 1.1)], "Chrome", 12, pos=(24, 5, 14), rot=OUT, scale=(1, 0.6))
    m.tube(spline([(24, 4.2, 14.5), (25, 4.4, 24), (21, 6, 33), (17.5, 8, 40)], 8), 0.55, "Chrome", 9)


@prop("complex")
def Sink(m):
    """Wall-hung basin 51 x 43 with its taps, the trap and the supply lines bare underneath. z = 0 is the floor."""
    z = 80.0
    m.loft([rrect(0, 20, z - 15, 18, 14, 5), rrect(0, 20, z - 13.5, 24, 20, 7), rrect(0, 20.5, z - 9, 38, 32, 9), rrect(0, 21, z - 4.5, 47, 39, 8), rrect(0, 21.3, z - 3.2, 49.6, 41.4, 6),
            rrect(0, 21.3, z - 0.6, 50.6, 42.4, 5.5), rrect(0, 21.3, z + 0.1, 49.8, 41.6, 5.2), rrect(0, 21.3, z + 0.1, 46, 38, 5)], "Porcelain", cap0=True)
    n = 48
    a = np.stack([np.interp(np.linspace(0, 24, n, endpoint=False), np.arange(25), np.append(c, c[0])) for c in rrect(0, 21.3, z + 0.1, 46, 38, 5).T], -1)
    b = [ell(0, 24.5, z + dz, w, l, n, p) for dz, w, l, p in ((-0.1, 20.8, 14.6, 2.7), (-0.9, 19.8, 13.7, 2.6), (-4, 18.2, 12.4, 2.5), (-8, 14.5, 9.8, 2.3), (-11, 8, 6, 2.1), (-12, 2.4, 2.4, 2))]
    b = [np.stack([np.interp(np.linspace(0, 1, n, endpoint=False), np.arange(n + 1) / n, np.append(c, c[0])) for c in q.T], -1) for q in b]
    C = np.zeros((7, n, 3))
    C[3:, :, 1] = np.array([0.15, 0.3, 0.6, 1.0])[:, None]
    C[2:, 33:40, 1] = np.maximum(C[2:, 33:40, 1], 0.9)                    # the rust line under the tap
    k = len(m.parts)
    m.loft([a] + b, "Porcelain", out="auto", C=C)
    face_to(m, (0, 24, z + 25), k)
    m.lathe([(2.5, 0.1), (2.2, 0.35), (1.4, 0.2), (0, -0.2)], "Chrome", 20, (0, 24.5, z - 11.9))
    m.rbox((49.5, 2.4, 7), 0.9, "Porcelain", (0, 1.4, z + 3.0), sub=4, wear=0.3)
    # 4 inch centreset faucet with two handles.
    m.loft([rrect(0, 7.4, z + h, w, l, r) for h, w, l, r in ((0, 15.6, 5.4, 2.6), (0.9, 15.6, 5.4, 2.6), (1.8, 14.2, 4.2, 2.0))], "Chrome", cap1=True)
    m.tube(spline([(0, 7.4, z + 1), (0, 7.8, z + 5), (0, 12, z + 7.2), (0, 17.5, z + 6.2), (0, 19, z + 4.6)], 6), np.linspace(1.5, 0.95, 25), "Chrome", 14)
    for x in (-5.2, 5.2):
        m.lathe([(1.7, 1.6), (1.5, 2.6), (1.0, 3.2), (1.0, 3.9), (1.9, 4.3), (2.2, 5.2), (2.0, 6.2), (1.2, 6.7), (0, 6.8)], "Chrome", 20, (x, 7.4, z))
    # P-trap: tailpiece, bend, wall arm, slip nuts, escutcheon.
    t = spline([(0, 24.5, z - 13), (0, 24.5, z - 24), (0, 24.0, z - 30), (0, 20.5, z - 33.5), (0, 16.8, z - 30), (0, 16.4, z - 26), (0, 14, z - 23.2), (0, 8, z - 22.6), (0, 0.4, z - 22.4)], 6)
    m.tube(t, 1.75, "ChromeOld", 16)
    for j in (9, 24, 38):
        d = norm(t[j + 1] - t[j])
        m.tube(np.stack([t[j] - d * 1.2, t[j] + d * 1.2]), 2.4, "ChromeOld", 10)
    m.lathe([(4.2, 0), (4.0, 0.6), (2.2, 1.6)], "ChromeOld", 24, pos=(0, 0.1, z - 22.4), rot=OUT)
    for x in (-10, 10):
        m.rod((x, 0, z - 28), (x, 5, z - 28), 0.8, "ChromeOld", 10)
        m.lathe([(2.4, 0), (2.2, 0.4), (1.0, 0.7)], "ChromeOld", 18, pos=(x, 0.1, z - 28), rot=OUT)
        m.lathe([(1.5, 0), (1.6, 0.9), (0, 1.0)], "ChromeOld", 10, pos=(x, 5, z - 28), rot=OUT, scale=(1, 0.55))
        m.tube(spline([(x, 4.4, z - 27), (x * 1.08, 5, z - 20), (x * 0.7, 6.8, z - 11), (x * 0.52, 7.4, z - 4)], 6), 0.5, "ChromeOld", 8)


@prop("complex")
def Tub(m):
    """A 5 ft enamelled steel tub in an alcove. The apron is the plane x = 0, the tub runs to x = 74 and y 0..152."""
    L, W, H = 152.0, 74.0, 39.0
    cx, cy = W / 2, L / 2
    rim = [rrect(cx, cy, H - 1.2, W, L, 1.0), rrect(cx, cy, H - 0.4, W - 0.3, L - 0.3, 1.2), rrect(cx, cy, H, W - 1.6, L - 1.6, 1.8), rrect(cx + 1, cy, H, W - 17, L - 14, 14),
           rrect(cx + 1, cy, H - 0.6, W - 18.6, L - 16, 14.5), rrect(cx + 1, cy, H - 3, W - 20.5, L - 19, 15), rrect(cx + 1, cy + 2, H - 20, W - 25, L - 32, 15), rrect(cx + 1, cy + 3, H - 30, W - 31, L - 44, 14),
           rrect(cx + 1, cy + 3, H - 33.4, W - 40, L - 56, 11), rrect(cx + 1, cy + 3, H - 33.8, W - 56, L - 80, 5)]
    C = np.zeros((len(rim), 24, 3))
    C[5:, :, 1] = np.array([0.12, 0.35, 0.7, 0.9, 0.8])[:, None]
    k = len(m.parts)
    m.loft(rim, "Porcelain", out="auto", C=C, cap1=True)
    face_to(m, (cx, cy, 160), k)
    # Apron: rolled lip, a recessed field with soft edges.
    xs = [(0.0, H - 1.2), (0.0, H - 4.5), (0.9, H - 5.6), (2.6, H - 6.2), (2.8, 9), (2.0, 6.5), (0.3, 5), (0.3, 0.8)]
    ys = np.concatenate([[0, 6], np.linspace(9, L - 9, 12), [L - 6, L]])
    P = np.array([[(x * smooth(5, 9, min(y, L - y)) if 2 <= r <= 6 else x, y, zz) for y in ys] for r, (x, zz) in enumerate(xs)])
    C = np.zeros(P.shape)
    C[..., 1] = np.interp(P[..., 2], [0, 4, 14], [1.0, 0.7, 0.05])
    m.grid(P, "Porcelain", out=(60, cy, 15), C=C)
    m.lathe([(2.6, 0.15), (2.3, 0.5), (1.4, 0.3), (0, 0.1)], "ChromeOld", 20, (cx + 1, 46, H - 33.8))
    # Spout, valves and overflow on the end wall (y = 0), and the shower head above.
    m.tube(spline([(cx, 0, 56), (cx, 8, 56), (cx, 13.5, 55.6), (cx, 15.6, 53.2)], 6), np.linspace(2.9, 2.2, 19), "Chrome", 18)
    for x in (cx - 10, cx, cx + 10):
        m.lathe([(3.6, 0), (3.4, 0.8), (1.6, 2.2), (1.3, 4.5), (2.4, 5.0), (2.9, 6.4), (2.6, 8.0), (1.4, 8.6), (0, 8.7)], "Chrome", 24, pos=(x, 0, 74), rot=OUT)
    m.lathe([(3.4, 0), (3.2, 0.7), (0, 1.0)], "ChromeOld", 24, pos=(cx, 11.6, H - 9), rot=OUT)
    m.lathe([(3.0, 0), (2.6, 0.7), (1.2, 1.2)], "Chrome", 22, pos=(cx, 0, 197), rot=OUT)
    arm = spline([(cx, 0, 197), (cx, 7, 197.5), (cx, 13, 194), (cx, 16, 190)], 6)
    m.tube(arm, 0.95, "Chrome", 12)
    d = norm(arm[-1] - arm[-2])
    s = np.cumsum([0, 1.4, 2.8, 1.2, 0.8])
    m.tube(np.stack([arm[-1] + d * t for t in s]), [1.2, 1.4, 2.8, 3.7, 3.6], "ChromeOld", 24)


@prop("complex")
def MirrorCabinet(m):
    """A medicine cabinet: steel frame, the mirror a slot of its own."""
    W, H = 46.0, 61.0
    m.rbox((W, 9.5, H), 0.6, "Enamel", (0, 4.7, 0))
    for s in (-1, 1):
        m.rbox((1.5, 1.2, H + 0.6), 0.4, "ChromeOld", (s * (W / 2 - 0.5), 10.0, 0))
        m.rbox((W + 0.6, 1.2, 1.5), 0.4, "ChromeOld", (0, 10.0, s * (H / 2 - 0.5)))
    a, b = W / 2 - 1.2, H / 2 - 1.2
    m.quad([(a, 10.1, -b), (-a, 10.1, -b), (-a, 10.1, b), (a, 10.1, b)], "MirrorGlass", uv=((0, 1), (1, 1), (1, 0), (0, 0)), normal=(0, 1, 0))
    m.lathe([(0.6, 0), (0.8, 1.2), (0.6, 1.8), (0, 1.9)], "Chrome", 12, pos=(W / 2 - 2.2, 10.6, -H / 2 + 6), rot=OUT)


@prop()
def BathLight(m):
    """Wall strip over the mirror: steel channel and end sockets; the tube is a separate actor (ALFMotelAmbience drives it)."""
    m.rbox((66, 5.5, 8), 0.7, "Enamel", (0, 2.75, 0), sub=3)
    for s in (-1, 1):
        m.rbox((2.4, 4.2, 4.4), 0.6, "PlasticWhite", (s * 31, 7.2, 0))


@prop()
def BathTubeMesh(m):
    """The tube alone, along X. One slot only: its glow is driven on slot 0."""
    m.lathe([(0, -29), (1.3, -29), (1.3, 29), (0, 29)], "Tube", 18, rot=rotm(0, 90, 0), uv01=True)


@prop("box")
def ToiletPaper(m):
    for s in (-1, 1):
        m.rbox((1.2, 7.5, 4), 0.5, "ChromeOld", (s * 7.2, 3.7, 0))
    m.rod((-6.8, 5.6, 0), (6.8, 5.6, 0), 1.0, "PlasticWhite", 12)
    m.lathe([(2.2, -5.2), (4.6, -5.2), (4.9, -4.9), (4.9, 4.9), (4.6, 5.2), (2.2, 5.2)], "PaperWhite", 30, pos=(0, 5.6, 0), rot=rotm(0, 90, 0))
    P = np.stack([np.stack([np.linspace(-5, 5, 7), 10.5 + 1.2 * np.sin(k * 3) * np.linspace(0.2, 1, 7), np.full(7, -1 - 17 * k)], -1) for k in np.linspace(0, 1, 10)])
    m.grid(P, "PaperWhite", both=True)


@prop()
def TowelBar(m):
    for s in (-1, 1):
        m.rbox((4, 1.0, 4), 0.4, "Chrome", (s * 28, 0.5, 0))
        m.rbox((1.8, 7, 1.8), 0.5, "Chrome", (s * 28, 3.8, 0))
    m.rod((-28, 6.4, 0), (28, 6.4, 0), 0.8, "Chrome", 12)
    # A thin grey towel hung over it, longer in front.
    ns = Noise3(81)
    path = np.concatenate([np.stack([np.full(9, 4.6), np.linspace(-24, -0.6, 9)], -1), [[5.0, 0.9], [6.4, 1.3], [7.8, 0.9]], np.stack([np.full(13, 8.3), np.linspace(-1, -44, 13)], -1)])
    x = np.linspace(-17, 15, 27)
    rows = []
    for y, z in path:
        w = min(1, abs(min(z, 0)) / 14) * (0.35 if y < 6 else 1.0)
        f = 1.1 * np.sin(x / 3.1 + 1.3 * ns(np.stack([x / 9, 0 * x, 0 * x + z / 30], -1)))
        rows.append(np.stack([x * (1 - 0.06 * min(1, abs(z) / 30)), y + f * w, z + 0.8 * np.sin(x / 9) * (abs(z) > 10)], -1))
    m.grid(np.stack(rows), "Towel", both=True)


@prop("box")
def BathBin(m):
    m.lathe([(0, 0.6), (9.2, 0), (9.6, 0.6), (11.8, 26), (12.4, 26.4), (12.3, 27), (11.6, 26.8), (9.2, 1.4), (0, 1.2)], "PlasticWhite", 36)
    _crumple(m, 9.5, 41, "PaperWhite", 0.6, 0.9, 22, z=17)


@prop("box")
def Plunger(m):
    m.lathe([(7.2, 0), (7.4, 1.5), (6.4, 5), (3.6, 7.4), (1.9, 9), (1.8, 11), (1.2, 11.2)], "RedRubber", 30)
    m.lathe([(1.15, 10), (1.15, 52), (0.8, 53), (0, 53.2)], "Plywood", 14)


@prop()
def Soap(m):
    m.rbox((8, 5.4, 2.4), 1.1, "Soap", (0, 0, 1.2), seg=4)


@prop("box")
def Vent(m):
    """Extractor grille in the ceiling (z = 0)."""
    m.rbox((26, 26, 1.6), 0.6, "PlasticWhite", (0, 0, -0.8), C0=(0, 0.5, 0))
    for k in range(11):
        m.rbox((21, 0.9, 0.4), 0.1, "Dark", (0, -10 + k * 2, -1.65), wear=0)


@prop("complex")
def BathDoor(m):
    """A moulded six-panel door, 79 x 203 x 3.5, hinge edge at x = 0, faces at y = 0 and y = 3.5."""
    W, H, T = 79.0, 203.0, 3.5
    m.rbox((W, T - 1.4, H), 0.3, "DoorPaint", (W / 2, T / 2, H / 2), sub=10)
    xs = [0, 13, 35.5, 43.5, 66, W]
    zs = [0, 19, 74, 90, 155, 169, 191, H]
    def uv(P):
        return np.asarray(P)[:, [0, 2]] / [100, -100]

    def wear(P):
        C = np.zeros((len(P), 3))
        e = np.minimum(np.minimum(P[:, 0], W - P[:, 0]), np.minimum(P[:, 2], H - P[:, 2]))
        C[:, 2] = np.exp(-e / 1.5)
        C[:, 1] = 0.75 * np.exp(-P[:, 2] / 14) + 0.7 * np.exp(-np.hypot(P[:, 0] - 72, P[:, 2] - 96) / 11)     # kicks, hands
        return C
    for y, n in ((0.0, -1), (T, 1)):
        for i in range(5):
            for j in range(7):
                x0, x1, z0, z1 = xs[i], xs[i + 1], zs[j], zs[j + 1]
                if not (i in (1, 3) and j in (1, 3, 5)):
                    q = np.array([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], float)
                    m.quad(q, "DoorPaint", uv=uv(q), normal=(0, n, 0), n=(6, 8), C=wear)
                    continue
                loops = []          # an ogee down to the groove and a raised field back up
                for inset, dep, dark in ((0, 0, 0), (0.7, 0.25, 0.1), (1.5, 0.62, 0.55), (2.2, 0.62, 0.6), (4.6, 0.12, 0.0)):
                    a0, a1, b0, b1, yy = x0 + inset, x1 - inset, z0 + inset, z1 - inset, y - n * dep
                    loops.append((np.array([(a0, yy, b0), (a1, yy, b0), (a1, yy, b1), (a0, yy, b1)], float), dark))
                for (A, d0), (B, d1) in zip(loops[:-1], loops[1:]):
                    for k in range(4):
                        q = np.array([A[k], A[(k + 1) % 4], B[(k + 1) % 4], B[k]])
                        nn = np.cross(q[1] - q[0], q[3] - q[0])
                        nn = -nn if nn[1] * n < 0 else nn
                        m.add(q, [[0, 1, 2], [0, 2, 3]], np.tile(nn, (4, 1)), uv(q), "DoorPaint", [[d0, 0.3, 0], [d0, 0.3, 0], [d1, 0.3, 0], [d1, 0.3, 0]])
                m.quad(loops[-1][0], "DoorPaint", uv=uv(loops[-1][0]), normal=(0, n, 0), C=[0, 0.1, 0])
    for x in (0.0, W):          # the long edges
        m.quad([(x, 0, 0), (x, T, 0), (x, T, H), (x, 0, H)], "DoorPaint", normal=(x - 1, 0, 0), C=[0, 0.3, 0.8], n=(1, 10))
    for s, y in ((-1, 0.0), (1, T)):
        r = OUT if s > 0 else (0, 0, -OUT[2])
        m.lathe([(3.1, 0), (3.0, 0.5), (1.4, 1.0), (1.2, 3.4), (2.3, 4.4), (2.8, 5.8), (2.5, 7.2), (1.4, 7.9), (0, 8.0)], "Brass", 24, pos=(W - 6.5, y, 94), rot=r)
    for z in (22, 101, 182):
        m.rod((-0.3, -0.3, z - 4.5), (-0.3, -0.3, z + 4.5), 0.75, "Brass", 12)
        m.rbox((3.4, 0.25, 8.6), 0.08, "Brass", (1.7, -0.1, z))
