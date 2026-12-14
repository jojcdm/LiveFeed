# LIVE FEED - a small cloth solver for props (round 3: E3-13 towel, E3-32 window curtain, E3-37 shower curtain). Plain Python with numpy and scipy:
# position based dynamics on a grid, with the floor, boxes and the cloth itself as obstacles.   python Scripts/lf_cloth.py [towel curtain shower]
# Writes Saved/Round3/src/SM_R3_Cloth_*.obj (cm, Z up), each a closed sheet with real thickness. Scripts/place_round3.py places them.
import math
import os
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lf_props_round3 as r3  # noqa: E402


class Cloth:
    def __init__(self, P, rest_u, rest_v, thick, bend=0.12, shear=0.35, grav=981.0, damp=0.012):
        self.p, self.q = P.astype(np.float64).copy(), P.astype(np.float64).copy()      # (nv, nu, 3)
        self.w = np.ones(P.shape[:2])
        self.ru, self.rv, self.th, self.bend, self.shear, self.g, self.damp = rest_u, rest_v, thick, bend, shear, grav, damp

    def _pairs(self, a, b, rest, k):
        """a, b: slices into the grid; moves both ends of every constraint towards its rest length."""
        pa, pb = self.p[a], self.p[b]
        wa, wb = self.w[a][..., None], self.w[b][..., None]
        d = pb - pa
        L = np.linalg.norm(d, axis=-1, keepdims=True) + 1e-9
        c = d * ((L - rest) / L * k / np.maximum(wa + wb, 1e-9))
        self.p[a] += c * wa
        self.p[b] -= c * wb

    def _solve(self):
        s = slice
        for o in (0, 1):
            n = (self.p.shape[1] - o) // 2 * 2 + o
            self._pairs(np.s_[:, o:n:2], np.s_[:, o + 1:n + 1:2], self.ru, 1.0) if n > o else None
            m = (self.p.shape[0] - o) // 2 * 2 + o
            self._pairs(np.s_[o:m:2, :], np.s_[o + 1:m + 1:2, :], self.rv, 1.0) if m > o else None
        dg = math.hypot(self.ru, self.rv)
        for o in (0, 1):
            m = (self.p.shape[0] - o) // 2 * 2 + o
            self._pairs(np.s_[o:m:2, :-1], np.s_[o + 1:m + 1:2, 1:], dg, self.shear)
            self._pairs(np.s_[o:m:2, 1:], np.s_[o + 1:m + 1:2, :-1], dg, self.shear)
        for o in range(4):
            a = np.arange(o, self.p.shape[1] - 2, 4)
            self._pairs(np.ix_(range(self.p.shape[0]), a), np.ix_(range(self.p.shape[0]), a + 2), 2 * self.ru, self.bend)
            a = np.arange(o, self.p.shape[0] - 2, 4)
            self._pairs(np.ix_(a, range(self.p.shape[1])), np.ix_(a + 2, range(self.p.shape[1])), 2 * self.rv, self.bend)

    def step(self, dt, iters=14, hit=True, wind=None, push=None):
        v = (self.p - self.q) * (1 - self.damp)
        self.q = self.p.copy()
        m = self.w[..., None]
        self.p = self.p + m * v
        self.p[..., 2] -= self.w * self.g * dt * dt
        if wind is not None:
            self.p += m * wind * dt * dt
        for _ in range(iters):
            self._solve()
        if hit:
            self._self(2)
        if push:
            push(self)

    def _self(self, n):
        nv, nu = self.p.shape[:2]
        for _ in range(n):
            P = self.p.reshape(-1, 3)
            pr = cKDTree(P).query_pairs(self.th, output_type="ndarray")
            if len(pr) == 0:
                return
            i, j = pr[:, 0], pr[:, 1]
            far = np.maximum(np.abs(i // nu - j // nu), np.abs(i % nu - j % nu)) > max(2, math.ceil(self.th / min(self.ru, self.rv)) + 1)
            i, j = i[far], j[far]
            d = P[j] - P[i]
            L = np.linalg.norm(d, axis=1, keepdims=True) + 1e-9
            c = d / L * (self.th - L) * .5
            add, cnt = np.zeros_like(P), np.ones(len(P))
            np.add.at(add, i, -c)
            np.add.at(add, j, c)
            np.add.at(cnt, i, .6)
            np.add.at(cnt, j, .6)
            self.p += (add / cnt[:, None]).reshape(self.p.shape) * self.w[..., None]
            # friction between layers: touching points lose most of their speed
            t = np.zeros(len(P), bool)
            t[i] = t[j] = True
            t = t.reshape(nv, nu)
            self.q[t] += (self.p[t] - self.q[t]) * .25


def floor(z=0.0, mu=.75):
    def f(c):
        low = c.p[..., 2] < z + c.th * .5
        c.p[..., 2] = np.where(low, z + c.th * .5, c.p[..., 2])
        c.q[low] += (c.p[low] - c.q[low]) * mu
    return f


def smooth(P, n=1):
    for _ in range(n):
        Q = np.pad(P, ((1, 1), (1, 1), (0, 0)), mode="edge")
        P = .5 * P + .125 * (Q[:-2, 1:-1] + Q[2:, 1:-1] + Q[1:-1, :-2] + Q[1:-1, 2:])
    return P


def fine(P, k):
    """The same sheet with k times the rows and columns (cubic)."""
    from scipy.ndimage import map_coordinates
    nv, nu = P.shape[:2]
    V, U = np.meshgrid(np.linspace(0, nv - 1, (nv - 1) * k + 1), np.linspace(0, nu - 1, (nu - 1) * k + 1), indexing="ij")
    return np.stack([map_coordinates(P[..., c], [V, U], order=3, mode="nearest") for c in range(3)], -1)


def thick_mesh(P, t, uv=(1.0, 1.0), hem=0.0, fuzz=0.0, seed=1):
    """A closed sheet t cm thick round P; hem thickens the last rows; fuzz roughens both faces (terry loops)."""
    n = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0))
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-9
    nv, nu = P.shape[:2]
    e = np.minimum(np.minimum(np.arange(nu)[None], nu - 1 - np.arange(nu)[None]), np.minimum(np.arange(nv)[:, None], nv - 1 - np.arange(nv)[:, None]))
    h = t * .5 * (np.where(e == 0, .35, 1.0) + hem * np.where((e > 0) & (e < 4), 1, 0))
    g = np.random.default_rng(seed)
    A = P + n * (h + fuzz * g.random((nv, nu)))[..., None]
    B = P - n * (h + fuzz * g.random((nv, nu)))[..., None]
    m = r3.TMesh()
    grid = lambda Q: (lambda u, v: tuple(Q[int(round(v * (nv - 1))), int(round(u * (nu - 1)))]))
    rect = (0, 0, uv[0], uv[1])
    m.sheet(nu - 1, nv - 1, grid(B), rect)
    m.sheet(nu - 1, nv - 1, grid(A), rect, flip=True)
    ring = [(0, i) for i in range(nu)] + [(j, nu - 1) for j in range(1, nv)] + [(nv - 1, i) for i in range(nu - 2, -1, -1)] + [(j, 0) for j in range(nv - 2, 0, -1)]
    k0, L = len(m.v), len(ring)
    m.v += [tuple(A[r]) for r in ring] + [tuple(B[r]) for r in ring]
    for k in range(L):
        a, b = k0 + k, k0 + (k + 1) % L
        m.uv[len(m.f)] = {i: (.5, .02) for i in (a, b, a + L, b + L)}
        m.f.append((a, a + L, b + L, b))
    return m


def towel():
    """A wet bath towel let go from one hand: 120 x 62 cm, 7 mm terry."""
    nu, nv, d = 84, 44, 1.45
    U, V = np.meshgrid(np.arange(nu) * d, np.arange(nv) * d)
    g = np.random.default_rng(4)
    P = np.stack([U - nu * d / 2, V * .25 + 2 * np.sin(U * .13), 118 - V * .97 + 1.5 * np.sin(U * .21 + V * .1)], -1) + g.normal(0, .12, (nv, nu, 3))
    c = Cloth(P, d, d, 1.7, bend=.16, damp=.02)
    for (j, i) in ((0, 24), (0, 25), (0, 26), (0, 60), (0, 61)):                        # gathered in a fist
        c.w[j, i] = 0
    fl, dt = floor(0), 1 / 120
    for s in range(150):
        for i, x in ((24, -3), (25, 0), (26, 3), (60, 1), (61, 4)):
            t = min(s / 90, 1)
            c.p[0, i] = c.q[0, i] = P[0, i] * (1 - t) + np.array((x, 2.0 * (i > 40), 92.0)) * t
        c.step(dt, 12, s % 2 == 0, push=fl)
    c.w[:] = 1
    for s in range(560):
        c.step(dt, 14, True, wind=np.array((60.0, 35.0, 0)) if s < 60 else None, push=fl)
        if s > 420:
            c.damp = .12
    P = c.p.copy()
    P[..., :2] -= P[..., :2].mean((0, 1))
    P = fine(smooth(P, 1), 2)
    P[..., 2] = np.maximum(P[..., 2], .42)
    return "Towel", thick_mesh(P, .66, (nu * d / 100, nv * d / 100), hem=.5, fuzz=.10)


def drape(W, H, full, seed, nu, nv, pleats, sway, thick, bend, sill=None):
    """A curtain W wide and H tall, cut `full` times wider than its rail and gathered by hand: unequal pleats, pinned at the rings."""
    g = np.random.default_rng(seed)
    du, dv = W * full / (nu - 1), H / (nv - 1)
    s = np.linspace(0, 1, nu)
    k = np.sort(np.concatenate([[0, 1], (np.arange(1, pleats) + g.uniform(-.28, .28, pleats - 1)) / pleats]))   # ring positions along the cloth
    rail = np.interp(np.linspace(0, 1, pleats + 1), np.linspace(0, 1, pleats + 1), np.clip((np.arange(pleats + 1) + g.uniform(-.22, .22, pleats + 1)) / pleats, 0, 1))
    rail[0], rail[-1] = 0, 1
    x = np.interp(s, k, rail) * W - W / 2
    ph = np.interp(s, k, np.arange(pleats + 1))
    need = np.interp(s, k, np.concatenate([np.diff(k), [0]]) * W * full)                                        # cloth between two rings stands out as a pleat
    y = np.sin(ph * np.pi) * np.sign(np.cos(np.floor(ph) * np.pi) + 1e-6) * np.minimum(need * .42, 9.0) * np.where(np.floor(ph) % 2 == 0, 1, -1)
    P = np.stack([np.repeat(x[None], nv, 0), np.repeat(y[None], nv, 0), np.repeat((-np.arange(nv) * dv)[:, None], nu, 1)], -1)
    P += g.normal(0, .12, P.shape)
    c = Cloth(P, du, dv, thick, bend=bend, damp=.02)
    top = P[0].copy()
    pins = [int(round(q * (nu - 1))) for q in k]
    for i in pins:
        for o in (-1, 0, 1):
            if 0 <= i + o < nu:
                c.w[0, i + o] = 0
                top[i + o, 1] *= .35
    c.w[0] = 0
    dt = 1 / 100
    top0 = P[0].copy()
    for n in range(520):
        t = min(n / 140, 1)
        c.p[0] = c.q[0] = top0 * (1 - t) + top * t
        wind = np.array((sway * math.sin(n * .05), sway * .8 * math.sin(n * .031 + 1), 0)) if n < 330 else None
        c.step(dt, 16, n % 2 == 0, wind=wind, push=sill)
        if n > 430:
            c.damp = .10
    return c


def curtain():
    c = drape(118, 150, 1.9, 8, 150, 76, 9, 150, 1.5, .10)
    return "Curtain", thick_mesh(smooth(fine(smooth(c.p, 6), 2), 4), .30, (1.9 * 1.18, 1.5), hem=1.2)


def shower():
    c = drape(96, 172, 1.75, 21, 130, 84, 11, 190, 1.2, .05)
    return "Shower", thick_mesh(smooth(fine(smooth(c.p, 6), 2), 4), .12, (1.0, 1.0), hem=1.0)


ALL = {"towel": towel, "curtain": curtain, "shower": shower}

if __name__ == "__main__":
    for k in sys.argv[1:] or ALL:
        n, m = ALL[k]()
        b = np.array(m.v)
        print(k, "triangles", r3.write(m, f"SM_R3_Cloth_{n}", 80.0), "bounds", b.min(0).round(1), b.max(0).round(1), flush=True)
