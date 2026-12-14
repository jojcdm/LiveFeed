"""LIVE FEED - the officer's duty uniform: creased long sleeves with buttoned cuffs, trousers and black duty boots, modelled
in code round the MetaHuman officer's body (reference pose) and skinned to its bones.
Reads build/body_*.bin, build/outfit_*.bin, build/bones.json (one-off dumps of the two MetaHuman meshes: keep them); writes
build/uniform_*.bin and build/T_*.png, which Scripts/create_uniform_mesh.py turns into /Game/LiveFeed/Bodycam/Uniform.
Run with the lf9 venv:  python build_uniform_mesh.py
"""
import json

import numpy as np
from scipy.interpolate import PchipInterpolator as Pc
from scipy.ndimage import gaussian_filter, gaussian_filter1d

from uniform_lib import (B, TAU, Limb, Noise, add, bake, cord, disc, folds, gauss, load, low_fourier, outward, png,
                         ray_profile, ring_tris, rings, smooth01, tiles, tube_mesh, write)


CUFF = 5.4      # cm, the cuff's length


# ---- sleeves ---------------------------------------------------------------------------------------------------
def sleeve_height(th, s, J, cuff0):
    """Fold height (cm, >= 0) of the shirt sleeve. J = elbow, cuff0 = where the cuff starts."""
    fore = smooth01(J - 2, J + 8, s) * (1 - smooth01(cuff0 - 0.6, cuff0, s))
    upper = 1 - smooth01(J - 6, J + 3, s)
    body = 1 - smooth01(cuff0 - 0.5, cuff0, s)
    h = fore * (0.20 * folds(3, th, s, 0.045, 1.25, 13.0) + 0.12 * folds(17, th, s, -0.07, 1.7, 9.0))   # halved (S2-09): deep soft rolls read as inflated rubber
    h += upper * (0.62 * folds(29, th, s, -0.04, 1.2, 14.0) + 0.30 * folds(31, th, s, 0.08, 1.8, 8.0))
    # The elbow: folds fan out from the inside of the bend.
    h += 0.75 * gauss(s, J + 0.5, 5.2) * (0.30 + 0.70 * (0.5 + 0.5 * np.cos(th)) ** 1.2) * rings(41, th, s, 2.6, 2.4, 0.0)
    # Cloth pushed up against the cuff.
    h += 0.38 * gauss(s, cuff0 - 2.8, 2.6) * body * rings(53, th, s, 1.9, 1.2, 2.0)
    return h + body * (0.10 * folds(61, th, s, 0.12, 3.2, 3.0) + 0.05 * folds(67, th, s, -0.2, 5.5, 1.6))


def arm_weights(C, side, J, s):
    """Linear along the twist bones, with a soft elbow."""
    S, E, H = (C[f'{b}_{side}'] for b in ('upperarm', 'lowerarm', 'hand'))
    up, lo = (E - S) / np.linalg.norm(E - S), (H - E) / np.linalg.norm(H - E)
    k = smooth01(J - 4.5, J + 4.5, s)
    out = []
    for root, o, d, base, g in (('upperarm', S, up, 0.0, 1 - k), ('lowerarm', E, lo, J, k)):
        ch = sorted([(base, f'{root}_{side}')] + [(base + (C[b] - o) @ d, b) for b in (f'{root}_twist_01_{side}', f'{root}_twist_02_{side}')])
        pos = [p for p, _ in ch]
        out += [(b, np.interp(s, pos, np.eye(len(ch))[i]) * g) for i, (_, b) in enumerate(ch)]
    return out


def build_sleeve(side, C, body, outfit, maps):
    sg = 1 if side == 'l' else -1
    S, E, H = (C[f'{b}_{side}'] for b in ('upperarm', 'lowerarm', 'hand'))
    up = (E - S) / np.linalg.norm(E - S)
    front = (H - E) - ((H - E) @ up) * up                     # the side the elbow bends to
    limb = Limb([S, E, H], front / np.linalg.norm(front), 2.6)
    J, L = limb.joint, limb.len + 0.7
    cuff0 = L - CUFF
    s = np.r_[np.linspace(4, J - 9, 26)[:-1], np.linspace(J - 9, J + 9, 62)[:-1], np.linspace(J + 9, cuff0 - 8, 22)[:-1],
              np.linspace(cuff0 - 8, cuff0 + 0.05, 34), np.array([0.12, 0.3, 0.8, 1.7, 2.8, 3.9, 4.8, 5.1, CUFF]) + cuff0]
    nth = 96
    a = np.linspace(0, TAU, nth, endpoint=False)              # mirrored on the right arm, so one set of maps fits both
    P, D = limb.dirs(s, a * sg)
    r, ro = ray_profile(*body, P, D, 11.0), ray_profile(*outfit, P, D, 13.0)
    R = gaussian_filter1d(low_fourier(r), 2.0, axis=0)
    R = R + np.interp(s, [0, 10, 24, J, J + 8, cuff0 - 6, cuff0], [1.0, 1.5, 1.4, 0.8, 0.45, 0.3, 0.35])[:, None]
    R = np.maximum(R, (ro + 0.35) * (1 - smooth01(8, 12, s))[:, None])
    # The cuff: a stiff, slightly oval band over the glove's wrist.
    rc = 2.95 * (1 + 0.10 * np.cos(2 * (a - 1.2)))            # 4.45 -> 3.5 (S2-09) -> 2.95 (S3-14): closed round the wrist
    k = smooth01(cuff0 - 5.0, cuff0 - 0.1, s)[:, None] ** 1.6   # the sleeve is gathered into it
    R = R * (1 - k) + (rc + 0.30)[None] * k
    TH, SS = np.meshgrid(a, s)
    R = R + sleeve_height(TH, SS, J, cuff0)
    on = s >= cuff0 + 0.06
    R[on] = rc + np.interp(s[on], [cuff0, cuff0 + 0.3, L - 0.3, L], [0.16, 0.30, 0.30, 0.16])[:, None] + 0.05 * (folds(71, TH, SS, 0.0, 2.2, 3.5)[on] - 0.4)
    R[on] += (0.2 * smooth01(2.05, 2.12, TH) * (1 - smooth01(2.6, 3.1, TH)))[on]     # the buttoned overlap
    R = np.maximum(R, r * (s < L - 1)[:, None] + 0.3)
    print(f'sleeve {side}: skin {r[s > J + 8].mean():.2f}, forearm {R[(s > J + 8) & (s < cuff0 - 4)].mean():.2f}, wrist skin {r[on].mean():.2f} max {r[on].max():.2f}, cuff {R[on].mean():.2f} cm')
    x, n, uv, tri, sv = tube_mesh(limb, s, R, (4.5, 0.28), sg < 0)
    add(x, n, uv, tri, 0, arm_weights(C, side, J, sv))
    for bs in (cuff0 + 1.5, cuff0 + 3.7):
        q = np.array([bs])
        Pb, Db = limb.dirs(q, np.array([2.35 * sg]))
        rr = np.interp(2.35, a, R[np.searchsorted(s, bs)])
        disc(Pb[0] + Db[0, 0] * (rr + 0.02), Db[0, 0], limb.at(q)[1][0], 0.52, 0.17, 3, arm_weights(C, side, J, q))
    if not maps:
        return
    nu, nv = 1024, 2048
    TT, S2 = np.meshgrid(np.linspace(0, TAU, nu, endpoint=False), np.linspace(4.0, L, nv))
    full = sleeve_height(TT, S2, J, cuff0)
    dv, du = (L - 4.0) / nv, TAU * 5.6 / nu
    Hh = (full - gaussian_filter(full, (0.55 / dv, 0.75 / du), mode=('nearest', 'wrap'))) * 1.15   # minus what the mesh has
    seam = np.abs(TT - np.pi) * 5.6
    Hh += -0.07 * np.exp(-(seam / 0.10) ** 2) + 0.025 * np.exp(-((seam - 0.55) / 0.22) ** 2)
    Hh -= 0.030 * np.exp(-((seam - 0.55) / 0.05) ** 2) * (np.mod(S2 / 0.32, 1) < 0.62)
    inc = S2 > cuff0
    Hh += (1 - inc) * (0.07 * folds(81, TT, S2, 0.10, 3.6, 4.5, sharp=0.5) + 0.035 * folds(83, TT, S2, -0.16, 6.5, 2.4, sharp=0.5))   # fine sharp creases
    thread = np.zeros_like(Hh)
    for off in (0.45, CUFF - 0.55):                                                                       # cuff stitching
        Hh += inc * (0.03 * np.exp(-((S2 - cuff0 - off) / 0.25) ** 2)
                     - 0.035 * np.exp(-((S2 - cuff0 - off) / 0.05) ** 2) * (np.mod(TT * 5.0 / 0.32, 1) < 0.62))
        thread += inc * np.exp(-((S2 - cuff0 - off) / 0.045) ** 2) * (np.mod(TT * 5.0 / 0.32, 1) < 0.62)
    thread += np.exp(-((seam - 0.55) / 0.045) ** 2) * (np.mod(S2 / 0.32, 1) < 0.62)
    worn = np.clip(np.exp(-((S2 - L + 0.12) / 0.14) ** 2) + 0.7 * np.exp(-((S2 - cuff0 - 0.12) / 0.10) ** 2), 0, 1)     # rubbed edges
    Hh += inc * 0.05 * (folds(71, TT, S2, 0.0, 2.2, 3.5) - 0.4) - 0.06 * np.exp(-((S2 - cuff0) / 0.08) ** 2)
    cav = bake('DutySleeve', Hh, du, dv) * (1 - 0.45 * np.exp(-((S2 - cuff0 + 0.25) / 0.35) ** 2))
    d = full - gaussian_filter(full, (1.6 / dv, 1.6 / du), mode=('nearest', 'wrap'))
    png('DutySleeve_M', np.stack([cav * np.clip(1 + d * 1.3, 0.45, 1), np.clip(d * 2.5, 0, 1), np.clip(0.8 * thread + 0.6 * worn, 0, 1)], -1))


# ---- trousers --------------------------------------------------------------------------------------------------
def leg_height(th, s, J, L):
    """Trouser folds. s runs from the hip joint down; th 0 = front."""
    h = 0.75 * (1 - smooth01(J - 14, J, s)) * folds(103, th, s, 0.03, 1.2, 20.0) + 0.45 * folds(107, th, s, -0.035, 1.5, 15.0)
    h += 0.65 * smooth01(J, J + 10, s) * folds(109, th, s, 0.025, 1.2, 17.0)
    h += 0.95 * gauss(s, J + 1, 6.5) * (0.35 + 0.65 * (0.5 - 0.5 * np.cos(th)) ** 1.2) * rings(113, th, s, 3.2, 3.0, np.pi)
    h += 1.15 * gauss(s, L - 9.5, 5.0) * (0.45 + 0.55 * (0.5 + 0.5 * np.cos(th))) * rings(127, th, s, 3.0, -2.0, 0.0)   # break
    h += 0.6 * gauss(s, 16, 6) * (0.5 + 0.5 * np.cos(th)) * rings(131, th, s, 3.6, 3.5, 1.2)
    h += 0.10 * folds(137, th, s, 0.1, 3.2, 4.0)
    return h + 0.22 * (np.exp(-(th / 0.07) ** 2) + np.exp(-((TAU - th) / 0.07) ** 2)) * smooth01(14, 22, s)             # press


def build_leg(side, C, body, outfit, maps):
    sg = 1 if side == 'l' else -1
    hip, K, A = (C[f'{b}_{side}'] for b in ('thigh', 'calf', 'foot'))
    limb = Limb([[10.6 * sg, 2.6, hip[2]], K + [0, 0.3, 0], A + [0, 0.6, -5.2]], np.array([0.0, 1, 0]), 5.0)
    J, L = limb.joint, limb.len + 0.2
    s = np.r_[np.linspace(7, J - 12, 34)[:-1], np.linspace(J - 12, J + 12, 44)[:-1], np.linspace(J + 12, L - 20, 20)[:-1], np.linspace(L - 20, L, 44)]
    a = np.linspace(0, TAU, 96, endpoint=False)
    P, D = limb.dirs(s, a * sg)
    # Inwards, rays reach the other thigh: stop them at the middle plane.
    inw = -D[..., 0] * sg
    lim = np.where(inw > 0.2, np.abs(P[:, None, 0]) / np.maximum(inw, 0.2), 99)
    r, ro = np.minimum(ray_profile(*body, P, D, 13.5), lim), np.minimum(ray_profile(*outfit, P, D, 17.0), lim)
    R = np.maximum(gaussian_filter1d(low_fourier(r, 2), 3.0, axis=0) + 0.9,
                   np.interp(s, [7, 25, J, J + 18, L - 8, L], [10.0, 9.2, 7.9, 7.9, 7.9, 8.2])[:, None])
    R = np.maximum(R, (ro + 0.2) * (1 - smooth01(24, 34, s))[:, None])
    TH, SS = np.meshgrid(a, s)
    R = np.minimum(R + leg_height(TH, SS, J, L) * smooth01(7, 14, SS), lim * 1.03)
    x, n, uv, tri, sv = tube_mesh(limb, s, R, (3.0, 0.3), sg < 0)
    k, p = smooth01(J - 7, J + 7, sv), 0.55 * (1 - smooth01(6, 20, sv))
    add(x, n, uv, tri, 1, [('pelvis', p), (f'thigh_{side}', (1 - k) * (1 - p)), (f'calf_{side}', k * (1 - p))])
    if not maps:
        return
    nu, nv = 1024, 2048
    TT, S2 = np.meshgrid(np.linspace(0, TAU, nu, endpoint=False), np.linspace(7.0, L, nv))
    full = leg_height(TT, S2, J, L)
    dv, du = (L - 7.0) / nv, TAU * 8.3 / nu
    Hh = (full - gaussian_filter(full, (1.1 / dv, 1.0 / du), mode=('nearest', 'wrap'))) * 1.15
    for a0 in (TAU / 4, 3 * TAU / 4):
        seam = np.abs(TT - a0) * 8.3
        Hh += -0.09 * np.exp(-(seam / 0.12) ** 2) + 0.035 * np.exp(-((seam - 0.5) / 0.3) ** 2)
    Hh -= 0.06 * np.exp(-((S2 - (L - 2.2)) / 0.10) ** 2)
    cav = bake('DutyTrouser', Hh, du, dv)
    d = full - gaussian_filter(full, (2.4 / dv, 2.4 / du), mode=('nearest', 'wrap'))
    png('DutyTrouser_M', np.stack([cav * np.clip(1 + d, 0.45, 1), np.clip(d * 1.8, 0, 1), 0 * cav], -1))


# ---- boots -----------------------------------------------------------------------------------------------------
def build_boot(side, C):
    sg = 1 if side == 'l' else -1
    A, Bl = C[f'foot_{side}'], C[f'ball_{side}']
    ax = (Bl - A) * [1, 1, 0]
    ax /= np.linalg.norm(ax)
    lat = np.array([ax[1], -ax[0], 0]) * sg                   # towards the outside of the foot
    org = np.array([A[0], A[1], 0])

    def world(t, l, z):
        return org + np.multiply.outer(t, ax) + np.multiply.outer(l, lat) + np.multiply.outer(z, np.array([0, 0, 1.0]))

    def bw(X):
        t, z = (X - org) @ ax, X[:, 2]
        ball, calf = smooth01(13.0, 17.5, t) * (1 - smooth01(9, 14, z)), smooth01(10.5, 18.0, z)
        return [(f'calf_{side}', calf), (f'ball_{side}', ball * (1 - calf)), (f'foot_{side}', (1 - ball) * (1 - calf))]

    # Side profile: F = shin / instep / toe-top line, K = calf / heel / sole line; W = half width.
    q = np.linspace(0, 1, 13)
    F = Pc(q, [[4.6, 27], [4.6, 21], [4.7, 16], [5.4, 13], [7.2, 10.9], [10.0, 9.2], [13.0, 7.9], [16.0, 7.1], [19.0, 6.7], [22.0, 6.3], [24.6, 5.3], [26.3, 3.6], [26.7, 2.4]])
    Kk = Pc(q, [[-6.9, 27], [-6.8, 21], [-6.5, 15], [-6.9, 10], [-7.8, 6], [-7.9, 2.0], [0, 2.0], [7, 2.0], [13, 2.0], [18, 2.0], [22, 2.0], [25, 2.0], [26.4, 2.2]])
    W = Pc(q, [5.3, 5.2, 4.7, 4.5, 4.5, 4.5, 4.7, 5.1, 5.35, 5.25, 4.6, 3.2, 1.4])
    Lc = Pc(q, [0, 0, 0, 0, 0, 0.1, 0.2, 0.35, 0.35, 0.1, -0.2, -0.4, -0.4])
    u, nth = np.linspace(0, 1, 84), 48
    uu = u[:, None]
    f, k = F(u), Kk(u)
    a = np.linspace(0, TAU, nth, endpoint=False)
    e = 2 / 2.35
    cc, ss = np.sign(np.cos(a)) * np.abs(np.cos(a)) ** e, np.sign(np.sin(a)) * np.abs(np.sin(a)) ** e
    m, d = 0.5 * (f + k), 0.5 * (f - k)
    t, z = m[:, :1] + d[:, :1] * cc, m[:, 1:] + d[:, 1:] * cc
    l = Lc(uu) + W(uu) * ss * (1 + 0.10 * np.clip(-cc, 0, 1) * smooth01(0.4, 0.6, uu))
    # Leather: ankle creases, toe cap and its seam, flex creases over the ball, the sunken tongue.
    n1, front, vamp = Noise(211), np.clip(cc, 0, 1)[None], smooth01(0.6, 0.66, uu)
    disp = 0.22 * gauss(uu, 0.27, 0.07) * np.sin(uu * 95 + 1.5 * np.sin(2 * a)) * (0.4 + 0.6 * front)
    disp = disp + 0.10 * gauss(t, 15.5, 1.6) * np.sin(t * 5.2 + 2 * n1(t / 4, l / 3, 0 * t)) * front
    disp += 0.13 * (t > 19.2) * vamp - 0.10 * gauss(t, 19.1, 0.12) * vamp
    disp += -0.30 * smooth01(0.80, 0.90, cc)[None] * (uu < 0.58) + 0.10 * n1(t / 5, l / 4 + 8, z / 5)
    X = world(t + disp * cc * 0.4, l + disp * ss, z + disp * cc * (uu > 0.3)).reshape(-1, 3)
    n, cap, j = len(u), len(X), np.arange(nth)
    X = np.vstack([X, X[-nth:].mean(0)])
    tri = np.vstack([ring_tris(n, nth), np.stack([(n - 1) * nth + j, (n - 1) * nth + (j + 1) % nth, np.full(nth, cap)], 1)])
    N, tri = outward(X, tri, np.vstack([np.repeat(world(m[:, 0], 0 * u, m[:, 1]), nth, 0), X[-1:]]))
    add(X, N, np.stack([(X - org) @ ax, (X - org) @ lat + X[:, 2]], 1) / 8.0, tri, 2, bw(X))
    # Sole: an outline stepped down through the welt, the lugged side wall and the tread edge. Faceted.
    to = np.linspace(-8.2, 27.1, 60)
    hw = gaussian_filter1d(np.interp(to, [-8.2, -7.6, -6, -3, 3, 9, 15, 19, 23, 25.4, 26.6, 27.1], [0, 2.4, 3.9, 4.35, 4.0, 4.2, 5.4, 5.75, 5.0, 3.5, 2.0, 0]), 0.8)
    hw[[0, -1]] = 0.3
    lc = np.interp(to, [-8, 8, 15, 22, 27], [0, 0.15, 0.35, 0.0, -0.45])
    ot, ol = np.r_[to, to[-2:0:-1]], np.r_[lc + hw, (lc - hw)[-2:0:-1]]
    M = len(ot)
    wrap = lambda v: 0.5 * (np.roll(v, -1) - np.roll(v, 1))
    nt, nl = wrap(ol), -wrap(ot)
    ln = np.maximum(np.hypot(nt, nl), 1e-9)
    nt, nl = nt / ln, nl / ln
    if (nt * (ot - 9.5) + nl * ol).sum() < 0:
        nt, nl = -nt, -nl
    prof = [(2.35, -0.25), (2.35, 0.32), (2.0, 0.36), (1.95, 0.15), (0.5, 0.12), (-0.35, -0.02), (-0.35, -0.6)]
    Xs = []
    for zc, off in prof:
        o = off - 0.16 * (np.arange(M) % 3 == 0) * (0.0 < zc < 1.97)
        Xs.append(world(ot + nt * o, ol + nl * o, zc + 0.9 * gauss(ot, 2.6, 1.9) * (zc < 0.4)))
    X, j, b0 = np.concatenate(Xs + [world(np.array([9.0]), np.array([0.0]), np.array([-0.35]))]), np.arange(M), (len(prof) - 1) * M
    tri = np.vstack([ring_tris(len(prof), M), np.stack([b0 + j, b0 + (j + 1) % M, np.full(M, len(prof) * M)], 1)])
    _, tri = outward(X, tri, np.array([X[:, 0].mean(), X[:, 1].mean(), 1.0]))
    X2, T2 = X[tri].reshape(-1, 3), np.arange(tri.size).reshape(-1, 3)
    fn = np.cross(X2[1::3] - X2[0::3], X2[2::3] - X2[0::3])
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-9)
    add(X2, np.repeat(fn, 3, 0), np.stack([(X2 - org) @ ax, (X2 - org) @ lat], 1) / 8.0, T2, 3, bw(X2))
    # Laces: crossed cords over the tongue, following the instep line, and the eyelets.
    us, v = np.linspace(0.20, 0.545, 9), np.linspace(0, 1, 9)
    for i in range(len(us) - 1):
        p0, p1 = F(us[i]), F(us[i + 1])
        nx = np.array([-(p1 - p0)[1], (p1 - p0)[0]]) / np.linalg.norm(p1 - p0)
        nx = nx if nx.sum() > 0 else -nx
        pt = np.outer(1 - v, p0) + np.outer(v, p1)
        for d1 in (1, -1):
            lift = 0.16 + 0.16 * np.cos((v - 0.5) * np.pi) * (1.25 if d1 > 0 else 0.7) - 0.45 * np.abs(2 * v - 1) ** 3
            cord(world(pt[:, 0] + nx[0] * lift, d1 * (1 - 2 * v) * 2.1, pt[:, 1] + nx[1] * lift), 0.21, 4, bw)
    for p in F(us):
        for d1 in (1, -1):
            c = world(np.array([p[0]]), np.array([d1 * 2.25]), np.array([p[1] - 0.1]))[0]
            nn = lat * d1 * 0.35 + ax * 0.6 + np.array([0, 0, 0.6])
            nn /= np.linalg.norm(nn)
            tt = ax - (ax @ nn) * nn
            disc(c + nn * 0.02, nn, tt / np.linalg.norm(tt), 0.36, 0.14, 4, bw(c[None]))


def main():
    C = {k: np.array(v) for k, v in json.load(open(B / 'bones.json')).items()}
    body, outfit = load('body'), load('outfit')
    for side in 'lr':
        build_sleeve(side, C, body, outfit, side == 'l')
        build_leg(side, C, body, outfit, side == 'l')
        build_boot(side, C)
    tiles()
    write()


if __name__ == '__main__':
    main()
