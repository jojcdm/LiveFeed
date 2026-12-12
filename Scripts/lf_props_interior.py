# LIVE FEED - the meshes of motel room 205 and its bathroom (realism loop round 1), modelled in plain numpy: lathes, lofts,
# sweeps, rounded boxes and a small cloth solver. Real dimensions, smooth normals, UVs and vertex colours:
#   vertex colour R = crevice darkening, G = dirt (foot of things, drips), B = edge wear. M_R205_Surface reads them.
#
# Step 1, outside Unreal (numpy, Pillow, opencv, scipy):   python Scripts/lf_props_interior.py [name ...]
#         writes Saved/Room205Build/mesh/SM_R205_*.glb (Scripts/lf_room205_textures.py writes the textures beside it)
# Step 2, in the editor:   Scripts/lf_tool.sh py Scripts/import_room205.py    -> /Game/LiveFeed/Motel/Room205
# Then Scripts/create_motel_map.py places them (Scripts/motel_room205.py).
#
# Frame: centimetres in Unreal's axes (X, Y, Z up). Things that stand against a wall have it at y = 0 and face +Y; meshes
# named SM_R205_Room_* are in the room's frame (origin = world (1620, -390, 300); x to the back, y to the north wall).
import json
import math
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "Saved", "Room205Build", "mesh")
RNG = np.random.RandomState


# ---------------------------------------------------------------------------------------------------------------
# Small maths
# ---------------------------------------------------------------------------------------------------------------
def norm(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def rotm(yaw=0.0, pitch=0.0, roll=0.0):
    """Unreal's FRotator as a matrix for column vectors."""
    y, p, r = (math.radians(a) for a in (yaw, pitch, roll))
    cy, sy, cp, sp, cr, sr = math.cos(y), math.sin(y), math.cos(p), math.sin(p), math.cos(r), math.sin(r)
    rows = np.array([[cp * cy, cp * sy, sp],
                     [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp],
                     [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]])
    return rows.T


class Noise3:
    """Value noise on a hashed lattice, vectorised."""
    def __init__(self, seed):
        self.t = RNG(seed).rand(4096)

    def __call__(self, p):
        p = np.asarray(p, float)
        i = np.floor(p).astype(np.int64)
        f = p - i
        f = f * f * (3 - 2 * f)
        out = 0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    h = ((i[..., 0] + dx) * 73856093 ^ (i[..., 1] + dy) * 19349663 ^ (i[..., 2] + dz) * 83492791) & 4095
                    w = (f[..., 0] if dx else 1 - f[..., 0]) * (f[..., 1] if dy else 1 - f[..., 1]) * (f[..., 2] if dz else 1 - f[..., 2])
                    out = out + w * self.t[h]
        return out

    def fbm(self, p, n=4):
        return sum(self(np.asarray(p) * 2.03 ** k + 17.1 * k) * 0.5 ** k for k in range(n)) / sum(0.5 ** k for k in range(n))


class Mesh:
    def __init__(self, name, collision="none", dirt=0.0, dirt_h=10.0):
        self.name, self.collision, self.parts, self.dirt, self.dirt_h = name, collision, [], dirt, dirt_h

    # -- raw --
    def add(self, P, F, N, UV, slot, C=None, pos=(0, 0, 0), rot=None, both=False):
        P, N, UV, F = np.asarray(P, float), norm(np.asarray(N, float)), np.asarray(UV, float), np.asarray(F, int)
        C = np.zeros((len(P), 3)) if C is None else np.broadcast_to(np.asarray(C, float), (len(P), 3)).copy()
        if rot is not None:
            R = rot if isinstance(rot, np.ndarray) else rotm(*rot)
            P, N = P @ R.T, N @ R.T
        P = P + np.asarray(pos, float)
        g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
        keep = np.linalg.norm(g, axis=1) > 1e-9
        F, g = F[keep], g[keep]
        bad = (g * N[F].sum(1)).sum(1) < 0
        F[bad] = F[bad][:, ::-1]
        self.parts.append([P, N, UV, C, F, slot])
        if both:   # a second skin for thin sheets, so each side has its own normal
            self.parts.append([P - N * 0.06, -N, UV, C, F[:, ::-1], slot])
        return self

    def merge(self, other, pos=(0, 0, 0), rot=None, slots=None):
        for P, N, UV, C, F, s in other.parts:
            self.add(P, F.copy(), N, UV, (slots or {}).get(s, s), C, pos, rot)
        return self

    # -- surfaces --
    def grid(self, P, slot, uv=None, wrap=False, out=None, flip=False, C=None, both=False, **kw):
        """A (rows, cols, 3) sheet with smooth normals. wrap: the columns close on themselves. out: a point (or an axis
        polyline per row) the normals must point away from."""
        P = np.asarray(P, float)
        h, w = P.shape[:2]
        Q = np.concatenate([P, P[:, :1]], 1) if wrap else P
        W = Q.shape[1]
        if wrap:
            E = np.concatenate([P[:, -1:], P, P[:, :2]], 1)
            du = E[:, 2:2 + W] - E[:, 0:W]
        else:
            du = np.gradient(Q, axis=1)
        dv = np.gradient(Q, axis=0) if h > 1 else np.zeros_like(Q)
        # Rows that collapse to a point (caps) borrow the neighbouring row's direction.
        for r, n in ((0, 1), (h - 1, h - 2)):
            if np.abs(Q[r] - Q[r][:1]).max() < 1e-6:
                du[r] = du[n]
        N = norm(np.cross(du, dv))
        if out is not None:
            o = np.asarray(out, float)
            if (N * (Q - (o if o.ndim == 1 else o[:, None]))).sum() < 0:
                N = -N
        if flip:
            N = -N
        if uv is None:
            su = np.concatenate([[0], np.linalg.norm(np.diff(Q, axis=1), axis=2).max(0).cumsum()]) / 100
            sv = np.concatenate([[0], np.linalg.norm(np.diff(Q, axis=0), axis=2).max(1).cumsum()]) / 100
            UV = np.stack(np.meshgrid(su, sv), -1)
        else:
            UV = np.asarray(uv, float)
        if C is not None:
            C = np.asarray(C, float)
            if C.ndim == 3:
                if wrap and C.shape[1] == w:
                    C = np.concatenate([C, C[:, :1]], 1)
                C = C.reshape(-1, 3)
        i = np.arange(h * W).reshape(h, W)
        a, b, c, d = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
        F = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
        return self.add(Q.reshape(-1, 3), F, N.reshape(-1, 3), UV.reshape(-1, 2), slot, C, both=both, **kw)

    def quad(self, p, slot, uv=((0, 0), (1, 0), (1, 1), (0, 1)), C=None, n=(1, 1), normal=None, **kw):
        """A flat sheet from 4 corners (subdivided n = (across, up))."""
        p = np.asarray(p, float)
        uv = np.asarray(uv, float)
        s, t = np.meshgrid(np.linspace(0, 1, n[0] + 1), np.linspace(0, 1, n[1] + 1))
        w = np.stack([(1 - s) * (1 - t), s * (1 - t), s * t, (1 - s) * t], -1)
        P, UV = w @ p, w @ uv
        nn = norm(np.cross(p[1] - p[0], p[3] - p[0]))
        if normal is not None and nn @ np.asarray(normal, float) < 0:
            nn = -nn
        i = np.arange(P.shape[0] * P.shape[1]).reshape(P.shape[:2])
        a, b, c, d = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
        F = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
        P = P.reshape(-1, 3)
        return self.add(P, F, np.repeat(nn[None], len(P), 0), UV.reshape(-1, 2), slot, C(P) if callable(C) else C, **kw)

    def rbox(self, size, r, slot, centre=(0, 0, 0), seg=3, sub=1, wear=1.0, uvscale=100.0, fn=None, uvrot=False, C0=None, **kw):
        """A box with truly rounded edges (radius r). sub: subdivisions of the flat parts; fn displaces points."""
        h = np.asarray(size, float) / 2
        r = min(r, 0.49 * min(size))
        arc = np.linspace(0, math.pi / 4, seg + 1)[1:]
        tg = np.tan(arc)
        centre = np.asarray(centre, float)
        for ax in range(3):
            u, v = (ax + 1) % 3, (ax + 2) % 3
            def axis(hh):
                inner = hh - r
                flat = np.linspace(-inner, inner, sub + 1)
                return (np.concatenate([np.full(seg, -inner), flat, np.full(seg, inner)]),
                        np.concatenate([-tg[::-1], np.zeros(sub + 1), tg]))
            pu, du = axis(h[u])
            pv, dv = axis(h[v])
            U, V = np.meshgrid(pu, pv)
            DU, DV = np.meshgrid(du, dv)
            for s in (-1, 1):
                D = np.zeros(U.shape + (3,))
                D[..., ax], D[..., u], D[..., v] = s, DU, DV
                N = norm(D)
                P = np.zeros_like(D)
                P[..., ax], P[..., u], P[..., v] = s * (h[ax] - r), U, V
                P = P + N * r
                w = smooth(0.02, 0.3, 1 - np.abs(N).max(-1)) * wear
                C = np.zeros(P.shape)
                if C0 is not None:
                    C += np.asarray(C0, float)
                C[..., 2] = np.maximum(C[..., 2], w)
                a, b = (1, 2) if ax == 0 else ((0, 2) if ax == 1 else (0, 1))
                UV = np.stack([P[..., a] + centre[a], -(P[..., b] + centre[b])], -1) / uvscale
                if uvrot:
                    UV = UV[..., ::-1]
                i = np.arange(U.size).reshape(U.shape)
                q = [i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()]
                F = np.concatenate([np.stack([q[0], q[1], q[2]], 1), np.stack([q[0], q[2], q[3]], 1)])
                PP, NN = P.reshape(-1, 3) + centre, N.reshape(-1, 3)
                if fn is not None:
                    PP = fn(PP)
                self.add(PP, F, NN, UV.reshape(-1, 2), slot, C.reshape(-1, 3), **kw)
        return self

    def lathe(self, prof, slot, n=32, centre=(0, 0, 0), scale=(1, 1), sharp=35.0, uv01=False, C=None, inside=False, **kw):
        """(radius, z) profile round Z; hard edges where it turns more than `sharp` degrees."""
        prof = np.asarray(prof, float)
        for seg in _split(prof, sharp):
            t = np.linspace(0, 2 * math.pi, n, endpoint=False)
            P = np.stack([seg[:, :1] * np.cos(t) * scale[0], seg[:, :1] * np.sin(t) * scale[1], np.repeat(seg[:, 1:], n, 1)], -1) + np.asarray(centre, float)
            d = np.diff(seg, axis=0)
            # Outward is to the right of the profile's direction when it is listed from the bottom up on the outside.
            NN = np.concatenate([d, d[-1:]])
            NN[1:-1] = norm(d[:-1]) + norm(d[1:])
            nr, nz = NN[:, 1], -NN[:, 0]
            if inside:
                nr, nz = -nr, -nz
            T = np.linspace(0, 2 * math.pi, n + 1)
            N = np.stack([nr[:, None] * np.cos(T) / scale[0], nr[:, None] * np.sin(T) / scale[1], np.repeat(nz[:, None], n + 1, 1)], -1)
            Q = np.concatenate([P, P[:, :1]], 1)
            if uv01:
                z0, z1 = prof[:, 1].min(), prof[:, 1].max()
                UV = np.stack([np.repeat((T / (2 * math.pi))[None], len(seg), 0), np.repeat(1 - (seg[:, 1:] - z0) / max(z1 - z0, 1e-6), n + 1, 1)], -1)
            else:
                s = np.concatenate([[0], np.linalg.norm(d, axis=1).cumsum()])
                UV = np.stack([np.repeat((T * prof[:, 0].max() / 100)[None], len(seg), 0), np.repeat(s[:, None] / 100, n + 1, 1)], -1)
            i = np.arange(Q.shape[0] * Q.shape[1]).reshape(Q.shape[:2])
            a, b, c, e = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
            self.add(Q.reshape(-1, 3), np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, e], 1)]), N.reshape(-1, 3), UV.reshape(-1, 2), slot, C, **kw)
        return self

    def tube(self, path, r, slot, n=10, closed=False, caps=True, C=None, **kw):
        path = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(r, float), (len(path),))
        T = norm(np.gradient(path, axis=0)) if not closed else norm(np.roll(path, -1, 0) - np.roll(path, 1, 0))
        up = np.array([0, 0, 1.0]) if abs(T[0][2]) < 0.9 else np.array([1.0, 0, 0])
        U = [norm(np.cross(T[0], up))]
        for k in range(1, len(path)):
            U.append(norm(U[-1] - T[k] * (U[-1] @ T[k])))
        U = np.array(U)
        V = np.cross(T, U)
        t = np.linspace(0, 2 * math.pi, n, endpoint=False)
        ring = path[:, None] + r[:, None, None] * (np.cos(t)[None, :, None] * U[:, None] + np.sin(t)[None, :, None] * V[:, None])
        if closed:
            ring = np.concatenate([ring, ring[:1]])
            path = np.concatenate([path, path[:1]])
        self.grid(ring, slot, wrap=True, out=path, C=C, **kw)
        if caps and not closed:
            for e, s in ((0, -1), (-1, 1)):
                P = np.concatenate([ring[e], path[e][None]])
                F = [[k, (k + 1) % n, n] for k in range(n)]
                self.add(P, F, np.repeat((s * T[e])[None], n + 1, 0), np.zeros((n + 1, 2)), slot, C, **kw)
        return self

    def loft(self, rings, slot, out=None, cap0=False, cap1=False, sharp=True, C=None, **kw):
        """Closed rings (k, n, 3) joined into a skin. A repeated ring marks a hard edge."""
        rings = np.asarray(rings, float)
        cuts = [0] + [k for k in range(1, len(rings)) if np.abs(rings[k] - rings[k - 1]).max() < 1e-9] + [len(rings)]
        cen = rings.mean(axis=(0, 1)) if out is None else out
        for a, b in zip(cuts[:-1], cuts[1:]):
            if b - a > 1:
                self.grid(rings[a:b], slot, wrap=True, out=None if isinstance(cen, str) else cen, C=None if C is None else np.asarray(C)[a:b], **kw)
        for on, ring, s in ((cap0, rings[0], 0), (cap1, rings[-1], 1)):
            if on:
                c = ring.mean(0)
                n = len(ring)
                N = norm(np.cross(ring[0] - c, ring[n // 4] - c))
                if N @ (c - rings.mean(axis=(0, 1))) < 0:
                    N = -N
                P = np.concatenate([ring, c[None]])
                self.add(P, [[k, (k + 1) % n, n] for k in range(n)], np.repeat(N[None], n + 1, 0), P[:, :2] / 100, slot, None, **kw)
        return self

    def sweep(self, prof, path, slot, closed_prof=True, sharp=30.0, C=None, caps=True, **kw):
        """An open 3D polyline path with a 2D profile (side, up); mitred corners, for trim. side = right of the path."""
        prof, path = np.asarray(prof, float), np.asarray(path, float)
        T = norm(np.diff(path, axis=0))
        side = np.cross(T, [0, 0, 1.0])
        vert = np.abs(T[:, 2]) > 0.9
        frames = []
        for k in range(len(path)):
            a, b = side[max(k - 1, 0)], side[min(k, len(side) - 1)]
            m = norm(a + b)
            frames.append(m / max(m @ a, 0.3))
        pr = np.concatenate([prof, prof[:1]]) if closed_prof else prof
        area = 0.5 * np.sum(prof[:, 0] * np.roll(prof[:, 1], -1) - np.roll(prof[:, 0], -1) * prof[:, 1])
        for seg in _split(pr, sharp):
            for k in range(len(path) - 1):
                A = np.stack([path[k] + s * frames[k] + np.array([0, 0, u]) for s, u in seg])
                B = np.stack([path[k + 1] + s * frames[k + 1] + np.array([0, 0, u]) for s, u in seg])
                L = np.linalg.norm(path[k + 1] - path[k])
                d = np.diff(seg, axis=0)
                nn = np.concatenate([d, d[-1:]])
                nn[1:-1] = norm(d[:-1]) + norm(d[1:])
                nn = np.stack([nn[:, 1], -nn[:, 0]], 1) * (1 if area > 0 else -1)
                sd = side[k]
                N = norm(nn[:, :1] * sd + nn[:, 1:] * np.array([0, 0, 1.0]))
                s = np.concatenate([[0], np.linalg.norm(d, axis=1).cumsum()]) / 100
                steps = max(int(L // 40), 1)
                t = np.linspace(0, 1, steps + 1)
                P = A[None] * (1 - t)[:, None, None] + B[None] * t[:, None, None]
                UV = np.stack([np.repeat(t[:, None] * L / 100, len(seg), 1), np.repeat(s[None], steps + 1, 0)], -1)
                i = np.arange(P.shape[0] * P.shape[1]).reshape(P.shape[:2])
                a, b, c, e = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
                self.add(P.reshape(-1, 3), np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, e], 1)]), np.tile(N, (steps + 1, 1)), UV.reshape(-1, 2), slot, C, **kw)
        return self

    def rod(self, p0, p1, r, slot, n=12, **kw):
        return self.tube(np.linspace(p0, p1, 2), r, slot, n, **kw)

    # -- finish --
    def data(self):
        by = {}
        for p in self.parts:
            by.setdefault(p[5], []).append(p)
        out = []
        for slot, ps in by.items():
            P, N, UV, C = (np.concatenate([p[k] for p in ps]) for k in range(4))
            off = np.cumsum([0] + [len(p[0]) for p in ps[:-1]])
            F = np.concatenate([p[4] + o for p, o in zip(ps, off)])
            if self.dirt:
                C = C.copy()
                C[:, 1] = np.maximum(C[:, 1], self.dirt * np.exp(-np.maximum(P[:, 2], 0) / self.dirt_h))
            out.append((slot, P, norm(N), UV, np.clip(C, 0, 1), F))
        return out


def _split(prof, sharp):
    """A polyline cut at corners sharper than `sharp` degrees, so each piece gets smooth normals of its own."""
    keep = np.concatenate([[True], np.linalg.norm(np.diff(prof, axis=0), axis=1) > 1e-9])
    prof = prof[keep]
    d = norm(np.diff(prof, axis=0))
    cuts = [0]
    for k in range(1, len(prof) - 1):
        if math.degrees(math.acos(np.clip(d[k - 1] @ d[k], -1, 1))) > sharp:
            cuts.append(k)
    cuts.append(len(prof) - 1)
    return [prof[a:b + 1] for a, b in zip(cuts[:-1], cuts[1:])]


def ell(cx, cy, z, a, b, n=48, p=2.0, b2=None):
    """A superellipse ring: half sizes a (x), b (+y) and b2 (-y)."""
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    c, s = np.cos(t), np.sin(t)
    x = np.sign(c) * np.abs(c) ** (2 / p) * a
    y = np.sign(s) * np.abs(s) ** (2 / p) * np.where(s >= 0, b, b if b2 is None else b2)
    return np.stack([cx + x, cy + y, np.full(n, float(z))], -1)


def rrect(cx, cy, z, w, l, r, per=6):
    """A rounded rectangle ring (w along x, l along y), the same point count whatever the size."""
    pts = []
    for qx, qy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for a in np.radians(np.linspace(a0, a0 + 90, per)):
            pts.append((cx + qx * (w / 2 - r) + r * math.cos(a), cy + qy * (l / 2 - r) + r * math.sin(a), z))
    return np.array(pts)


def bez(*p, n=12):
    p = [np.asarray(q, float) for q in p]
    t = np.linspace(0, 1, n)[:, None]
    while len(p) > 1:
        p = [a * (1 - t) + b * t for a, b in zip(p[:-1], p[1:])]
    return p[0]


def spline(pts, n=8):
    """Catmull-Rom through the points."""
    p = np.asarray(pts, float)
    p = np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]])
    out = []
    for k in range(1, len(p) - 2):
        t = np.linspace(0, 1, n, endpoint=False)[:, None]
        a, b, c, d = p[k - 1:k + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.concatenate(out + [p[-2:-1]])


# ---------------------------------------------------------------------------------------------------------------
# Cloth: position-based dynamics on a grid, against rounded boxes and the floor.
# ---------------------------------------------------------------------------------------------------------------
class Cloth:
    def __init__(self, P, spacing=None, mask=None, stretch=1.0, bend=0.3, shear=0.6):
        self.P = np.asarray(P, float).copy()
        self.V = np.zeros_like(self.P)
        h, w = self.P.shape[:2]
        self.mask = np.ones((h, w), bool) if mask is None else mask
        s = spacing
        self.con = []
        sl = np.s_
        for k, st in ((1, stretch), (2, bend)):
            for off in range(2 * k):
                ia = np.arange(w - k)
                ia = ia[(ia % (2 * k)) == off] if k == 1 else ia[((ia // 1) % (2 * k)) == off]
                self.con.append((sl[:, ia], sl[:, ia + k], s * k, st))
                ja = np.arange(h - k)
                ja = ja[(ja % (2 * k)) == off]
                self.con.append((sl[ja, :], sl[ja + k, :], s * k, st))
        for off in range(2):
            ja = np.arange(h - 1)
            ja = ja[ja % 2 == off]
            self.con.append((np.ix_(ja, np.arange(w - 1)), np.ix_(ja + 1, np.arange(1, w)), s * math.sqrt(2), shear))
            self.con.append((np.ix_(ja, np.arange(1, w)), np.ix_(ja + 1, np.arange(w - 1)), s * math.sqrt(2), shear))
        self.pin = np.zeros((h, w), bool)

    def solve(self, colliders, steps=300, iters=12, dt=1 / 60, g=-981.0, damp=0.985, friction=0.6, force=None, thick=0.5, vmax=250.0):
        P, V, m = self.P, self.V, self.mask
        live = (m & ~self.pin)[..., None].astype(float)
        for step in range(steps):
            V[..., 2] += g * dt
            if force is not None:
                V += force(P, step) * dt
            V *= damp
            sp = np.linalg.norm(V, axis=-1, keepdims=True)
            V *= np.minimum(1, vmax / np.maximum(sp, 1e-6))
            old = P.copy()
            P += V * dt * live
            for it in range(iters):
                for a, b, rest, st in self.con:
                    pa, pb = P[a], P[b]
                    wa, wb = live[a], live[b]
                    ok = (m[a] & m[b])[..., None]
                    d = pb - pa
                    L = np.maximum(np.linalg.norm(d, axis=-1, keepdims=True), 1e-6)
                    c = st * (L - rest) / L * ok / np.maximum(wa + wb, 1e-6)
                    P[a] = pa + d * c * wa
                    P[b] = pb - d * c * wb
                if it % 3 == 2 or it == iters - 1:
                    for col in colliders:
                        Q, hit = col(P, thick)
                        mv = Q - old
                        n = norm(Q - P)
                        tang = mv - n * (mv * n).sum(-1, keepdims=True)
                        Q = np.where(hit[..., None], Q - tang * friction, Q)
                        P[...] = np.where((hit & ~self.pin)[..., None], Q, P)
            V[...] = (P - old) / dt
        return self


def box_col(lo, hi, r=3.0, top_fn=None):
    """Keeps points outside a rounded box."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    c, h = (lo + hi) / 2, (hi - lo) / 2 - r

    def f(P, thick):
        q = P - c
        inner = np.clip(q, -h, h)
        d = q - inner
        L = np.linalg.norm(d, axis=-1)
        R = r + thick
        hit = L < R
        deep = L < 1e-6   # inside the core: out through the nearest face
        out = inner + d / np.maximum(L, 1e-9)[..., None] * R
        if deep.any():
            gap = (h + R) - np.abs(q)
            ax = np.argmin(gap, -1)
            e = np.eye(3)[ax]
            full = np.where(e > 0, np.sign(q + 1e-9) * (h + R), q)
            out = np.where(deep[..., None], full, out)
        return out + c, hit
    return f


def floor_col(z=0.0):
    def f(P, thick):
        hit = P[..., 2] < z + thick
        Q = P.copy()
        Q[..., 2] = np.where(hit, z + thick, P[..., 2])
        return Q, hit
    return f


def cloth_mesh(m, cl, slot, uvscale=100.0, dirt=None, s=1.0, both=True, fine=0.0, seed=1):
    """Adds a solved cloth; masked cells are left out."""
    P = cl.P
    h, w = P.shape[:2]
    UV = np.stack(np.meshgrid(np.arange(w) * s / uvscale, np.arange(h) * s / uvscale), -1)
    du, dv = np.gradient(P, axis=1), np.gradient(P, axis=0)
    N = norm(np.cross(du, dv))
    if N[cl.mask][:, 2].mean() < 0:
        N = -N
    # Creases darken: where the sheet curves inwards.
    lap = np.zeros((h, w))
    lap[1:-1, 1:-1] = ((P[2:, 1:-1] + P[:-2, 1:-1] + P[1:-1, 2:] + P[1:-1, :-2]) / 4 - P[1:-1, 1:-1] * 1.0).__mul__(N[1:-1, 1:-1]).sum(-1) / s
    C = np.zeros((h, w, 3))
    C[..., 0] = np.clip(lap * 2.2, 0, 0.6)
    if dirt is not None:
        C[..., 1] = dirt(P)
    i = np.arange(h * w).reshape(h, w)
    ok = cl.mask[:-1, :-1] & cl.mask[:-1, 1:] & cl.mask[1:, 1:] & cl.mask[1:, :-1]
    a, b, c, d = i[:-1, :-1][ok], i[:-1, 1:][ok], i[1:, 1:][ok], i[1:, :-1][ok]
    F = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
    used = np.unique(F)
    re = np.full(h * w, -1)
    re[used] = np.arange(len(used))
    m.add(P.reshape(-1, 3)[used], re[F], N.reshape(-1, 3)[used], UV.reshape(-1, 2)[used], slot, C.reshape(-1, 3)[used], both=both)


# ---------------------------------------------------------------------------------------------------------------
# GLB
# ---------------------------------------------------------------------------------------------------------------
def write_glb(mesh, path):
    """Unreal (x, y, z) cm -> glTF (x, z, y) m: a swap (mirror), so the winding is turned round too."""
    blob, views, acc, prims, mats = bytearray(), [], [], [], []

    def put(a, comp, typ, target, mm=False):
        while len(blob) % 4:
            blob.append(0)
        raw = a.tobytes()
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(raw), "target": target})
        blob.extend(raw)
        e = {"bufferView": len(views) - 1, "componentType": comp, "count": int(a.shape[0]), "type": typ}
        if mm:
            e["min"], e["max"] = a.min(0).tolist(), a.max(0).tolist()
        acc.append(e)
        return len(acc) - 1

    tris = 0
    for slot, P, N, UV, C, F in mesh.data():
        col = np.concatenate([C, np.ones((len(C), 1))], 1)
        at = {"POSITION": put((P[:, [0, 2, 1]] * 0.01).astype(np.float32), 5126, "VEC3", 34962, True),
              "NORMAL": put(N[:, [0, 2, 1]].astype(np.float32), 5126, "VEC3", 34962),
              "TEXCOORD_0": put(UV.astype(np.float32), 5126, "VEC2", 34962),
              "COLOR_0": put(col.astype(np.float32), 5126, "VEC4", 34962)}
        idx = put(F[:, ::-1].reshape(-1).astype(np.uint32), 5125, "SCALAR", 34963)
        mats.append({"name": slot, "doubleSided": False})
        prims.append({"attributes": at, "indices": idx, "material": len(mats) - 1})
        tris += len(F)
    js = {"asset": {"version": "2.0", "generator": "LIVE FEED lf_props_interior"}, "scene": 0, "scenes": [{"nodes": [0]}],
          "nodes": [{"mesh": 0, "name": mesh.name}], "meshes": [{"name": mesh.name, "primitives": prims}], "materials": mats,
          "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": acc}
    j = json.dumps(js).encode()
    j += b" " * (-len(j) % 4)
    blob.extend(b"\0" * (-len(blob) % 4))
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(blob)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))
    return tris


BUILDERS = {}


def prop(collision="none", **kw):
    """collision: none | box (one box) | complex (the mesh itself, for bullets and feet)."""
    def deco(fn):
        name = fn.__name__
        BUILDERS[name] = (lambda: _run(fn, name, collision, kw))
        return fn
    return deco


def _run(fn, name, collision, kw):
    m = Mesh("SM_R205_" + name, collision, **kw)
    fn(m)
    return m


def main(argv):
    import lf_room205_models, lf_room205_smalls  # noqa: F401, E401  (they register the builders)
    import lf_props_interior as me
    os.makedirs(OUT, exist_ok=True)
    info_path = os.path.join(OUT, "meshes.json")
    info = json.load(open(info_path)) if os.path.exists(info_path) else {}
    for name, build in me.BUILDERS.items():
        if argv and not any(name.lower().startswith(a.lower()) for a in argv):
            continue
        m = build()
        tris = write_glb(m, os.path.join(OUT, m.name + ".glb"))
        info[m.name] = {"collision": m.collision, "tris": tris, "slots": [d[0] for d in m.data()]}
        P = np.concatenate([d[1] for d in m.data()])
        print("%-28s %6d tris  %s .. %s  %s" % (m.name, tris, P.min(0).round(1), P.max(0).round(1), info[m.name]["slots"]))
    if not argv:
        info = {k: v for k, v in info.items() if k[8:] in me.BUILDERS}
    json.dump(info, open(info_path, "w"), indent=1)


if __name__ == "__main__":
    sys.path.insert(0, HERE)
    main(sys.argv[1:])
