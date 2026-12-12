# LIVE FEED - exterior props and textures for the Bluebird Motor Inn (realism loop, 2026-12-11).
#
# Two halves in one file:
#   python Scripts/lf_props_exterior.py            (plain Python with numpy, Pillow, OpenCV) writes the sources:
#       Saved/Exterior/src/*.obj   meshes in cm, Z up, weighted normals, hard edges over 40 degrees, UVs in metres
#       Saved/Exterior/src/*.png   decal sheet, rain beads, number plates, signs and machine fronts
#   import lf_props_exterior in the editor: mesh(name) / texture(name) import a source once into
#       /Game/LiveFeed/Motel/Exterior/{Meshes,Tex} and again whenever the source is newer than the asset.
# Everything is made here from scratch; the names on signs and plates are invented.
#
# Frames: wall items (AC unit, door hardware, window frame, fixtures) have X along the wall, -Y out of the wall, Z up,
# which is the map script's facade frame. Ground items stand on Z = 0.
import math
import os
import random
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Saved", "Exterior", "src")
DEST = "/Game/LiveFeed/Motel/Exterior"


# ===============================================================================================================
# Plain Python: mesh building
# ===============================================================================================================
class Mesh:
    def __init__(self):
        self.v, self.f, self.smooth = [], [], 40.0

    def add(self, verts, faces, xf=None):
        n = len(self.v)
        self.v += [xf(p) if xf else tuple(p) for p in verts]
        self.f += [tuple(i + n for i in f) for f in faces]
        return self

    def merge(self, o, xf=None):
        return self.add(o.v, o.f, xf)

    def box(self, c, s, b=0.0, xf=None):
        """A box centred on c, size s, edges chamfered by b."""
        h = [k / 2.0 for k in s]
        b = min(b, 0.45 * min(s))
        idx, vs, fs = {}, [], []

        def vert(k, a):
            if b <= 1e-4:
                a = -1
            if (k, a) not in idx:
                idx[(k, a)] = len(vs)
                vs.append([c[i] + k[i] * (h[i] - (0 if (i == a or a < 0) else b)) for i in range(3)])
            return idx[(k, a)]

        cs = [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]

        def face(ids):
            ids = list(dict.fromkeys(ids))
            if len(ids) < 3:
                return
            m = [sum(vs[i][k] for i in ids) / len(ids) for k in range(3)]
            n = [m[k] - c[k] for k in range(3)]
            # order round the outward direction
            ax = max(range(3), key=lambda k: abs(n[k]) / max(h[k], 1e-6))
            nn = n
            l = math.sqrt(sum(q * q for q in nn)) or 1
            nn = [q / l for q in nn]
            u = [0, 0, 0]
            u[(ax + 1) % 3] = 1
            d = sum(u[k] * nn[k] for k in range(3))
            u = [u[k] - d * nn[k] for k in range(3)]
            w = [nn[1] * u[2] - nn[2] * u[1], nn[2] * u[0] - nn[0] * u[2], nn[0] * u[1] - nn[1] * u[0]]
            ids.sort(key=lambda i: math.atan2(sum((vs[i][k] - m[k]) * w[k] for k in range(3)),
                                              sum((vs[i][k] - m[k]) * u[k] for k in range(3))))
            fs.append(ids)

        for a in range(3):
            for s_ in (-1, 1):
                face([vert(k, a) for k in cs if k[a] == s_])
        if b > 1e-4:
            for a in range(3):
                p, q = [i for i in range(3) if i != a]
                for sp in (-1, 1):
                    for sq in (-1, 1):
                        e = [k for k in cs if k[p] == sp and k[q] == sq]
                        face([vert(k, p) for k in e] + [vert(k, q) for k in e])
            for k in cs:
                face([vert(k, a) for a in range(3)])
        return self.add(vs, fs, xf)

    def tube(self, path, r, sides=8, cap=True, xf=None):
        """A round tube along a path; r a number or one per point."""
        rs = r if isinstance(r, (list, tuple)) else [r] * len(path)
        vs, fs = [], []
        up = (0.0, 0.0, 1.0)
        pu = None
        for i, p in enumerate(path):
            a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
            t = norm(sub(b, a))
            if pu is None:
                ref = up if abs(t[2]) < 0.9 else (1.0, 0.0, 0.0)
                pu = norm(cross(ref, t))
            u = norm(sub(pu, mul(t, dot(pu, t))))
            pu = u
            w = cross(t, u)
            for k in range(sides):
                an = 2 * math.pi * (k + 0.5) / sides
                vs.append(tuple(p[j] + rs[i] * (math.cos(an) * u[j] + math.sin(an) * w[j]) for j in range(3)))
        for i in range(len(path) - 1):
            for k in range(sides):
                a, b = i * sides + k, i * sides + (k + 1) % sides
                fs.append((a, b, b + sides, a + sides))
        if cap:
            fs.append(tuple(reversed(range(sides))))
            fs.append(tuple((len(path) - 1) * sides + k for k in range(sides)))
        return self.add(vs, fs, xf)

    def cyl(self, p0, p1, r, sides=14, b=0.0, xf=None):
        if b <= 0:
            return self.tube([p0, p1], r, sides, True, xf)
        t = norm(sub(p1, p0))
        return self.tube([p0, add(p0, mul(t, b)), sub(p1, mul(t, b)), p1], [r - b, r, r, r - b], sides, True, xf)

    def grid(self, nu, nv, fn, double=0.0, xf=None, flip=False):
        """A sheet fn(u, v) -> (x, y, z), u and v 0-1. double > 0 adds a back face that far below."""
        vs = [fn(i / nu, j / nv) for j in range(nv + 1) for i in range(nu + 1)]
        fs = []
        for j in range(nv):
            for i in range(nu):
                a = j * (nu + 1) + i
                q = (a, a + 1, a + nu + 2, a + nu + 1)
                fs.append(tuple(reversed(q)) if flip else q)
        self.add(vs, fs, xf)
        if double:
            self.add([(p[0], p[1], p[2] - double) for p in vs], [tuple(reversed(f)) for f in fs], xf)
        return self

    def prism(self, poly, axis, a0, a1, xf=None):
        """A polygon (list of 2D points) extruded along an axis from a0 to a1; fan caps (convex outlines)."""
        n = len(poly)
        area = sum(poly[i][0] * poly[(i + 1) % n][1] - poly[(i + 1) % n][0] * poly[i][1] for i in range(n))
        if area < 0:
            poly = list(reversed(poly))

        def at(p, a):
            return (a, p[0], p[1]) if axis == 0 else ((p[1], a, p[0]) if axis == 1 else (p[0], p[1], a))
        vs = [at(p, a0) for p in poly] + [at(p, a1) for p in poly]
        fs = [(i, (i + 1) % n, (i + 1) % n + n, i + n) for i in range(n)]
        fs += [tuple(reversed(range(n))), tuple(range(n, 2 * n))]
        return self.add(vs, fs, xf)


def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def norm(a):
    l = math.sqrt(dot(a, a)) or 1.0
    return tuple(x / l for x in a)


def rotz(deg, about=(0, 0, 0)):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return lambda p: (about[0] + (p[0] - about[0]) * c - (p[1] - about[1]) * s,
                      about[1] + (p[0] - about[0]) * s + (p[1] - about[1]) * c, p[2])


def rotx(deg, about=(0, 0, 0)):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return lambda p: (p[0], about[1] + (p[1] - about[1]) * c - (p[2] - about[2]) * s,
                      about[2] + (p[1] - about[1]) * s + (p[2] - about[2]) * c)


def move(d, then=None):
    return lambda p: (then or (lambda q: q))(tuple(a + b for a, b in zip(p, d)))


def value_noise(seed):
    r = random.Random(seed)
    tab = [r.random() for _ in range(4096)]

    def n1(i, j, k):
        return tab[(i * 73 + j * 179 + k * 283) & 4095]

    def n(x, y=0.0, z=0.0):
        i, j, k = math.floor(x), math.floor(y), math.floor(z)
        fx, fy, fz = x - i, y - j, z - k
        fx, fy, fz = [t * t * (3 - 2 * t) for t in (fx, fy, fz)]
        v = 0.0
        for a in (0, 1):
            for b in (0, 1):
                for c in (0, 1):
                    v += n1(i + a, j + b, k + c) * (fx if a else 1 - fx) * (fy if b else 1 - fy) * (fz if c else 1 - fz)
        return v
    return n


def write_obj(mesh, path, smooth=40.0):
    """Corner normals: the area-weighted mean of the faces that share the point and lie within `smooth` degrees."""
    key = {}
    vid = []
    for p in mesh.v:
        k = tuple(round(c * 200) for c in p)
        vid.append(key.setdefault(k, len(key)))
    fn, around = [], {}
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
    out = ["# LIVE FEED lf_props_exterior.py"]
    out += ["v %.4f %.4f %.4f" % (p[0], -p[1], p[2]) for p in mesh.v]   # the importer maps (x, y, z) to (x, -y, z)
    vn, vt, fl = [], [], []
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
            vt.append("vt %.4f %.4f" % (mesh.v[i][ua] / 100.0, mesh.v[i][va] / 100.0))
            c.append("%d/%d/%d" % (i + 1, len(vt), len(vn)))
        fl.append("f " + " ".join(reversed(c)))
    with open(path, "w") as h:
        h.write("\n".join(out + vt + vn + fl) + "\n")


# ---------------------------------------------------------------------------------------------------------------
# The props. Each function returns {mesh name: Mesh}; one mesh per material.
# ---------------------------------------------------------------------------------------------------------------
def railing(L, seed, posts=True):
    """Welded steel railing along +X from 0 to L on Z = 0: rails, 1.6 cm pickets 12 cm apart (a few bent), posts."""
    r = random.Random(seed)
    m = Mesh()
    m.box((L / 2, 0, 100), (L, 5, 4), 0.6)
    m.box((L / 2, 0, 12), (L, 4, 3), 0.4)
    n = int(L // 12)
    for i in range(1, n):
        x = L * i / n
        bend = r.uniform(-4, 4) if r.random() < 0.07 else r.uniform(-0.25, 0.25)
        out = r.uniform(-2, 2) if abs(bend) > 1 else 0.0
        m.tube([(x, 0, 12), (x + bend * 0.6, out * 0.7, 40), (x + bend, out, 62), (x, 0, 99)], 0.8, 6, False)
    k = max(1, int(round(L / 180.0)))
    for i in range(k + 1):
        x = min(max(L * i / k, 2.5), L - 2.5)
        m.box((x, 0, 49), (4, 4, 98), 0.4)
        m.box((x, 0, 0.6), (11, 11, 1.2), 0.2)
        for sx in (-4, 4):
            m.cyl((x + sx, -4, 1.2), (x + sx, -4, 2.2), 0.8, 6)
            m.cyl((x + sx, 4, 1.2), (x + sx, 4, 2.2), 0.8, 6)
    return m


def ac_unit():
    """Through-wall PTAC, 106 x 41 cm, 24 cm proud of the wall: a pressed, rounded case, a discharge grille of angled
    slats on top, the intake grille below, a control door. Origin on the wall at the unit's centre."""
    case, slats, dark = Mesh(), Mesh(), Mesh()
    W, H, D = 100.0, 41.0, 24.0
    # case: frame round the front opening, so the slats sit back in it
    case.box((0, -D / 2 - 0.5, H / 2 - 2.2), (W, D, 4.4), 1.4)
    case.box((0, -D / 2 - 0.5, -H / 2 + 1.6), (W, D, 3.2), 1.2)
    for s in (-1, 1):
        case.box((s * (W / 2 - 1.8), -D / 2 - 0.5, 0), (3.6, D - 0.4, H - 1), 1.2)
    case.box((0, -D + 1.0, 4.2), (W - 5, 1.6, 2.2), 0.5)                 # the bar between the two grilles
    case.box((W / 2 - 13, -D + 0.4, 11.2), (17, 1.2, 10.5), 0.4)         # control door
    case.box((W / 2 - 13, -D - 0.4, 7.2), (5, 0.8, 1.2), 0.3)            # its finger pull
    case.box((0, -0.6, 0), (W + 8, 1.2, H + 8), 0.4)                     # wall sleeve flange
    r = random.Random(3)
    for i in range(6):                                                   # upper discharge slats, tilted
        z = 7.2 + i * 1.75
        slats.box((-9, -D + 2.2, z), (W - 30, 2.6, 0.35), 0.1, rotx(28 + r.uniform(-3, 3), (0, -D + 2.2, z)))
    for i in range(11):                                                  # lower intake slats
        z = -16.3 + i * 1.8
        dz = -0.8 if i == 4 else 0.0                                     # one is bent
        slats.box((0, -D + 1.8, z + dz), (W - 7, 1.8, 0.4), 0.1, rotx(-20 + r.uniform(-2, 2), (0, -D + 1.8, z)))
    for x in (-30, 0, 30):
        slats.box((x, -D + 2.4, -7.4), (0.8, 1.2, 20), 0.1)
    dark.box((0, -D / 2 - 1, 0), (W - 6, D - 8, H - 6), 0.0)
    return {"SM_AC_Case": case, "SM_AC_Slats": slats, "SM_AC_Dark": dark}


def door_hardware():
    """Lever set, deadbolt, peephole, hinge knuckles and a kick plate. Origin at the slab's centre (98 x 4.5 x 207),
    the outside face at Y = -2.25, hinge side -X."""
    m, k = Mesh(), Mesh()
    f = -2.25
    x, z = 41.0, -9.0
    m.box((x, f - 0.5, z - 1), (6.2, 1.0, 19), 0.35)                        # escutcheon
    m.cyl((x, f - 0.8, z + 2), (x, f - 5.2, z + 2), 1.35, 16, 0.2)          # spindle
    m.tube([(x + 1, f - 5.0, z + 2), (x - 3, f - 5.6, z + 2), (x - 8, f - 5.2, z + 1.8), (x - 12.5, f - 4.2, z + 1.6)],
           [1.25, 1.15, 1.0, 0.85], 12)                                     # lever
    m.cyl((x, f - 1.0, z - 6.5), (x, f - 1.8, z - 6.5), 1.1, 12, 0.15)      # key cylinder
    m.cyl((x, f - 0.0, z + 17), (x, f - 1.9, z + 17), 3.1, 20, 0.5)         # deadbolt rose
    m.cyl((x, f - 1.6, z + 17), (x, f - 2.5, z + 17), 1.5, 14, 0.2)
    m.box((x, f - 2.55, z + 17), (0.35, 0.3, 1.6), 0.0)                     # keyway
    m.cyl((0, f, 48), (0, f - 0.7, 48), 1.15, 14, 0.2)                      # peephole
    for hz in (-82, 0, 82):
        m.cyl((-49.6, f - 0.5, hz - 5.5), (-49.6, f - 0.5, hz + 5.5), 0.95, 10, 0.2)
        m.box((-47.6, f - 0.15, hz), (3.6, 0.3, 11), 0.08)
    k.box((0, f - 0.12, -91), (88, 0.24, 20), 0.06)                         # kick plate
    for sx in (-41, -14, 14, 41):
        for sz in (-99, -83):
            k.cyl((sx, f - 0.2, sz), (sx, f - 0.42, sz), 0.45, 8)
    return {"SM_Door_Hardware": m, "SM_Door_Kick": k}


def window_frame():
    """Sliding aluminium window, 160 x 120 cm opening; origin at the opening's centre, on the wall's outside face."""
    m, sill = Mesh(), Mesh()
    for z, h in ((58.2, 3.6), (-58.2, 3.6)):
        m.box((0, 4.5, z), (160, 7, h), 0.35)
    for x in (-78.4, 78.4):
        m.box((x, 4.5, 0), (3.2, 7, 116), 0.35)
    m.box((1.8, 3.2, 0), (4.2, 2.4, 113), 0.3)        # the sliding sash's meeting stile, in front
    m.box((-1.8, 5.8, 0), (4.2, 2.4, 113), 0.3)
    for z in (55, -55):
        m.box((40, 3.2, z), (76, 2.2, 3.4), 0.3)
        m.box((-40, 5.8, z), (76, 2.2, 3.4), 0.3)
    m.box((75, 3.2, 0), (3.4, 2.2, 110), 0.3)
    m.box((-75, 5.8, 0), (3.4, 2.2, 110), 0.3)
    m.box((4.2, 1.6, -6), (1.6, 1.2, 9), 0.25)        # pull
    sill.prism([(6, -60), (-5.5, -61.2), (-5.5, -65.5), (6, -65.5)], 0, -84, 84)
    return {"SM_Window_Frame": m, "SM_Window_Sill": sill}


def dumpster():
    """A 4-yard front-loader: 200 wide (X), 150 deep, front (-Y) lower than the back, ribs, fork pockets, casters,
    two plastic lids (one thrown back), and what sticks out of it."""
    body, lids, wheels, bags, card = Mesh(), Mesh(), Mesh(), Mesh(), Mesh()
    nz = value_noise(9)
    W, D, zb = 200.0, 150.0, 16.0
    ht = lambda y: 112.0 + (y + D / 2) / D * 22.0

    def skin(x, y, z, nx, ny):   # dents: a few cm, low frequency, only away from edges
        d = (nz(x * 0.022 + 3, z * 0.03, y * 0.022) - 0.5) * 5.0
        return x - nx * max(d, 0), y - ny * max(d, 0), z

    def wall(p0, p1, n):
        def fn(u, v):
            x, y = p0[0] + (p1[0] - p0[0]) * u, p0[1] + (p1[1] - p0[1]) * u
            z = zb + (ht(y) - zb) * v
            e = min(u, 1 - u, v, 1 - v)
            q = skin(x, y, z, n[0], n[1]) if e > 0.01 else (x, y, z)
            return q
        body.grid(26, 16, fn)
        t = 3.4
        body.grid(1, 1, lambda u, v: (p0[0] + (p1[0] - p0[0]) * u - n[0] * t, p0[1] + (p1[1] - p0[1]) * u - n[1] * t,
                                      zb + (ht(p0[1] + (p1[1] - p0[1]) * u) - zb) * v), flip=True)
    w2, d2 = W / 2, D / 2
    wall((-w2, -d2), (w2, -d2), (0, -1))
    wall((w2, -d2), (w2, d2), (1, 0))
    wall((w2, d2), (-w2, d2), (0, 1))
    wall((-w2, d2), (-w2, -d2), (-1, 0))
    body.box((0, 0, zb), (W, D, 2), 0.0)
    # ribs: pressed channels
    for x in (-72, -36, 0, 36, 72):
        body.box((x, -d2 - 1.8, 70), (7, 4, 74), 1.2)
        body.box((x, d2 + 1.8, 76), (7, 4, 96), 1.2)
    for s in (-1, 1):
        for y in (-52, 52):
            body.box((s * (w2 + 1.8), y, 66), (4, 7, 92), 1.2)
        # fork pocket: a square sleeve welded along the side
        body.box((s * (w2 + 7), 0, 79), (13, 112, 2), 0.4)
        body.box((s * (w2 + 7), 0, 63), (13, 112, 2), 0.4)
        body.box((s * (w2 + 13), 0, 71), (2, 112, 18), 0.4)
        body.box((s * (w2 + 2), -d2 - 2, 22), (9, 9, 12), 1)
    # top rim
    sl = math.degrees(math.atan2(22.0, D))
    for s in (-1, 1):
        body.box((s * w2, 0, 123), (6, D + 6, 5), 0.8, rotx(sl, (0, 0, 123)))
    body.box((0, -d2, 112), (W + 6, 6, 6), 0.8)
    body.box((0, d2, 134), (W + 6, 6, 6), 0.8)
    body.cyl((-w2 - 4, d2 + 5, 137), (w2 + 4, d2 + 5, 137), 1.6, 8)          # lid hinge rod
    # lids: rotomoulded, ribbed and sagging; the right one thrown back

    def lid(x0, x1, deg):
        hinge = (0, d2 + 5, 138)

        def fn(u, v):
            x = x0 + (x1 - x0) * u
            y = d2 + 4 - (D + 12) * v
            rib = 1.6 if 0.12 < (u * 4) % 1 < 0.5 and 0.06 < v < 0.94 else 0.0
            sag = -5.0 * math.sin(u * math.pi) * math.sin(v * math.pi) * (1.0 + 0.5 * nz(u * 3, v * 3, x0))
            return (x, y, 139 + rib + sag - (D + 12) * v * math.tan(math.radians(sl)))
        lids.grid(24, 14, fn, double=1.2, xf=rotx(deg, hinge), flip=True)
        lids.box(((x0 + x1) / 2, -d2 - 7, 115), (x1 - x0, 2, 5), 0.5, rotx(deg, hinge))
    lid(-w2 - 2, -1, -6)
    lid(1, w2 + 2, -118)
    for x in (-80, 80):
        for y in (-58, 58):
            wheels.cyl((x - 2.6, y, 8), (x + 2.6, y, 8), 8, 18, 1.0)
            body.box((x - 4, y, 11), (1, 7, 12), 0.2)
            body.box((x + 4, y, 11), (1, 7, 12), 0.2)
            body.box((x, y, 17), (11, 11, 1.5), 0.2)

    def bag(c, s, seed):
        bn = value_noise(seed)

        def fn(u, v):
            a, b = u * 2 * math.pi, (v - 0.5) * math.pi
            d = (math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))
            r = 1.0 + 0.34 * (bn(d[0] * 2 + 5, d[1] * 2 + 5, d[2] * 2 + 5) - 0.5)
            crease = abs(bn(d[0] * 5 + 9, d[1] * 5 + 9, d[2] * 2.2 + 9) - 0.5)
            r += 0.16 * crease - 0.05
            z = d[2] * r
            if z > 0.72:                                                   # gathered neck and knot
                k = min((z - 0.72) / 0.3, 1.0)
                d = (d[0] * (1 - 0.35 * k), d[1] * (1 - 0.35 * k), d[2] * (1 + 0.25 * k))
            z = max(d[2] * r, -0.62)                                       # sits flat
            return (c[0] + s[0] * d[0] * r, c[1] + s[1] * d[1] * r, c[2] + s[2] * (z + 0.62))
        bags.grid(34, 22, fn)
        bags.tube([(c[0], c[1], c[2] + s[2] * 1.6), (c[0] + 1, c[1], c[2] + s[2] * 1.72), (c[0] + 5, c[1] + 2, c[2] + s[2] * 1.82)],
                  [3.0, 1.6, 4.0], 8)
    bag((45, -20, 92), (38, 34, 26), 1)
    bag((78, 25, 100), (30, 36, 24), 2)
    bag((30, 40, 102), (34, 30, 25), 3)
    bag((62, -2, 112), (28, 26, 20), 4)
    bag((-132, -30, 0), (34, 30, 27), 5)      # on the ground beside it
    bag((-128, 28, 0), (29, 33, 24), 6)
    bag((-160, 2, 0), (27, 25, 22), 7)
    # flattened boxes
    card.box((66, -52, 122), (62, 2, 46), 0.2, lambda p: rotz(8)(rotx(24, (0, -52, 110))(p)))
    card.box((142, -62, 20), (40, 34, 40), 0.3, rotz(20, (142, -62, 0)))
    card.box((146, -14, 1), (70, 52, 1.2), 0.2, rotz(-14, (146, -14, 0)))
    return {"SM_Dumpster_Body": body, "SM_Dumpster_Lids": lids, "SM_Dumpster_Wheels": wheels, "SM_Dumpster_Bags": bags,
            "SM_Dumpster_Card": card}


def lot_lamp():
    """A tapered steel pole, a bent arm toward +Y and a cobra head whose lens is at (0, 125, 800)."""
    m, lens, base = Mesh(), Mesh(), Mesh()
    path = [(0, 0, 40), (0, 0, 300), (0, 0, 600), (0, 0, 720), (0, 6, 768), (0, 26, 796), (0, 60, 808), (0, 96, 811)]
    m.tube(path, [9, 8, 6.6, 6.0, 4.4, 3.6, 3.2, 3.0], 12)
    m.box((0, 0, 41), (30, 30, 3), 0.5)
    for s in (-1, 1):
        for t in (-1, 1):
            m.cyl((s * 11, t * 11, 42), (s * 11, t * 11, 47), 1.6, 6)
    m.box((0, -9.5, 78), (9, 1.2, 14), 0.4)          # hand hole cover

    def head(u, v):
        a = u * 2 * math.pi
        t = v
        y = 92 + 66 * t
        w = 3.4 + 12.5 * math.sin(min(t * 1.25, 1) * math.pi / 2) * math.sqrt(max(1 - (max(t - 0.55, 0) / 0.46) ** 2, 0.0))
        h = 0.62 * w
        z = math.sin(a) * h
        return (math.cos(a) * w, y, 811 + (z if z > 0 else z * 0.45))
    m.grid(18, 14, head, flip=True)
    lens.grid(14, 6, lambda u, v: (math.cos(u * 2 * math.pi) * 10.5 * math.cos(v * math.pi / 2),
                                   128 + math.sin(u * 2 * math.pi) * 19 * math.cos(v * math.pi / 2),
                                   806 - 5.5 * math.sin(v * math.pi / 2)), flip=True)
    base.tube([(0, 0, -5), (0, 0, 37), (0, 0, 40)], [26, 25, 22], 20)
    return {"SM_LotLamp": m, "SM_LotLamp_Lens": lens, "SM_LotLamp_Base": base}


def wall_pack():
    """A bulkhead wall light: cast housing and a sloped lens below; origin on the wall."""
    m, lens = Mesh(), Mesh()
    m.prism([(0, 12), (-9, 11), (-17, 4), (-17, 1), (0, -12)], 0, -15, 15)
    for x in (-15.4, 15.4):
        m.prism([(0, 13), (-10, 12), (-18.5, 5), (-18.5, 0), (0, -13.4)], 0, x - 0.7, x + 0.7)
    lens.prism([(-17.4, 1), (-17.2, 0), (-1, -12.4), (-1, -9)], 0, -13.6, 13.6)
    m.tube([(6, -1.2, 12), (6, -1.2, 60)], 1.1, 8)
    return {"SM_WallPack": m, "SM_WallPack_Lens": lens}


def tube_fixture():
    """A 120 cm surface strip light on the soffit (Z = 0): channel, lampholders, one T8 tube (its own mesh)."""
    m, t = Mesh(), Mesh()
    m.box((0, 0, -2.6), (124, 11, 5.2), 0.6)
    for x in (-60.6, 60.6):
        m.box((x, 0, -7.2), (2.0, 4.2, 5.2), 0.5)
    t.tube([(-59.4 + i * 118.8 / 16, 0, -8.2) for i in range(17)], 1.3, 12)
    return {"SM_TubeFixture": m, "SM_Tube": t}


def steps():
    """Three precast treads, 140 (Y) x 24.6 (X) x 16.7: rounded, chipped nosings worn down in the middle.
    Origin at the tread's nose on its centre line, top at Z = 0, rising flight along +X."""
    out = {}
    for s in range(3):
        n = value_noise(40 + s)
        m = Mesh()
        prof = []     # (x, z, wear weight)
        for k in range(7):
            a = math.pi / 2 * k / 6
            prof.append((2.0 - 2.0 * math.sin(a), -2.0 + 2.0 * math.cos(a), 1.0))
        prof = [(24.9, 0, 0), (19, 0, 0.1), (13, 0, 0.35), (8, 0, 0.6), (5, 0, 0.85)] + prof
        prof += [(0.0, -4.2, 0.7), (0.6, -5.6, 0.2), (2.0, -6.2, 0.0), (2.2, -9, 0), (2.2, -13, 0), (2.2, -16.8, 0)]
        ny = 56

        def fn(u, v, prof=prof, n=n, s=s):
            i = min(int(round(u * (len(prof) - 1))), len(prof) - 1)
            x, z, w = prof[i]
            y = -70 + 140 * v
            foot = math.exp(-((y - (6 - 4 * s)) / 30.0) ** 2)
            chip = max(n(y * 0.16, 3.1) - 0.72, 0) * 9.0 + max(n(y * 0.5, 8.1) - 0.8, 0) * 3.5
            d = w * (0.9 * foot + chip)
            z2 = z - d * 0.8 + (n(x * 0.3, y * 0.1) - 0.5) * 0.15
            return (x + d * 0.7, y, z2)
        m.grid(len(prof) - 1, ny, fn, flip=True)
        for v, fl in ((0.0, False), (1.0, True)):
            ring = [fn(i / (len(prof) - 1), v) for i in range(len(prof))]
            ring += [(24.9, ring[0][1], -16.8)]
            c = (12.0, ring[0][1], -8.0)
            vs = [c] + ring
            fs = [(0, i + 1, (i + 1) % len(ring) + 1) for i in range(len(ring))]
            m.add(vs, [tuple(reversed(q)) for q in fs] if fl else fs)
        out["SM_Step_%d" % s] = m
    return out


def wheel_stop():
    m = Mesh()
    n = value_noise(5)

    def fn(u, v):
        pr = [(-8, 0), (-7, 8), (-5, 11.5), (-3.5, 12.5), (3.5, 12.5), (5, 11.5), (7, 8), (8, 0)]
        y, z = pr[min(int(round(u * 7)), 7)]
        x = -90 + 180 * v
        c = max(n(x * 0.09, u * 4) - 0.7, 0) * 7
        return (x, y * (1 - c * 0.05), z - c * (1 if z > 5 else 0))
    m.grid(7, 60, fn, flip=True)
    for v in (0.0, 1.0):
        ring = [fn(i / 7, v) for i in range(8)]
        m.add(ring, [tuple(range(8)) if v == 0.0 else tuple(reversed(range(8)))])
    return {"SM_WheelStop": m}


def utility_pole():
    """A 10 m wood pole with two crossarms, insulators and a transformer can; the road runs along X."""
    m, g = Mesh(), Mesh()
    m.tube([(0, 0, -30), (2, 0, 400), (5, 1, 800), (8, 2, 1050)], [15, 13.5, 11.5, 10], 10)
    m.box((8, 0, 1000), (9, 240, 11), 0.6)
    m.box((7, 0, 900), (9, 190, 11), 0.6)
    for y in (-110, -60, 60, 110):
        g.tube([(8, y, 1005), (8, y, 1012), (8, y, 1016), (8, y, 1020)], [1.5, 5, 3, 4], 8)
    for y in (-85, 85):
        g.tube([(7, y, 905), (7, y, 912), (7, y, 918)], [1.5, 5, 3.5], 8)
    g.tube([(5, -34, 740), (5, -34, 744), (5, -34, 828), (5, -34, 834)], [19, 22, 22, 17], 16)
    g.tube([(5, -30, 834), (5, -30, 852)], [3, 2], 8)
    return {"SM_UtilityPole": m, "SM_UtilityPole_Fittings": g}


SPAN = 3200.0


def wires():
    """The wires between two poles SPAN apart along +X, sagging; attached at the insulators."""
    m = Mesh()
    for y, z, sag, r in ((-110, 1020, 70, 1.1), (-60, 1020, 78, 1.1), (60, 1020, 66, 1.1), (110, 1020, 74, 1.1),
                         (-85, 918, 95, 1.6), (85, 918, 90, 1.6), (0, 760, 120, 3.0), (3, 700, 130, 2.4)):
        m.tube([(SPAN * t / 24 + 8, y, z - sag * 4 * (t / 24) * (1 - t / 24)) for t in range(25)], r, 5, False)
    return {"SM_Wires": m}


def street_lamp():
    m, lens = Mesh(), Mesh()
    m.tube([(0, 0, 0), (0, 0, 400), (0, 0, 820), (0, 20, 880), (0, 90, 915), (0, 210, 930)], [11, 9, 7, 5, 4, 4], 10)
    m.box((0, 235, 931), (24, 64, 12), 4)
    lens.box((0, 240, 923), (17, 36, 6), 2)
    return {"SM_StreetLamp": m, "SM_StreetLamp_Lens": lens}


def tree(seed, height, spread, leaves):
    """Trunk, recursive branches and loose leaf cards: a silhouette against the sky glow, not a hero tree."""
    r = random.Random(seed)
    wood, leaf = Mesh(), Mesh()
    tips = []

    def branch(p, d, l, rad, depth):
        pts, q, dd = [p], p, d
        for _ in range(3):
            dd = norm((dd[0] + r.uniform(-.22, .22), dd[1] + r.uniform(-.22, .22), dd[2] + r.uniform(-.05, .16)))
            q = add(q, mul(dd, l / 3))
            pts.append(q)
        wood.tube(pts, [rad, rad * 0.86, rad * 0.72, rad * 0.55], 6 if depth < 2 else 4, False)
        if depth >= 4:
            tips.append(q)
            return
        if depth >= 2:
            tips.append(pts[2])
        for _ in range(r.choice((2, 3, 3)) if depth else 4):
            a, e = r.uniform(0, 2 * math.pi), r.uniform(0.35, 0.95)
            o = (math.cos(a) * spread, math.sin(a) * spread, e * 0.6)
            branch(q if r.random() < 0.7 else pts[2], norm(add(mul(dd, 0.8), o)), l * r.uniform(0.58, 0.8), rad * 0.55, depth + 1)
    branch((0, 0, 0), (0, 0, 1), height * 0.34, height * 0.022, 0)
    for t in tips:
        for _ in range(leaves):
            c = add(t, tuple(r.gauss(0, height * 0.045) for _ in range(3)))
            s = r.uniform(5, 11) * height / 700
            a, b = norm(tuple(r.gauss(0, 1) for _ in range(3))), norm(tuple(r.gauss(0, 1) for _ in range(3)))
            b = norm(cross(a, b))
            leaf.add([add(c, mul(a, s)), add(c, mul(b, s * 0.55)), add(c, mul(a, -s)), add(c, mul(b, -s * 0.55))], [(0, 1, 2, 3)])
    return wood, leaf


def shrub():
    r = random.Random(77)
    m = Mesh()
    for _ in range(420):
        a, d = r.uniform(0, 2 * math.pi), abs(r.gauss(0, 24))
        p = (math.cos(a) * d, math.sin(a) * d, 0)
        lean = (math.cos(a) * r.uniform(5, 34), math.sin(a) * r.uniform(5, 34), r.uniform(28, 74))
        s = (-math.sin(a) * r.uniform(.6, 1.6), math.cos(a) * r.uniform(.6, 1.6), 0)
        mid = add(p, (lean[0] * .35, lean[1] * .35, lean[2] * .65))
        m.add([sub(p, s), add(p, s), add(mid, s), sub(mid, s), add(p, lean)], [(0, 1, 2, 3), (3, 2, 4)])
    return {"SM_Shrub": m}


def leaf_drift():
    """Wet leaves, butts and scraps along the foot of a wall: 160 x 45 cm, thickest at Y = 0."""
    r = random.Random(12)
    m, p = Mesh(), Mesh()
    for _ in range(170):
        c = (r.gauss(0, 42), -abs(r.gauss(0, 13)), r.uniform(0.15, 1.1))
        s, a = r.uniform(1.6, 3.8), r.uniform(0, 6.28)
        u, w = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        curl = r.uniform(0.0, 0.5) * s
        pts = [(s, 0, curl), (0.2 * s, 0.5 * s, 0), (-s, 0, curl * .6), (0.2 * s, -0.5 * s, 0)]
        m.add([(c[0] + q[0] * u[0] + q[1] * w[0], c[1] + q[0] * u[1] + q[1] * w[1], c[2] + q[2]) for q in pts], [(0, 1, 2, 3)])
    for _ in range(7):
        x, y, a = r.uniform(-70, 70), -r.uniform(2, 38), r.uniform(0, 6.28)
        p.cyl((x, y, 0.45), (x + math.cos(a) * 2.6, y + math.sin(a) * 2.6, 0.45), 0.4, 7)
    p.box((34, -22, 0.4), (9, 6, 0.3), 0.0, rotz(33, (34, -22, 0)))
    p.box((-48, -12, 0.5), (7, 11, 0.3), 0.0, rotz(-21, (-48, -12, 0)))
    return {"SM_LeafDrift": m, "SM_Scraps": p}


def chair():
    """A white resin stacking chair."""
    m = Mesh()
    m.grid(10, 10, lambda u, v: ((u - .5) * (43 + 4 * v), (v - .5) * 42, 41 + 2.4 * v - 2.5 * math.sin(u * math.pi) * math.sin(v * math.pi)), double=1.0)
    m.grid(10, 2, lambda u, v: ((u - .5) * (43 + 4 * round(v)), -21.2, 41 - 3 * v), flip=True)
    for i in range(7):                                      # back slats
        x = -16.5 + 5.5 * i
        m.tube([(x * .95, 20, 42), (x, 24.5, 58), (x * 1.04, 27.5, 70), (x * 1.04, 30, 79 + 2 * math.cos(i - 3))], [1.5, 1.5, 1.5, 1.2], 6)
    m.tube([(-21, 29, 74), (-12, 31, 80), (0, 32, 82), (12, 31, 80), (21, 29, 74)], 2.2, 8)
    for s in (-1, 1):
        m.tube([(s * 23, 29, 74), (s * 23, 24, 60), (s * 22.5, 20, 42), (s * 25, 25, 0)], [2, 2, 2.2, 1.6], 8)
        m.tube([(s * 25.5, -23, 0), (s * 24, -20, 41), (s * 25, -19, 62), (s * 26, -10, 66), (s * 25.5, 8, 66), (s * 23.5, 25, 64)],
               [1.6, 2.2, 2.2, 2.6, 2.4, 2.0], 8)
    return {"SM_ResinChair": m}


def car():
    """A saloon silhouette for the traffic on the road and cars parked far off: X forward, 455 long. Never seen close."""
    body, glass, wheels, head, tail = Mesh(), Mesh(), Mesh(), Mesh(), Mesh()
    st = [(-227, 52, 66, 72), (-222, 34, 84, 80), (-190, 26, 93, 86), (-130, 24, 96, 88), (60, 24, 94, 89), (130, 25, 88, 88),
          (190, 27, 80, 84), (218, 34, 70, 76), (227, 44, 60, 66)]          # x, z low, z high, half width
    ring = lambda x, lo, hi, w: [(x, -w * .94, lo), (x, w * .94, lo), (x, w, (lo + hi) / 2), (x, w * .95, hi - 5), (x, w * .84, hi),
                                 (x, -w * .84, hi), (x, -w * .95, hi - 5), (x, -w, (lo + hi) / 2)]
    vs = [p for s in st for p in ring(*s)]
    fs = [(i * 8 + k, i * 8 + (k + 1) % 8, (i + 1) * 8 + (k + 1) % 8, (i + 1) * 8 + k) for i in range(len(st) - 1) for k in range(8)]
    fs += [tuple(reversed(range(8))), tuple(range((len(st) - 1) * 8, len(st) * 8))]
    body.add(vs, fs)
    cab = [(-165, 93, 80), (-105, 138, 60), (-20, 143, 61), (45, 136, 60), (112, 89, 78)]
    top = [(x, s * w, z) for x, z, w in cab for s in (-1, 1)]
    glass.add(top + [(x, s * 79, 88) for x, _, _ in cab for s in (-1, 1)],
              [(i * 2, i * 2 + 2, i * 2 + 3, i * 2 + 1) for i in range(4)] +
              [(10 + i * 2, 12 + i * 2, i * 2 + 2, i * 2) for i in range(4)] +
              [(i * 2 + 1, i * 2 + 3, 13 + i * 2, 11 + i * 2) for i in range(4)])
    body.box((-42, 0, 142.5), (110, 112, 4), 1.5)
    for x in (-138, 138):
        for s in (-1, 1):
            wheels.cyl((x, s * 66, 32), (x, s * 88, 32), 32, 18, 3)
    for s in (-1, 1):
        head.box((221, s * 58, 64), (14, 26, 11), 3)
        tail.box((-223, s * 60, 74), (10, 28, 11), 2)
    return {"SM_FarCar_Body": body, "SM_FarCar_Glass": glass, "SM_FarCar_Wheels": wheels, "SM_FarCar_Head": head,
            "SM_FarCar_Tail": tail}


def building(name, W, D, H, bays, floors, canopy, seed, pitched=False):
    """A low roadside block seen across the road: walls with a parapet, roof plant, recessed windows split over a dark
    and a lit mesh. The front is at Y = 0 and faces +Y (the motel); it runs back along -Y."""
    r = random.Random(seed)
    wall, dark, lit = Mesh(), Mesh(), Mesh()
    wall.box((0, -D / 2, H / 2), (W, D, H), 2)
    if pitched:
        wall.prism([(8, H), (-D / 2, H + D * 0.26), (-D - 8, H)], 0, -W / 2 - 20, W / 2 + 20)
    else:
        for y in (-6, -D + 6):
            wall.box((0, y, H + 20), (W, 12, 40), 2)
        for x in (-W / 2 + 6, W / 2 - 6):
            wall.box((x, -D / 2, H + 20), (12, D, 40), 2)
        for _ in range(3):
            wall.box((r.uniform(-.35, .35) * W, -r.uniform(.3, .7) * D, H + 45), (r.uniform(90, 170), 120, 90), 3)
        wall.tube([(W * .3, -D * .4, H), (W * .3, -D * .4, H + 330)], 4, 6)
    fh = H / floors
    for f in range(floors):
        for b in range(bays):
            x = -W / 2 + W * (b + 0.5) / bays
            door = f == 0 and b % 4 == 1
            w, h = (95, 215) if door else ((W / bays * 0.66, fh * 0.52) if canopy or f == 0 else (110, 120))
            z = h / 2 + 2 if door else f * fh + fh * 0.52
            (lit if r.random() < (0.45 if canopy else 0.22) else dark).box((x, 1.5, z), (w, 4, h), 0)
            wall.box((x, 5, z + h / 2 + 4), (w + 16, 10, 6), 1)
            if not door:
                wall.box((x, 6, z - h / 2 - 4), (w + 16, 12, 6), 1)
                wall.box((x, 4, z), (5, 5, h), 0)
    if canopy:
        wall.box((0, 130, H * .82), (W * .94, 260, 34), 3)
        for x in (-W * .42, 0, W * .42):
            wall.cyl((x, 235, 0), (x, 235, H * .8), 9, 10)
    return {f"SM_{name}": wall, f"SM_{name}_Dark": dark, f"SM_{name}_Lit": lit}


def mesa():
    """The ridge along the horizon: flat-topped, stepped, broken by gullies. A quarter ring, radius 1, scaled in the map."""
    m = Mesh()
    n = value_noise(21)

    def fn(u, v):
        a = math.radians(-20 + 220 * u)
        h = n(u * 9, 1.0)
        top = (0.30 if h > 0.62 else (0.17 if h > 0.42 else 0.06)) + 0.05 * n(u * 60, 2.0) + 0.02 * n(u * 220, 3)
        pr = [(0.88, 0.0), (0.95, 0.28), (0.972, 0.55), (0.985, 0.97), (1.0, 1.0), (1.1, 1.0)]
        rr, k = pr[min(int(round(v * 5)), 5)]
        rr += 0.02 * n(u * 90, v * 3)
        return (math.cos(a) * rr * 30000, math.sin(a) * rr * 30000, top * k * 11000 - 100)
    m.grid(420, 5, fn, flip=True)
    return {"SM_Mesa": m}


def town_lights():
    """Far lights as tiny lanterns on the horizon, by colour; denser toward the town (az -60). Distances 160-420 m."""
    r = random.Random(64)
    out = {k: Mesh() for k in ("Sodium", "White", "Red", "Green")}
    for i in range(330):
        a = math.radians(r.gauss(-62, 26) if r.random() < 0.62 else r.uniform(-175, 175))
        d = r.uniform(16000, 42000)
        z = -20 + r.choice((250, 450, 800, 900, 900)) + r.uniform(-60, 120)
        if math.sin(a) > 0.2 and r.random() < 0.8:
            continue
        k = r.choices(("Sodium", "White", "Red", "Green"), (58, 34, 6, 2))[0]
        s = r.uniform(10, 20) * d / 20000
        out[k].box((math.cos(a) * d + 800, math.sin(a) * d - 600, z), (s, s, s * 0.7), 0)
    # the road, seen end on: pairs of lamps marching off both ways
    for s in (-1, 1):
        for i in range(9):
            x = s * (11500 + 3400 * i)
            out["Sodium"].box((x + 800, -3250 - 900 * (i % 2), 905), (40 + 5 * i, 40 + 5 * i, 16 + 2 * i), 0)
    # a mast with obstruction lights
    for z in (2600, 5200):
        out["Red"].box((-19000, -31000, z), (70, 70, 70), 0)
    return {"SM_Town_" + k: v for k, v in out.items()}


def downspout():
    m = Mesh()
    m.box((0, -4, 290), (8, 6, 560), 0.8)
    m.box((0, -9, 8), (8, 18, 6), 0.8, rotx(14, (0, -4, 8)))
    for z in (60, 250, 330, 520):
        m.box((0, -3.6, z), (13, 7.6, 2.4), 0.3)
    return {"SM_Downspout": m}


def extinguisher_cabinet():
    m, d = Mesh(), Mesh()
    m.box((0, -8, 0), (28, 16, 66), 1.0)
    d.box((0, -16.3, 4), (20, 0.6, 46), 0.2)
    return {"SM_FireCabinet": m, "SM_FireCabinet_Glass": d}


def build_meshes():
    out = {}
    out["SM_Railing_A"] = railing(1387, 1)
    out["SM_Railing_B"] = railing(627, 2)
    out["SM_Railing_BEnd"] = railing(173, 3)
    for fn in (ac_unit, door_hardware, window_frame, dumpster, lot_lamp, wall_pack, tube_fixture, steps, wheel_stop, utility_pole,
               wires, street_lamp, shrub, leaf_drift, chair, car, mesa, town_lights, downspout, extinguisher_cabinet):
        out.update(fn())
    for i, (s, h, sp, lv) in enumerate(((4, 760, 0.95, 30), (11, 980, 0.7, 26), (23, 620, 1.2, 34))):
        w, l = tree(s, h, sp, lv)
        out["SM_Tree%d_Wood" % i], out["SM_Tree%d_Leaf" % i] = w, l
    out.update(building("Bld_Diner", 1500, 800, 420, 8, 1, False, 3))
    out.update(building("Bld_Gas", 1100, 700, 400, 6, 1, True, 8))
    out.update(building("Bld_Shops", 2400, 1000, 720, 10, 2, False, 14))
    out.update(building("Bld_House", 900, 800, 520, 5, 2, False, 5, pitched=True))
    os.makedirs(SRC, exist_ok=True)
    tris = 0
    for k, m in out.items():
        write_obj(m, os.path.join(SRC, k + ".obj"), 60.0 if ("Bags" in k or "Lids" in k) else 40.0)
        tris += sum(len(f) - 2 for f in m.f)
    print(len(out), "meshes,", tris, "triangles")


# ===============================================================================================================
# Plain Python: textures
# ===============================================================================================================
def build_textures():
    import cv2
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont
    os.makedirs(SRC, exist_ok=True)
    rng = np.random.default_rng(7)
    S = 512

    def fbm(n, octaves=5, base=4, seed=0):
        r = np.random.default_rng(seed)
        acc, amp = np.zeros((n, n), np.float32), 1.0
        tot = 0
        for o in range(octaves):
            k = min(base * 2 ** o, n)
            acc += amp * cv2.resize(r.random((k, k), np.float32), (n, n), interpolation=cv2.INTER_CUBIC)
            tot += amp
            amp *= 0.55
        return acc / tot
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    ss = lambda a, b, t: np.clip((t - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((t - a) / (b - a), 0, 1))

    def font(sz, names=("arialbd.ttf", "arial.ttf")):
        for n in names:
            try:
                return ImageFont.truetype("C:/Windows/Fonts/" + n, sz)
            except OSError:
                pass
        return ImageFont.load_default()

    # -- decal sheet, 4 x 4 cells: colour + how much of it
    cells = []

    def cell(rgb, a):
        rgb = np.asarray(rgb, np.float32)
        if rgb.ndim == 1:
            rgb = np.broadcast_to(rgb, (S, S, 3)).copy()
        e = np.minimum(np.minimum(xx, 1 - xx), np.minimum(yy, 1 - yy))
        cells.append(np.dstack([rgb, np.clip(a, 0, 1) * ss(0.0, 0.05, e)]))

    def shoe(seed, side, fade):
        im = np.zeros((S, S), np.uint8)
        pts = []
        for t in np.linspace(0, 2 * np.pi, 80):           # outsole outline, toe up, 512 = 32 cm
            y = -math.cos(t)
            w = 0.40 - 0.10 * math.exp(-((y - 0.18) / 0.30) ** 2) - (0.05 if y > 0.5 else 0)
            pts.append((256 + side * 12 * (1 - y * y) + math.sin(t) * w * 222, 256 + y * 226))
        cv2.fillPoly(im, [np.int32(pts)], 255)
        tread = np.zeros_like(im)
        for k in range(-4, 40):
            y = k * 14
            cv2.polylines(tread, [np.int32([[x, y + (9 if (i % 2) else 0)] for i, x in enumerate(range(100, 420, 17))])], False, 255, 7)
        cv2.circle(tread, (256, 130), 44, 0, -1)
        cv2.circle(tread, (256, 130), 36, 255, 6)
        cv2.circle(tread, (256, 130), 16, 255, 6)
        er = cv2.erode(im, np.ones((13, 13)))
        a = np.maximum(np.minimum(tread, er), im - cv2.erode(im, np.ones((7, 7)))).astype(np.float32) / 255
        a = cv2.GaussianBlur(a, (0, 0), 1.6)
        n = fbm(S, 5, 4, seed)
        a *= ss(fade, fade + 0.22, n) * (0.6 + 0.4 * ss(0.2, 0.8, np.abs(yy - 0.5) * 2))
        return a
    mud = (0.085, 0.07, 0.052)
    cell(mud, shoe(1, 1, 0.40))                                                             # 0,0 print
    cell(mud, shoe(2, -1, 0.52))                                                            # 1,0 a fainter one
    n = fbm(S, 5, 3, 3)
    lines = cv2.resize(np.random.default_rng(5).random((90, 5), np.float32), (S, S), interpolation=cv2.INTER_CUBIC)   # long thin streaks
    smear = ss(.55, .95, lines) * ss(.35, .6, fbm(S, 4, 3, 4))
    cell((0.05, 0.047, 0.043), smear * ss(.5, .15, np.hypot((xx - .5) * 1.1, (yy - .5) * 2.4)))   # 2,0 sole scuff
    dr = np.hypot(xx - .5, yy - .5) + (fbm(S, 4, 3, 5) - .5) * .34
    cell((0.07, 0.058, 0.042), ss(.34, .2, dr) * (.45 + .55 * n) + .5 * np.exp(-((dr - .3) / .014) ** 2) * n)   # 3,0 spill
    im = np.zeros((S, S), np.float32)                                                       # 0,1 gum and butts
    for _ in range(26):
        c = rng.integers(40, 470, 2)
        t = np.zeros_like(im)
        cv2.ellipse(t, (int(c[0]), int(c[1])), (int(rng.integers(5, 13)), int(rng.integers(4, 10))), float(rng.integers(0, 180)), 0, 360, 1, -1)
        im = np.maximum(im, t * rng.uniform(.4, 1))
    cell((0.04, 0.038, 0.036), cv2.GaussianBlur(im, (0, 0), 1.3))
    o = np.hypot(xx - .5, (yy - .5) * 1.15) + (fbm(S, 5, 3, 6) - .5) * .4
    cell((0.022, 0.02, 0.019), ss(.36, .08, o) * (.6 + .4 * fbm(S, 4, 8, 7)))               # 1,1 oil
    im = np.zeros((S, S), np.uint8)                                                         # 2,1 crack
    p = np.array([20.0, 250.0])
    stack = [(p, 0.0, 1.0)]
    while stack:
        p, a, w = stack.pop()
        while 8 < p[0] < 504 and 8 < p[1] < 504 and w > .25:
            a += rng.normal(0, .35)
            a *= .93
            q = p + np.array([math.cos(a), math.sin(a)]) * 12
            cv2.line(im, tuple(np.int32(p)), tuple(np.int32(q)), int(255 * w), 3 if w > .6 else 2, cv2.LINE_AA)
            if rng.random() < .06:
                stack.append((q.copy(), a + rng.choice([-1, 1]) * rng.uniform(.6, 1.2), w * .7))
            p = q
            w -= .004
    cell((0.02, 0.019, 0.018), cv2.GaussianBlur(im.astype(np.float32) / 255, (0, 0), .9))
    t = ss(.16, .12, np.abs(xx - .5 + .05 * np.sin(yy * 3))) * ss(.3, .6, fbm(S, 5, 6, 8))
    cell((0.03, 0.03, 0.03), t * (np.sin(yy * S * .42 + np.abs(xx - .5) * 160) > -.2) * .8 + t * .2)   # 3,1 tyre

    def runs(seed, count, rgb_a, rgb_b, wmin=.006, wmax=.03):
        r = np.random.default_rng(seed)
        a = np.zeros((S, S), np.float32)
        for _ in range(count):
            x0, w, l = r.uniform(.15, .85), r.uniform(wmin, wmax), r.uniform(.25, .95)
            path = x0 + .012 * np.sin(yy * r.uniform(4, 12) + r.uniform(0, 6)) + .02 * (fbm(S, 3, 4, int(r.integers(999)))[:, :1] - .5)
            a = np.maximum(a, np.exp(-((xx - path) / w) ** 2) * ss(l, l * .25, yy) * ss(0, .03, yy) * r.uniform(.4, 1))
        a = np.maximum(a, ss(.1, .0, yy) * ss(.45, .3, np.abs(xx - .5)) * .7)
        g = fbm(S, 5, 8, seed + 1)
        rgb = np.asarray(rgb_a)[None, None] * g[..., None] + np.asarray(rgb_b)[None, None] * (1 - g[..., None])
        cell(rgb, a * (.55 + .6 * g))
    runs(11, 16, (.30, .115, .03), (.13, .05, .018))                                        # 0,2 rust runs
    runs(12, 9, (.26, .11, .035), (.11, .048, .02), .004, .016)                             # 1,2 thin rust
    runs(13, 22, (.06, .06, .05), (.03, .032, .028), .01, .06)                              # 2,2 black water runs
    k = ss(.55, .75, fbm(S, 5, 10, 14)) * ss(0, .35, yy) * ss(.5, .42, np.abs(xx - .5))     # 3,2 kick marks
    sc = np.zeros((S, S), np.uint8)
    for _ in range(38):
        a, c = rng.normal(0, .5), (rng.integers(40, 470), int(np.clip(rng.normal(330, 80), 30, 490)))
        l = rng.integers(12, 70)
        cv2.line(sc, (int(c[0]), c[1]), (int(c[0] + l * math.cos(a)), int(c[1] + l * math.sin(a))), int(rng.integers(90, 255)), int(rng.integers(2, 7)), cv2.LINE_AA)
    cell((.03, .028, .026), np.maximum(k * .5, cv2.GaussianBlur(sc.astype(np.float32) / 255, (0, 0), 2.2)))
    h = np.hypot((xx - .5) * 1.5, yy - .5) + (fbm(S, 4, 4, 15) - .5) * .25
    cell((.05, .042, .032), ss(.42, .05, h) * (.4 + .6 * fbm(S, 5, 12, 16)))                # 0,3 hand dirt
    sp = (fbm(S, 6, 5, 17) - .5) * .5 + np.hypot(xx - .5, yy - .5)
    cell((.30, .275, .23), np.exp(-((sp - .33) / .02) ** 2) * .9 + ss(.3, .2, sp) * .12)    # 1,3 dried mineral edge
    m = fbm(S, 6, 4, 18)
    cell((.045, .05, .032), ss(.5, .72, m) * ss(1.0, .2, 1 - yy))                           # 2,3 mould, heaviest low
    cell((.06, .05, .04), ss(.48, .66, fbm(S, 6, 5, 19)) * ss(.52, .2, np.hypot(xx - .5, yy - .5)))   # 3,3 general dirt
    sheet = np.vstack([np.hstack(cells[i * 4:i * 4 + 4]) for i in range(4)])
    rgb = np.clip(sheet[..., :3], 0, 1) ** (1 / 2.2)
    # colour dilated nowhere: each cell's colour fills the cell, so filtering can't pull in white
    Image.fromarray((np.dstack([rgb, sheet[..., 3:]]) * 255).astype(np.uint8), "RGBA").save(os.path.join(SRC, "T_Ext_Decals.png"))

    # -- rain beads on car paint: tiling height -> normal, and a mask
    N = 1024
    hgt = np.zeros((N, N), np.float32)
    r = np.random.default_rng(31)
    Y, X = np.mgrid[0:N, 0:N].astype(np.float32)

    def bead(cx, cy, rad, sy, hh):
        R = int(rad * sy * 1.3) + 3
        ys, xs = np.arange(int(cy) - R, int(cy) + R + 1), np.arange(int(cx) - R, int(cx) + R + 1)
        gx, gy = np.meshgrid(xs - cx, (ys - cy) / sy)
        d = np.clip(1 - (gx * gx + gy * gy) / (rad * rad), 0, 1)
        v = np.sqrt(d) * rad * hh
        ix = np.ix_(ys % N, xs % N)
        hgt[ix] = np.maximum(hgt[ix], v)
    for rad_lo, rad_hi, c in ((2, 4, 5200), (4, 8, 1500), (8, 15, 260)):
        for _ in range(c):
            rad = r.uniform(rad_lo, rad_hi)
            bead(r.uniform(0, N), r.uniform(0, N), rad, r.uniform(.9, 1.3), .55)
    for _ in range(16):                                                      # runs that swept a clean track
        x, w = r.uniform(0, N), r.uniform(5, 9)
        y0, l = r.uniform(0, N), int(r.uniform(200, 700))
        for s in range(0, l):
            x += r.normal(0, .25)
            xs = np.arange(int(x - w - 4), int(x + w + 5))
            hgt[int(y0 + s) % N, xs % N] *= np.clip((np.abs(xs - x) - w) / 4, 0, 1)
        bead(x, y0 + l, w, 1.7, .6)
    hgt = cv2.GaussianBlur(np.pad(hgt, 16, mode="wrap"), (0, 0), .8)[16:-16, 16:-16]
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) / 2
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) / 2
    nrm = np.dstack([-gx, -gy, np.ones_like(gx)])
    nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
    Image.fromarray(((nrm * .5 + .5) * 255).astype(np.uint8)).save(os.path.join(SRC, "T_Ext_Beads_N.png"))

    # -- number plates: the car mesh uses the top 45 % of the tile for the plate, the rest is its back and screws
    plates = [("SAGUARO", "7KR-2914", "Sun Country", (238, 226, 196), (120, 40, 24)),
              ("ALDERNE", "HVT 608", "The Border State", (222, 230, 236), (22, 52, 110)),
              ("SAGUARO", "3PD-7750", "Sun Country", (238, 226, 196), (120, 40, 24)),
              ("WEST CALDER", "84B 117", "High Plains", (226, 232, 220), (24, 84, 54))]
    sheet = Image.new("RGB", (1024, 1024), (150, 150, 148))
    for i, (st, num, motto, bg, ink) in enumerate(plates):
        t = Image.new("RGB", (512, 512), (150, 150, 148))
        d = ImageDraw.Draw(t)
        d.rectangle((0, 0, 512, 236), fill=bg)
        d.rounded_rectangle((7, 7, 505, 228), 16, outline=ink, width=4)
        d.text((256, 34), st, font=font(40, ("georgiab.ttf", "arialbd.ttf")), fill=ink, anchor="mm")
        f = font(128, ("bahnschrift.ttf", "arialbd.ttf"))
        tw = d.textlength(num, font=f)
        g = Image.new("L", (int(tw) + 8, 150), 0)
        ImageDraw.Draw(g).text((4, 75), num, font=f, fill=255, anchor="lm")
        g = g.resize((430, 150))
        t.paste(Image.new("RGB", g.size, ink), (41, 54), g)
        d.text((256, 212), motto, font=font(22, ("georgiai.ttf", "arial.ttf")), fill=ink, anchor="mm")
        for x, c in ((46, (200, 150, 30)), (466, (60, 130, 70))):
            d.rectangle((x - 20, 18, x + 20, 44), fill=c)
            d.text((x, 31), "27" if x > 99 else "OCT", font=font(17), fill=(250, 250, 250), anchor="mm")
        a = np.asarray(t).astype(np.float32)
        g1 = fbm(512, 5, 5, 50 + i)[..., None]
        spl = (fbm(512, 5, 40, 60 + i)[..., None] > .72) * .3
        grime = np.clip(ss(.5, .9, g1) * .5 + ss(.0, .5, yy[..., None]) * .2 + spl, 0, .8)
        a = a * (1 - grime) + np.array([72, 62, 50]) * grime
        sheet.paste(Image.fromarray(a.astype(np.uint8)), ((i % 2) * 512, (i // 2) * 512))
    sheet.save(os.path.join(SRC, "T_Ext_Plates.png"))

    # -- signs and machine fronts, 2 x 4 cells of 1024 x 512: (text, lettering, ground)
    sh = Image.new("RGB", (2048, 2048), (0, 0, 0))

    def sign(ix, iy, fn):
        t = Image.new("RGB", (1024, 512))
        fn(ImageDraw.Draw(t), t)
        a = np.asarray(t).astype(np.float32)
        n1 = cv2.resize(fbm(512, 5, 5, 70 + ix + iy * 2), (1024, 512))[..., None]
        sh.paste(Image.fromarray((a * (0.72 + .35 * n1)).clip(0, 255).astype(np.uint8)), (ix * 1024, iy * 512))

    def gas(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(206, 208, 200))
        d.rectangle((0, 0, 1024, 230), fill=(150, 26, 22))
        d.text((512, 118), "DUNMORE FUEL", font=font(100, ("ariblk.ttf", "arialbd.ttf")), fill=(245, 240, 225), anchor="mm")
        for i, (a, b) in enumerate((("REG", "3.29 9"), ("DIESEL", "3.84 9"))):
            d.text((70, 300 + i * 130), a, font=font(76), fill=(30, 30, 34), anchor="lm")
            d.text((950, 300 + i * 130), b, font=font(104), fill=(180, 24, 18), anchor="rm")

    def diner(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(16, 12, 14))
        d.rounded_rectangle((24, 24, 1000, 488), 60, outline=(255, 90, 60), width=14)
        d.text((512, 190), "Rosalie's", font=font(176, ("segoescb.ttf", "georgiab.ttf")), fill=(255, 190, 90), anchor="mm")
        d.text((512, 390), "DINER  OPEN 24 HRS", font=font(78), fill=(120, 220, 255), anchor="mm")

    def pawn(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(214, 180, 40))
        d.text((512, 175), "HOLLIS PAWN", font=font(112, ("ariblk.ttf", "arialbd.ttf")), fill=(24, 24, 28), anchor="mm")
        d.text((512, 365), "LOANS * TOOLS * GOLD", font=font(74), fill=(140, 20, 16), anchor="mm")

    def store(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(226, 228, 226))
        d.rectangle((0, 350, 1024, 512), fill=(20, 80, 66))
        d.text((512, 180), "MESA SELF STORAGE", font=font(76, ("ariblk.ttf", "arialbd.ttf")), fill=(20, 80, 66), anchor="mm")
        d.text((512, 430), "UNITS FROM $29", font=font(84), fill=(240, 240, 236), anchor="mm")

    def soda(d, t):                                                           # turned 90 degrees in the map
        d.rectangle((0, 0, 1024, 512), fill=(142, 16, 20))
        g = Image.new("RGB", (512, 1024), (142, 16, 20))
        e = ImageDraw.Draw(g)
        for k in range(26):
            e.arc((-260 - k * 4, 130 + k * 6, 700 + k * 4, 1160), 200, 330, fill=(226, 214, 206), width=3)
        e.text((206, 170), "ICE COLD", font=font(84, ("ariblk.ttf", "arialbd.ttf")), fill=(250, 244, 236), anchor="mm")
        r_ = Image.new("L", (760, 220), 0)
        ImageDraw.Draw(r_).text((380, 110), "Zippy Cola", font=font(104, ("segoescb.ttf", "georgiab.ttf")), fill=255, anchor="mm")
        r_ = r_.rotate(62, expand=True)
        g.paste(Image.new("RGB", r_.size, (252, 246, 238)), (-65, 190), r_)
        e.rectangle((410, 130, 500, 900), fill=(26, 26, 28))
        for k in range(8):
            c = [(170, 20, 24), (30, 110, 50), (220, 130, 20), (90, 40, 20)][k % 4]
            e.rectangle((422, 150 + 62 * k, 488, 200 + 62 * k), fill=c)
            e.text((455, 175 + 62 * k), ("COLA", "LIME", "ORANGE", "ROOT")[k % 4], font=font(14), fill=(250, 250, 250), anchor="mm")
        e.rectangle((432, 680, 478, 760), fill=(70, 70, 74))
        e.rectangle((60, 920, 380, 1000), fill=(12, 12, 13))
        t.paste(g.rotate(90, expand=True), (0, 0))

    def ice(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(214, 224, 230))
        d.text((512, 250), "ICE", font=font(390, ("ariblk.ttf", "arialbd.ttf")), fill=(26, 70, 140), anchor="mm")
        for k in range(60):
            x, y = rng.integers(0, 1024), rng.integers(330, 512)
            d.polygon([(x, y), (x + 30, y - 10), (x + 44, y + 16), (x + 12, y + 28)], outline=(150, 180, 205))

    def vacancy(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(20, 12, 10))
        d.text((590, 256), "VACANCY", font=font(168, ("bahnschrift.ttf", "arialbd.ttf")), fill=(255, 70, 26), anchor="mm")
        d.text((90, 256), "NO", font=font(100, ("bahnschrift.ttf", "arialbd.ttf")), fill=(52, 24, 18), anchor="mm")

    def rules(d, t):
        d.rectangle((0, 0, 1024, 512), fill=(222, 220, 210))
        d.rectangle((14, 14, 1010, 498), outline=(160, 20, 20), width=10)
        d.text((512, 110), "PARKING FOR", font=font(96), fill=(160, 20, 20), anchor="mm")
        d.text((512, 230), "REGISTERED GUESTS ONLY", font=font(62), fill=(160, 20, 20), anchor="mm")
        d.text((512, 350), "ALL OTHERS TOWED AT", font=font(60), fill=(30, 30, 30), anchor="mm")
        d.text((512, 430), "OWNER'S EXPENSE", font=font(60), fill=(30, 30, 30), anchor="mm")
    for i, fn in enumerate((gas, diner, pawn, store, soda, ice, vacancy, rules)):
        sign(i % 2, i // 2, fn)
    sh.save(os.path.join(SRC, "T_Ext_Signs.png"))
    print("textures done")


SIGN_CELLS = {n: ((i % 2) / 2 + .002, (i // 2) / 4 + .002, (i % 2) / 2 + .498, (i // 2) / 4 + .248)
              for i, n in enumerate(("gas", "diner", "pawn", "store", "soda", "ice", "vacancy", "rules"))}


# ===============================================================================================================
# In the editor: importing
# ===============================================================================================================
_cache = {}


def _stale(path, src):
    import unreal
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        return True
    ua = os.path.join(ROOT, "Content", path.replace("/Game/", "") + ".uasset")
    return os.path.exists(src) and os.path.exists(ua) and os.path.getmtime(src) > os.path.getmtime(ua)


def _import(src, folder, name):
    import unreal
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", folder), ("destination_name", name), ("replace_existing", True),
                 ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    got = None
    for p in t.get_editor_property("imported_object_paths"):
        o = unreal.EditorAssetLibrary.load_asset(p)
        if isinstance(o, (unreal.StaticMesh, unreal.Texture2D)):
            got = o
        elif o is not None:
            unreal.EditorAssetLibrary.delete_asset(p)
    if got is None:
        raise RuntimeError("EXTERIOR: import failed for " + src)
    return got


def _sources():
    if not os.path.exists(os.path.join(SRC, "T_Ext_Signs.png")):
        import subprocess
        subprocess.check_call(["python", os.path.join(ROOT, "Scripts", "lf_props_exterior.py")])


def mesh(name, collide="none"):
    """A prop's mesh. collide: none, box (its bounds) or complex (bullets meet the real triangles)."""
    import unreal
    path = f"{DEST}/Meshes/{name}"
    if path in _cache:
        return _cache[path]
    _sources()
    src = os.path.join(SRC, name + ".obj")
    if _stale(path, src):
        sm = _import(src, f"{DEST}/Meshes", name)
        ses = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
        ses.remove_collisions(sm)
        if collide == "box":
            ses.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
        elif collide == "complex":
            sm.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        unreal.EditorAssetLibrary.save_loaded_asset(sm)
    _cache[path] = unreal.EditorAssetLibrary.load_asset(path)
    return _cache[path]


def texture(name, kind="color"):
    import unreal
    path = f"{DEST}/Tex/{name}"
    if path in _cache:
        return _cache[path]
    _sources()
    src = os.path.join(SRC, name + ".png")
    if _stale(path, src):
        tx = _import(src, f"{DEST}/Tex", name)
        if kind == "normal":
            tx.set_editor_property("srgb", False)
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        else:
            for a in ("address_x", "address_y"):
                tx.set_editor_property(a, unreal.TextureAddress.TA_CLAMP)
        unreal.EditorAssetLibrary.save_loaded_asset(tx)
    _cache[path] = unreal.EditorAssetLibrary.load_asset(path)
    return _cache[path]


if __name__ == "__main__" and "unreal" not in sys.modules:
    what = sys.argv[1:] or ["meshes", "textures"]
    if "meshes" in what:
        build_meshes()
    if "textures" in what:
        build_textures()
