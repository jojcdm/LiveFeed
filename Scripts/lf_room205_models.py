# LIVE FEED - what lf_props_interior.py builds for room 205, part 1: the room's skin, curtains, bed and furniture.
# (Part 2, lf_room205_smalls.py: small things, wall fittings and the bathroom.)
# Frame and conventions: see lf_props_interior.py. Slots name the material instance: "Wood" -> MI_R205_Wood.
import math

import numpy as np

from lf_props_interior import Cloth, Mesh, Noise3, RNG, bez, box_col, cloth_mesh, floor_col, norm, prop, rotm, rrect, smooth, spline

# The room (its own frame): x 0..760, y 0..380, z 0..276; the bathroom takes x 475..760, y 0..225.
RX, RY, RZ = 760.0, 380.0, 276.0
PX, BX, PY, BY = 475.0, 485.0, 225.0, 215.0      # partition faces: bedroom side / bathroom side
DOOR = (250.0, 350.0, 210.0)                      # main door in the facade wall (y0, y1, height)
WIN = (30.0, 190.0, 95.0, 215.0)                  # window (y0, y1, z0, z1)
BDOOR = (90.0, 170.0, 205.0)                      # bathroom doorway in the partition
WAINS = 100.0
SKIN = 2.6                                        # wall finish in front of the structural wall
CHASE = (684.0, 155.0)                            # tub alcove: the tub's front face x, the stub wall's y


def cell(k, n=4):
    """A cell of the 4 x 4 labels sheet as a quad's UVs (v down). Corners run from +X to -X, and +X is on the right of someone facing
    the thing (Unreal is left-handed), so U starts at the cell's right edge (E2-04: print was mirrored)."""
    u, v, e = (k % n) / n, (k // n) / n, 0.004
    return ((u + 1 / n - e, v + 1 / n - e), (u + e, v + 1 / n - e), (u + e, v + e), (u + 1 / n - e, v + e))


# ---------------------------------------------------------------------------------------------------------------
# The shell
# ---------------------------------------------------------------------------------------------------------------
def _wall(m, a, b, z0, z1, slot, normal, u0=0.0, holes=(), off=0.0, step=12.0):
    """A wall sheet from a to b (plan points), subdivided, with rectangular holes (s0, s1, z0, z1) along it. UV in
    metres: u runs along the wall from u0, v down from the ceiling."""
    a, b, n = np.asarray(a, float), np.asarray(b, float), np.asarray(normal, float)
    L = np.linalg.norm(b - a)
    cs = sorted({0.0, L, *[h for H in holes for h in H[:2]]} | set(np.arange(step, L - 1, step)))
    cz = sorted({z0, z1, *[min(max(h, z0), z1) for H in holes for h in H[2:]]} | set(np.arange(z0 + step, z1 - 1, step)))
    s, z = np.meshgrid(cs, cz)
    p = a[None, None] + (b - a)[None, None] * (s / L)[..., None] + n[:2] * off
    P = np.concatenate([p, z[..., None]], -1)
    UV = np.stack([(s + u0) / 100, (RZ - z) / 100], -1)
    C = np.zeros(P.shape)
    # Dark where walls meet the ceiling, each other and the floor; hand height grime is in the material's mask.
    C[..., 0] = np.clip(np.exp(-np.minimum(s, L - s) / 9) * 0.35 + np.exp(-np.maximum(RZ - z, 0) / 8) * 0.35, 0, 0.5)
    C[..., 1] = np.clip(np.exp(-np.abs(z - z0) / 16) * 0.7, 0, 1)
    i = np.arange(s.size).reshape(s.shape)
    ms, mz = (s[:-1, :-1] + s[1:, 1:]) / 2, (z[:-1, :-1] + z[1:, 1:]) / 2
    ok = np.ones(ms.shape, bool)
    for h in holes:
        ok &= ~((ms > h[0]) & (ms < h[1]) & (mz > h[2]) & (mz < h[3]))
    q = [i[:-1, :-1][ok], i[:-1, 1:][ok], i[1:, 1:][ok], i[1:, :-1][ok]]
    F = np.concatenate([np.stack([q[0], q[1], q[2]], 1), np.stack([q[0], q[2], q[3]], 1)])
    m.add(P.reshape(-1, 3), F, np.repeat(n[None], s.size, 0), UV.reshape(-1, 2), slot, C.reshape(-1, 3))


N_, S_, E_, W_ = (0, -1, 0), (0, 1, 0), (-1, 0, 0), (1, 0, 0)    # normals: of the north wall (points south) and so on
BED_WALLS = [   # (from, to, normal, u0, holes): the bedroom's outline, u0 running round it so the marks never repeat
    ((0, RY), (RX, RY), N_, 0.0, ()),
    ((RX, RY), (RX, PY), E_, 760.0, ()),
    ((RX, PY), (PX, PY), S_, 915.0, ()),
    ((PX, PY), (PX, 0), E_, 1200.0, ((PY - BDOOR[1], PY - BDOOR[0], 0, BDOOR[2]),)),
    ((PX, 0), (0, 0), S_, 1425.0, ()),
    ((0, 0), (0, RY), W_, 1900.0, ((DOOR[0], DOOR[1], 0, DOOR[2]), (WIN[0], WIN[1], WIN[2], WIN[3]))),
]


@prop()
def Room_Walls(m):
    """Aged wallpaper above, wood panelling to a metre, in the bedroom; tile and paint in the bathroom."""
    for a, b, n, u0, holes in BED_WALLS:
        off = 0.4 if a[0] == b[0] == PX or a[1] == b[1] == PY else SKIN
        _wall(m, a, b, WAINS - 2, RZ + 3, "Wallpaper", n, u0, holes, off)
        _wall(m, a, b, 0, WAINS, "Panel", n, u0, holes, off + 0.7)
    # Bathroom: x BX..760, y 0..BY. Tile to 130 cm, to 205 round the tub; mildewed paint above.
    cx, cy = CHASE
    tile = [((BX, 0), (cx, 0), S_, 0.0, 130), ((cx, 0), (RX, 0), S_, cx - BX, 205), ((RX, 0), (RX, cy), E_, 275.0, 205),
            ((RX, cy), (cx, cy), N_, 430.0, 205), ((cx, cy), (cx, BY), E_, 506.0, 130), ((cx, BY), (BX, BY), N_, 566.0, 130),
            ((BX, BY), (BX, 0), W_, 765.0, 130)]
    for a, b, n, u0, h in tile:
        holes = ((BY - BDOOR[1], BY - BDOOR[0], 0, BDOOR[2]),) if n is W_ else ()
        o = SKIN if n is S_ or a[0] == b[0] == RX else 0.4
        _wall(m, a, b, 0, h, "BathTile", n, u0, holes, o + 0.6)
        _wall(m, a, b, h - 1, RZ + 3, "BathPaint", n, u0, holes, o)
        if not holes:   # the bullnose cap row on top of the tile
            n3 = np.array(n, float)
            A, B = np.array([*a, h], float) + n3 * (o + 0.6), np.array([*b, h], float) + n3 * (o + 0.6)
            prof = (0 * n3, n3 * 0.35 + [0, 0, -0.4], n3 * 0.35 + [0, 0, -4.5], [0, 0, -4.9])
            m.grid(np.stack([np.stack([A + t, B + t]) for t in prof]), "Porcelain", out=A - n3 * 50)
            m.quad([A - n3 * 1.2, B - n3 * 1.2, B, A], "Porcelain", normal=(0, 0, 1))


def _casing(m, face, sgn, y0, y1, h, slot, z0=0.0, sill=False):
    """Mitred flat casing on the wall plane x = face (facing sgn) round an opening."""
    prof = [(-0.2, 0), (1.5, 0), (1.9, 0.7), (1.9, 4.6), (1.2, 5.6), (1.2, 6.2), (-0.2, 6.2)]
    for side in ("l", "r", "t") + (("b",) if sill else ()):
        for k in range(len(prof)):
            (d0, w0), (d1, w1) = prof[k], prof[(k + 1) % len(prof)]

            def pt(d, w, e):
                x = face + sgn * d
                if side in "lr":
                    return (x, y0 - w if side == "l" else y1 + w, (z0 - (w if sill else 0)) if e == 0 else h + w)
                return (x, (y0 - w) if e == 0 else (y1 + w), h + w if side == "t" else z0 - w)
            q = np.array([pt(d0, w0, 0), pt(d0, w0, 1), pt(d1, w1, 1), pt(d1, w1, 0)])
            if np.linalg.norm(np.cross(q[1] - q[0], q[3] - q[0])) < 1e-6:
                continue
            c = np.array([face + sgn * 0.8, {"l": y0 - 3.1, "r": y1 + 3.1}.get(side, 0), {"t": h + 3.1, "b": z0 - 3.1}.get(side, 0)])
            ref = q.mean(0) - c
            ref[1 if side in "tb" else 2] = 0
            L = np.linalg.norm(q[1] - q[0]) / 100
            m.quad(q, slot, uv=((0, w0 / 100), (L, w0 / 100), (L, w1 / 100), (0, w1 / 100)), normal=ref, C=[0, 0, 0.8 if 0 < k < 5 else 0.2], n=(6, 1))


@prop()
def Room_Trim(m):
    """Baseboards, chair rail, ceiling angle, door and window casings with jambs."""
    base = [(0, 0), (1.5, 0), (1.5, 7.2), (1.1, 8.4), (0.5, 9.0), (0, 9.0)]
    rail = [(0, 0), (1.2, 0.6), (2.0, 1.6), (2.3, 2.6), (2.0, 3.6), (2.6, 4.2), (2.6, 5.2), (0, 5.4)]
    ang = [(-0.6, 0), (1.6, 0), (1.6, 0.25), (-0.35, 0.25), (-0.35, 2.2), (-0.6, 2.2)]
    o = SKIN + 0.7
    x0, x1, y0, y1, px, py = o, RX - o, o, RY - o, PX - 1.1, PY + 1.1
    def to3(path, z):
        return [(x, y, z) for x, y in path]
    long_run = [(x0, DOOR[1] + 7), (x0, y1), (x1, y1), (x1, py), (px, py), (px, BDOOR[1] + 7)]
    for path in (long_run, [(px, BDOOR[0] - 7), (px, y0), (x0, y0), (x0, DOOR[0] - 7)]):
        m.sweep(base, to3(path, 0.6), "Trim")
    for path in (long_run, [(px, BDOOR[0] - 7), (px, y0), (x0, y0), (x0, WIN[0] - 8)], [(x0, WIN[1] + 8), (x0, DOOR[0] - 7)]):
        m.sweep(rail, to3(path, WAINS - 2.5), "Trim")
    m.sweep(ang, to3([(x0, y1), (x1, y1), (x1, py), (px, py), (px, y0), (x0, y0), (x0, y1)], RZ - 0.3), "TileGrid", sharp=20)
    _casing(m, SKIN, 1, *DOOR, "Trim")
    _casing(m, PX - 0.4, -1, *BDOOR, "TrimPaint")
    _casing(m, BX + 1.0, 1, *BDOOR, "TrimPaint")
    _casing(m, SKIN, 1, WIN[0], WIN[1], WIN[3], "Trim", z0=WIN[2], sill=True)
    # Jambs and stops of the bathroom doorway; reveals and the inside sash frame of the window.
    for y, s in ((BDOOR[0], 1), (BDOOR[1], -1)):
        m.rbox((12.6, 2.0, BDOOR[2]), 0.25, "TrimPaint", (480, y + s * 0.6, BDOOR[2] / 2), sub=6, uvrot=True)
        m.rbox((3.4, 1.0, BDOOR[2]), 0.2, "TrimPaint", (477, y + s * 2.0, BDOOR[2] / 2), sub=2, uvrot=True)
    m.rbox((12.6, BDOOR[1] - BDOOR[0], 2.0), 0.25, "TrimPaint", (480, 130, BDOOR[2] - 0.6), sub=4)
    m.rbox((12, BDOOR[1] - BDOOR[0], 0.9), 0.4, "Brass", (480, 130, 0.9))    # threshold strip
    for y, s in ((WIN[0], 1), (WIN[1], -1)):
        m.quad([(-9, y, WIN[2]), (SKIN, y, WIN[2]), (SKIN, y, WIN[3]), (-9, y, WIN[3])], "TrimPaint", normal=(0, s, 0))
        m.rbox((2.4, 3.4, WIN[3] - WIN[2]), 0.3, "Aluminium", (-7.6, y + s * 1.7, (WIN[2] + WIN[3]) / 2))
    m.quad([(-9, WIN[0], WIN[3]), (SKIN, WIN[0], WIN[3]), (SKIN, WIN[1], WIN[3]), (-9, WIN[1], WIN[3])], "TrimPaint", normal=(0, 0, -1))
    m.rbox((14.5, WIN[1] - WIN[0] + 14, 2.4), 0.6, "Trim", (0, 110, WIN[2] - 0.6), sub=4)          # the inside sill
    for z in (WIN[2] + 2.2, WIN[3] - 1.7):
        m.rbox((2.4, WIN[1] - WIN[0], 3.4), 0.3, "Aluminium", (-7.6, 110, z))
    m.rbox((2.6, 4.2, WIN[3] - WIN[2]), 0.3, "Aluminium", (-7.0, 110, (WIN[2] + WIN[3]) / 2))
    m.rbox((1.4, 2.0, 9), 0.4, "Aluminium", (-5.2, 110, 150))


@prop()
def Room_Ceiling(m):
    """A 2 ft lay-in ceiling over the bedroom: most tiles clean, four stained, one sagging wet, one knocked askew."""
    R, T, z = RNG(5), 61.0, RZ
    x0, y0 = 9.0, 12.0     # the grid starts off the corner, so the edge tiles are cut
    bad = {(3, 4): 10, (4, 4): 11, (8, 5): 12, (6, 1): 13}
    for i in range(-1, 13):
        for j in range(-1, 7):
            ax, bx = max(x0 + i * T, 0), min(x0 + (i + 1) * T, RX)
            ay, by = max(y0 + j * T, 0), min(y0 + (j + 1) * T, RY)
            if bx - ax < 1 or by - ay < 1 or (ax >= PX - 1 and by <= PY + 1):
                continue
            c = bad.get((i, j), R.randint(0, 10))
            fl = R.randint(0, 2, 2) if c < 10 else (0, 0)
            sag = {10: 2.4, 11: 6.5}.get(c, R.uniform(0, 0.5))
            n = 14 if sag > 1 else 2
            s, t = np.meshgrid(np.linspace(0, 1, n + 1), np.linspace(0, 1, n + 1))
            fx, fy = (ax + (bx - ax) * s - (x0 + i * T)) / T, (ay + (by - ay) * t - (y0 + j * T)) / T
            zz = z - sag * (16 * s * (1 - s) * t * (1 - t)) ** 0.7 + R.uniform(0, 0.3)
            if (i, j) == (5, 2):
                zz = z + 3.0 * s + 0.6     # pushed up at one edge: somebody has been up there
            uu, vv = np.where(fl[0], 1 - fx, fx), np.where(fl[1], 1 - fy, fy)
            e = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy))
            C = np.zeros(s.shape + (3,))
            C[..., 0] = np.exp(-e * T / 2.5) * 0.35
            m.grid(np.stack([ax + (bx - ax) * s, ay + (by - ay) * t, zz], -1), "CeilingTile",
                   uv=np.stack([(c % 4 + 0.004 + uu * 0.992) / 4, (c // 4 + 0.004 + vv * 0.992) / 4], -1), out=(380, 190, 900), C=C)
    tee = [(-1.2, -0.35), (1.2, -0.35), (1.2, 0.1), (-1.2, 0.1)]
    for i in range(13):
        x = x0 + i * T
        if x < RX:
            m.sweep(tee, [(x, PY if x > PX else 0, z), (x, RY, z)], "TileGrid")
    for j in range(7):
        y = y0 + j * T
        if y < RY:
            m.sweep(tee, [(0, y, z - 0.02), (RX if y > PY else PX, y, z - 0.02)], "TileGrid")


@prop()
def Room_Carpet(m):
    """The carpet: flattened paths, a loose ripple, dirt by the door and the bed. UV in metres."""
    ns = Noise3(8)
    path = np.array([(5, 300), (90, 270), (200, 165), (330, 110), (475, 130)], float)
    for ax, bx, ay, by in ((0, PX, 0, RY), (PX, RX, PY, RY)):
        X, Y = np.meshgrid(np.linspace(ax, bx, int((bx - ax) / 6) + 1), np.linspace(ay, by, int((by - ay) / 6) + 1))
        z = 1.1 + (ns.fbm(np.stack([X, Y, 0 * X], -1) / 45) - 0.5) * 0.5
        d = (X - 150) * 0.35 + (Y - 205) * 0.94 + 6 * np.sin(X / 23)          # a buckle running from the window to the bed
        z += 1.5 * np.exp(-(d / 4.5) ** 2) * smooth(40, 80, X) * smooth(205, 150, X)
        D = np.full(X.shape, 1e9)
        for a, b in zip(path[:-1], path[1:]):
            t = np.clip(((X - a[0]) * (b - a)[0] + (Y - a[1]) * (b - a)[1]) / ((b - a) @ (b - a)), 0, 1)
            D = np.minimum(D, np.hypot(X - a[0] - t * (b - a)[0], Y - a[1] - t * (b - a)[1]))
        C = np.zeros(X.shape + (3,))
        C[..., 1] = np.clip(0.65 * np.exp(-(D / 42) ** 2) + 0.5 * np.exp(-np.hypot(X, Y - 300) / 55), 0, 1)
        C[..., 0] = 0.45 * np.exp(-np.minimum(np.minimum(X, RX - X), np.minimum(Y, RY - Y)) / 7)
        m.grid(np.stack([X, Y, z], -1), "Carpet", uv=np.stack([X, Y], -1) / 100, out=(380, 190, -500), C=C)


@prop()
def Room_BathFloor(m):
    X, Y = np.meshgrid(np.linspace(BX, RX, 47), np.linspace(0, BY, 37))
    C = np.zeros(X.shape + (3,))
    e = np.minimum(np.minimum(X - BX, RX - X), np.minimum(Y, BY - Y))
    C[..., 0] = 0.5 * np.exp(-e / 5)
    # Grime round the toilet's foot, along the tub and into the corners.
    C[..., 1] = np.clip(np.exp(-e / 12) * 0.8 + 0.9 * np.exp(-np.hypot(X - 636, Y - 32) / 16) + 0.8 * np.exp(-np.abs(X - CHASE[0]) / 7), 0, 1)
    uv = np.stack([X, Y], -1) / 100
    m.grid(np.stack([X, Y, 0 * X + 1.1], -1), "BathFloor", uv=uv, out=(600, 100, -500), C=C)
    m.grid(np.stack([X, Y, 0 * X + RZ], -1), "BathPaint", uv=uv + 9, out=(600, 100, 900), C=C * [1, 0.5, 0])


@prop()
def Room_PeelFlaps(m):
    """Strips of wallpaper that have let go at the top and curl down off the wall."""
    R = RNG(3)
    yn, xp = RY - SKIN, PX - 0.4
    for x, y, n, w, L, z in ((128, yn, N_, 17, 46, 252), (146, yn, N_, 9, 25, 247), (430, yn, N_, 13, 30, 262), (xp, 196, E_, 14, 38, 258),
                             (xp, 40, E_, 10, 22, 240), (705, yn, N_, 20, 60, 268), (250, SKIN, S_, 15, 34, 250)):
        t = np.linspace(0, 1, 16)
        ang = np.radians(90 - 165 * smooth(0, 1, t))        # from its lower edge the sheet folds outwards and over
        out = np.concatenate([[0], np.cumsum(np.cos(ang))[:-1]]) * L / 16 * 0.55
        up = np.concatenate([[0], np.cumsum(np.sin(ang))[:-1]]) * L / 16
        s = np.linspace(-0.5, 0.5, 9)[:, None]
        nn, sd = np.array(n, float), np.array([abs(n[1]), abs(n[0]), 0], float)
        ww = w * (0.65 + 0.35 * np.cos(t * 2.2)) + R.uniform(-1, 1, 16)
        P = np.stack([np.array([x, y, z - L * 0.5]) + nn * (0.3 + o) + np.array([0, 0, u]) + sd * (s * q) + nn * (s ** 2 * 3 * k)
                      for o, u, q, k in zip(out, up, ww, t)])
        m.grid(P, "PaperBack", both=True, C=[0.1, 0.5, 0])


# ---------------------------------------------------------------------------------------------------------------
# Curtains
# ---------------------------------------------------------------------------------------------------------------
def drape(m, slot, y0, y1, ztop, zbot, depth, pleat, seed, droop=None, flare=1.0, dirt=0.5, x0=0.0, cols=16, rows=44):
    """Pinch-pleated cloth hanging in the y-z plane, its folds opening and wandering on the way down."""
    R, ns = RNG(seed), Noise3(seed)
    W = y1 - y0
    k = max(int(W / pleat), 2)
    n = k * cols + 1
    t = np.linspace(0, 1, n)
    v = np.linspace(0, 1, rows) ** 0.9
    ph = np.cumsum(np.concatenate([[0], np.repeat(R.uniform(0.75, 1.25, k), cols)]))
    ph = ph / ph[-1] * k * 2 * math.pi
    amp = np.interp(t, np.linspace(0, 1, k + 1), R.uniform(0.7, 1.25, k + 1))
    P, C = np.zeros((rows, n, 3)), np.zeros((rows, n, 3))
    q = lambda a, b, c: ns(np.stack([t * a, np.full(n, b), np.full(n, float(c))], -1)) - 0.5
    for r, vv in enumerate(v):
        wander = q(5, vv * 1.7, 0) * 1.3 * vv
        f = np.sin(ph + wander)
        sharp = np.sign(f) * np.abs(f) ** (1.6 - 0.9 * vv)                       # pinched at the top, rounder below
        x = x0 + depth * amp * (0.55 + 0.25 * vv * flare) * sharp + q(3, vv * 2, 5) * 3 * vv
        y = y0 + W * t + np.cos(ph + wander) * pleat * 0.16 * (0.3 + vv) + q(2, vv * 1.3, 9) * 5 * vv
        z = np.full(n, ztop + (zbot - ztop) * vv)
        if droop:                                                                # a corner off its hooks
            c, w, d = droop
            g = np.exp(-((t - c) / w) ** 2) * (1 - vv)
            z = z - d * g * math.sqrt(1 - vv)
            x = x + 4 * g
        P[r] = np.stack([x, y, z + q(6, 0, 1) * 2 * vv], -1)
        C[r, :, 0] = np.clip(0.55 * smooth(0.1, -1.0, sharp), 0, 0.55)           # the folds' valleys
        C[r, :, 0] = np.clip(C[r, :, 0] + 0.35 * (abs((ztop - zbot) * (1 - vv) - 9.0) < 2.0), 0, 0.7)    # the hem's seam, 9 cm up
        C[r, :, 1] = np.clip(dirt * (smooth(0.75, 1.0, vv) + 0.35 * (q(4, vv * 3, 2) + 0.5)), 0, 1)
    s = np.concatenate([[0], np.linalg.norm(np.diff(P[0], axis=0), axis=1).cumsum()]) * 1.5 / 100
    m.grid(P, slot, uv=np.stack(np.meshgrid(s, v * (ztop - zbot) / 100), -1), C=C, both=True)


@prop()
def Room_Curtains(m):
    """Heavy old drapes either side of the window, a third of it left open; brass rod, rings and brackets."""
    drape(m, "Curtain", 12, 84, 230, 64, 4.4, 8.5, 11, droop=(0.9, 0.10, 9), x0=14.5)
    drape(m, "Curtain", 139, 212, 230, 64, 4.6, 8.0, 12, x0=14.5)
    m.rod((14.5, 4, 232.5), (14.5, 222, 232.5), 1.1, "Brass", 14)
    for y in (4, 222):
        m.lathe([(0, -1.8), (1.4, -1.2), (2.0, 0), (1.4, 1.2), (0, 1.8)], "Brass", 14, pos=(14.5, y, 232.5), rot=(0, 0, 90))
    for y in (9, 110, 217):
        m.rod((SKIN, y, 232.5), (14.5, y, 232.5), 0.5, "Brass", 8)
        m.rbox((0.5, 3, 7), 0.2, "Brass", (SKIN + 0.3, y, 232.5))
    t = np.linspace(0, 2 * math.pi, 12, endpoint=False)
    for y in [*np.linspace(13, 83, 9), *np.linspace(140, 211, 9)]:
        m.tube(np.stack([14.5 + 1.6 * np.cos(t), y + 0 * t, 232.0 + 1.6 * np.sin(t)], -1), 0.14, "Brass", 5, closed=True)


@prop()
def ShowerCurtain(m):
    """Vinyl curtain on rings, pushed two thirds shut, mildewed along the hem. Frame: rod along y at x = 0, floor z = 0."""
    drape(m, "ShowerVinyl", 4, 88, 195.5, 24, 3.6, 10.5, 21, flare=1.3, dirt=0.9, droop=(0.36, 0.07, 10))
    m.rod((0, 0, 198.5), (0, 152, 198.5), 1.25, "Chrome", 16)
    for y in (0.6, 151.4):
        m.lathe([(3.2, 0), (3.2, 0.5), (1.9, 1.4), (1.3, 1.6)], "Chrome", 20, pos=(0, y, 198.5), rot=(0, 0, 90 if y > 5 else -90))
    t = np.linspace(0, 2 * math.pi, 14, endpoint=False)
    for y in np.linspace(6, 86, 8):
        if abs(y - 35) > 5:
            m.tube(np.stack([2.0 * np.cos(t), y + 0.4 * np.cos(t), 197.6 + 2.6 * np.sin(t)], -1), 0.16, "Chrome", 6, closed=True)


# ---------------------------------------------------------------------------------------------------------------
# The bed, in the room's frame: headboard against the north wall.
# ---------------------------------------------------------------------------------------------------------------
BED = (214.0, 366.0, 172.0, 372.0)     # mattress x0, x1, y0 (foot), y1 (head)
BED_TOP = 57.0


@prop("complex")
def Room_BedFrame(m):
    x0, x1, y0, y1 = BED
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    m.rbox((164, 3.0, 62), 0.6, "Wood", (cx, 374.2, 74), sub=8)            # headboard: a framed panel screwed to the wall
    for x in (cx - 79, cx + 79):
        m.rbox((7, 4.4, 64), 0.8, "Wood", (x, 373.4, 74), sub=4, uvrot=True)
    m.rbox((168, 5.2, 6), 1.2, "Wood", (cx, 373.2, 107), sub=10)
    m.rbox((151, 4.0, 5), 0.8, "Wood", (cx, 373.6, 47), sub=8)
    for x in (x0 + 5, x1 - 5):                                              # steel frame, legs, glides
        m.rbox((3.5, 190, 3.5), 0.3, "DarkSteel", (x, cy, 15.5), sub=4)
        for y in (y0 + 14, cy, y1 - 14):
            m.rod((x, y, 1), (x, y, 15), 1.5, "DarkSteel", 12)
            m.lathe([(2.6, 0), (2.8, 0.6), (2.0, 2.2), (1.5, 2.6)], "Rubber", 14, (x, y, 1))
    ns = Noise3(6)

    def soft(P):
        return P + (ns.fbm(P / 22)[:, None] - 0.5) * np.array([1.6, 1.6, 1.4])
    m.rbox((150, 198, 18), 2.5, "Ticking", (cx, cy, 26.5), sub=14, fn=soft, C0=(0, 0.35, 0), wear=0)
    mm = Mesh("mattress")                                                   # pushed a little out of line; piped edges
    mm.rbox((152, 200, 21), 4.5, "Sheet", sub=24, fn=lambda P: soft(P + 90) - 90, wear=0, C0=(0, 0.15, 0))
    for z in (-9.2, 9.2):
        mm.tube(rrect(0, 0, z, 150, 198, 7), 0.55, "Ticking", 7, closed=True)
    m.merge(mm, (cx, cy - 1.5, 46), rotm(1.6))


@prop("complex")
def Room_Bedspread(m):
    """The spread, pulled half off towards the window side and the foot: solved cloth over the mattress."""
    x0, x1, y0, y1 = BED
    s, h, w = 3.4, 70, 74
    cx, cy = (x0 + x1) / 2 - 13, y0 + 62
    X, Y = np.meshgrid((np.arange(w) - w / 2) * s, (np.arange(h) - h / 2) * s)
    ns, a = Noise3(41), math.radians(6)
    # Gathered along its length before it is let go, so the slack has to fold; turned a few degrees.
    P = np.stack([cx + (X * math.cos(a) - Y * math.sin(a)) * 0.955, cy + (X * math.sin(a) + Y * math.cos(a)) * 0.86, 0 * X], -1)
    P[..., 2] = 64 + 10 * np.abs(np.sin(Y / 13 + 1.6 * ns(np.stack([X / 40, Y / 40, 0 * X], -1)))) + 4 * ns.fbm(np.stack([X / 18, Y / 18, 0 * X], -1))
    cl = Cloth(P, s, bend=0.45, shear=0.7)
    cl.solve([box_col((x0, y0 - 1, 17), (x1, y1, BED_TOP), 4.5), floor_col(1.4)], 420, 14, damp=0.975, friction=0.5, thick=0.9)
    cloth_mesh(m, cl, "Bedspread", s=s, dirt=lambda P: np.clip(0.65 * np.exp(-np.maximum(P[..., 2] - 2, 0) / 9) + 0.5 * smooth(0.62, 0.8, ns.fbm(P / 30)), 0, 1))


@prop("complex")
def Room_TopSheet(m):
    """The top sheet, thrown back towards the head and over the far side."""
    x0, x1, y0, y1 = BED
    s, h, w = 3.0, 46, 66
    X, Y = np.meshgrid((np.arange(w) - w / 2) * s, (np.arange(h) - h / 2) * s)
    ns, a = Noise3(77), math.radians(-9)
    P = np.stack([306 + (X * math.cos(a) - Y * math.sin(a)) * 0.93, 297 + (X * math.sin(a) + Y * math.cos(a)) * 0.50, 0 * X], -1)
    P[..., 2] = 66 + 14 * np.abs(np.sin(Y / 10 + 2.4 * ns(np.stack([X / 30, Y / 45, 0 * X], -1)))) + 5 * ns.fbm(np.stack([X / 14, Y / 14, 0 * X], -1))
    cl = Cloth(P, s, bend=0.2, shear=0.6)
    cl.solve([box_col((x0, y0, 17), (x1, y1, BED_TOP), 4.5), floor_col(1.4)], 380, 12, damp=0.97, friction=0.55, thick=1.9)
    cloth_mesh(m, cl, "Sheet", s=s, dirt=lambda P: np.clip(0.2 + 0.7 * smooth(0.6, 0.78, ns.fbm(P / 24)), 0, 1))


def _pillow(m, seed, w=68.0, d=46.0, puff=1.0, dent=((0.1, 0.0), 15, 7), slot="Pillow"):
    """Two sewn sheets blown up by a pressure and let settle on the bed with a head's dent in it."""
    s = 2.2
    nx, ny = int(w / s), int(d / s)
    X, Y = np.meshgrid((np.arange(nx) - (nx - 1) / 2) * s, (np.arange(ny) - (ny - 1) / 2) * s)
    ns = Noise3(seed)
    A = Cloth(np.stack([X, Y, 4 + 0.6 * ns.fbm(np.stack([X / 6, Y / 6, 0 * X], -1))], -1), s, bend=0.35)
    B = Cloth(np.stack([X, Y, 2 + 0 * X], -1), s, bend=0.35)
    rim = np.ones(X.shape, bool)
    rim[1:-1, 1:-1] = False
    (dx, dy), dr, dd = dent
    for k in range(170):
        for c, sg in ((A, 1), (B, -1)):
            n = norm(np.cross(np.gradient(c.P, axis=1), np.gradient(c.P, axis=0)))
            pr = 5200 * puff * np.clip((10.5 - np.mean(A.P[..., 2] - B.P[..., 2])) / 6, 0, 1) + 300
            c.V += n * sg * pr / 60
            if k > 110 and sg > 0:
                r = np.hypot(c.P[..., 0] - dx * w, (c.P[..., 1] - dy * d) * 1.2)
                c.V[..., 2] -= 60 * np.exp(-(r / dr) ** 2) * dd / 7
            c.solve([floor_col(0)], 1, 8, g=-350, damp=0.93, friction=0.3, thick=0.2)
        mid = (A.P[rim] + B.P[rim]) / 2      # sewn together round the rim
        A.P[rim], B.P[rim] = mid, mid
        low = (A.P[..., 2] < B.P[..., 2] + 0.2) & ~rim
        A.P[..., 2] = np.where(low, B.P[..., 2] + 0.2, A.P[..., 2])
    for c, sg in ((A, 1), (B, -1)):
        cloth_mesh(m, c, slot, s=s, both=False, dirt=lambda P: np.clip(0.15 + 0.75 * smooth(0.55, 0.75, ns.fbm(P / 13)), 0, 1))
        p = m.parts[-1]
        if p[1][:, 2].mean() * sg < 0:
            p[1], p[4] = -p[1], p[4][:, ::-1]
    m.tube(np.concatenate([A.P[0], A.P[1:, -1], A.P[-1, -2::-1], A.P[-2:0:-1, 0]]), 0.28, slot, 5, closed=True)


@prop("box")
def PillowA(m):
    _pillow(m, 5)


@prop("box")
def PillowB(m):
    _pillow(m, 9, w=64, d=44, puff=0.8, dent=((-0.12, 0.05), 13, 10))


# ---------------------------------------------------------------------------------------------------------------
# Furniture (wall at y = 0, facing +Y)
# ---------------------------------------------------------------------------------------------------------------
def _handle(m, c, w=9.0):
    """A drooping brass bail pull on two roses."""
    for s in (-1, 1):
        m.lathe([(1.1, 0), (1.1, 0.25), (0.6, 0.5), (0.5, 1.4), (0, 1.5)], "Brass", 12, pos=(c[0] + s * w / 2, c[1], c[2]), rot=(0, 0, -90))
    p = [(-w / 2, 1.2, 0), (-w / 2 + 0.6, 1.7, -2.2), (0, 1.9, -2.9), (w / 2 - 0.6, 1.7, -2.2), (w / 2, 1.2, 0)]
    m.tube(spline(np.array(p) + c, 5), 0.28, "Brass", 8)


def _cabinet(m, W, D, H, cols, rows, pull, over=1.2, kick=8.0):
    """A case with real, separate drawer fronts. pull: {(col, row): cm open}."""
    m.rbox((W, D, 2.4), 0.5, "Wood", (0, D / 2, H - 1.2), sub=8)
    body = W - 2 * over
    for x in (-body / 2 + 1, body / 2 - 1):
        m.rbox((2, D - 1.5, H - 2.4), 0.3, "Wood", (x, D / 2 - 0.7, (H - 2.4) / 2), sub=4, uvrot=True)
    m.rbox((body - 4, 1.2, H - 2.6), 0.1, "Wood", (0, 0.8, (H - 2.6) / 2))
    m.rbox((body - 4, 1.8, kick), 0.2, "Wood", (0, D - 4, kick / 2))
    m.rbox((body - 4, D - 3, 1.6), 0.2, "Wood", (0, D / 2 - 0.5, kick + 0.4))
    cw, rh = (body - 4) / cols, (H - 2.4 - kick - 1.2) / rows
    for c in range(cols + 1):
        m.rbox((1.8, 2, H - kick - 2.4), 0.2, "Wood", (-body / 2 + 2 + c * cw, D - 2.4, kick + (H - kick - 2.4) / 2), uvrot=True)
    for r in range(rows + 1):
        m.rbox((body - 4, 2, 1.4), 0.2, "Wood", (0, D - 2.4, kick + 0.9 + r * rh))
    m.quad([(-body / 2 + 2, 4, kick + 2), (body / 2 - 2, 4, kick + 2), (body / 2 - 2, 4, H - 3), (-body / 2 + 2, 4, H - 3)], "Dark", normal=(0, 1, 0))
    for c in range(cols):
        for r in range(rows):
            o = pull.get((c, r), 0.0)
            mm = Mesh("drawer")
            mm.rbox((cw - 1.0, 1.9, rh - 1.0), 0.45, "Wood", sub=4)
            mm.rbox((cw - 7, 0.8, rh - 6), 0.35, "Wood", (0, 1.0, 0), sub=2)               # raised field
            if o > 1.5:                                                                     # the drawer's box
                for sx in (-1, 1):
                    mm.rbox((1.1, o + 6, rh - 5), 0.15, "Plywood", (sx * (cw / 2 - 2.2), -(o + 6) / 2 - 0.6, -0.8))
                mm.rbox((cw - 5, o + 6, 0.6), 0.1, "Plywood", (0, -(o + 6) / 2 - 0.6, -rh / 2 + 2.6))
            for hx in ((-cw / 4, cw / 4) if cw > 60 else (0,)):
                _handle(mm, np.array((hx, 1.5, 1.2)))
            m.merge(mm, (-body / 2 + 2 + (c + 0.5) * cw, D - 0.6 + o, kick + 0.9 + (r + 0.5) * rh), (0.8 if o >= 1 else 0, 0, 0))


@prop("complex", dirt=0.5, dirt_h=8)
def Dresser(m):
    _cabinet(m, 160, 46, 77, 2, 3, {(0, 1): 9.0, (1, 0): 5.0, (1, 2): 0.8})


@prop("complex", dirt=0.5, dirt_h=8)
def Nightstand(m):
    _cabinet(m, 50, 42, 57, 1, 2, {(0, 1): 2.5})


@prop("complex", dirt=0.4, dirt_h=8)
def Table(m):
    """Round laminate table on a steel pedestal, its edge band chipped."""
    m.lathe([(0, 71.2), (35, 71.2), (36.6, 71.6), (37.0, 72.4), (37.0, 73.6), (36.5, 74.4), (35.4, 74.8), (0, 74.8)], "Laminate", 56, sharp=50, C=[0, 0, 0.15])
    m.lathe([(3.1, 3), (3.1, 69), (9, 70.5), (9, 71.2)], "DarkSteel", 24)
    for k in range(4):
        c, s = math.cos(math.radians(45 + k * 90)), math.sin(math.radians(45 + k * 90))
        m.tube(spline([(3 * c, 3 * s, 9), (15 * c, 15 * s, 7), (28 * c, 28 * s, 2.6)], 6), np.linspace(2.2, 1.4, 13), "DarkSteel", 10)
        m.lathe([(1.8, 0), (1.8, 1.2), (1.2, 2.4)], "Rubber", 12, (28 * c, 28 * s, 0))


@prop("complex")
def Chair(m):
    """Chromed tube chair with a cracked vinyl seat and back, standing at the origin (placed on its side)."""
    ns = Noise3(2)
    for s in (-1, 1):
        m.tube(bez((s * 20, 20, 1), (s * 20, 19, 22), (s * 20, 18, 44), n=6), 1.15, "Chrome", 12)
        m.tube(spline([(s * 20, 18.6, 40), (s * 20, 14, 43.5), (s * 20, -14, 43.5), (s * 19.6, -21, 50), (s * 19, -26, 84)], 8), 1.15, "Chrome", 12)
        m.tube(np.linspace((s * 20, -15, 43), (s * 20, -24, 1), 5), 1.15, "Chrome", 12)
        for y in (20, -24):
            m.lathe([(1.5, 0), (1.6, 2.4), (1.2, 2.6)], "Rubber", 12, (s * 20, y, 0))
    for y in (19, -20):
        m.rod((-20, y, 20), (20, y, 20), 0.9, "Chrome", 10)

    def pad(P):
        q = P.copy()
        q[:, 2] += 1.6 * (1 - (P[:, 0] / 22) ** 2) * (1 - (P[:, 1] / 21) ** 2) * (P[:, 2] > 0) + (ns.fbm(P / 7) - 0.5) * 0.8
        return q
    for size, pos, rot in (((44, 42, 6.5), (0, 0, 47.5), (0, 0, 0)), ((42, 30, 4.5), (0, -25.5, 72), (0, 0, 97))):
        mm = Mesh("pad")
        mm.rbox(size, 2.2, "Vinyl", sub=12, fn=pad)
        mm.tube(rrect(0, 0, 0, size[0] + 0.3, size[1] + 0.3, 3.0), 0.45, "Vinyl", 6, closed=True)
        m.merge(mm, pos, rot)


@prop("box")
def MiniFridge(m):
    m.rbox((47, 44, 80), 1.8, "Enamel", (0, 22, 42), sub=4)
    m.rbox((46.4, 4.5, 62), 1.5, "Enamel", (0, 47, 33), sub=4)
    m.rbox((46.4, 4.5, 15), 1.5, "Enamel", (0, 47, 73.5), sub=3)
    for z, h in ((52, 14), (72, 8)):
        m.rbox((2.2, 2.2, h), 0.8, "Chrome", (-20, 50.5, z))
    for x in (-19, 19):
        for y in (6, 40):
            m.rod((x, y, 0), (x, y, 2.5), 1.6, "Rubber", 10)


@prop("box")
def Microwave(m):
    m.rbox((46, 33, 26), 1.2, "Enamel", (0, 16.5, 14), sub=3)
    m.rbox((33, 1.6, 23.5), 0.5, "Dark", (-5.8, 33.4, 14))
    m.rbox((10.8, 1.4, 23.5), 0.4, "Dark", (16.6, 33.3, 14))
    m.rbox((1.4, 2.4, 18), 0.6, "Enamel", (9.6, 35.2, 14))
    m.quad([(20.8, 34.06, 4), (12.4, 34.06, 4), (12.4, 34.06, 24), (20.8, 34.06, 24)], "Labels", uv=cell(10), normal=(0, 1, 0))


@prop()
def Room_Closet(m):
    """The alcove behind the bathroom: a shelf, a rail and bent wire hangers."""
    m.rbox((30, 152, 2.2), 0.3, "Wood", (742, 302, 182), sub=3)
    m.rod((728, 226.5, 170), (728, 377, 170), 1.3, "Chrome", 14)
    for y in (227, 376.5):
        m.rbox((3.5, 1.2, 12), 0.3, "Chrome", (728, y, 172))
    R = RNG(12)
    hook = spline([(0, 0, -5.4), (0, 0, -2.4), (-1.5, 0, -1), (-1.2, 0, 0.9), (0, 0, 1.6), (1.4, 0, 0.8)], 5)
    for y in (247, 256, 262, 290, 331, 338, 345):
        s = 20 + R.uniform(-1, 1)
        body = np.array([(0, 0, -5.4), (0, s, -15), (0, s - 1, -16.4), (0, 0, -16.6 - R.uniform(0, 2)), (0, 1 - s, -16.4), (0, -s, -15), (0, 0, -5.4)])
        for p, r in ((hook, rotm()), (body, rotm(90 + R.uniform(-25, 25)))):
            m.tube(p @ r.T + [728, y, 170.0], 0.14, "Chrome", 5)


@prop("box")
def Ptac(m):
    """The through-wall heater / air conditioner's room cabinet: 104 x 21 x 41, beige plastic gone yellow."""
    W, D, H = 104.0, 21.0, 41.0
    m.rbox((W, D, H), 1.6, "Beige", (0, D / 2, H / 2), sub=6)
    m.rbox((W - 5, 2.6, 24), 1.0, "Beige", (0, D + 0.7, 14), sub=4)                       # the removable front
    for k in range(13):                                                                    # intake slots low down
        m.rbox((W - 14, 0.5, 0.75), 0.2, "Dark", (0, D + 1.95, 5 + k * 1.25), wear=0)
    m.quad([(-W / 2 + 5, 4, H + 0.06), (W / 2 - 24, 4, H + 0.06), (W / 2 - 24, D - 3, H + 0.06), (-W / 2 + 5, D - 3, H + 0.06)], "Dark", normal=(0, 0, 1))
    for k in range(30):                                                                    # discharge grille on top
        m.rbox((0.5, D - 7, 1.0), 0.2, "Beige", (-W / 2 + 6 + k * 2.5, D / 2 + 0.5, H + 0.45))
    for y in (4, D / 2, D - 3):
        m.rbox((W - 28, 0.8, 1.1), 0.2, "Beige", (-9.5, y, H + 0.5))
    m.rbox((17, D - 7, 0.8), 0.3, "Beige", (W / 2 - 13, D / 2, H + 0.4))                   # controls
    for x in (W / 2 - 18, W / 2 - 9):
        m.lathe([(1.6, 0), (1.6, 1.4), (1.3, 1.7), (0, 1.7)], "Dark", 18, (x, D / 2 + 1, H + 0.8))
    m.quad([(8, D + 2.05, 21), (-8, D + 2.05, 21), (-8, D + 2.05, 23.5), (8, D + 2.05, 23.5)], "Labels", uv=cell(13), normal=(0, 1, 0))
    m.tube(spline([(W / 2 - 2, 6, 8), (W / 2 + 6, 4, 3), (W / 2 + 13, 2.5, 8), (W / 2 + 16, 1.2, 17)]), 0.45, "Rubber", 8)
