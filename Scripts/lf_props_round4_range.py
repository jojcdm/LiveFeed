# LIVE FEED - the firing range's part of lf_props_round4.py: notices, brass, bin, cartons, mats, divider wear (E3-25 to E3-28, E3-30, E3-45).
# World coordinates of Lvl_Range unless noted; the rear wall's face is x = -600. Built by:  python Scripts/lf_props_round4.py
import math

import cv2
import numpy as np
from PIL import Image, ImageDraw

from lf_props_interior import Mesh, Noise3, norm, rotm, rrect, smooth, spline
from lf_props_round4 import art, fbm, font, frame, prop, save

NOTE = [("QUALIFICATION SCHEDULE", "plain", (226, 220, 190), ("Thursday groups, 18:00 to 21:00", "", "Sept 04   Group A   lanes 1-3", "Sept 11   Group B   lanes 1-3", "Sept 18   Group C   lanes 4-6", "Sept 25   Make-up night",
         "Oct 02   Group A   low light", "Oct 09   Group B   low light", "", "Bring 100 rounds, belt, vest, light.", "Scores are posted the next morning.")),
        ("CLEANING ROTA", "grid", (232, 231, 226), ("Week 36|Ortiz|done", "Week 37|Hale|done", "Week 38|Brandt|done", "Week 39|Ortiz|", "Week 40|Whitlock|", "Week 41|Hale|", "Week 42|Brandt|")),
        ("LANE 2 CARRIER OUT OF ORDER", "big", (240, 222, 120), ("Do not send targets.", "Use a stand and the", "yellow line instead.", "", "Parts on order 08/30")),
        ("LEAD SAFETY", "plain", (222, 230, 232), ("Wash your hands and face with cold water", "and soap before you eat, drink or smoke.", "", "Change your shirt before you go home.", "Do not dry sweep. Use the HEPA vacuum.", "Blood lead tests: ask at the front desk.", "",
         "Questions: ext. 214")),
        ("FOR SALE", "hand", (236, 234, 220), ("Duty belt, 36, good", "two mag pouches", "light holder", "", "$40 for the lot", "ask for Dee, nights")),
        ("MISFIRE DRILL", "plain", (232, 231, 226), ("1.  Keep the muzzle downrange.", "2.  Wait thirty seconds.", "3.  Tap, rack, reassess.", "4.  Put duds in the red can.", "5.  Tell the range officer.", "", "Never reuse a dented round.", "Never hand back a hot gun.")),
        ("SCORES  AUG 28", "grid", (232, 231, 226), ("Hale|247|pass", "Ortiz|241|pass", "Whitlock|238|pass", "Brandt|219|pass", "Dunn|201|pass", "Reyes|178|re-shoot")),
        ("LOST AND FOUND", "hand", (200, 222, 190), ("One ear muff, left", "Glove, medium", "Reading glasses", "", "in the cabinet"))]


@art
def Notices():
    """E3-26: eight different sheets with real text, 1024 x 1340 a cell, 4 x 2."""
    W, H = 1024, 1340
    im = Image.new("RGB", (4 * W, 2 * H), (210, 208, 200))
    r = np.random.default_rng(26)
    hand = ("segoescb.ttf", "comicbd.ttf", "arialbd.ttf")
    for k, (title, kind, bg, lines) in enumerate(NOTE):
        p = Image.new("RGB", (W, H), bg)
        d = ImageDraw.Draw(p)
        y = 96
        for part in ([title] if len(title) < 24 else ["LANE 2 CARRIER", "OUT OF ORDER"]):
            f = font(92 if len(title) < 18 else 62, hand if kind == "hand" else ("arialbd.ttf",))
            d.text((W / 2, y), part, font=font(92, ("ariblk.ttf",)) if kind == "big" else f, fill=(24, 24, 28), anchor="mm")
            y += 120
        if kind in ("plain", "grid"):
            d.line((70, y - 40, W - 70, y - 40), fill=(60, 60, 66), width=5)
        y += 20
        if kind == "grid":
            y0 = y
            for n, row in enumerate(["NAME|SCORE|RESULT" if "SCORES" in title else "WEEK|NAME|DONE"] + list(lines)):
                for c, t in enumerate(row.split("|")):
                    pen = c == 2 and n > 0 and "SCORES" not in title
                    f = ("segoesc.ttf",) if pen else (("arialbd.ttf",) if n == 0 else ("arial.ttf",))
                    d.text(((90, 400, 700)[c], y + 40), t, font=font(46, f), fill=(30, 44, 130) if pen else (30, 30, 34), anchor="lm")
                d.line((70, y + 88, W - 70, y + 88), fill=(120, 120, 124), width=3)
                y += 92
            for x in (70, 380, 680, W - 70):
                d.line((x, y0 - 40, x, y - 4), fill=(120, 120, 124), width=3)
        else:
            size = {"plain": 45, "big": 74, "hand": 76}[kind]
            for t in lines:
                fs = hand if kind == "hand" else ("arial.ttf",)
                while font(size, fs).getlength(t) > W - 150:
                    size -= 2
                d.text((W / 2 if kind == "big" else 80, y + 40), t, font=font(size, fs), fill=(34, 40, 110) if kind == "hand" else (34, 34, 38), anchor="mm" if kind == "big" else "lm")
                y += int(size * 1.55)
        if kind in ("plain", "big"):                                                       # signed and dated by hand
            d.line([(560 + q * 9, H - 150 + 26 * math.sin(q * 1.15 + k) * r.uniform(.3, 1.2)) for q in range(34)], fill=(26, 36, 120), width=5, joint="curve")
            d.text((700, H - 92), "Range Officer   8/%d" % r.integers(10, 30), font=font(32, ("arial.ttf",)), fill=(50, 50, 54), anchor="mm")
        if k in (0, 5):
            d.ellipse((640, 820, 890, 1070), outline=(190, 168, 128), width=8)               # a mug's ring
        a = np.asarray(p).astype(np.float32)
        yy, xx = np.mgrid[0:H, 0:W]
        a *= (.93 + .10 * fbm(W, H, 5, 5, k) - .10 * np.exp(-((yy - H / 2) / 5.0) ** 2) * (k % 3 == 0))[..., None]
        e = np.minimum(np.minimum(xx, W - xx), np.minimum(yy, H - yy))
        a *= (1 - .16 * np.exp(-e / 40.0) * fbm(W, H, 9, 3, k + 40))[..., None] * np.array((1, .99, .96 - .02 * (k % 3)))
        im.paste(Image.fromarray(a.clip(0, 255).astype(np.uint8)), ((k % 4) * W, (k // 4) * H))
    save("T_R4_Notices", im)


@prop
def NoticeSheets():
    """Board centre y -50, z 160 (inside 88 x 66): sheets that hang from one or two pins, overlap, and curl."""
    m, r = Mesh("SM_R4_Notices"), np.random.default_rng(2)
    X0 = -600 + 1.5
    put = ((0, 28, 11, 21, 28, 1.5, 2.6), (6, 33, -17, 17, 22, -3, 2.0), (1, 7, 12, 20, 26, -2.2, 1.4), (4, 12, -15, 14, 18, 5, 3.0), (2, -15, 14, 22, 28, 1.2, 1.0), (3, -11, -14, 19, 25, -1.5, 2.2), (5, -33, 7, 18, 24, 2.4, 3.2),
           (7, -34, -21, 12, 15, -6, 2.4))
    u, v = np.meshgrid(np.linspace(0, 1, 17), np.linspace(0, 1, 21))
    for n, (k, dy, dz, w, h, tilt, curl) in enumerate(put):
        uu = u if n % 2 == 0 else 1 - u
        c1 = np.clip(uu + v - 1.15, 0, 1) ** 2 * 4.5 * curl                                # a lower corner comes forward
        c2 = np.clip(v - .55, 0, 1) ** 2 * curl * 1.3 + .25 * np.sin(u * 5 + n) * v
        c3 = np.clip((1 - uu) + (1 - v) - 1.5, 0, 1) ** 2 * 3.2 * curl * (n % 3 == 0)
        a = math.radians(tilt)

        def at(s, t, out):                                                                   # s to the reader's right (-Y), t down
            px, pz = (s - .5) * w, (.5 - t) * h
            return np.stack([X0 + .12 + .16 * n + np.maximum(out, 0), -50 + dy - (px * math.cos(a) - pz * math.sin(a)), 160 + dz + px * math.sin(a) + pz * math.cos(a)], -1)
        m.grid(at(u, v, c1 + c2 + c3), "Notice", uv=np.stack([((k % 4) + .002 + u * .996) / 4, ((k // 4) + .002 + v * .996) / 2], -1), out=(-1000, -50, 160), both=True, C=[1, 1, 1])
        R = rotm(0, -90, 0)
        R = R if R[0, 2] > 0 else rotm(0, 90, 0)
        for s in ((.5,) if n % 3 == 1 else (.12, .88)):
            q = at(np.array(s), np.array(.04), np.array(.2))
            m.lathe([(.16, 0), (.16, .3), (.42, .45), (.5, .8), (.4, 1.1), (0, 1.2)], ("PinRed", "PinBlue", "PinSteel")[(n + int(s * 10)) % 3], 12, C=[1, 1, 1], pos=q, rot=R)
    for _ in range(60):                                                                      # old pin holes
        y, z, x = -50 + r.uniform(-43, 43), 160 + r.uniform(-32, 32), X0 + .03
        m.quad([(x, y - .11, z - .11), (x, y + .11, z - .11), (x, y + .11, z + .11), (x, y - .11, z + .11)], "Hole", normal=(1, 0, 0), C=[1, 1, 1])
    return m


def case9(n=10):
    """A fired 9 mm case: rim, groove, straight wall with a lip, hollow and dark inside."""
    m = Mesh("c")
    m.lathe([(0, 0), (.46, 0), (.498, .04), (.498, .12), (.43, .16), (.43, .22), (.495, .30), (.483, 1.915), (.44, 1.92)], "Brass", n, sharp=40)
    m.lathe([(.44, 1.92), (.43, .42), (0, .36)], "BrassDark", n, inside=True)
    return m


@prop
def BrassFill():
    """E3-28. Origin: the pail's foot; its false bottom is z 22 at radius 13.9, its rim z 28.4. Cases at every angle, three deep, no mound."""
    m, g, one = Mesh("SM_R4_BrassFill"), np.random.default_rng(28), case9()
    s, R = .2, 13.6
    N = int(2 * R / s) + 1
    ax = (np.arange(N) - N / 2) * s
    X, Y = np.meshgrid(ax, ax, indexing="ij")
    Hf = np.full((N, N), 22.1)
    t = np.linspace(-.95, .95, 7)
    ix = lambda v: np.clip((v + N / 2 * s) / s, 0, N - 1).astype(int)
    for k in range(760):
        best = None
        for _ in range(9 if k > 250 else 4):
            a, q, yaw = g.uniform(0, 2 * math.pi), (R - .9) * math.sqrt(g.random()), g.uniform(0, 2 * math.pi)
            el = math.radians(abs(g.normal(0, 26)) if g.random() < .8 else g.uniform(55, 90)) * (1 if g.random() < .62 else -1)
            d = np.array([math.cos(yaw) * math.cos(el), math.sin(yaw) * math.cos(el), math.sin(el)])
            px, py = q * math.cos(a) + t * d[0], q * math.sin(a) + t * d[1]
            if np.hypot(px, py).max() > R - .45:
                continue
            z = (Hf[ix(px), ix(py)] - t * d[2]).max() + .40
            if best is None or z < best[0]:
                best = (z, d, px, py)
        if best is None:
            continue
        z, d, px, py = best
        for e in range(7):
            w = (X - px[e]) ** 2 + (Y - py[e]) ** 2
            Hf = np.maximum(Hf, np.where(w < .25, z + t[e] * d[2] + np.sqrt(np.clip(.25 - w, 0, 1)), -1))
        _, u, v = frame(d)
        M = np.stack([u, v, d], 1)
        if np.linalg.det(M) < 0:
            M[:, 0] *= -1
        dull = g.random()
        col = (1.05 - .65 * dull ** 1.5) * np.array([1, 1 - .10 * dull, 1 - .25 * dull])
        m.merge(one, pos=np.array([px[3], py[3], z]) - M @ np.array([0, 0, .96]), rot=M)
        for q in m.parts[-len(one.parts):]:
            q[3] = np.broadcast_to(col, (len(q[0]), 3)).copy()
    return m


def folded(r, w, h, folds, crumple):
    """A sheet of paper folded along straight lines and creased: every face stays flat, so it reads as paper and not as stone."""
    u, v = np.meshgrid(np.linspace(-w / 2, w / 2, 46), np.linspace(-h / 2, h / 2, 60))
    P = np.stack([u, v, 0 * u], -1)
    for _ in range(folds):
        a = r.uniform(0, math.pi)
        o = r.uniform(-.28, .28, 2) * np.array([w, h])
        side = -(u - o[0]) * math.sin(a) + (v - o[1]) * math.cos(a)
        flat = P.reshape(-1, 3)
        near = flat[np.argsort(np.abs(side).ravel())[:40]]                                    # the fold's line as it lies now
        p0, ax = near.mean(0), np.linalg.svd(near - near.mean(0), full_matrices=False)[2][0]
        t, Q = math.radians(r.uniform(35, 150) * r.choice((-1, 1))), P - near.mean(0)
        turned = Q * math.cos(t) + np.cross(ax, Q) * math.sin(t) + ax * (Q @ ax)[..., None] * (1 - math.cos(t))
        P = np.where((side > 0)[..., None], p0 + turned, P)
    n = norm(np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)))
    bump = np.zeros_like(u)
    for _ in range(26):                                                                          # sharp small creases
        a = r.uniform(0, math.pi)
        bump += r.uniform(.5, 1.6) * np.abs(np.mod((u * math.cos(a) + v * math.sin(a)) / r.uniform(9, 26) + r.random(), 1) - .5)
    return P + n * ((bump - bump.mean()) * crumple)[..., None], np.stack([u / w + .5, v / h + .5], -1)


@prop
def BinFill():
    """E3-27. Origin on the floor at the bin's middle: a black liner pushed down into the bin and folded over its rim, creased targets in it."""
    r, m, ns = np.random.default_rng(27), Mesh("SM_R4_BinFill"), Noise3(27)
    t = np.linspace(0, 2 * math.pi, 120, endpoint=False)
    ring = lambda q, z: ns(np.stack([np.cos(t) * q, np.sin(t) * q, np.full(120, z)], -1)) - .5
    prof = [(28.6, 49), (28.9, 56), (28.8, 66), (28.2, 71.0), (26.9, 72.6), (25.2, 71.8), (24.0, 66), (23.4, 58), (22.5, 50), (17, 45.5), (8, 43.8), (.3, 43.2)]
    P = np.array(spline([(a, 0, b) for a, b in prof], 4))
    rows = []
    for k, (rad, _, z) in enumerate(P):
        fr = k / len(P)
        pl = np.sin(t * 23 + 8 * ring(2, z / 22)) * .5 + ring(5, z / 14) * 2.2
        q = rad + pl * (.22 if .30 < fr < .46 else (.55 if fr < .42 else .9 * min(1, rad / 8)))
        rows.append(np.stack([q * np.cos(t), q * np.sin(t), z + ring(3, 8) * (9 if k < 3 else .9)], -1))
    m.grid(np.array(rows), "Liner", wrap=True, both=True, C=[1, 1, 1])
    for k in range(13):
        big = k < 8
        P, uv = folded(r, 46 if big else 22, 60 if big else 28, 4 if big else 2, .42)
        P = (P - P.mean((0, 1))) @ rotm(r.uniform(0, 360), r.uniform(-35, 35), r.uniform(-35, 35)).T
        P *= min(1, 20.0 / np.linalg.norm(P[..., :2], axis=-1).max())
        a, q = r.uniform(0, 6.28), r.random() * max(21.5 - np.linalg.norm(P[..., :2], axis=-1).max(), 1)
        P = P * np.array([1, 1, .62]) + np.array([math.cos(a) * q, math.sin(a) * q, 49 + k * 1.75])
        P[..., 2] = np.maximum(P[..., 2], 44.5)
        m.grid(P, "Target" if k % 4 else "Kraft", uv=uv, both=True, C=np.ones(P.shape) * r.uniform(.72, 1.0))
    return m


@art
def Target():
    """A used paper target: grey silhouette, scoring rings, shot holes with torn pale rims."""
    W, H = 1024, 1340
    im = Image.new("RGB", (W, H), (222, 217, 204))
    d, r = ImageDraw.Draw(im), np.random.default_rng(5)
    d.ellipse((W * .37, H * .07, W * .63, H * .29), fill=(44, 46, 52))
    d.rounded_rectangle((W * .15, H * .31, W * .85, H * 1.02), 110, fill=(44, 46, 52))
    for k in range(5):
        a = 70 + k * 62
        d.ellipse((W / 2 - a, H * .53 - a * 1.25, W / 2 + a, H * .53 + a * 1.25), outline=(176, 174, 168), width=4)
    d.text((W / 2, H * .53), "X", font=font(54), fill=(190, 188, 180), anchor="mm")
    for _ in range(19):
        x, y, s = W / 2 + r.normal(0, 120), H * .52 + r.normal(0, 170), r.uniform(8, 11)
        d.polygon([(x + math.cos(a) * s * q * 1.7, y + math.sin(a) * s * q * 1.7) for a, q in zip(np.linspace(0, 6.28, 12)[:-1], r.uniform(.8, 1.25, 11))], fill=(196, 190, 176))
        d.ellipse((x - s, y - s, x + s, y + s), fill=(14, 13, 12))
    a = np.asarray(im).astype(np.float32) * (.88 + .18 * fbm(W, H, 5, 5, 3))[..., None]
    save("T_R4_Target", a.clip(0, 255).astype(np.uint8))


@art
def BoxArt():
    """Printed card, 2 x 2 cells of 1024: 0 the target cartons' end, 1 a side with a shipping label, 2 plain with scuffs, 3 plain."""
    W = 1024
    im = Image.new("RGB", (2 * W, 2 * W))
    r = np.random.default_rng(9)
    yy, xx = np.mgrid[0:W, 0:W]
    ink = (44, 30, 22)
    for k in range(4):
        a = np.array((150, 112, 72), np.float32) * (.86 + .26 * fbm(W, W, 4, 6, k + 70))[..., None] * (1 + .03 * np.sin(yy * 2 * math.pi / 9.0))[..., None]
        p = Image.fromarray(a.clip(0, 255).astype(np.uint8))
        d = ImageDraw.Draw(p)
        if k == 0:
            d.text((W / 2, 300), "PAPER TARGETS", font=font(100, ("ariblk.ttf",)), fill=ink, anchor="mm")
            d.text((W / 2, 420), "TYPE B    QTY 250    23 x 35 in", font=font(50, ("arial.ttf",)), fill=ink, anchor="mm")
            d.rectangle((90, 520, 934, 528), fill=ink)
            for q in range(2):                                                                # this way up
                x = 190 + q * 150
                d.rectangle((x - 56, 590, x + 56, 720), outline=ink, width=7)
                d.polygon([(x, 606), (x - 34, 650), (x + 34, 650)], fill=ink)
                d.rectangle((x - 12, 648, x + 12, 704), fill=ink)
            d.text((760, 660), "LOT 0417", font=font(56, ("consolab.ttf",)), fill=ink, anchor="mm")
        if k == 1:
            d.rectangle((250, 260, 770, 640), fill=(226, 224, 216))
            for q, t in enumerate(("SHIP TO", "RANGE CONTROL", "BLDG 4  REAR DOCK", "COUNTY ANNEX RD")):
                d.text((275, 300 + q * 43), t, font=font(36 if q else 26, ("arial.ttf",)), fill=(30, 30, 34), anchor="lm")
            x = 280
            while x < 740:
                w = int(r.integers(2, 9))
                d.rectangle((x, 490, x + w, 600), fill=(20, 20, 22))
                x += w + int(r.integers(3, 9))
        a = np.asarray(p).astype(np.float32)
        e = np.minimum(np.minimum(xx, W - xx), np.minimum(yy, W - yy))
        wear = smooth(.55, .8, fbm(W, W, 16, 4, k + 80) + .35 * np.exp(-e / 16.0))[..., None] * .22
        a = a * (1 - wear) + np.array((176, 146, 108)) * wear
        for _ in range(7):                                                                       # rubs
            x, y, L, t = *r.uniform(0, W, 2), r.uniform(60, 320), r.uniform(-.5, .5)
            q, s = (xx - x) * -math.sin(t) + (yy - y) * math.cos(t), (xx - x) * math.cos(t) + (yy - y) * math.sin(t)
            a *= (1 - .16 * np.exp(-(q / 3.5) ** 2) * (s > 0) * (s < L))[..., None]
        dm = fbm(W, W, 3, 4, k + 90)                                                             # an old water mark
        a *= (1 - .07 * np.exp(-((dm - .66) / .02) ** 2) - .07 * smooth(.62, .72, dm))[..., None]
        im.paste(Image.fromarray(a.clip(0, 255).astype(np.uint8)), ((k % 2) * W, (k // 2) * W))
    save("T_R4_Box", im)


@prop
def Boxes():
    """E3-27: the four cartons and the two target rolls, in their old places: bowed sides, crushed corners, tape that tore."""
    m, r = Mesh("SM_R4_Boxes"), np.random.default_rng(4)
    soft = (((1, 1, 1), (1, -1, -1)), ((1, -1, 1), (-1, 1, 1)), ((1, 1, 1), (1, -1, 1)), ((1, 1, 1), (1, 1, -1)))
    for b, (c, s, yaw, face) in enumerate((((-568, 6, 19), (46, 64, 38), 3, 0), ((-570, 1, 53), (42, 58, 30), -7, 0), ((-574, -390, 201), (36, 46, 25), 11, 1), ((-572, -429, 196), (30, 22, 16), -5, 2))):
        ns, S = Noise3(b + 3), np.array(s) / 2.0
        a, l, h = S

        def bent(P):
            o = P.copy()
            for x in range(3):
                i, j = [k for k in range(3) if k != x]
                bow = (1 - np.clip(np.abs(P[..., i] / S[i]), 0, 1) ** 2) * (1 - np.clip(np.abs(P[..., j] / S[j]), 0, 1) ** 2)
                o[..., x] += (np.abs(P[..., x]) > S[x] * .97) * np.sign(P[..., x]) * bow * (-1.3 * (b < 2) if x == 2 else .9)
            for q in soft[b]:
                e = S * np.array(q)
                k = np.exp(-(np.linalg.norm(P - e, axis=-1) / 5.0) ** 2)
                o = o - e / np.linalg.norm(e) * (k * (2.6 + 1.3 * ns(P / 1.9)))[..., None]
            return o + (ns.fbm(P / 9)[..., None] - .5) * .35
        u, v = np.meshgrid(np.linspace(-1, 1, 41), np.linspace(-1, 1, 33))
        shade = np.repeat((1 - .35 * np.exp(-np.minimum(1 - np.abs(u), 1 - np.abs(v)) / .02))[..., None], 3, -1)
        for x in range(3):
            i, j = [(1, 2), (0, 2), (0, 1)][x]
            for sg in (-1, 1):
                P = np.zeros(u.shape + (3,))
                P[..., x], P[..., i], P[..., j] = sg * S[x], u * S[i], v * S[j]
                k = face if x == 0 and sg > 0 else (3 if x == 2 else (1 if x == 1 and sg > 0 else 2))
                uu, vv = (1 - u) / 2 if x == 0 and sg > 0 else (u + 1) / 2, (1 - v) / 2          # (the reader's right on +X faces is -Y)
                m.grid(bent(P), "Card", uv=np.stack([((k % 2) + .004 + uu * .992) / 2, ((k // 2) + .004 + vv * .992) / 2], -1), out=(0, 0, 0), C=shade, pos=c, rot=(yaw, 0, 0))
        L = l * (1.0 if b != 1 else .62)                                                         # tape along the top seam, one torn short and lifting
        u, v = np.meshgrid(np.linspace(-2.4, 2.4, 9), np.linspace(-L, L, 60))
        P = bent(np.stack([u, v - (l - L) * (b == 1), np.full(u.shape, h)], -1))
        P[..., 2] += .12 + .20 * ns(np.stack([u / 1.4, v / 3.0, 0 * u], -1)) + np.where(v > L - 7, (v - L + 7) ** 2 * .05 * (b % 2 == 1), 0)
        P[-1, :, 1] += r.uniform(-1.2, .6, 9)
        m.grid(P, "Tape", out=(0, 0, -50), both=True, C=[1, 1, 1], pos=c, rot=(yaw, 0, 0))
        for sg in (-1, 1):
            if b == 1 and sg > 0:
                continue
            u, v = np.meshgrid(np.linspace(-2.4, 2.4, 9), np.linspace(0, 9, 14))
            P = bent(np.stack([u, np.full(u.shape, sg * l), h - v], -1)) + np.array([0, sg * .12, 0])
            P[-1, :, 2] += r.uniform(-.8, .8, 9)
            m.grid(P, "Tape", out=(0, 0, 0), both=True, C=[1, 1, 1], pos=c, rot=(yaw, 0, 0))
    ns = Noise3(31)
    for p0, p1, rad in (((-548, -44, 0), (-592, -40, 88), 4.2), ((-556, -54, 0), (-594, -50, 84), 3.4)):      # rolled targets: spiral ends, rubber bands
        p0, p1 = np.array(p0, float), np.array(p1, float)
        d, u, v = frame(p1 - p0)
        t = np.linspace(0, 2 * math.pi * 3.3, 150)
        q, s = rad * (1 - .055 * t / 6.28), np.linspace(0, 1, 24)[:, None, None]
        ring = (np.cos(t) * q)[:, None] * u + (np.sin(t) * q)[:, None] * v
        P = p0 + ring[None] * (1 + .03 * np.sin(s * 9)) + (p1 - p0) * s + d * (.5 * ns(np.stack([t / 2, 0 * t, 0 * t], -1)))[None, :, None] * (s > .5)
        m.grid(P, "Paper", both=True, C=[1, 1, 1])
        tt = np.linspace(0, 2 * math.pi, 30, endpoint=False)
        for z in (.22, .78):
            m.tube(p0 + (p1 - p0) * z + (np.cos(tt)[:, None] * u + np.sin(tt)[:, None] * v) * (rad * 1.02), .16, "PinRed", 5, closed=True, C=[1, 1, 1])
    return m


@prop
def RunnerMat():
    """E3-30: a ribbed entrance mat, 180 x 90 cm, origin in the middle of its underside: 9 mm of ribbed pile in a rubber lip, corners curled, trodden flat along the walk (X)."""
    m, ns, L, D = Mesh("SM_R4_Mat"), Noise3(30), 90.0, 45.0

    def lift(x, y):
        a, b = np.clip(x / L + y / D - 1.62, 0, 1), np.clip(-x / L - y / D - 1.72, 0, 1)
        return 34 * a ** 2 + 22 * b ** 2 + .5 * (1 + np.sin(x / 31 + 1)) * np.clip(np.abs(y) / D, 0, 1) ** 4 + .2 * ns(np.stack([x / 26, y / 26, 0 * x], -1))
    x, y = np.meshgrid(np.linspace(-L + 2.2, L - 2.2, 301), np.linspace(-D + 2.2, D - 2.2, 241))
    walk = smooth(.25, .8, np.exp(-(y / 19) ** 2) * (.6 + .8 * ns.fbm(np.stack([x / 40, y / 22, 0 * x], -1))))
    rib = .5 + .5 * np.cos(y * 2 * math.pi / 2.0)
    g = np.random.default_rng(1).random(x.shape)
    z = .42 + .40 * rib ** .7 * (1 - .55 * walk) + .12 * g + lift(x, y)
    t = ns.fbm(np.stack([x / 14, y / 14, 0 * x + 4], -1))
    dust = np.clip(.10 + .60 * walk * (.5 + t) + .35 * smooth(.6, .8, t), 0, .8)[..., None]
    col = np.array((.052, .046, .040)) * (.45 + .75 * rib)[..., None] * (.75 + .5 * g)[..., None] * (1 - dust) + np.array((.135, .120, .100)) * dust * (.65 + .5 * g)[..., None]
    m.grid(np.stack([x, y, z], -1), "Pile", C=col, out=(0, 0, -500))
    k = rrect(0, 0, 0, 2 * L, 2 * D, 2.2, 8)
    ring = np.concatenate([np.linspace(a, b, max(int(np.linalg.norm(b - a) / 2), 1) + 1)[:-1] for a, b in zip(k, np.roll(k, -1, 0))])
    rows = []
    for off, zz in ((0, 0), (0, .12), (.5, .34), (1.2, .50), (2.0, .52), (2.6, .40)):
        q = ring * np.array([1 - off / L, 1 - off / D, 0])
        rows.append(np.stack([q[:, 0], q[:, 1], zz + lift(q[:, 0], q[:, 1])], -1))
    rows = np.array(rows)
    m.grid(rows, "Pile", wrap=True, out=(0, 0, -60), C=np.array((.020, .020, .021)) * (1 + 1.2 * ns(rows / 9))[..., None])
    return m


@art
def DividerWear():
    """E3-25: RGBA, one 150 x 180 cm divider face: black gouges with grey torn lips, powder haze by the opening, a few dull staples, no white lines."""
    W, H = 2048, 2458
    s, r = W / 150.0, np.random.default_rng(25)
    rgb, al = np.zeros((H, W, 3), np.float32), np.zeros((H, W), np.float32)

    def over(c, a, box=(0, H, 0, W)):
        q = np.s_[box[0]:box[1], box[2]:box[3]]
        a = np.clip(a, 0, 1)[..., None]
        old = al[q][..., None]
        out = a + old * (1 - a)
        rgb[q] = np.where(out > 1e-4, (np.asarray(c, np.float32) * a + rgb[q] * old * (1 - a)) / np.maximum(out, 1e-4), rgb[q])
        al[q] = out[..., 0]

    def poly(pts, c, alpha):
        x0, y0 = np.floor(pts.min(0)).astype(int) - 2
        x1, y1 = np.ceil(pts.max(0)).astype(int) + 3
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, W), min(y1, H)
        if x1 <= x0 or y1 <= y0:
            return
        m = np.zeros((y1 - y0, x1 - x0), np.uint8)
        cv2.fillPoly(m, [np.round((pts - [x0, y0]) * 8).astype(np.int32)], 255, cv2.LINE_AA, 3)
        over(c, m.astype(np.float32) / 255 * alpha, (y0, y1, x0, x1))

    def stroke(x, y, a, L, w, c, alpha, jag=.35):
        t = np.linspace(0, 1, max(int(L / 3), 4))
        b = r.normal(0, .12)
        p = np.stack([x + np.cumsum(np.cos(a + b * t)) * L / len(t), y + np.cumsum(np.sin(a + b * t)) * L / len(t)], 1)
        o = np.array([-math.sin(a), math.cos(a)]) * (w * np.sin(np.pi * t ** .7) * (1 + jag * r.normal(size=len(t))))[:, None] / 2
        poly(np.concatenate([p + o, (p - o)[::-1]]), c, alpha)
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    cl = fbm(W, H, 5, 6, 3)
    for side in (0, 1):                                                                        # (the decal is mirrored on the other face: haze at both ends)
        q = np.hypot((xx - side * W) / (46 * s), (yy - .40 * H) / (40 * s))
        over((.016, .015, .015), .55 * np.clip(1 - q, 0, 1) ** 1.3 * (.45 + .9 * cl))
    over((.15, .145, .135), .22 * smooth(.50, .78, fbm(W, H, 7, 5, 9)) * smooth(.45, .75, yy / H))                                # lead dust low down
    over((.11, .11, .108), .40 * smooth(.35, .62, fbm(W, H, 4, 5, 21) * np.exp(-((yy / H - .52) / .10) ** 2)))                    # polished by hips and bags
    for _ in range(120):                                                                        # faint scuffs, dark grey on black
        stroke(r.uniform(0, W), np.clip(r.normal(.55, .2), .03, .98) * H, r.normal(0, .4), r.exponential(6) * s, r.uniform(.08, .3) * s, (.10, .10, .098), r.uniform(.12, .4))
    for _ in range(46):                                                                         # gouges: a torn lip under, the black cut over it, crumbs along it
        x, y, a = r.uniform(0, W), np.clip(r.normal(.50, .18), .05, .97) * H, r.normal(0, .5) + (math.pi if r.random() < .5 else 0)
        L, w, g = r.exponential(5) * s + 1.2 * s, r.uniform(.10, .55) * s, r.uniform(.10, .17)
        stroke(x + .10 * s, y + .14 * s, a, L, w * 1.35, (g, g, g * .97), .65)
        stroke(x, y, a, L, w, (.006, .006, .006), .97)
        for _ in range(3 if L > 5 * s else 0):
            t = r.random()
            stroke(x + math.cos(a) * L * t, y + math.sin(a) * L * t + r.normal(0, .3) * s, r.uniform(0, 6.28), .9 * s, .45 * s, (.010, .010, .010), .95)
    for cx, cy in ((36, 42), (118, 60)):                                                        # staples left in twos and threes, a paper corner still under one
        x, y = (cx + r.normal(0, 6)) * s, (cy + r.normal(0, 6)) * s
        poly(np.array([(x + q * math.cos(t), y + q * math.sin(t)) for t, q in zip(np.linspace(0, 6.28, 12)[:-1], r.uniform(.4, 1.3, 11) * s)]), (.30, .285, .245), .9)
        for _ in range(5):
            x, y, a = (cx + r.normal(0, 7)) * s, (cy + r.normal(0, 8)) * s, r.choice([0, 1.57, .6]) + r.normal(0, .12)
            stroke(x + 2, y + 4, a, 1.15 * s, .16 * s, (.004, .004, .004), .7, 0)
            stroke(x, y, a, 1.1 * s, .09 * s, (.22, .215, .20), .95, 0)
    srgb = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * np.power(np.maximum(rgb, 1e-6), 1 / 2.4) - .055)
    save("T_R4_DividerWear", np.concatenate([srgb, al[..., None]], -1))


@prop
def Tape():
    """A patch of grey cloth tape, 12 x 5 cm in the XZ plane facing +Y: wrinkled, its torn end lifting. Origin in its middle, on the board."""
    m, ns, r = Mesh("SM_R4_Tape"), Noise3(5), np.random.default_rng(6)
    u, v = np.meshgrid(np.linspace(-1, 1, 81), np.linspace(-1, 1, 37))
    x, z = u * 6.0, v * 2.45
    x = x + np.where(np.abs(u) > .93, np.sign(u) * .28 * (np.abs(np.mod(v * 5.5, 1) - .5) * 2 + .8 * ns(np.stack([v * 7, u, 0 * u], -1))), 0)
    wr = np.zeros_like(x)
    for _ in range(9):
        a, q = r.normal(1.35, .35), r.uniform(-5, 5)
        q = (x - q) * math.sin(a) - z * math.cos(a)
        wr += r.uniform(.10, .30) * np.exp(-(q / r.uniform(.12, .3)) ** 2) * smooth(-1, .4, np.sin(z * r.uniform(.4, 1.2) + r.uniform(0, 6)))
    y = .10 + wr + .05 * ns(np.stack([x / 1.2, z / 1.2, 0 * x], -1)) + 4.5 * np.clip(u + .35 * v - .93, 0, 1) ** 1.5
    col = np.array((.145, .148, .150)) * (.75 + .45 * ns.fbm(np.stack([x / 2.4, z / 1.6, 0 * x + 3], -1)))[..., None] * (1 - .45 * np.exp(-np.minimum(1 - np.abs(v), 1 - np.abs(u) * .98) / .05))[..., None]
    m.grid(np.stack([x, y, z], -1), "Pile", out=(0, -100, 0), C=col, both=True)
    return m


@prop
def StandKit():
    """E3-45: what rough lumber carries, for a 2 x 2 in post along Z (origin at its foot, 5 cm square, 170 tall): splintered stray hits, staples in rows, screw heads at the foot."""
    m, r = Mesh("SM_R4_StandKit"), np.random.default_rng(45)
    for k in range(34):                                                                         # staples and torn paper where targets hung
        s, z, o = r.choice((-1, 1)), r.uniform(95, 168), r.uniform(-1.9, 1.9)
        a, n = r.uniform(-.5, .5), 2.52 * s
        p = np.array([[n, o - .6 * math.cos(a), z - .6 * math.sin(a)], [n + .10 * s, o - .5 * math.cos(a), z - .5 * math.sin(a)], [n + .10 * s, o + .5 * math.cos(a), z + .5 * math.sin(a)], [n, o + .6 * math.cos(a), z + .6 * math.sin(a)]])
        m.tube(p, .05, "PinSteel", 4, C=[1, 1, 1])
        if k % 4 == 0:
            u, v = np.meshgrid(np.linspace(-1, 1, 7), np.linspace(-1, 1, 7))
            w, h = r.uniform(.6, 1.6), r.uniform(.5, 1.3)
            m.grid(np.stack([n + s * (.05 + .5 * np.clip(u * v, 0, 1) * r.random()), o + u * w * (1 - .3 * np.abs(v)), z + v * h * (1 - .4 * np.abs(u))], -1), "Paper", both=True, C=[.9, .9, .9])
    return m
