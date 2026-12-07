# Real bodycam reference: what the six CPD clips measured

Source: `bwc_clips.zip` from Jack, 2026-12-07. These are six Chicago Police Department Axon Body 3 releases published by COPA.

- The clips live at `C:\Dev\BWC_Reference\clips` and are **not** in the repo.
- Scripts are in `Scripts/` and run with plain Python + OpenCV + SciPy. ffmpeg is used for the audio.

| Script | What it does |
|---|---|
| `analyze_bwc.py` | Per frame: brightness, 36-row brightness profile, camera motion (phase correlation), sharpness |
| `analyze_bwc_sat.py` | Per frame: count of near-white pixels in a grid. Muzzle flashes saturate |
| `find_bwc_flashes.py` | Finds 1–2 frame brightness spikes |
| `find_bwc_shots_audio.py`, `find_bwc_shots_hf.py` | Find impulsive sounds and high-frequency cracks |
| `match_bwc_shots.py` | Finds moments where a sound impulse and a video spike line up |
| `bwc_audio_window.py` | Lists the audio around a given moment |
| `bwc_sheet.py` | Builds contact sheets of consecutive frames, for looking at them |
| `bwc_motion_stats.py` | Chest-camera sway and step rhythm |
| `bwc_image_stats.py` | Night image statistics, real clips vs game screenshots |

## Findings

### 1. Walking chest-camera motion (used)

- 310 four-second windows with a clear step rhythm. Step rhythm measured at about 1.5–1.75 Hz.
- Band-limited 1–5 Hz sway: **pitch 0.96°, yaw 1.23°, roll 0.62° RMS**.
- The CMU chest mocap we already use gives 0.78°, 1.14° and 0.55°. That's the same motion, slightly smaller.
- Mean pitch rate while walking: **11.4°/s** in real footage. The game's chest-bone mount measured **11.8–12.4°/s** at 30 fps, so it already matches.
- The game had **no torso twist (yaw)** in chest-bone mode. Fix: the recorded CMU twist is now added at 1.08× (1.23 / 1.14), via the `ChestTwistFromMocap` setting.
- Overall camera angular speed (all footage): median 15–33°/s, 99th percentile 150–285°/s.
- Assumption: 5.1 px per degree at 640 px wide, from an equidistant fisheye with about 146° diagonal field of view.

### 2. Burned-in overlay (used)

- Real Axon Body 3 footage shows two right-aligned lines at the top right: `YYYY-MM-DD HH:MM:SS -0500`, then `AXON BODY 3 <serial>`, then the maker's logo.
- **There is no REC dot and no battery icon.**
- The game now uses the same layout with its own fictional names (`LF BODY 3 X60A4417`, offset `-0600`). There's no real brand or logo.
- The art mockup's REC and battery are behind `bShowRecIndicator` (off by default).

### 3. Muzzle flash (not changed: no usable sample)

- I searched every frame in two ways: 1–2 frame brightness and saturation bursts, and sound impulses matched to video.
- **None of the six clips shows the camera wearer's own gun flash in a way that can be measured.** The strongest events were:
  - An arm or hand covering the lens.
  - Blue lightbar strobes, which repeat every 0.5–0.9 s.
  - Clip 06, 02:05:34 (frames 4007–4010): a **weapon-mounted light** sweeping across the officer's own handgun. It lasted 3 frames and was a cool white, not a flash. The two shots heard there (133.64 s and 133.80 s) show no flash frame.
- The flash model therefore keeps its literature values (2.2 ms, 2200 K, captured in 1–2 frames as a rolling-shutter band).
- The README's suggested rifle footage (Syracuse PD and the NJ OAG folders) is the next thing to measure.

### 4. Gunshot audio (for the future audio pass)

- Axon audio limits gunshots hard: about **0.76–0.77 of full scale**, never clipping digitally.
- About 50 ms after a shot the level is still about 30% of the peak, from echo and limiter recovery.
- The first 30–130 s of each clip has **no audio**. That's the Axon pre-event buffer, which records video only until the officer activates the camera.

### 5. Image look (measured, not yet matched)

Night frames, real (median of 14–56 frames per clip) vs game:

| | Real Axon | Game, night test map |
|---|---|---|
| Median brightness (0–255) | 32–41 | 5–19 |
| Clipped pixels | 0.2–0.9% | 0.6–1.1% |
| Dark-area noise | 2.0–3.1 | 2.5–4.4 |
| Colour saturation (HSV S) | 70–105 | 108–145 |

- Real footage is brighter and less saturated. Part of that is the scene: real streets have street lights, while our test map is moonlight plus the flashlight.
- I tried auto-exposure metering and bias changes on the test map, and they barely moved the result. Re-check once the Bluebird motel blockout has practical lights, before retuning exposure or white balance.
