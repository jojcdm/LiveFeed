# LIVE FEED - every sound the project has no recording of, synthesised (no downloads): 9 mm shots with the space they are
# fired in, gun handling, boots per surface, cloth and duty belt, breathing, and the beds (fans, tubes, rain, CRT, road, radio).
# Out: Import/Audio/<Folder>/<Name>_NN.wav, 48 kHz mono 16-bit, DRY OF THE MIC CHAIN: the 150 Hz high-pass, the treble cut,
# the clipping and the level control are applied live on SM_BodycamMic (Source/LiveFeed/Audio/LFMicChain.h).
# Run: python Scripts/synth_audio.py [folder ...]      (needs numpy + scipy; the seed is fixed, so it rebuilds the same files)
# Then: Scripts/lf_tool.sh py Scripts/import_synth_audio.py
import os
import sys
import zlib
import numpy as np
import scipy.signal as sg
from scipy.io import wavfile

SR = 48000
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Import", "Audio")
C = 343.0
BANDS = [(60, 180), (180, 400), (400, 900), (900, 2000), (2000, 4500), (4500, 9000), (9000, 18000)]


def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def n_(sec):
    return int(round(sec * SR))


def band(x, lo, hi, order=2):
    return sg.sosfilt(sg.butter(order, [max(lo, 10), min(hi, 23000)], "band", fs=SR, output="sos"), x)


def lp(x, f, order=2):
    return sg.sosfilt(sg.butter(order, min(f, 23000), "low", fs=SR, output="sos"), x)


def hp(x, f, order=2):
    return sg.sosfilt(sg.butter(order, f, "high", fs=SR, output="sos"), x)


def noise(r, n, slope_db_oct=0.0):
    """Gaussian noise with a spectral slope (-3 = pink, -6 = brown)."""
    f = np.fft.rfftfreq(n, 1 / SR)
    g = np.zeros_like(f)
    g[1:] = (np.maximum(f[1:], 20) / 1000.0) ** (slope_db_oct / 6.02)
    x = np.fft.irfft(np.fft.rfft(r.standard_normal(n)) * g, n)
    return x / (x.std() + 1e-12)


def decay(n, tau):
    return np.exp(-np.arange(n) / (tau * SR))


def add(dst, src, t, gain=1.0):
    i = int(round(t * SR))
    if i >= len(dst):
        return
    s = src[:len(dst) - i]
    dst[i:i + len(s)] += s * gain


def ring(r, modes, sec, spread=0.02):
    """A struck part: (Hz, gain, decay seconds) modes, each a little off every time."""
    n = n_(sec)
    t = np.arange(n) / SR
    y = np.zeros(n)
    for f, g, tau in modes:
        y += g * r.uniform(0.7, 1.3) * np.sin(2 * np.pi * f * r.normal(1, spread) * t + r.uniform(0, 0.6)) * np.exp(-t / (tau * r.uniform(0.8, 1.2)))
    return y


def click(r, sec, lo, hi, tau):
    n = n_(sec)
    return band(r.standard_normal(n) * decay(n, tau), lo, hi)


def finish(x, peak=0.89, fade_in=0.0005, fade_out=0.01):
    x = np.asarray(x, float) - np.mean(x)
    a, b = n_(fade_in), n_(fade_out)
    x[:a] *= np.linspace(0, 1, a)
    x[-b:] *= np.linspace(1, 0, b)
    return x * peak / (np.abs(x).max() + 1e-12)


def loop(x, cross=0.75):
    """Seamless loop: the end is faded (equal power) into the start."""
    c = n_(cross)
    w = np.sin(np.linspace(0, np.pi / 2, c))
    y = x[:-c].copy()
    y[:c] = x[:c] * w + x[-c:] * w[::-1]
    return y


def write(folder, name, x):
    d = os.path.join(OUT, folder)
    os.makedirs(d, exist_ok=True)
    wavfile.write(os.path.join(d, name + ".wav"), SR, np.round(np.clip(x, -1, 1) * 32767).astype(np.int16))


# ---------------------------------------------------------------- spaces
def shoebox(r, size, src, mic, refl, t_early, rt, tail_gain=1.0, length=None):
    """Impulse response of a box, without the direct sound. refl: wall -> reflection factor per band, walls in the order
    x0 x1 y0 y1 z0 z1 (0 = open). Mirror images up to t_early, then noise that decays with rt (s per band)."""
    length = length or max(rt) * 1.1
    n = n_(length)
    trains = np.zeros((len(BANDS), n))
    size, src, mic = map(np.array, (size, src, mic))
    d0 = np.linalg.norm(src - mic)
    reach = [int(np.ceil(t_early * C / (2 * s))) + 1 for s in size]
    refl = np.array(refl)                                     # 6 x bands
    for ix in range(-reach[0], reach[0] + 1):
        for iy in range(-reach[1], reach[1] + 1):
            for iz in range(-reach[2], reach[2] + 1):
                for p in range(8):
                    q = np.array([p & 1, (p >> 1) & 1, (p >> 2) & 1])
                    m = np.array([ix, iy, iz])
                    img = 2 * m * size + (1 - 2 * q) * src
                    d = np.linalg.norm(img - mic)
                    t = (d - d0) / C
                    if t <= 1e-5 or t >= t_early:
                        continue
                    hits = np.concatenate([[abs(a - b), abs(a)] for a, b in zip(m, q)])   # bounces on the 0 and 1 side of each axis
                    g = np.prod(refl ** hits[:, None], axis=0) * d0 / d
                    if g.max() < 1e-4:
                        continue
                    # Real walls are rough and full of fittings: each bounce smears the pulse a little.
                    k = int(hits.sum())
                    j = max(0, int((t + abs(r.normal(0, 2e-4 * k))) * SR))
                    if j < n:
                        trains[:, j] += g * r.choice([1, 1, 1, -1] if k > 2 else [1])
    out = np.zeros(n)
    t = np.arange(n) / SR
    for b, (lo, hi) in enumerate(BANDS):
        e = band(trains[b], lo, hi)
        a, z = n_(t_early * 0.5), n_(t_early)
        level = np.sqrt(np.mean(e[a:z] ** 2))
        tail = band(r.standard_normal(n), lo, hi)
        tail /= tail.std() + 1e-12
        env = np.exp(-6.91 * (t - t_early * 0.75) / rt[b]) * np.clip((t - t_early * 0.3) / (t_early * 0.6), 0, 1)
        out += e + tail * env * level * tail_gain
    return out


ECHO = 0.22     # level of a far echo against the direct blast, at gain 1


def far_echo(r, n, dist_extra, gain, spread, cut):
    """A building across the lot: the shot comes back late, dull and smeared."""
    y = np.zeros(n)
    i = n_(dist_extra / C)
    m = min(n_(spread), n - i)
    if m > 0:
        y[i:i + m] = lp(r.standard_normal(m) * decay(m, spread / 4) * np.clip(np.arange(m) / n_(0.006), 0, 1), cut) * gain * ECHO
    return y


def wall(*v):
    return list(v)


CONC = wall(.97, .96, .95, .93, .91, .87, .78)
PAINT = wall(.95, .95, .94, .93, .91, .88, .80)
BAFFLE = wall(.90, .82, .72, .66, .62, .58, .50)
RUBBER = wall(.75, .60, .45, .35, .28, .22, .18)
DRYW = wall(.82, .88, .92, .92, .90, .86, .78)
CARPET = wall(.92, .85, .68, .50, .40, .34, .28)
SOFT = wall(.85, .75, .60, .52, .48, .44, .38)
WETASPH = wall(.97, .97, .96, .95, .93, .90, .84)
OPEN = wall(0, 0, 0, 0, 0, 0, 0)


def space(r, kind):
    j = lambda v, s=0.12: v + r.normal(0, s)
    if kind == "Range":      # a low, long concrete lane room: slap from side walls and ceiling, the far end after ~150 ms
        h = shoebox(r, (34, 11, 3.0), (j(7.6), j(5.0, .3), 1.45), (j(7.0), j(5.0, .05), 1.30),
                    [CONC, RUBBER, CONC, CONC, CONC, BAFFLE], 0.16, (1.55, 1.45, 1.35, 1.2, 1.0, 0.75, 0.5), 2.4, 1.9)
        h += far_echo(r, len(h), j(52, .6), 0.016, 0.10, 1500)
        return h * 1.5
    if kind == "Room":       # carpet, bed, curtains, drywall: short, boxy, very loud early reflections
        return shoebox(r, (7.6, 3.8, 2.8), (j(3.0), j(1.8, .2), 1.45), (j(2.4), j(1.8, .05), 1.30),
                       [DRYW, DRYW, DRYW, SOFT, CARPET, DRYW], 0.045, (0.55, 0.45, 0.38, 0.33, 0.30, 0.26, 0.2), 1.8, 0.8) * 1.3
    if kind == "Walkway":    # slab, soffit and the facade on one side, the lot on the other, the L-wing's echo
        h = shoebox(r, (26, 1.9, 2.75), (j(9.0, .5), 1.0, 1.45), (j(8.4, .4), 1.0, 1.30),
                    [OPEN, PAINT, OPEN, PAINT, CONC, PAINT], 0.09, (0.6, 0.6, 0.55, 0.5, 0.42, 0.34, 0.25), 0.6, 1.6)
        h += far_echo(r, len(h), j(34, 2), 0.030, 0.12, 2600) + far_echo(r, len(h), j(118, 5), 0.012, 0.30, 1100)
        return h + far_echo(r, len(h), j(190, 8), 0.005, 0.40, 800)
    # Lot: one hard ground bounce, the motel's face, the wing, then the block across the road.
    h = shoebox(r, (60, 40, 40), (j(30), j(16, .5), 1.45), (j(29.4), j(16, .5), 1.30), [OPEN, OPEN, OPEN, OPEN, WETASPH, OPEN],
                0.05, (.2,) * 7, 0.0, 2.2)
    for d, g, s, c in ((5, .10, .05, 6500), (13, .07, .06, 5500), (30, .045, .08, 4200), (46, .026, .10, 3200), (74, .012, .16, 2200), (126, .015, .22, 1300), (205, .009, .35, 900),
                       (330, .004, .5, 650)):
        h += far_echo(r, len(h), d * r.uniform(.93, 1.07), g * r.uniform(.8, 1.25), s, c)
    n = len(h)
    h += lp(r.standard_normal(n), 700) * np.exp(-np.arange(n) / (0.42 * SR)) * 0.0006      # sky and trees: a soft roll
    return h


def muzzle(r):
    """The blast 0.6 m in front of the chest, heard from behind: a Friedlander pulse (~0.35 ms positive phase), its
    smaller second pulse as the gas outruns the bullet, the jet's roar, and the body-borne thump through arms and vest."""
    n = n_(0.06)
    t = np.arange(n) / SR
    y = np.zeros(n)
    for t0, g, td in ((0.0005, 1.0, r.uniform(.30e-3, .42e-3)), (0.0005 + r.uniform(.5e-3, .9e-3), r.uniform(.25, .45), r.uniform(.4e-3, .6e-3))):
        u = np.clip(t - t0, 0, None) / td
        y += np.where(t >= t0, g * (1 - u) * np.exp(-1.1 * u), 0)
    jet = band(r.standard_normal(n), 250, 9000, 1) * np.clip((t - .0007) / .0006, 0, 1) * np.exp(-np.clip(t - .001, 0, None) / r.uniform(.0020, .0030))
    thump = np.sin(2 * np.pi * r.uniform(105, 135) * t) * np.exp(-t / .016) * np.clip(t / .002, 0, 1)
    return y + jet * 0.55 + thump * 0.05


def slide(r):
    """Slide hits the rear stop ~12 ms after the shot and goes home ~42 ms after it: steel on steel, under the blast."""
    y = np.zeros(n_(0.14))
    for t0, g in ((r.uniform(.010, .014), .6), (r.uniform(.038, .047), 1.0)):
        add(y, click(r, .03, 1200, 11000, .0012), t0, g * 1.6)
        add(y, ring(r, [(2350, .5, .006), (3900, .5, .005), (5600, .35, .004), (8100, .2, .003), (640, .5, .008)], .05), t0, g * .5)
    return y


def shots():
    for kind in ("Range", "Room", "Walkway", "Lot"):
        for i in range(8):
            r = rng_for(f"shot{kind}{i}")
            dry = muzzle(r)
            h = space(r, kind)
            y = np.zeros(len(h) + len(dry))
            y[:len(dry)] += dry
            w = sg.fftconvolve(dry, h)
            y[:len(w)] += w
            add(y, slide(r), 0.0005, 0.025)
            # The capsule overloads tens of dB below the blast's true peak: squash it, so clip and tail fit one 16-bit file.
            y = y / np.abs(y).max()
            write("Shots", f"Shot_{kind}_{i + 1:02d}", finish(np.tanh(y * 5.0), .94, .0002, .05))


# ---------------------------------------------------------------- gun handling
STEEL = [(1850, .6, .010), (3120, .7, .009), (4700, .5, .007), (6900, .35, .005), (9300, .2, .004)]
POLY = [(310, .8, .010), (720, .8, .008), (1350, .5, .006), (2200, .3, .004)]


def handling():
    def clack(r, weight, steel=1.0, poly=.6, hz=(900, 9000)):
        y = np.zeros(n_(.16))
        add(y, click(r, .05, hz[0], hz[1], .0015), 0, 1.4 * weight)
        add(y, ring(r, STEEL, .12, .04), 0, .35 * steel)
        add(y, ring(r, POLY, .12, .05), .0004, .5 * poly)
        return y

    def scrape(r, sec, lo, hi, rise=.5):
        n = n_(sec)
        t = np.linspace(0, 1, n)
        e = np.clip(t / rise, 0, 1) * np.clip((1 - t) / .25, 0, 1)
        grit = np.abs(lp(r.standard_normal(n), 90)) * 12
        return band(noise(r, n, -2), lo, hi) * e * (.4 + grit)

    def make(name, count, fn):
        for i in range(count):
            r = rng_for(f"{name}{i}")
            write("Weapon", f"{name}_{i + 1:02d}", finish(fn(r)))

    def seq(r, sec, *parts):
        y = np.zeros(n_(sec))
        for t, g, x in parts:
            add(y, x, t * r.uniform(.94, 1.06), g * r.uniform(.8, 1.2))
        return y

    make("TriggerReset", 5, lambda r: seq(r, .07, (0.001, .5, clack(r, .6, .5, .9, (1500, 8000)))))
    make("DryFire", 4, lambda r: seq(r, .12, (0.001, 1, clack(r, 1, .7, 1, (1000, 8000)))))
    make("MagRelease", 4, lambda r: seq(r, .30, (0.001, .5, clack(r, .7, .5, 1)), (.03, .30, scrape(r, .16, 700, 6000)), (.17, .30, clack(r, .4, .4, .8))))
    make("MagIn", 4, lambda r: seq(r, .26, (0.001, .30, clack(r, .5, .4, 1)), (.02, .40, scrape(r, .18, 600, 5500, .3))))
    make("MagSeat", 5, lambda r: seq(r, .22, (0.001, 1, clack(r, 1.2, .8, 1.6, (350, 7000))), (.009, .5, clack(r, .8, 1, .4))))
    make("SlideRelease", 5, lambda r: seq(r, .30, (0.001, .25, clack(r, .6, .7, .3)), (.004, .25, scrape(r, .035, 1500, 9000, .8)), (.036, 1.2, clack(r, 1.5, 1.5, 1.2, (500, 10000))),
                                          (.043, .5, clack(r, .6, 1.2, .3))))
    make("SlideLock", 4, lambda r: seq(r, .14, (0.001, 1, clack(r, 1, 1.4, .5, (900, 10000)))))
    make("MagDrop", 5, lambda r: seq(r, .75, (0.001, 1, clack(r, 1.3, .7, 2.0, (250, 6000))), (r.uniform(.14, .2), .5, clack(r, .9, .8, 1.4)),
                                     (r.uniform(.25, .33), .28, clack(r, .8, .8, 1.2)), (r.uniform(.36, .42), .14, clack(r, .6, .6, 1))))
    make("HolsterOut", 4, lambda r: seq(r, .55, (0.001, .7, clack(r, 1, .25, 1.5, (400, 5000))), (.05, .50, scrape(r, .30, 350, 4200, .6))))
    make("HolsterIn", 4, lambda r: seq(r, .60, (0.001, .45, scrape(r, .34, 350, 4200, .7)), (.36, 1, clack(r, 1.2, .3, 1.8, (300, 5000)))))
    make("LightSwitch", 5, lambda r: seq(r, .09, (0.001, .8, clack(r, .8, .25, 1.1, (1200, 7000))), (r.uniform(.022, .03), .35, clack(r, .5, .2, .9, (1500, 7000)))))
    make("Grip", 8, lambda r: seq(r, .24, (0.001, .5, scrape(r, .13, 250, 2600, .3)), (r.uniform(.03, .09), .35, clack(r, .3, .1, 1, (300, 3000)))))


# ---------------------------------------------------------------- boots
def steps():
    """Heel strike, roll, toe: a duty boot as the chest hears it: mostly thump through the body, a little sole noise."""
    def step(r, surf):
        y = np.zeros(n_(.42))
        roll = r.uniform(.085, .13)
        hard = dict(Concrete=1.0, Mat=.30, Carpet=.14, Wet=.8, Stairs=1.15)[surf]
        for t0, g in ((.002, 1.0), (roll, r.uniform(.30, .5))):
            body = ring(r, [(78, .9, .030), (135, .9, .022), (230, .6, .014), (410, .30, .008)], .16, .08)
            add(y, body, t0, g * (.75 if surf in ("Mat", "Carpet") else .6))
            top = {"Concrete": 5500, "Mat": 1500, "Carpet": 1100, "Wet": 5000, "Stairs": 6500}[surf]
            add(y, click(r, .05, 350, top, .0035), t0, g * 1.5 * hard)
            add(y, ring(r, [(620, .5, .006), (1180, .4, .004), (2100, .25, .003)], .04, .1), t0, g * .6 * hard)
        n = len(y)
        t = np.arange(n) / SR
        mid = np.exp(-((t - roll * .55) / (roll * .5)) ** 2)
        if surf in ("Concrete", "Stairs"):          # sand under the sole
            grit = np.zeros(n)
            for k in range(r.integers(14, 34)):
                add(grit, click(r, .006, 2200, 9500, .0005), abs(r.normal(roll * .6, .035)), r.exponential(.35))
            y += grit + band(r.standard_normal(n), 1200, 6000) * mid * .035
        if surf == "Carpet":
            y += band(r.standard_normal(n), 400, 2600) * mid * .05
        if surf == "Mat":                           # rubber: a faint squeak of grip now and then
            y += band(r.standard_normal(n), 300, 1800) * mid * .05
        if surf == "Wet":                           # a film of water: the slap, the spray, a few drops closing up
            e = np.exp(-np.clip(t - .004, 0, None) / .035) * np.clip(t / .004, 0, 1) + .55 * np.exp(-((t - roll * 1.15) / .03) ** 2)
            y += band(noise(r, n, -2), 900, 10000) * e * .22
            for k in range(r.integers(4, 10)):
                m = n_(.018)
                u = np.arange(m) / SR
                f0 = r.uniform(900, 2800)
                add(y, np.sin(2 * np.pi * (f0 * u + f0 * 9 * u * u)) * np.exp(-u / .004), r.uniform(.02, .26), r.uniform(.03, .13))
        if surf == "Stairs":                        # precast tread on a steel stringer: it rings a little
            add(y, ring(r, [(182, .6, .07), (315, .5, .055), (540, .3, .04), (905, .15, .03)], .35, .03), .003, .35)
        return y

    for surf in ("Concrete", "Mat", "Carpet", "Wet", "Stairs"):
        for i in range(12):
            r = rng_for(f"step{surf}{i}")
            write("Steps", f"Step_{surf}_{i + 1:02d}", finish(step(r, surf)))


# ---------------------------------------------------------------- body
def body():
    for i in range(12):
        r = rng_for(f"cloth{i}")
        n = n_(r.uniform(.28, .55))
        t = np.linspace(0, 1, n)
        e = np.zeros(n)
        for _ in range(r.integers(2, 5)):
            e += r.uniform(.4, 1) * np.exp(-((t - r.uniform(.15, .85)) / r.uniform(.06, .18)) ** 2)
        fine = np.abs(lp(r.standard_normal(n), 60)) * 14
        write("Body", f"Cloth_{i + 1:02d}", finish(band(noise(r, n, -3), 350, 6500, 1) * e * (.35 + fine) * np.sin(np.pi * t) ** .5, .8, .01, .04))
    for i in range(12):                              # duty belt: leather stick-slip, a keeper's snap, keys now and then
        r = rng_for(f"belt{i}")
        y = np.zeros(n_(.5))
        t0, gap = r.uniform(.01, .05), r.uniform(.006, .011)
        for k in range(r.integers(10, 26)):
            add(y, ring(r, [(480, .7, .004), (1150, .6, .003), (2300, .25, .002)], .02, .06), t0, r.uniform(.12, .4))
            t0 += gap * r.uniform(.75, 1.3)
            gap *= r.uniform(.96, 1.07)
        if i % 2:
            add(y, click(r, .02, 700, 5000, .002) + .4 * ring(r, POLY, .02), r.uniform(.05, .3), .7)
        if i % 3 == 0:
            for k in range(r.integers(2, 6)):
                add(y, ring(r, [(3400, .5, .018), (5150, .6, .015), (7400, .4, .011), (9800, .2, .008)], .09, .08), r.uniform(.03, .38), r.uniform(.06, .24))
        write("Body", f"Belt_{i + 1:02d}", finish(y, .8, .002, .04))
    for i in range(5):
        for kind in ("In", "Out"):
            r = rng_for(f"breath{kind}{i}")
            n = n_(r.uniform(.55, .75) if kind == "In" else r.uniform(.7, .95))
            t = np.linspace(0, 1, n)
            src = noise(r, n, -2)
            y = (band(src, 900, 2400) * .8 + band(src, 2600, 6200) * .55 + band(src, 350, 800) * .25) if kind == "In" else \
                (band(src, 350, 1000) * 1.0 + band(src, 1100, 2300) * .55 + band(src, 2600, 5000) * .22)
            e = np.sin(np.pi * t ** (.8 if kind == "In" else .5)) ** 1.5 * (1 + .25 * lp(r.standard_normal(n), 9) / .02 * .05)
            write("Body", f"Breath_{kind}_{i + 1:02d}", finish(y * e, .8, .02, .05))


# ---------------------------------------------------------------- beds
def rain(r, sec, rate, lo, hi, drop_tau, hiss, size=1.0):
    """Rain as what it is: thousands of separate drops a second, over the wash of the ones too far to tell apart."""
    n = n_(sec)
    y = np.zeros(n + SR)
    k = r.poisson(rate * sec)
    kinds = [band(r.standard_normal(n_(.02)) * decay(n_(.02), drop_tau * r.uniform(.5, 2)), lo * r.uniform(.8, 1.6), hi * r.uniform(.5, 1)) for _ in range(48)]
    kinds = [d / (np.abs(d).max() + 1e-9) for d in kinds]
    at = r.integers(0, n, k)
    g = np.minimum(r.pareto(1.6, k) * .05 * size, 1.0)
    pick = r.integers(0, len(kinds), k)
    for a, b, c in zip(at, g, pick):
        y[a:a + len(kinds[c])] += kinds[c] * b
    y = y[:n]
    w = band(noise(r, n, -2.0), lo * .6, hi, 1)
    return y / (y.std() + 1e-9) * (1 - hiss) + w / w.std() * hiss


def slow(r, n, hz, depth):
    m = max(4, int(n / SR * hz * 4) + 4)
    g = np.interp(np.linspace(0, m - 1, n), np.arange(m), r.standard_normal(m))
    return 10 ** (np.clip(g, -2.5, 2.5) * depth / 20)


def hum(r, n, base, harm, wobble=.02):
    t = np.arange(n) / SR
    return sum(g * np.sin(2 * np.pi * base * k * t + r.uniform(0, 6.28)) for k, g in harm) * slow(r, n, .7, wobble * 20)


def beds():
    def bed(name, x, cross=.75, rms=-20.0):
        x = loop(x - x.mean(), cross)
        x = x * 10 ** (rms / 20) / x.std()
        if np.abs(x).max() > .97:                    # a stray peak: lean on it, the bed's level is what matters
            x = np.tanh(x / .97) * .97
        write("Beds", name, x)

    n = n_(16.75)
    r = rng_for("vent")                              # big axial supply and exhaust fans: broad roar, blade tone, duct rumble
    t = np.arange(n) / SR
    v = noise(r, n, -4.5) + .55 * band(noise(r, n, -2), 220, 2600, 1) + .5 * band(noise(r, n, 0), 160, 520)
    v += .16 * np.sin(2 * np.pi * 174 * t + .8 * np.sin(2 * np.pi * .23 * t)) + .10 * np.sin(2 * np.pi * 348 * t) + .10 * np.sin(2 * np.pi * 116.4 * t)
    bed("RangeVent", v * slow(r, n, .5, .5))

    r = rng_for("tubes")
    bed("TubeHum", hum(r, n, 120, [(1, 1), (2, .65), (3, .22), (4, .30), (5, .1), (6, .16), (8, .08), (10, .05)]) + .05 * noise(r, n, 0))
    r = rng_for("ballast")                           # a dying ballast: the same 120 Hz, but ragged and rich on top
    t = np.arange(n) / SR
    p = np.sin(2 * np.pi * 120 * t)
    raw = np.tanh(6 * p) * .5 + np.abs(p) ** 12 * 1.4
    buzz = band(raw, 220, 6500, 1) * slow(r, n, 5, 1.6) + .35 * band(r.standard_normal(n), 1500, 7000) * np.abs(p) ** 6
    bed("Ballast", buzz + .5 * hum(r, n, 120, [(1, 1), (2, .5)]))

    r = rng_for("rainlot")
    bed("RainLot", rain(r, 16.75, 5200, 1200, 11000, .0011, .62) * slow(r, n, .3, .7) + .25 * noise(r, n, -5))
    r = rng_for("rainroof")                          # under the walkway's roof: the lot's rain from one side, dull drumming above
    x = .75 * lp(rain(r, 16.75, 4200, 900, 8000, .0013, .7), 4800, 1) + .55 * band(rain(r, 16.75, 900, 180, 1500, .006, .45, 1.6), 130, 1300)
    for _ in range(46):                              # the gutter drips on the rail and slab
        d = click(r, .05, 900, 5200, .0025) + .5 * ring(r, [(r.uniform(700, 1900), 1, .009)], .05)
        add(x, d / np.abs(d).max(), r.uniform(0, 16.6), r.uniform(1.2, 4.0))
    bed("RainRoof", x * slow(r, n, .3, .6))
    r = rng_for("rainin")                            # in the room: windows and roof take everything above ~1 kHz
    bed("RainMuffled", lp(band(rain(r, 16.75, 1500, 150, 1800, .006, .55, 1.4), 90, 900, 1), 750) + .3 * noise(r, n, -6))
    r = rng_for("crt")                               # detuned channel: hiss through a 3-inch speaker, with mains and field buzz
    f = band(noise(r, n, 0), 450, 5800, 1) + .25 * band(hum(r, n, 60, [(k, 1 / k ** .5) for k in range(1, 30)]), 300, 3000) * .5
    bed("CRT", f * slow(r, n, 9, .5))
    r = rng_for("vending")                           # ice and soda machines: compressor hum with a beat, fan
    bed("Vending", hum(r, n, 59.4, [(1, .5), (2, 1), (3, .5), (4, .6), (6, .3), (8, .15)], .04) + .5 * band(noise(r, n, -4), 120, 1500, 1) + .25 * hum(r, n, 121.3, [(1, 1), (2, .4)]))
    n = n_(41)
    r = rng_for("road")                              # a road a few hundred metres off in the wet: a wash, and single cars in it
    road = .5 * band(noise(r, n, -5), 60, 1500, 1)
    t = np.arange(n) / SR
    for _ in range(7):
        c, w = r.uniform(0, 41), r.uniform(1.6, 3.6)
        road += band(noise(r, n, -3.5), 180, r.uniform(1400, 2600), 1) * np.exp(-((t - c) / w) ** 2) * r.uniform(.5, 1.5)
    bed("RoadFar", road, 2.0)
    n = n_(16.75)
    r = rng_for("room")                              # the building itself: a fridge-less, fan-less, not quite silent room
    bed("RoomTone", noise(r, n, -5) + .12 * hum(r, n, 60, [(1, .3), (2, 1), (4, .3)]))
    for i in range(5):                               # radio: the squelch opens, a moment of noise, the tail crash. Never a voice.
        r = rng_for(f"squelch{i}")
        n = n_(r.uniform(.28, .8))
        x = band(noise(r, n, 0), 380, 3100, 3) * (.35 + .25 * (lp(r.standard_normal(n), 25) / .03 * .1))
        k = n_(.09)
        x[-k:] *= np.linspace(2.4, 1.6, k)
        add(x, click(r, .02, 500, 3000, .002), 0.001, 2)
        write("Radio", f"Squelch_{i + 1:02d}", finish(np.tanh(x * 1.2), .8, .001, .004))


ALL = dict(Shots=shots, Weapon=handling, Steps=steps, Body=body, Beds=beds)
if __name__ == "__main__":
    for k in (sys.argv[1:] or ALL):
        ALL[k]()
        print("done", k)
