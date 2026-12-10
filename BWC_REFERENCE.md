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

### 1b. Gait, roll and idle sway (cloud-side analysis, 1,400+ walking windows; applied 2026-12-07)

| Measure | Real footage | Game before | Game now (measured in a test run) |
|---|---|---|---|
| Walk cadence | median 1.5 steps/s (10th–90th percentile 1.25–2.0) | 150 cm/s ÷ 72 cm = 2.1 | 115 cm/s ÷ 74 cm = 1.55 by design (counted 1.4 in an 8 s test) |
| Sprint cadence | 2.75–3.3 Hz | 450 ÷ 150 = 3.0 | unchanged (2026-12-08: 3.75 from the newer clips, see 1c) |
| Crouch speed | — | 100 cm/s | 77 cm/s (scaled with walk) |
| Walk roll, once per stride | sine amplitude ±3° (per-clip medians 2.8–4.7, calm walk 1.6). My own rougher estimate: 1.9° | anim only | ±3°, varied ±30% per stride, plus 0.6° jitter per step. Measured 3.3° |
| Walk pitch bob, per step | about 1.0° (range 0.6–1.35). My own estimate: 1.16° | already from the animation | measured 1.14° (unchanged) |
| Standing sway | about 0.4° RMS in pitch and roll (0.2–0.6). My own estimate: 0.64 / 0.30 | about 0 in chest-bone mode | 0.4° setting, measured 0.48 / 0.44 (breathing at 0.25 Hz plus slow drift) |
| Night motion blur | trails as long as the frame-to-frame motion, so a full 1/30 s shutter | Motion Blur 0.3 | 1.0. The overlay is drawn after post-processing, so it is not blurred |
| Weapon light on a near wall | blows white for about 3 frames (about 100 ms), then recovers | brightening adapt speed 1.7 | 8 |

### 1c. Movement and optics clips (Jack's batch of 2026-12-08, no gunfire; analysed in the project chat, applied 2026-12-08)

Game numbers measured in a hidden 1280x720 run at a fixed 60 fps: 6 s of sprinting and 6 s of walking on the range (camera rotation relative to the aim, steady-speed frames only; `Saved/Batch_refclips/`).

| Measure | Real footage | Game before | Game now |
|---|---|---|---|
| Sprint step rate | 3.75–4.0 steps/s | 2.7 (the 150 cm sprint stride was also stretched 1.1x by the speed factor) | `SprintStepsPerSecond` 3.75: stride = speed ÷ 3.75. Measured stride rhythm 1.82 Hz = 3.64 steps/s |
| Sprint vertical swing | about ±9–12° | 6.5° peak to peak (±3.2°) | 14.3° peak to peak (±7°, about 70% of the real swing): a nod down at each footfall (`SprintNodDegrees` 2) plus a pitch rock that alternates with the feet (`SprintRockPitchDegrees` 5), each step ±20% |
| Sprint camera turn rate | 80–110°/s RMS | 90°/s | 95°/s. The faster steps would push it to about 125°/s, so the chest twist and roll are scaled by `SprintTwistScale` 0.7 at a full sprint (yaw 22.4° → 16.9° p2p, roll 14.9° → 9.5° p2p) |
| Walk step rate | 1.25–1.75 Hz | 1.55 by design | unchanged |
| Calm-walk vertical wobble | 1–3° p2p | 4.1° p2p (98th–2nd percentile, includes the slow drift) | unchanged, as asked |
| Near-field focus | fixed focus: hands, flashlight and gun at 30–40 cm are slightly soft | everything sharp | gun and hands soft (2.5 px blur at 35 cm, up to 5 px closer in); 1 m and beyond under 1 px. Done in the lens material after tonemapping (engine depth of field made the auto exposure darken night frames by a third). Off in sight view (B). `NearBlurPx`, `NearBlurAtCm`, `FocusDistanceCm` (section 5) |
| Barrel distortion | horizons bow near the frame edges | already present: lens pass `BarrelK1` 0.25, `BarrelK2` 0.06 | unchanged |
| Night colour | slight magenta cast in dark areas | faint green-cyan cast | faint magenta cast, `NightShadowTint` 0.5 (negative = the old green-cyan). Night near-wall frame mean RGB 41.5/37.7/32.6 → 44.7/39.4/34.5 |
| Night noise | more sensor noise in the dark areas | gain-scaled shadow noise | +35% more at full exposure gain (`NightNoiseBoost` 0.35, grows with the square of the gain; daytime unchanged) |
| Weapon-light hotspot on a near wall | blooms | dirty-lens FFT bloom 1.1, threshold 0.75 | unchanged. Raising the bloom to 1.35 made the auto-exposure meter darken the whole night frame by about 35% (mean 41.5 → 26.0) in one run, so I left it at 1.1 |

### 1d. Batch 2: screen recordings of the Jersey City and Manchester releases (2026-12-08, nothing applied)

Jack's four files in `C:\Dev\BWC_Reference\batch2`. The direct downloads were blocked, so these are screen recordings of the browser playback. Assumed mapping, to be confirmed: the three 1-minute files are Jersey City BWC 1–3 (`b2_JC1..3`), and the 2:47 file is Manchester (`b2_MAN`). Per-frame data is in `analysis\b2_*.npz` and audio in `audio\b2_*.wav`, from `analyze_bwc.py` and `analyze_bwc_sat.py`. Only the officer's own weapon was in scope. No stills were written.

| File | Recorded as | Unique frames per second (duplicate check) | Audio |
|---|---|---|---|
| b2_JC1 | 1548x866, constant 30 fps, 60.4 s | 22–28 (19% duplicates, worst in the middle of the clip) | limited at 0.22 of full scale |
| b2_JC2 | 1540x864, 30 fps, 61.4 s | 14–17, briefly 23 (45% duplicates) | same |
| b2_JC3 | 1542x870, 30 fps, 62.1 s | 15–17 (47% duplicates) | same |
| b2_MAN | 1558x882 (video area x 4–1547, y 44–879), 30 fps, 167.5 s | 14–18 (45% duplicates) | same |

A duplicate is a frame with near-zero difference from the previous one and no camera shift. In JC2, JC3 and MAN they come in a strict alternating pattern: the camera moves, holds, moves, holds. So the browser showed about 15 new frames a second, or the source itself is 15 fps. Either way, the recording holds only every other frame of a 30 fps original.

**What this rules out for now:**

- **Muzzle-flash frame counts:** at 15 unique frames per second, a 1-frame flash is caught or lost depending on the dropped frame, so the counts can't be trusted.
- **Per-shot jolt and recovery time:** the jolt is spread over pairs of frames and recovery is at 67 ms resolution. That is too coarse against our 30 fps model.
- **Shot timestamps from audio:** the recorder's audio is compressed flat. Every loud event peaks at the same 0.21–0.22, and no clear volley of sharp, matching impulses stands out. The automatic detectors (`b2_shots.py`, `b2_onsets.py` in the session scratchpad) find speech, door and handling noises just as readily as possible shots. Without seeing the frames, they can't tell the officer's own shots apart.

**Needed to measure the weapon properly** (any one is enough):

1. The original files: Jersey City MP4s and the Manchester WMV. Download them by hand from the release pages; the direct links are blocked for scripts.
2. Or, from Jack: the time of each shot by the camera wearer in each recording (m:ss). I can then measure the jolt, the flash visibility and the cadence around those moments from the numeric data. JC1 is the best candidate (22–28 unique fps).
3. Or a new screen recording with the player at 100% size and no other tabs playing, after checking the browser plays at a full 30 fps.

No setting changes are proposed from this batch.

### 2. Burned-in overlay (used)

- Real Axon Body 3 footage shows two right-aligned lines at the top right: `YYYY-MM-DD HH:MM:SS -0500`, then `AXON BODY 3 <serial>`, then the maker's logo.
- **There is no REC dot and no battery icon.**
- The game uses the same two-line layout. The second line is in an original format (`LFC-2  SN 07-4417`), so it doesn't copy the real maker's model or serial pattern. There's no brand or logo.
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

Microphone chain (cloud-side analysis):
- 150 Hz high-pass.
- About −10 dB above 3 kHz.
- 15.5 kHz AAC cutoff.
- Limiter at about −2 dBFS.
- Noise floor −30 to −40 dBFS. Median level −19 to −29 dBFS.
- Audio starts only when the record button is pressed. Before that, there are 41–120 s of silent pre-event video.
- Shots showed no measurable flash and no measurable recoil jolt, so the weapon spec values stay.

My own measurements:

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

### 5b. Lit-scene look vs the six CPD clips (2026-12-09, applied)

`Scripts/bwc_look_stats.py` (numbers only, no frames written): 90 frames per clip, split into lit (median ≥ 60) and dark frames, against the range booth view at 1280x720. Columns are 0–255 except where noted.

| | Median | Black (2%) | White (98%) | Saturation | Sharpness (99% Laplacian) | Dark-area noise | 8x8 blocking (1 = none) |
|---|---|---|---|---|---|---|---|
| Real, lit frames (5 clips) | 67–85 | 10–20 | 161–251 | 40–81 | 27–90 | 1.9–4.4 | 1.01–1.26 |
| Game, lit range, bias −0.4 (old) | 16 | 11 | 87–91 | 58 | 42–44 | 2.5 | 1.0 |
| Game, lit range, bias 1.5 (now) | 75 | 29 | 203 | 38 | 92 | 2.3 | 0.95 |
| Real, dark frames | 25–43 | 4–11 | 179–251 | 49–106 | 42–155 | 1.9–6.6 | 1.03–1.20 |
| Game, night range + weapon light, −0.4 → 1.5 | 12 → 13 | 10 | 100 → 169 | 53 → 48 | 40 → 55 | 1.6 → 1.9 | 1.0 |

- **Applied:** `ExposureBias` 1.5 (DA_Bodycam had −0.4). Noise, sharpness and saturation were already inside the real range; the game was about two stops too dark in lit scenes, with no real whites.
- **Still off:** blacks are a little lifted in lit scenes (29 vs 10–20), and there is no H.264 blocking (the real clips show mild blocking, 1.03–1.26). Both are small next to the exposure gap. A filmic toe or a contrast tweak would fix the first; a block-quantisation pass in the footage material would fix the second.

### 6. Night reference photos from Jack's asset pack (2026-12-10)

Five stills in `Incoming/Reference/Night` (Unsplash / Wikimedia, reference only, never shipped). They are phone and
DSLR photos, not bodycam frames, so only ratios are compared, by `Scripts/compare_night_refs.py` (linear light,
overlay rows cropped). `motel_staircase_exterior.jpg` is a daytime photo: layout reference only.

| | light r/g | light b/g | key/fill (p95/p25) | dark share | shadow r/g | shadow b/g |
|---|---|---|---|---|---|---|
| REF room, bedside lamp | 1.58 | 0.25 | 305 | 59% | 2.71 | 0.11 |
| REF room, dim lamp + TV | 1.21 | 0.69 | 11 | 14% | 1.43 | 0.37 |
| REF walkway (iPhone 14) | 0.95 | 0.70 | 71 | 22% | 0.91 | 1.65 |
| REF lot, rain (LED poles) | 1.14 | 0.54 | 22 | 6% | 1.02 | 0.78 |
| GAME room, round 5 (before) | 1.08 | 0.88 | 68 | 10% | 1.72 | 1.03 |
| GAME room, round 6 (pack IES) | 1.08 | 0.90 | 69 | 10% | 1.75 | 1.04 |
| GAME walkway, round 5 | 0.91 | 0.85 | 88 | 16% | 1.14 | 1.10 |
| GAME walkway, round 6 | 0.91 | 0.90 | 85 | 17% | 1.17 | 1.16 |
| GAME lot, round 5 | 0.94 | 0.83 | 67 | 14% | 1.31 | 1.18 |
| GAME lot, round 6 | 0.95 | 0.83 | 57 | 12% | 1.37 | 1.19 |

Read-out:
- **Lot:** the measured cobra-head (Type II) profile softened the pools: key/fill 67 -> 57. The rainy LED lot photo is 22,
  so the lot is still contrastier than the reference. The reference is lit by many LED poles, ours by three sodium heads.
- **Walkway:** contrast matches the photo already (85 vs 71); the T8 profiles changed little. The tubes stay green on
  purpose (art pack and the CPD clips).
- **Room:** the brightest 2% of game frames is the weapon light and the doorway, not the lamp, so "light colour" there is
  near neutral. The room's shadows read blue (b/g 1.04 vs 0.11-0.37 in the photos). The blue shadow tint of the grade was
  matched to the CPD bodycam clips (section 5b), which outrank phone stills, so the grade stays.
- Not changed from these numbers yet: the next lighting batch takes them up together with the fixtures' real candela.
