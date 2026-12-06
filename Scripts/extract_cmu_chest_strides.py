"""Extract real chest-mounted camera motion from CMU mocap BVH files.

Reads MocapData/CMU/*.bvh (data only), runs forward kinematics for the upper
thorax (Spine1) plus a chest-mount point ~14 cm below / ~11 cm in front of it,
finds heel strikes, and cuts the motion into strides (left strike -> next left
strike). Each stride is expressed relative to the smoothed walking path and
heading, resampled to a fixed number of samples, detrended so strides chain
seamlessly, and written to Content/LiveFeed/Data/ChestStrides.json.

Channels per sample (Unreal conventions):
  Up (cm), Right (cm), Fwd (cm), Pitch (deg, + nose up),
  Yaw (deg, + turned right), Roll (deg, + top leaning right)

Run with plain Python 3 + numpy:  python -I Scripts/extract_cmu_chest_strides.py
"""

import json
import math
import os
import sys

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "MocapData", "CMU")
OUT = os.path.join(ROOT, "Content", "LiveFeed", "Data", "ChestStrides.json")

CM_PER_UNIT = 2.54 / 0.45  # CMU ASF/BVH scale: 1 unit = 1/0.45 inch
SAMPLES = 48
MOUNT_OFFSET = np.array([0.0, -2.5, 2.0])  # in Spine1 local units: down, forward

GAIT = {
    "07_04": "slow",
    "07_12": "brisk",
    "77_29": "creep", "77_30": "creep", "77_32": "creep",
    "09_01": "run", "09_02": "run", "09_03": "run", "09_04": "run",
    "09_05": "run", "09_06": "run", "16_35": "run", "16_36": "run",
}


def parse_bvh(path):
    with open(path, "r") as f:
        tokens = f.read().split()
    i = 0
    joints = []  # dicts: name, parent, offset, channels
    stack = []
    end_site = False
    while tokens[i] != "MOTION":
        t = tokens[i]
        if t in ("ROOT", "JOINT"):
            joints.append({"name": tokens[i + 1], "parent": stack[-1] if stack else -1,
                           "offset": None, "channels": []})
            i += 2
        elif t == "End":
            end_site = True
            i += 2
        elif t == "{":
            stack.append(-2 if end_site else len(joints) - 1)
            i += 1
        elif t == "}":
            stack.pop()
            end_site = False
            i += 1
        elif t == "OFFSET":
            if stack[-1] >= 0 and joints[stack[-1]]["offset"] is None:
                joints[stack[-1]]["offset"] = np.array([float(x) for x in tokens[i + 1:i + 4]])
            i += 4
        elif t == "CHANNELS":
            n = int(tokens[i + 1])
            joints[stack[-1]]["channels"] = tokens[i + 2:i + 2 + n]
            i += 2 + n
        else:
            i += 1
    # End-site parents are -2 in the stack only for their own braces; fix parent indices.
    nframes = int(tokens[i + 2])
    ft = float(tokens[i + 5])
    nch = sum(len(j["channels"]) for j in joints)
    data = np.array(tokens[i + 6:i + 6 + nframes * nch], dtype=float).reshape(nframes, nch)
    return joints, data, ft


def rot_axis(axis, deg):
    a = np.radians(deg)
    c, s = np.cos(a), np.sin(a)
    n = len(a)
    R = np.zeros((n, 3, 3))
    if axis == "X":
        R[:, 0, 0] = 1; R[:, 1, 1] = c; R[:, 1, 2] = -s; R[:, 2, 1] = s; R[:, 2, 2] = c
    elif axis == "Y":
        R[:, 1, 1] = 1; R[:, 0, 0] = c; R[:, 0, 2] = s; R[:, 2, 0] = -s; R[:, 2, 2] = c
    else:
        R[:, 2, 2] = 1; R[:, 0, 0] = c; R[:, 0, 1] = -s; R[:, 1, 0] = s; R[:, 1, 1] = c
    return R


def forward_kinematics(joints, data, wanted):
    """Return {name: (pos[n,3], rot[n,3,3])} for the first joint with each wanted name."""
    n = data.shape[0]
    col = 0
    world = []
    out = {}
    for j in joints:
        pos_local = np.tile(j["offset"], (n, 1))
        R = np.tile(np.eye(3), (n, 1, 1))
        for ch in j["channels"]:
            v = data[:, col]
            col += 1
            if ch.endswith("position"):
                pos_local[:, "XYZ".index(ch[0])] += v
            else:
                R = R @ rot_axis(ch[0], v)
        if j["parent"] < 0:
            P, WR = pos_local, R
        else:
            pp, pr = world[j["parent"]]
            P = pp + np.einsum("nij,nj->ni", pr, pos_local)
            WR = pr @ R
        world.append((P, WR))
        if j["name"] in wanted and j["name"] not in out:
            out[j["name"]] = (P, WR)
    return out


def smooth(x, win):
    win = max(3, int(win) | 1)
    k = np.ones(win) / win
    pad = win // 2
    # Odd reflection keeps the walking trend going past the clip ends.
    pad = min(pad, len(x) - 1)
    head = 2 * x[:1] - x[pad:0:-1]
    tail = 2 * x[-1:] - x[-2:-pad - 2:-1]
    xp = np.concatenate([head, x, tail])
    win = 2 * pad + 1
    if x.ndim == 1:
        return np.convolve(xp, k, "valid")
    return np.stack([np.convolve(xp[:, c], k, "valid") for c in range(x.shape[1])], 1)


def heel_strikes(foot, fps, body_speed):
    """Starts of stance phases: foot horizontal speed drops and the foot is low."""
    v = np.zeros(len(foot))
    v[1:] = np.linalg.norm(np.diff(foot[:, [0, 2]], axis=0), axis=1) * fps
    v = smooth(v, fps * 0.04)
    h = foot[:, 1]
    low = np.percentile(h, 10)
    contact = (v < 0.3 * body_speed) & (h < low + 2.0)
    strikes = []
    min_len = int(0.05 * fps)
    k = 1
    while k < len(contact):
        if contact[k] and not contact[k - 1]:
            run = k
            while run < len(contact) and contact[run]:
                run += 1
            if run - k >= min_len and (not strikes or k - strikes[-1] > 0.25 * fps):
                strikes.append(k)
            k = run
        else:
            k += 1
    return strikes


def process(path):
    clip = os.path.splitext(os.path.basename(path))[0]
    joints, data, ft = parse_bvh(path)
    fps = 1.0 / ft
    fk = forward_kinematics(joints, data, {"Hips", "Spine1", "LeftFoot", "RightFoot"})
    chest_p, chest_R = fk["Spine1"]
    mount = chest_p + np.einsum("nij,j->ni", chest_R, MOUNT_OFFSET)
    hips = fk["Hips"][0]

    hv = np.zeros(len(hips))
    hv[1:] = np.linalg.norm(np.diff(hips[:, [0, 2]], axis=0), axis=1) * fps
    body_speed = np.median(smooth(hv, fps)[int(fps * 0.5):-int(fps * 0.5) or None])
    if body_speed < 3.0:  # units/s (~17 cm/s): standing
        return clip, []

    ls = heel_strikes(fk["LeftFoot"][0], fps, body_speed)
    rs = heel_strikes(fk["RightFoot"][0], fps, body_speed)
    events = sorted([(f, "L") for f in ls] + [(f, "R") for f in rs])
    # Keep only alternating sequences.
    alt = []
    for e in events:
        if alt and alt[-1][1] == e[1]:
            continue
        alt.append(e)
    if len(alt) < 3:
        return clip, []
    steps = np.diff([e[0] for e in alt])
    stride_frames = 2 * float(np.median(steps))

    path_s = smooth(mount, stride_frames)
    vel = np.gradient(path_s, axis=0) * fps
    fwd = vel.copy()
    fwd[:, 1] = 0
    fwd /= np.maximum(np.linalg.norm(fwd, axis=1, keepdims=True), 1e-6)
    up = np.array([0.0, 1.0, 0.0])
    right = np.cross(fwd, up)  # BVH: +X is the actor's left, so this points right

    d = mount - path_s
    off_up = d[:, 1] * CM_PER_UNIT
    off_right = np.einsum("ni,ni->n", d, right) * CM_PER_UNIT
    off_fwd = np.einsum("ni,ni->n", d, fwd) * CM_PER_UNIT

    cf = chest_R[:, :, 2]  # chest forward (+Z at rest)
    cu = chest_R[:, :, 1]  # chest up
    f_r = np.einsum("ni,ni->n", cf, right)
    f_f = np.einsum("ni,ni->n", cf, fwd)
    f_u = cf[:, 1]
    yaw = np.degrees(np.arctan2(f_r, f_f))
    pitch = np.degrees(np.arctan2(f_u, np.hypot(f_r, f_f)))
    u_r = np.einsum("ni,ni->n", cu, right)
    roll = np.degrees(np.arctan2(u_r, cu[:, 1]))
    chans = np.stack([off_up, off_right, off_fwd, pitch, yaw, roll], 1)

    heading = np.degrees(np.arctan2(fwd[:, 0], fwd[:, 2]))
    speed_cm = np.linalg.norm(vel[:, [0, 2]], axis=1) * CM_PER_UNIT

    strides = []
    gait = GAIT.get(clip, "walk")
    for a in range(len(alt) - 2):
        f0, s0 = alt[a]
        f1, _ = alt[a + 1]
        f2, _ = alt[a + 2]
        # Starting / stopping steps are rejected by the steady-speed test below.
        dur = (f2 - f0) / fps
        if not (0.45 < dur < 1.8):
            continue
        sp = speed_cm[f0:f2]
        mean_sp = float(sp.mean())
        if mean_sp < 30 or sp.max() > 1.25 * mean_sp or sp.min() < 0.75 * mean_sp:
            continue
        dh = (heading[f2] - heading[f0] + 180) % 360 - 180
        if abs(dh) > 15:
            continue
        seg = chans[f0:f2 + 1].copy()
        # Remove the per-stride mean and a linear ramp so the ends meet at zero.
        t = np.linspace(0, 1, len(seg))
        seg -= seg[:1] + np.outer(t, seg[-1] - seg[0])
        if np.abs(seg[:, :3]).max() > 15 or np.abs(seg[:, 3:]).max() > 20:
            continue  # likely a marker/joint flip
        ts = np.linspace(0, 1, SAMPLES)
        res = np.stack([np.interp(ts, t, seg[:, c]) for c in range(6)], 1)
        if s0 == "R":  # store every stride as left-foot-first
            res[:, 1] *= -1
            res[:, 4] *= -1
            res[:, 5] *= -1
        strides.append({
            "clip": clip,
            "gait": gait,
            "speed": round(mean_sp, 1),
            "length": round(mean_sp * dur, 1),
            "duration": round(dur, 3),
            "split": round((f1 - f0) / (f2 - f0), 3),
            "up": [round(x, 2) for x in res[:, 0]],
            "right": [round(x, 2) for x in res[:, 1]],
            "fwd": [round(x, 2) for x in res[:, 2]],
            "pitch": [round(x, 2) for x in res[:, 3]],
            "yaw": [round(x, 2) for x in res[:, 4]],
            "roll": [round(x, 2) for x in res[:, 5]],
        })
    return clip, strides


def main():
    files = sorted(f for f in os.listdir(SRC) if f.endswith(".bvh"))
    allstrides = []
    for f in files:
        clip, s = process(os.path.join(SRC, f))
        if s:
            amp = np.array([[np.ptp(x[k]) for k in ("up", "right", "fwd", "pitch", "yaw", "roll")] for x in s])
            print(f"{clip}: {len(s):2d} strides  gait={s[0]['gait']:5s} speed={np.mean([x['speed'] for x in s]):5.0f} cm/s "
                  f"dur={np.mean([x['duration'] for x in s]):.2f}s  p2p up/right/fwd={amp[:, 0].mean():.1f}/{amp[:, 1].mean():.1f}/{amp[:, 2].mean():.1f} cm "
                  f"pitch/yaw/roll={amp[:, 3].mean():.1f}/{amp[:, 4].mean():.1f}/{amp[:, 5].mean():.1f} deg")
        else:
            print(f"{clip}: no usable strides")
        allstrides += s
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    doc = {
        "source": "CMU Graphics Lab Motion Capture Database, mocap.cs.cmu.edu (BVH conversion by cgspeed). See MocapData/README.md.",
        "samples": SAMPLES,
        "channels": "up/right/fwd cm, pitch/yaw/roll deg; left foot strikes at 0, right foot at 'split', next left at 1",
        "strides": allstrides,
    }
    with open(OUT, "w", newline="\n") as fh:
        json.dump(doc, fh, separators=(",", ":"))
    print(f"\n{len(allstrides)} strides -> {OUT} ({os.path.getsize(OUT) / 1024:.0f} KB)")


if __name__ == "__main__":
    sys.exit(main())
