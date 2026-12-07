# LIVE FEED: project handoff

This file is for anyone (person or AI agent) picking up the project.

Last updated 2026-12-06.

## What the game is

LIVE FEED is a first-person game shown entirely through a police **chest-mounted bodycam**. The look and feel should be indistinguishable from real bodycam footage:
- fisheye lens and burned-in overlay
- harsh auto-exposure and compression
- chest-mount sway that follows real footsteps
- a realistic weapon light

The first location is the **Bluebird Motor Inn**, a rainy, run-down motel at night. The art direction comes from Gemini's handoff packs, which are in `ArtRef/`.

- Engine: **Unreal Engine 5.8**. It is installed at `C:\Users\jjack\Epic Games\UE_5.8`.
- Project: **`C:\Dev\LiveFeed\LiveFeed.uproject`**. This is a C++ project based on the First Person template. The original OneDrive copy is still in `Documents\Unreal Projects\LiveFeed`. Don't delete it; it is not the working copy.
- Source control: git with LFS for binary assets (`.gitattributes`). Branch `main`, no remote yet (nothing is pushed).

## How to run it

1. Open `C:\Dev\LiveFeed\LiveFeed.uproject`. It opens the night test map `Lvl_TestNight`.
2. Press **Play**.
3. Controls:

| Key | Action |
|---|---|
| WASD | Move |
| Mouse | Look |
| Shift | Sprint |
| C or Ctrl | Crouch |
| Q / E | Lean |
| Left mouse | Fire (only when the gun is up and ready) |
| Right mouse (hold) | Aim the handgun: arms out to eye level |
| R | Reload (tactical if rounds are left, slide-lock reload if empty) |
| H | Holster / draw the handgun |
| V | Compressed ready (gun tucked to the chest) on/off |
| F | Weapon light on/off |
| L | Range only: range lights on/off (night mode) |
| T | Range only: reset the targets (clears holes and the shot counter) |
| F1 | Range only: debug readout (shots, last split, holes, group size, zone) |

**Almost everything is tunable without code.** Open `Content/LiveFeed/Bodycam/DA_Bodycam`. Its sliders are grouped as follows:
1. Mount
2. Sway
3. Footsteps (incl. mocap)
4. Movement
5. Lens
6. Exposure
7. Sensor
8. Weapon (rifle pose, recoil, weapon light)
9. Overlay
10. Assets

Changes apply live in Play-In-Editor.

### Building (for agents)

- Build command:
  `"C:\Users\jjack\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" LiveFeedEditor Win64 Development "-Project=C:\Dev\LiveFeed\LiveFeed.uproject" -WaitMutex`
- The build fails with "Live Coding is active" if Jack's editor is open. Ask him to close it; never kill his editor.
- Python/asset work: run `UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<file> -unattended -nosplash -nullrhi`. Don't open the editor UI.
- Test runs: run `UnrealEditor.exe <uproject> -game -windowed ...` and end the process yourself straight after. Tell Jack before a window pops up, because otherwise he thinks Unreal is "opening by itself".

## What exists (by system)

### Camera rig: `Source/LiveFeed/Bodycam/LFBodycamRigComponent.*`

The camera is mounted on the chest, not the eyes (22 cm forward, 40 cm up from the capsule centre). It has:
- a 124° fisheye field of view
- a small downward bias, and it only partly follows aim pitch

Motion layers, all summed per frame:
- **Look lag**: a spring between the aim and the camera, plus roll when turning quickly.
- **Real mocap footsteps**. The 79 real strides from the CMU Motion Capture Database are described under *Mocap data* below. Each footfall plays one at random for the gait (walk, run or crouch-creep). It is locked to the footstep timing, mirrored per foot and scaled by speed. Tunables: `Mocap Amplitude`, `Mocap Yaw Scale`, and the Step Dip/Sway/Roll/Pitch multipliers.
- **Procedural step springs** at 25% on top, for variation. They are also the fallback if the data file is missing.
- **Body inertia** from acceleration, **breathing** when idle, **lean**, **crouch** blend and **recoil** spring.
- **Post-process**, applied by the rig:
  - histogram auto-exposure
  - FFT "dirty lens" streak bloom (`T_BodycamStreakKernel`)
  - motion blur, film toe, white balance
  - the lens material `M_BodycamLens`: barrel distortion, chromatic fringe, vignette, sensor noise, sharpening, compression blocks, highlight clipping

### Character: `LFBodycamCharacter.*`

- C++ `ACharacter`. All input is created in code (Enhanced Input).
- Speeds: walk 150, sprint 450, crouch 100 cm/s. Stride: 72 cm walking, 150 cm sprinting.
- Aim uses the **control rotation**. Never use `GetBaseAimRotation()` for the rig: it returns the camera itself, which causes a runaway feedback loop. That was the "camera looks straight up" bug.
- The rifle is `SKM_Rifle` in a low-ready pose (pitch −27°, yaw −9°). It follows the weapon mount, which lags the camera a little.
- **Weapon light**:
  - It sits 4 cm in front of the rifle's `Muzzle` socket, so it never self-shadows.
  - Hotspot: 5°/22°, cast shadows. Spill: 55°, no shadows. Both are derived from 600 lm at 5800 K, use inverse-square falloff and a 2 cm source radius.
  - No beam shaft by default (the `Flashlight Volumetric` slider, for rain or fog later).
  - Lens-flare ghosts are off: they showed as a blob in the sky.
- The full body is hidden but casts a shadow (`Show Body` toggle).
- **Armed chest view (fixed 2026-12-07):**
  - The lens sits centre-chest (`ArmedMountTrim` 0,0,1). The old trim (-4,-12,8) put it inside the left shoulder, because the rifle stance turns the chest about 17°. That was the dark curved mass with thin lines in the view (the shoulder mesh cut by the near plane).
  - The arms, and so the gun, now rotate about the shoulder line by the aim pitch, clamped to ±`ArmAimPitchLimit` (70°), on top of `LowReadyPitch` (`LFBodyMeshComponent.cpp`). It uses `GetBaseAimRotation` there, which is safe because it is the body mesh, not the camera. Measured muzzle pitch: −41° looking −35°, +15° looking +25°.
  - `ABP_TP_Rifle` has an `AO_Rifle` aim offset fed from the control pitch, but it has no visible effect on the arms in this setup. If it is ever made to work, remove the procedural pitch so it isn't applied twice.
  - Aiming is real chest-cam aiming (Jack's choice): the sights never line up with the lens. See *Handgun* below.
- **Another agent is currently working on hands-on-gun and the body mesh** (`LFBodyMeshComponent.*`, plus edits to the character, rig and settings). Coordinate before touching those files.

### Handgun (the starting weapon, 2026-12-07). Spec: `Docs/Handgun_Spec.md`

- **The gun:** "LF-9 duty pistol", original and unbranded. 9 mm, 17+1, 2 spare magazines, 0.945 kg loaded, 11.5 g lighter per round fired. Mesh `SKM_Pistol` scaled to 0.835 (202 mm). `StartingWeapon` on the character picks Pistol or Rifle; the rifle path still works.
- **Ammo:** 124 gr (8.04 g) at 350 m/s gives 3.16 N·s free-recoil impulse.
- **Slide:** 30 mm travel, 46 ms cycle, case ejected to the right (a physics brass actor), slide locks back on empty. No shot until the slide is back in battery and the trigger has reset (server checks too).
- **Flip:** 6° calm, 12° stressed (heart rate), 20° one-handed. Peak at about 70 ms. Return 0.12 s / 0.4 s / 1.7 s. ±25% shot-to-shot, about 7° strong-side tilt, 0.6° side spread. Fast shooting stacks. Camera recoil is nearly 0.
- **Sway:** tremor bands at 2.6/8.8 Hz vertical and 4.1/9.4 Hz sideways, postural and breathing about 1.5–2× the rifle's. Extra sway right after raising the gun settles over about 2 s.
- **States:** holstered → draw (1.5 s from the lower right) → low ready (muzzle 45° down, gun at the bottom-right edge, half follows look pitch) → aim on right mouse (0.35 s raise; arms out, gun small near the top centre, barrel converges on screen centre with a short lag) → reload (gun brought up close to the lens) → holster.
- **How the pose works:** the character computes where the gun grip should be each frame. `LFBodyMeshComponent` solves both arms to it with two-bone IK and pushes the shoulders forward when aiming. The support hand rides on the gun except during the draw and reload.
- **Network:** the server owns the ammo count and the gun state. It allows a shot up to 70° off the view for the handgun (low ready points down), 35° for the rifle.
- **Screenshots:** `Saved/Handgun/` (low ready, aiming, mid-recoil, reload).
- **Arms (fixed 2026-12-07, before/after in `Saved/ArmFix/`):** the aimed arms were the mannequin's white plastic, 55 cm long, nearly locked straight, with the wrist twisted on its own. Now:
  - the body wears a dark navy uniform (`MI_Uniform_Navy`, setting `UniformMaterial`)
  - upper arm and forearm are 10% longer along the bone (`ArmLengthScale`, from ANSUR II male means of 33.6 + 26.9 cm vs the mannequin's 27.8 + 27.3)
  - a soft elbow bend (`AimArmExtension` 0.93) with the elbows pulled down and out (`ElbowPoleDownCm` 60, `ElbowPoleOutCm` 14)
  - 70% of the hand's roll goes into the forearm twist bones (`ForearmTwistShare`), so wrists no longer candy-wrap
- **Lower elbows (2026-12-07, before/after in `Saved/ArmFix2/`, sweep in `Saved/ArmFix2/sweep/`):** isosceles with low, relaxed elbows. `AimElbowDrop` (20 cm, DA_Bodycam section 11) sets how far each elbow sits off the shoulder-to-hand line; the arm reach, and so the sight distance, follows from it (each segment covers √(len² − drop²)). `AimGunDropCm` (8 cm) holds the gun a little below the true eye line; the barrel still converges on the aim point. `AimElbowDrop` 0 brings back the old `AimArmExtension` stance.
  - Measured (camera space): right elbow 1.6 cm below the lens, left elbow 11 cm below it; the forearms now rise into the frame from the lower-left and lower-right corners and edges to the gun near the top centre.
  - Sight 33 cm from the eye, muzzle 54 cm from the eye (was 44 and 64). Lower elbows shorten the reach; that is the trade-off.
  - Sweep: drops of 12 or less change little (the elbow pole already bends them); 22–25 cm pulls the hands to 20–25 cm from the lens and the arms fill most of the frame.
- **Limits:** the chest lens is 27 cm below the eyes and 13 cm below the shoulders, so the arms still fill the lower sides of the frame; they enter from the lower corners and side edges rather than straight up from the bottom centre. One-handed mode has no key yet (`SetOneHanded`). No magazine mesh in the hand during reload. Other players don't see the slide lock. Sound is a placeholder.
- **Files of the hands agent touched:** `LFBodyMeshComponent.*` (arm IK), `LFBodycamSettings.h` (section 11 Handgun), `LFBodycamCharacter.*`, `LFBodycamRigComponent.cpp`.

### Shooting range: `Lvl_Range` (the default map since 2026-12-07), `Source/LiveFeed/Range/`

- Indoor police-style range, 25 m and 6 lanes of 1.5 m: concrete floor, painted block walls, lane partitions and shelves at the firing line, angled rubber-faced side and overhead baffles, and an angled steel deflector over a rubber trap at the back.
- 33 overhead 5000 K LED strips (4500 lm each, about 400 lux). **L** turns them off for night mode, leaving a dim green exit light, so the weapon light, flash and exposure can be checked in the dark.
- Paper targets on stands (`ALFRangeTarget`): a generic silhouette with scoring zones, 58 × 88 cm, at 3, 7, 15 and 25 m (and 7 m and 15 m in the outer lanes). The player starts in lane 3, facing the 7 m target.
- A bullet that hits the paper leaves a 9 mm hole that stays until **T**. The server registers the hole from the shot's point damage and replicates it. Holes are too small to see from the firing line on a 720p bodycam, so use the **F1** readout for groups.
- `ALFRangeManager` also sets the range ventilation for gun smoke: 0.3 m/s downrange (NIOSH asks 0.25–0.5 m/s at the firing line), indoors.
- Rebuild with `Scripts/create_range_assets.py`, then `Scripts/create_range_map.py`.
- Screenshots: `Saved/Range/`.

### Gun smoke: `Source/LiveFeed/Weapon/LFGunSmoke.*`, tunables in `Content/LiveFeed/Weapon/DA_GunSmoke`

- Every shot: a forward muzzle jet (3–6 m/s, stopped by drag within 0.1 s) that becomes a slow warm cloud rising at about 0.18 m/s, drifting with the air, spreading (size grows with √t) and thinning out over about 3 s indoors (half that outdoors). Plus a small puff from the ejection port.
- After the last shot of a string, a hot-barrel wisp for 1.6 s, stronger at slide lock (it also curls out of the open chamber).
- Indoors, each shot adds a large faint haze puff (14 s life, capped at 40). It drifts downrange with the ventilation and slowly clears. All puffs are capped at 600.
- Drawn as lit translucent cards (one instanced mesh, sorted back to front) with a soft fade against walls. Smoke is faint under the range lights and glows in the weapon light at night. It appears in the shot's own frame; the flash stays a single frame.
- Deviation from the brief: the puffs are simulated on the CPU, not as Niagara GPU sprites, because Niagara systems can't be built by script here. A few hundred puffs cost very little. The card opacity is carried in each card's Z scale, because per-instance custom data read as 0 in this translucent material.
- All values are estimates. Screenshots: `Saved/GunSmoke/`.

### Weapon handling: `Source/LiveFeed/Weapon/` (full details and sources in its `README.md`)

- No crosshair. Shots leave the rifle's `Muzzle` socket along the real barrel, and the server validates them (origin, angle, cyclic rate).
- Recoil comes from real ballistics: M855 from a 16" carbine gives 6.37 N·s and 5.6 J. Muzzle rise is 1.5° (estimate), recovery 170 ms, rearward 2 cm. A fixed 1 kHz spring simulation makes strings of shots stack up.
- Hold sway is band-limited noise (posture, breathing, tremor) plus a heartbeat. Moving raises it, crouching lowers it, and sprinting builds exertion.
- Muzzle flash: 2.2 ms at 2200 K, as a 30 fps rolling-shutter bodycam captures it. The flash shows for one or two frames and lights only the rows that were exposing, then auto-exposure dips. 18% of shots get a secondary flash.
- Semi-auto by default: one shot per click. Set `bSemiAuto` off in a weapon profile for full-auto at 800 rpm.
- Tests: `Automation RunTests LiveFeed` (15 tests, all passing: 6 rifle, 6 pistol, 2 smoke, 1 range bullet holes).
- **Known issue (hands owner):** the animated rifle pose (`ABP_TP_Rifle`) points the barrel about 16° away from where you look. Shots go where the barrel points, so they land off view-centre. The rifle pose needs to shoulder or aim the gun along the control rotation.

### Real bodycam reference: `BWC_REFERENCE.md`

- Six real Chicago PD Axon Body 3 clips (kept outside the repo, in `C:\Dev\BWC_Reference`) were measured frame by frame.
- Walking camera pitch already matches real footage (game 12°/s, real 11.4°/s). Torso twist was missing and has been added from the recorded mocap.
- The burned-in overlay now copies the real layout: date, time and UTC offset, then model and serial, with no REC or battery.
- No usable own-gun muzzle flash was found in these clips, so the flash still uses its literature values.
- Second pass, tuned to the measured values:
  - walk 115 cm/s with a 74 cm step (1.55 steps/s; real median 1.5), crouch 77 cm/s, sprint unchanged
  - stride roll ±3° (varied ±30% per stride) plus 0.6° jitter per step
  - standing sway 0.4° RMS
  - Motion Blur 1.0 (full 1/30 s night shutter)
  - brightening adapt speed 8, so a weapon light on a near wall blows white for about 3 frames
  - overlay line 2 changed to `LFC-2  SN 07-4417`
- Microphone numbers for the audio pass are in `BWC_REFERENCE.md`: 150 Hz high-pass, −10 dB above 3 kHz, 15.5 kHz cutoff, limiter at −2 dBFS, and 41–120 s of silent pre-event video.
- Next data: the Syracuse PD and NJ OAG rifle footage.

### HUD: `LFBodycamHUD.*`

The burned-in overlay:
- top right: `LF-CAM 04  UNIT 4417` and a ticking date/time
- top left: a blinking red REC dot and a battery icon

### Maps

- `Content/LiveFeed/Maps/Lvl_Range` (startup and default) is the indoor shooting range described above.
- `Content/LiveFeed/Maps/Lvl_TestNight` is the test arena at night. It has a dim moon, a 3800 K greenish fluorescent, a 2400 K sodium lamp and a dim corner. The player spawns facing a wall 5 m away. Rebuild it with `Scripts/create_night_test_map.py`.
- `Content/FirstPerson/Lvl_FirstPerson` is the original daytime template map.

### Mocap data: `MocapData/`

- 27 BVH clips from the **CMU Graphics Lab Motion Capture Database** (mocap.cs.cmu.edu): walk, slow, brisk, run and creep.
- Terms: free for any use, including commercial games. Don't resell the raw data. Credit line: "The data used in this project was obtained from mocap.cs.cmu.edu." Details are in `MocapData/README.md`.
- `Scripts/extract_cmu_chest_strides.py` (Python with numpy) produces `Content/LiveFeed/Data/ChestStrides.json`. Re-run it if the clips change.

### Scripts

| Script | What it does |
|---|---|
| `Scripts/create_bodycam_assets.py` | Builds the lens material, the DA_Bodycam data asset and the streak bloom kernel |
| `Scripts/create_night_test_map.py` | Builds the night map |
| `Scripts/create_range_assets.py` | Builds the range, target, bullet-hole, smoke and uniform materials and DA_GunSmoke |
| `Scripts/create_range_map.py` | Builds the shooting range map |
| `Scripts/extract_cmu_chest_strides.py` | Builds the mocap step library |
| `Scripts/fix_default_map_gamemode.py` | One-off template fix |

### Art reference

`ArtRef/` holds Gemini's Bluebird Motor Inn handoff pack and reference images. The 2026-12-06 **LookDev & 1st Person pack** covers macro wetness, gloved hands, the muzzle flash, impacts, glass and reloads.

## Decisions and lessons so far

- The bodycam rides on the chest, so the aim and the camera are decoupled: the rifle points where you aim, and the camera sways around it.
- Movement had to feel weighty: input ramps in and out, there is real stride length, and motion is tied to footfalls rather than a sine wave.
- Jack asked for sway that is **with the steps, less exaggerated, and not patterned**. That led to the real mocap strides.
- Image clarity: render at 100% screen percentage with TSR. The bloom kernel must keep a 1.0 centre tap, or the whole image smears.
- `unreal.Rotator`'s positional order is (roll, pitch, yaw). Always pass keywords.
- A material used on an instanced mesh needs its "Used with Instanced Static Meshes" flag, or the game shows the default checkerboard.
- Hidden test runs must take screenshots with an explicit size (`HighResShot 1280x720`). `HighResShot 1` in a minimized window crashes the renderer.
- UE Python has no PIL. Textures are written as 16-bit PNG in pure Python, because HDR import through Interchange failed.

## Commit history (main)

| Commit | What it did |
|---|---|
| `5433b54` | Project and first bodycam rig |
| `a532eef` | Bluebird spec: streak bloom, film toe, weapon light, overlay HUD, ArtRef |
| `1c3b49b` | Mouse look fix, pitch clamp, invert-Y, bloom fix |
| `5476f6b` | Aim feedback-loop fix, weightier movement, sharper image, low-ready rifle |
| `8a5fdcf` and `91935b0` | Footstep-driven camera and realistic gait speeds |
| `b459575` | Camera steps from real chest motion capture (CMU) |
| `1d25baf` | Realistic weapon light and the night test map |
| `963839c` | (other agent) Animated rifle grip, chest-bone mount, crouch pose, reference flashlight profile |
| `6f6920e` | Gun mechanics: real-ballistics recoil, hold sway, rolling-shutter bodycam muzzle flash, barrel fire with server checks |
| `d3ec288` | Chest lens out of the left shoulder; gun follows vertical aim |
| `8b6bb26` | Handgun model: pistol profile, slide and ammo, two-stage flip, tests |
| `e0c8e5f` | Handgun states, arm IK, chest-cam aiming, reload, holster, brass |
| `8c2710c` | Shooting range map, bullet holes, range keys and readout, aimed-arm fix, gun smoke |
| (this commit) | Aimed arms: lower elbows (`AimElbowDrop`, `AimGunDropCm`) |

## In progress / next

1. **Game Animation Sample (GASP)** is downloaded at `C:\Dev\GASP`.
   - The full-body character (`SandboxCharacter_CMC`) and everything it depends on is **2,861 assets, about 4.7 GB**, with no path collisions with LiveFeed.
   - It needs about 20 engine plugins: PoseSearch, Chooser, MotionWarping, AnimationWarping, Mover and others listed in `GASP.uproject`.
   - It also needs GASP's collision channels (Traversable, Mouse, Obstacle), its gameplay tags and its DDCvar console variables.
   - Not migrated yet. Paused because another agent is working on the body and hands; agree who owns the character before migrating.
   - Plan: reparent the GASP character Blueprint onto `ALFBodycamCharacter`, or make a thin Blueprint child. Add a "ChestBone" camera mode that attaches to `spine_05`, drops the procedural layers to 0.2, and hides the head.
2. **Gun mechanics: first version done (2026-12-07).** Next:
   - fix the 16° rifle-pose offset (hands owner)
   - measure a real rifle muzzle flash from the Syracuse PD and NJ OAG footage listed in the clips README
   - re-check exposure and saturation against `BWC_REFERENCE.md` once the motel map has street and practical lights
   - get a measured AR-15 muzzle-rise figure: our 1.5° is an estimate, and the coordinator's Mantis 0.15° is unverified
   - add gunshot audio with bodycam microphone clipping
   - add a shotgun profile (Gemini numbers are in the README)
   - add bullet impacts and decals
   - GASP note: GASP's animation Blueprint has no rifle layer. Bringing in its body means either a layered upper-body rifle pose on top of GASP locomotion, or keeping the current Manny and `ABP_TP_Rifle`. Decide with the hands owner.
3. Later: the Bluebird motel blockout, rain and wetness, audio (bodycam mic clipping and AGC), and practical lights.
