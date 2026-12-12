# LIVE FEED: project handoff

This file is for anyone (person or AI agent) picking up the project.

## Start here (2026-12-12): the realism pass

- **Work on the branch `realism-loop`** (https://github.com/jojcdm/LiveFeed/tree/realism-loop), not `main`: the newest work is only there. It uses Git LFS: `git lfs install`, then `git clone -b realism-loop https://github.com/jojcdm/LiveFeed.git`.
- **Goal:** a viewer should take the game for real police bodycam footage.
- **Read in this order:** `Docs/Realism/Log.md` (what was done, known flaws, where the next round starts), `Docs/Realism/Loop.md` (rules and Jack's decided look), `Docs/Realism/Round_0_Findings.md` (59 flaws, 34/100), `Docs/Realism/References.md`. Before/after pictures: `Docs/Realism/shots`.
- **Not in the repo** (licences and size, see `.gitignore`): MetaHumans, Fab/Megascans scans, the 4K textures, City Sample cars, the Game Animation Sample and the captures in `Saved/`. A clone can be read and edited anywhere, but it only looks right, and can only be judged, on Jack's PC in `C:\Dev\LiveFeed`.
- **Test on Jack's PC:** `Scripts/lf_tool.sh build`, then `Scripts/realism_round.ps1 -Round N` (the bot plays both levels), then `Scripts/realism_sheets.py N`. Search the game logs for "Failed to compile" after any material change.
- **One agent at a time in `C:\Dev\LiveFeed`.** An agent elsewhere should push its own branch made from `realism-loop`.
- The sections below are from 2026-12-08 and partly out of date (the git remote, the start map).

Last updated 2026-12-08.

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
| B | Sight view on/off (remembered between sessions): while aiming, the view goes to the right eye and looks straight down the sights |
| K | Laser on/off |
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
- a 124Â° fisheye field of view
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
  - the footage material `M_FootageLook` (after the lens, before the overlay, which stays crisp): DA_Bodycam section **14 Footage Look**. See *Footage look* below.
- **Sight view** (B): while aiming, the camera blends in 0.25 s from the chest to the right eye (head bone + `EyeOffsetFromHead` + `SightViewEyeTrim`) and looks along the aim; FOV 124 â†’ 78Â°. Low ready, walking and reloads stay on the chest camera. Recoil, flip, flinch and the footage look all still apply. The sights go out to 58 cm (`SightViewSightCm`). Section **15 Sight View**. Saved in `GameUserSettings.ini` ([LiveFeed] bSightView). Not replicated: other players see the same arms either way.

### Footage look (2026-12-08): `M_FootageLook`, built by `Scripts/create_bodycam_assets.py`

Matched to measurements of real 720p H.264 chest-cam clips (about 2.8 Mb/s): low static grain, shadow noise that changes every frame, compression smear, faint 8Ã—8 blocks, lifted blacks, muted colour.
- Sensor noise: luma Ïƒ 2.5 code values in the shadows (`NoiseShadowCodes`), 1 in the mids (`NoiseMidCodes`), 0 in the highlights; new every frame. Chroma noise at half (`ChromaNoise` 0.5) in 3 px blotches. All of it grows with the auto-exposure gain (`NoiseGainScale`), so dark scenes get noisier.
- Compression: fine detail is smeared (`CompressionSmear` 0.55), more in dark and flat areas; a pull toward the 8Ã—8 block average (`Blocking` 0.3) leaves faint block edges; fast camera turns starve the detail further (`MotionStarve`, full at `MotionFullDegPerSec` 150Â°/s). 4:2:0 chroma (`bChroma420`).
- Tone: black floor 10/255 (`BlackFloorCodes`), soft highlight shoulder above 0.8 (`HighlightKnee`) so only about 0.2% of pixels clip, 30% desaturation (`Desaturate`), a green-cyan night cast in the shadows that grows with exposure gain (`NightShadowTint` 0.5).
- 720p softness above 720p (`bSoft720`, on).
- Lens material retuned so the two don't double up: `Vignette` 0.4 â†’ 0.24 (corners about 0.8), `SensorNoise` 0.3 â†’ 0 (the footage material's noise replaces it), `Sharpen` 0.3 â†’ 0.12 (10â€“15% halo), `Compression` 0.08 â†’ 0, `HighlightClip` 0.6 â†’ 0.25.
- Untick `bFootageLook` to compare. Before/after shots: `Saved/FootageLook/` (lit range, night with the weapon light, fast turn, and one 1280Ã—720 frame for statistics).
- Not done: ghost trails behind moving objects (needs the previous frame).

### Character: `LFBodycamCharacter.*`

- C++ `ACharacter`. All input is created in code (Enhanced Input).
- Speeds: walk 150, sprint 450, crouch 100 cm/s. Stride: 72 cm walking, 150 cm sprinting.
- Aim uses the **control rotation**. Never use `GetBaseAimRotation()` for the rig: it returns the camera itself, which causes a runaway feedback loop. That was the "camera looks straight up" bug.
- The rifle is `SKM_Rifle` in a low-ready pose (pitch âˆ’27Â°, yaw âˆ’9Â°). It follows the weapon mount, which lags the camera a little.
- **Weapon light**:
  - It sits 4 cm in front of the rifle's `Muzzle` socket, so it never self-shadows.
  - Hotspot: 5Â°/22Â°, cast shadows. Spill: 55Â°, no shadows. Both are derived from 600 lm at 5800 K, use inverse-square falloff and a 2 cm source radius.
  - No beam shaft by default (the `Flashlight Volumetric` slider, for rain or fog later).
  - Lens-flare ghosts are off: they showed as a blob in the sky.
- The full body is hidden but casts a shadow (`Show Body` toggle).
- **Armed chest view (fixed 2026-12-07):**
  - The lens sits centre-chest (`ArmedMountTrim` 0,0,1). The old trim (-4,-12,8) put it inside the left shoulder, because the rifle stance turns the chest about 17Â°. That was the dark curved mass with thin lines in the view (the shoulder mesh cut by the near plane).
  - The arms, and so the gun, now rotate about the shoulder line by the aim pitch, clamped to Â±`ArmAimPitchLimit` (70Â°), on top of `LowReadyPitch` (`LFBodyMeshComponent.cpp`). It uses `GetBaseAimRotation` there, which is safe because it is the body mesh, not the camera. Measured muzzle pitch: âˆ’41Â° looking âˆ’35Â°, +15Â° looking +25Â°.
  - `ABP_TP_Rifle` has an `AO_Rifle` aim offset fed from the control pitch, but it has no visible effect on the arms in this setup. If it is ever made to work, remove the procedural pitch so it isn't applied twice.
  - Aiming is real chest-cam aiming (Jack's choice): the sights never line up with the lens. See *Handgun* below.
- **Another agent is currently working on hands-on-gun and the body mesh** (`LFBodyMeshComponent.*`, plus edits to the character, rig and settings). Coordinate before touching those files.

### Handgun (the starting weapon, 2026-12-07). Spec: `Docs/Handgun_Spec.md`

- **The gun:** "LF-9 duty pistol", original and unbranded. 9 mm, 17+1, 2 spare magazines, 0.945 kg loaded, 11.5 g lighter per round fired. Mesh `SKM_Pistol` scaled to 0.835 (202 mm). `StartingWeapon` on the character picks Pistol or Rifle; the rifle path still works.
- **Ammo:** 124 gr (8.04 g) at 350 m/s gives 3.16 NÂ·s free-recoil impulse.
- **Slide:** 30 mm travel, 46 ms cycle, case ejected to the right (a physics brass actor), slide locks back on empty. No shot until the slide is back in battery and the trigger has reset (server checks too).
- **Flip (retuned 2026-12-07, "more powerful and explosive"):** 9Â° calm, 14Â° stressed (heart rate), 20Â° one-handed. Peak at about 40 ms. The return is underdamped (damping 0.5): back within 10% about 80 ms after the peak, then it dips 1â€“2Â° below the aim point and wobbles once or twice; settled by about 0.25 s. Stressed return 0.3 s, one-handed 1.7 s. The gun kicks back 4 cm and cants 1Â° plus up to Â±1.5Â° at random; strong-side yaw 0.8Â° Â± 0.6Â°. Â±20% shot-to-shot. Fast shooting stacks.
  - Why: player feedback said the recoil felt stiff. A real 9 mm flip is faster and underdamped; the old 6Â° was a crush-grip expert.
  - Old â†’ new: peak 6Â° â†’ 9Â°, peak time 70 â†’ 40 ms, return 120 ms critically damped â†’ 80 ms at damping 0.5, stressed 12Â° / 400 ms â†’ 14Â° / 300 ms, rearward 1.5 â†’ 4 cm, cant none â†’ 1Â° Â± 1.5Â°, yaw bias 0.74Â° â†’ 0.8Â°, camera recoil 2.5% of the flip â†’ a separate flinch.
  - Camera flinch: the chest camera jerks 0.45Â° up and 0.2Â° in roll with the flip, plus a 30 Hz shake of 0.15Â° that dies out in about 0.1 s (1â€“2 frames). The elbows give, because the arm IK follows the rearward kick and the cant.
  - All of these are in DA_Bodycam, section **12 Handgun Recoil** (`FlipPeakDeg`, `FlipPeakMs`, `FlipDamping`, `FlipReturnMs`, `FlipStressedDeg`, `FlipStressedReturnMs`, `KickBackCm`, `CantDeg`, `CantRandomDeg`, `KickYawDeg`, `KickYawRandomDeg`, `CameraFlinchDeg`, `CameraFlinchRollDeg`, `CameraShakeDeg`). They go onto a copy of the pistol profile at BeginPlay; untick `bOverrideHandgunRecoil` to use the profile's own values.
  - After the peak the slide's forward tap no longer drives the muzzle down (in the soft return spring it halved the return time); it still nudges the gun forward.
  - The slide's motion blur is the camera's own (Motion Blur 1.0), and the muzzle flash light already lights the hands for its one frame.
- **Sway:** tremor bands at 2.6/8.8 Hz vertical and 4.1/9.4 Hz sideways, postural and breathing about 1.5â€“2Ã— the rifle's. Extra sway right after raising the gun settles over about 2 s.
- **States:** holstered â†’ draw (1.5 s from the lower right) â†’ low ready (muzzle 45Â° down, gun at the bottom-right edge, half follows look pitch) â†’ aim on right mouse (0.35 s raise; arms out, gun small near the top centre, barrel converges on screen centre with a short lag) â†’ reload (gun brought up into the workspace in front of the chest) â†’ holster.
- **How the pose works:** the character computes where the gun grip should be each frame. `LFBodyMeshComponent` solves both arms to it with two-bone IK and pushes the shoulders forward when aiming. The support hand rides on the gun except during the draw and reload.
- **Network:** the server owns the ammo count and the gun state. It allows a shot up to 70Â° off the view for the handgun (low ready points down), 35Â° for the rifle.
- **Screenshots:** `Saved/Handgun/` (low ready, aiming, mid-recoil, reload).
- **Arms (fixed 2026-12-07, before/after in `Saved/ArmFix/`):** the aimed arms were the mannequin's white plastic, 55 cm long, nearly locked straight, with the wrist twisted on its own. Now:
  - the body wears a dark navy uniform (`MI_Uniform_Navy`, setting `UniformMaterial`)
  - upper arm and forearm are 10% longer along the bone (`ArmLengthScale`, from ANSUR II male means of 33.6 + 26.9 cm vs the mannequin's 27.8 + 27.3)
  - a soft elbow bend (`AimArmExtension` 0.93) with the elbows pulled down and out (`ElbowPoleDownCm` 60, `ElbowPoleOutCm` 14)
  - 70% of the hand's roll goes into the forearm twist bones (`ForearmTwistShare`), so wrists no longer candy-wrap
- **Lower elbows (2026-12-07, before/after in `Saved/ArmFix2/`, sweep in `Saved/ArmFix2/sweep/`):** isosceles with low, relaxed elbows. `AimElbowDrop` (20 cm, DA_Bodycam section 11) sets how far each elbow sits off the shoulder-to-hand line; the arm reach, and so the sight distance, follows from it (each segment covers âˆš(lenÂ² âˆ’ dropÂ²)). `AimGunDropCm` (8 cm) holds the gun a little below the true eye line; the barrel still converges on the aim point. `AimElbowDrop` 0 brings back the old `AimArmExtension` stance.
  - Measured (camera space): right elbow 1.6 cm below the lens, left elbow 11 cm below it; the forearms now rise into the frame from the lower-left and lower-right corners and edges to the gun near the top centre.
  - Sight 33 cm from the eye, muzzle 54 cm from the eye (was 44 and 64). Lower elbows shorten the reach; that is the trade-off.
  - Sweep: drops of 12 or less change little (the elbow pole already bends them); 22â€“25 cm pulls the hands to 20â€“25 cm from the lens and the arms fill most of the frame.
- **Visibility pass (2026-12-07, before/after in `Saved/Visibility/`):** Jack: "more visible what I am shooting, the arms still don't look right."
  - Arm hold: `AimElbowDrop` 20 â†’ 4, `AimGunDropCm` 8 â†’ 12, `AimShoulderProtractionCm` 6 â†’ 10, `ElbowPoleDownCm` 60 â†’ 30, and a new `SupportElbowPoleOutCm` 30 (the support elbow swings wider than the gun arm's 14). Sights 52 cm and muzzle 73 cm from the eyes (were 33 and 54).
  - Arm coverage of the picture: **44% â†’ 24%**. Measured by swapping the body to flat green for one frame and counting green pixels (`*_mask.png`). The target now shows below the hands.
  - Six holds were tried (coverage 44 / 32 / 25 / 26 / 28 / 24%). An extra 3Â° of mount pitch-up was also tried and rejected: the lens is below the gun, so tipping the gun up lowers it in the picture onto the target (37% coverage, the hands covered the aim point).
  - Uniform: navy albedo (0.07, 0.085, 0.13), roughness 0.92 (fabric); the hands past the cuffs are skin (0.42, 0.27, 0.19), roughness 0.6. The cuff mask uses the pre-skinned position, which only works through a vertex interpolator (`M_Uniform`). The arms now take the range light instead of reading as black blobs.
  - Bullet holes: a 1.6 cm torn white paper ring around the dark hole (`M_BulletHoleRing`); scoring still uses the true 9 mm hole.
  - Impacts: a miss kicks up a dust puff (10 puffs, 20â€“40 cm across within 0.25 s, settling). Steel gives a short orange spark flash, rubber and wood a smaller puff, paper almost none.
  - Laser module (optional, off by default): **K** toggles a green dot where the beam lands. It is zeroed to cross the bore at 10 m, sits 4 cm below and 3 cm ahead of the muzzle, and the dot is drawn at least 10 mrad wide (`LaserBloomMrad`), as a small camera sensor blooms it to a few pixels. There is no visible beam (a real one only shows in smoke). Section **13 Laser** in DA_Bodycam. Only the shooter sees it for now (not replicated).
  - The weapon-light hotspot is unchanged.
- **Grip, arms, sight view, aim lag (2026-12-08, shots in `Saved/Grip/`):** Jack: "fix the hands on the gun", "a mode that is just like first person that i can look straight down the sights", "arms should be pulled in a bit", and "the sights should lag behind".
  - Hands on the gun: the gun sat high in the hand (web about 1.5 cm below the beavertail, fingers under the trigger guard). The gun now sits `PistolInHandOffsetCm` (0, âˆ’0.5, âˆ’2.5) lower and back in the gun hand (the weapon mount moves; the IK moves the hand to match), so the web is high under the beavertail and the fingers wrap the grip. The support hand keeps its pistol-anim grip over the gun-hand fingers.
  - Thumbs: the cuff mask cut across the thumbs (navy thumbs). It is now a plane across the forearm 0.8 cm above the wrist bone (`CuffX`, M_Uniform), so the whole hand is skin.
  - Arms pulled in: sights 52 â†’ 47 cm from the eye, muzzle 73 â†’ 69 cm. Tucking the elbows at that distance pushed arm coverage to 39â€“44%, so the elbows now swing wide (`ElbowPoleOutCm` 14 â†’ 40, `SupportElbowPoleOutCm` 30 â†’ 45), with `ArmLengthScale` 1.1 â†’ 1.2 (matches the ANSUR upper arm) for a real elbow bend and `AimGunDropCm` 12 â†’ 14. Coverage 26% (was 23% at 52 cm). The forearms come in from the sides; the gun-arm elbow is still about 5 cm above the lens, because the lens is 18 cm below the shoulders.
  - Sight view: see the camera rig section above (key B).
  - Aim lag (`Weapon/LFAimLag.h`, section **16 Aim Lag**): a spring-damper on the gun's yaw and pitch against the view, damped on the gun's own speed, so it trails a turn by 2 Ã— damping Ã— rate / Ï‰ and swings back with a slight overshoot. `AimLagFreqHz` 7, `AimLagDamping` 0.65, `AimLagMaxDeg` 6: 2.7Â° behind at 90Â°/s, 0.27Â° overshoot, settled in 0.1 s; clamped at 6Â°. The gun turns about the forearms, so in sight view the front sight swings out of the notch and settles. Walking adds a figure-eight on the stride (1Â° side, 0.7Â° bob per stride at walking pace, up to 3.5Ã— at a run) and strafing pushes the gun 1.5Â° against the movement (`MoveSwayScale`). Shots go where the barrel points, so a lagging gun puts them behind the turn. Test `LiveFeed.Weapon.Pistol.AimLag`.
- **Gun look and fingers (2026-12-08, shots in `Saved/GunLook/`, `00_before_*` are the previous look):**
  - Pistol material `M_DutyPistol` (`Content/LiveFeed/Weapon`, built by `Scripts/create_range_assets.py`, setting `PistolMaterial`). It reuses the template pistol's own normal, AO/roughness and mask textures; `Masks.b` marks the slide. Frame: matte black polymer (albedo 0.022, roughness 0.65) with a fine stipple normal on the grip. Slide: dark nitride steel (metallic, albedo 0.09, roughness 0.45). Sharp slide edges (the baked bevels in the normal map) and the muzzle crown wear to bare steel (roughness 0.25). Sights plain black. Fingerprint/dust roughness variation from the AO/roughness texture plus noise. The existing generic markings (serial, "9 x 19MM") read lighter; no brand. Material parameters (group "Pistol"): `WearAmount`, `SightZ`, `FrameRough`, `SlideRough`, `Stipple`, `FrameColor`, `SlideColor`. The barrel hood is the same nitride (no separate bronze barrel: the mesh has no separate barrel part in its masks).
  - Fingers (`LFBodyMeshComponent::ApplyFingers`, section **17 Fingers**): after the arm IK, the trigger finger is solved onto the trigger (knuckle, middle-joint and side-to-side bend searched each frame; the last joint follows the middle one at 0.7). Aimed, its pad sits on the trigger face (`TriggerFaceCm`); otherwise it lies along the frame above the trigger guard (`IndexOnFrameCm`, trigger discipline at low ready, draw and reload). Holding fire pulls the trigger 5 mm (`TriggerPullMm`) in 40 ms: the pistol's Trigger bone slides back and the finger follows; it resets on release. Both thumbs lie forward along the left of the frame: support thumb under the slide (`SupportThumbTipCm`), gun-hand thumb resting on it (`StrongThumbTipCm`); the other fingers keep the pistol animation's wrap. Measured: thumb tips within 0.2 cm of their targets; the trigger finger's pad within about 0.8 cm of the face (the mannequin's long index finger has to curl hard round this small trigger).
  - `PistolInHandOffsetCm` Y âˆ’0.5 â†’ +0.5 (gun 1 cm further forward in the hand) to give the trigger finger room.
- **LF-9 pistol, hand fit, hold shake, smoke (2026-12-08, shots in `Saved/LF9/`):**
  - **The LF-9** is the gun in the hands now (section **18 LF-9**, `bUseLF9`; off = the old template pistol, which keeps all its settings). It is an original, unbranded full-size 9 mm modelled in code: `Import/Pistol/lf9.py` (build123d; venv `C:\Users\jjack\.venvs\lf9`, Python 3.12) writes the parts and `build/lf9_anchors.json`; `Import/Pistol/build_glb.py` turns them into one rigged glTF in the game's gun frame (X left, Y along the bore, Z up, cm, origin at the grip web; vertex colour R = edge wear, G = stippled grip); `Scripts/import_lf9.py` imports it to `Content/LiveFeed/Weapon/LF9/` and gives each part an instance of `M_LF9`. Rebuild order: `lf9.py` â†’ `build_glb.py` â†’ `create_range_assets.py` (makes `M_LF9`) â†’ `import_lf9.py`. The glb and `build/` are generated (not committed).
  - Bones: Root (frame), Slide (30 mm back on each shot), Barrel (rides 3 mm with the slide, `LF9BarrelTravelCm`), Trigger (5 mm), Magazine (falls free down the magwell along `LF9MagazineDropDir` during a reload). Marker bones (sockets can't be added from Python; the game finds bones by name the same way): Muzzle, ShellEject (brass and port smoke), RearSightNotch (the sight line: `GetPistolSightFromGrip`), FrontSightTop, TriggerFace.
  - Placement: the mesh sits `LF9WebInGunCm` (0.3, âˆ’1.45, 5.3) from the old gun frame, so all the hand and pose settings carry over. The gun-hand palm lands within about 0.3 cm (side to side) of the right-panel anchor and high on the grip.
  - `M_LF9`: matte black polymer frame and trigger (roughness 0.62, stipple normal on the grip), dark nitride slide (metallic, 0.42), bronze-grey steel barrel, black steel magazine with a polymer base plate. Holster wear in patches on the sharpest edges only, smooth procedural smudges in the gun's own space (no textures). Tritium-green front sight dot (emissive, `DotGlow` 8) in the post's rear face, so it shows at night. Parameters in group "LF9".
  - Fingers wrap the grip (`LFBodyMeshComponent::WrapGrip`, LF-9 only): the gun hand's middle, ring and little fingers round the right panel and front strap, tips on the left panel; the support palm is moved onto the left panel over them (`LF9SupportPalmCm`, `SupportPalmStandOffCm`) and its four fingers wrap over the gun-hand fingers to the right side. Each finger is solved (knuckle, middle-joint, side bend) for three points: middle joint at the near front corner, last joint at the far corner, pad on the far panel, `FingerStandOffCm` 0.85 off the surface. Trigger finger and thumbs as before, with LF-9 targets (`LF9TriggerPadOffsetCm` in front of the TriggerFace marker, `LF9IndexOnFrameCm`, thumb tips).
  - **Hold shake** (`Weapon/LFHoldMotion.h`, section **19 Hold Shake**): the pistol's sway bands are retuned so the aimed gun visibly shakes: 8.8/9.4 Hz tremor (peaks about 0.2Â°), 1â€“4 Hz arm drift (peaks 0.3â€“0.6Â°), breathing at 0.25 Hz and slow postural drift; roughly double at full exertion. Sway now turns the whole gun about a point 45 cm behind the grip (the shoulders, `SwayPivotBackCm`), so in sight view the sights wander over the target together; the shot's flip, side kick and cant still turn it about the wrist (the front sight jumps out of the notch). Bullets still go exactly where the barrel points.
  - **Sight-view parity:** both modes place the gun through the same `FLFHoldMotion::Apply` with the same sway, aim lag, movement sway, flip, overshoot, push-back and flinch. The eye now moves too: breathing, standing sway, steps and the flinch turn it (`SightViewHeadFollow` 0.6) and the recoil rocks it back (`SightViewHeadKickBack` 0.5), so the sight picture breaks on each shot. Same footage look. Test `LiveFeed.Weapon.Pistol.HoldParity`: barrel sway RMS 0.313Â° in both modes, flip peak 10.12Â° in both, and the front sight's wander seen from the eye is 0.26Â° (it must be at least half the barrel's).
  - **Smoke** about 80% less: 3 jet puffs at opacity 0.1 (was 5 at 0.35), smaller (3 cm start, 32 cm max) and shorter-lived (2.2 s); 1 faint port puff; a thin 0.8 s wisp from the muzzle **and** the ejection port; indoor haze at 0.012 (was 0.06), capped at 24. The card shader now pushes the round edge around with noise and breaks the density into threads, with a softer falloff. From the chest camera it is barely visible under the range lights; it shows mainly in the weapon light.
- **Low chest-cam aim, reload, magazines (2026-12-08, shots in `Saved/GunLow/`):** Jack, with real chest-cam footage: "how much lower the gun is ... the gun is still too far from the body ... when reloading the animation gets weird and we glitch through the body ... after a couple reloads it stops letting me reload."
  - **Aim:** the gun is held well below the lens and close: `AimGunDropCm` 14 â†’ 38, `AimSightDistanceCm` 47 â†’ 43, `AimMountPitchBias` 6 â†’ âˆ’1 (section 11). New chest-aim elbow pole (`ChestAimElbowPoleDownCm` 45, `ChestAimElbowPoleOutCm` 12, `ChestAimSupportElbowPoleOutCm` 15; low ready and sight view keep `ElbowPole*`): the elbows drop and come in, so the forearms rise in a V from the bottom corners. Picked from 15 trial setups in three hidden runs. Sight view is unchanged (it lerps to `SightViewSightCm` and no drop).
  - Measured (1280Ã—720, 7 m lane, `01_before_*` vs `02_after_*`): rear sight at (50%, 49%) of the frame (was 49%, 32%); camera to rear sight 43 cm (was 50); arm coverage 21% (was 26%), about 87% of it in the lower third (was 3%); forearms 30Â° (right) and 39Â° (left) above horizontal on screen (were 5Â° and 18Â°); the lens now looks down onto the slide over the hands. Elbow bend 67Â° right, 82Â° left (was 76Â° and 88Â°): with these arm lengths a gun this close cannot have a 20â€“30Â° bend.
  - **Reload clipping, cause:** not a montage (the reload is procedural): `ReloadGrip` (26, 2, âˆ’20) pulled the gun to 11 cm from the chest lens, so the hands and gun filled the lens and the wrist mesh stretched across it, while the gun arm lay flat across the chest. **Fix:** `ReloadGrip` (45, 3, âˆ’13) and `ReloadRotation` (30, âˆ’15, âˆ’25): the gun comes up into the workspace 30 cm in front of the lens, muzzle up, magwell to the support hand; the reload tucks the elbows like the chest aim (`ReloadElbowTuck` 1); `MagPouch` (12, âˆ’13, âˆ’56) sits on the belt surface. If aim is held, the last 20% of the reload already raises back to the aim (no dip to low ready). Checked against the body mesh's own front surface (reference-pose vertices): forearms, hands and gun stay at least 8 cm in front of the torso through the whole reload (`03`â€“`07` sheets: front, side and chest-camera views at 8 points).
  - **Reload stopping, cause:** not a state bug. The pistol carries 2 spare magazines (`SpareMagazines`); each empty reload drops the empty one, and a tactical reload only works if a spare holds more rounds than the gun, so the belt ran dry after a couple of reloads, with no feedback. **Fix:** `ALFRangeManager::bInfiniteMagazines` (on; only `Lvl_Range` has a range manager, so it is off on every other map): the pouches refill after every reload. A refused reload now pats the empty pouch with the support hand (0.9 s) and the F1 readout says why ("no spare magazines (pouches empty)", "magazine already full", ...); F1 also shows rounds and spares.
  - Tests (21, all passing): `LiveFeed.Bodycam.ReloadTenInARow` (the character on a range, fire and reload ten times; each reload starts, finishes and tops the gun up), `LiveFeed.Weapon.Reload.InfiniteMagazines`, `LiveFeed.Weapon.Reload.SpareMagazinesRunOut`.
- **Smoke, gun distance, steadier aim, visible magazine change (2026-12-08, before/after in `Saved/Batch_cdf9532_followup/`):** Jack, after testing cdf9532: "the smoke ... needs to be a little more fluid and less patterned and low quality", "the gun closer even on the bodycam perspective mode", "a little less shake on the gun when aiming", "when reloading i cannot see a new clip go into the gun".
  - **Gun distance:** new setting `AimGunFromCameraCm` (section 11) replaces `AimSightDistanceCm`: the rear sight's distance in front of the chest lens, measured from the lens itself (the lens-to-eye offset along the look is measured each frame). **35 cm** (was 46.6 cm measured with the old 43 cm eye setting). Rear sight still at the frame centre (camera space 35.2, -0.2, -0.4 cm). Sight view (B) unchanged.
  - **Steadier aim:** `AimSwayScale` 0.72 (section 19): while aiming, the gun's hold sway is 72% of the profile's (28% less; blended in with the raise). Before: 0.20 deg pitch / 0.22 deg yaw RMS at rest; after, at the same noise, 0.14 / 0.16 deg. Only the gun: the chest camera's walk bob and breathing are untouched; shots still go where the barrel points.
  - **Reload with a separate magazine (LF-9):** `HandMagazine` is a second copy of `SKM_LF9` showing only its Magazine material slot (`ShowMaterialSection`), attached to the gun. Timeline (fraction of the reload): 0.13 release, the empty magazine slides out of the well under gravity, at 0.19 it drops free as its own physics object (a 90 g box carrying the magazine-only mesh, ignores pawns, cleaned up after `DroppedMagazineLifeSeconds` 8 s); 0.36 the support hand takes the new magazine at the belt pouch; 0.42-0.60 brings it up in front of the lens (bowed 14 cm out from the body) and lines it up `ReloadMagApproachCm` 10 cm below the magwell; 0.60-0.70 pushes it up the well, 0.70-0.72 seats with 1.5 mm overtravel; the gun's own magazine takes over at 0.72 and the rounds count at 0.75 (slide release from lock). The support hand's IK target is on the magazine the whole time (`LF9HandOnMagCm`, wrist under the base plate); measured hand bone within 0.5 cm of it. Magazine geometry `LF9MagTopCm`, `LF9MagLengthCm` (section 18). `ReloadGrip` (45, 3, -13) -> (42, 8, -14) and `ReloadRotation` (30, -15, -25) -> (30, -20, -32): the gun forearm no longer crosses the frame centre and the magwell faces the lens. Test `LiveFeed.Bodycam.ReloadNewMagazineSeen`. The old template pistol keeps the old bone-scale reload.
  - **Smoke:** the motion is a curl-noise field now (`FLFSmokeSim::Swirl`: curl of three Perlin potentials, `TurbulenceSpeed` 6 cm/s, `TurbulenceScaleCm` 22, drifting at `TurbulenceHz` 0.35), so neighbouring puffs move together and curl instead of all wobbling on the same sine. Each puff has its own spin rate (up to `SpinDegPerSecond` 35, slowing as it spreads) and +/-28% size and life (`Variation`). More, smaller, thinner puffs: jet 3 x 0.1 at 3 cm -> 8 x 0.05 at 2.5 cm spread over the first 10 cm, port 1 x 0.07 -> 2 x 0.04; total smoke (opacity x area) within ~10% of the approved amount. Life 2.3 s +/-28% (1.7-2.9 s). `M_GunSmoke` shader rewritten: smooth 3D value noise (quintic fade, rotated octaves: no grid blocks), domain-warped by itself and evolving with time, sampled at the card's world position (every puff different), gaussian falloff that never reaches the card edge, plus a fade when a card is within 12-37 cm of the lens. Lit translucency and the 25 cm soft-particle fade as before. Rebuild just this material with `Scripts/rebuild_gun_smoke.py`.
  - Screenshots: `before/` and `after/` (same hidden 1280x720 run, fixed 60 fps step): `aimed`, `smoke_*` (0.15/0.6/1.5 s after a 3-shot string, and in the weapon light at night), `reload_uNN` (NN = percent through the reload; `after/reload_u62.png` is mid-insert), `capture_log.txt` (distances, sway, magazine state). Sheets: `reload_after_sheet.png`, `aim_before_after.png`.
- **Gun at walls, breathing, sprint and arm fatigue (2026-12-08, step A):**
  - **Weapon obstruction:** each frame a sphere (`ObstructionRadiusCm` 3) is swept from the shoulders to just past the muzzle (`ObstructionMarginCm` 4), against world static/dynamic, pawns and physics bodies (loose things under 5 kg, such as spent cases and dropped magazines, are ignored). How far it intrudes, over `ObstructionMaxRetractCm` 22, is how obstructed the gun is (0..1, pulled in at 2x `ObstructionBlendSpeed` 14/s, eased out at 1x). The gun comes back along its barrel by that share of 22 cm and tips its muzzle up by up to `ObstructionTiltDeg` 60 (eased in, so a light touch mostly pulls back), leaning `ObstructionInwardDeg` 15 in. Math in `Weapon/LFObstruction.h`; on/off `bWeaponObstruction`. All in section 11. Measured in the test world: a wall 12 cm short of the muzzle -> obstruction 0.70, muzzle 17.5 cm clear of the wall face. Very close walls also make the barrel converge steeply up onto the wall under the lens, which already keeps the muzzle out (wall 20 cm short: muzzle 7.9 cm clear). Shots still go where the barrel points (up into the wall). Sight view unchanged otherwise.
  - **Breathing cycle and post-sprint fatigue:** breathing is now a regular cycle (inhale 40%, exhale 45%, pause 15%; `BreathShape`) instead of a noise band, at the same RMS (2.2 mrad pitch, 0.4 yaw), so the baseline sway is unchanged (measured 0.213 deg RMS against 0.218 expected). Rate 15 breaths/min at rest, rising with exertion to 39/min after a 10 s sprint, 2.2x deeper; with the existing exertion (heart rate, band sway) the aimed sway right after a sprint is 2.0x rest, and both decay back over 45 s. Profile fields `BreathCycleMradPitch/Yaw`, `BreathsPerMinuteRest/Max`, `BreathExertionMultiplier` (section 4 Sway).
  - **Arm fatigue:** holding the aim past `ArmFatigueStartSeconds` 20 s grows the hold sway (smoothstep) to `ArmFatigueMaxMultiplier` 1.6x over `ArmFatigueRampSeconds` 40 s (measured x1.59); lowering the gun rests the arms, gone within `ArmFatigueRecoverySeconds` 2 s. Rifle profile: off (0). `AimSwayScale` 0.72 still applies on top.
  - Tests (26, all passing): `LiveFeed.Weapon.Pistol.BreathingAndExertion`, `LiveFeed.Weapon.Pistol.ArmFatigue`, `LiveFeed.Weapon.Obstruction` (the muzzle always comes back at least as far as the wall intrudes), `LiveFeed.Bodycam.ObstructionAtWall` (the character, a wall put in front of the gun, then taken away).
- **Reference-clip tuning (2026-12-08, shots in Saved/Batch_refclips/):** sprint at a fixed SprintStepsPerSecond 3.75 (was 2.7 measured), with a sprint pitch swing (SprintNodDegrees 2, SprintRockPitchDegrees 5: 14 deg p2p, about 70% of the real +/-9-12) and SprintTwistScale 0.7 keeping the turn rate at 95 deg/s RMS (real 80-110). Walk unchanged. Near-field softness of the fixed-focus lens in M_BodycamLens (NearBlurPx 2.5 at NearBlurAtCm 35, FocusDistanceCm 300; off in sight view). Night: faint magenta shadow cast (NightShadowTint), NightNoiseBoost 0.35. Barrel distortion and bloom unchanged. Rebuild both post materials with Scripts/rebuild_bodycam_post.py. Numbers in BWC_REFERENCE.md section 1c. Test LiveFeed.Bodycam.NearFieldBlur.
- **Limits:** the chest lens is 27 cm below the eyes and 13 cm below the shoulders, so the arms still fill the lower sides of the frame; they enter from the lower corners and side edges rather than straight up from the bottom centre. One-handed mode has no key yet (`SetOneHanded`). The pouch tug is local only (not replicated). Other players don't see the slide lock. Sound is a placeholder.
- **Files of the hands agent touched:** `LFBodyMeshComponent.*` (arm IK), `LFBodycamSettings.*` (sections 11 Handgun, 12 Handgun Recoil, 13 Laser, 14 Footage Look, 15 Sight View, 16 Aim Lag, 17 Fingers, 18 LF-9, 19 Hold Shake), `LFBodycamCharacter.*`, `LFBodycamHUD.cpp` (F1 ammo lines), `LFBodycamRigComponent.*`, `Weapon/LFAimLag.h`, `Weapon/LFHoldMotion.h`, `Weapon/LFWeaponDynamicsComponent.*` (infinite magazines), `Range/LFRangeManager.h` (`bInfiniteMagazines`), `Weapon/Tests/LFReloadTests.cpp`, `M_DutyPistol`, `M_LF9`, `Import/Pistol/`, `Scripts/import_lf9.py`.

### Shooting range: `Lvl_Range` (the default map since 2026-12-07), `Source/LiveFeed/Range/`

- Indoor police-style range, 25 m and 6 lanes of 1.5 m: concrete floor, painted block walls, lane partitions and shelves at the firing line, angled rubber-faced side and overhead baffles, and an angled steel deflector over a rubber trap at the back.
- 33 overhead 5000 K LED strips (4500 lm each, about 400 lux). **L** turns them off for night mode, leaving a dim green exit light, so the weapon light, flash and exposure can be checked in the dark.
- Paper targets on stands (`ALFRangeTarget`): a generic silhouette with scoring zones, 58 Ã— 88 cm, at 3, 7, 15 and 25 m (and 7 m and 15 m in the outer lanes). The player starts in lane 3, facing the 7 m target.
- A bullet that hits the paper leaves a 9 mm hole with a 1.6 cm torn white ring that stays until **T**. The server registers the hole from the shot's point damage and replicates it. Even with the ring, holes past 7 m are about a pixel on a 720p bodycam, so use the **F1** readout for groups.
- `ALFRangeManager` also sets the range ventilation for gun smoke: 0.3 m/s downrange (NIOSH asks 0.25â€“0.5 m/s at the firing line), indoors.
- Rebuild with `Scripts/create_range_assets.py`, then `Scripts/create_range_map.py`.
- Screenshots: `Saved/Range/`.

### Gun smoke: `Source/LiveFeed/Weapon/LFGunSmoke.*`, tunables in `Content/LiveFeed/Weapon/DA_GunSmoke`

- Every shot: a small forward muzzle jet (3â€“6 m/s, stopped by drag within 0.1 s) that becomes a slow warm cloud rising at about 0.18 m/s, drifting with the air, spreading (size grows with âˆšt) and thinning out over about 2 s indoors (half that outdoors). Plus a faint puff from the ejection port. Cut about 80% on 2026-12-08 after Jack found it fake and too thick (values in the handgun section).
- After the last shot of a string, a thin hot-barrel wisp for 0.8 s from the muzzle and the ejection port, stronger at slide lock.
- Indoors, each shot adds two large, very faint haze puffs (14 s life, capped at 40). They drift downrange with the ventilation and slowly clear. All puffs are capped at 600.
- **Smoke v2 (2026-12-08, from Jack's three reference videos):**
  - Muzzle bloom: 6 big, slow, faint puffs thrown wide (50Â° cone) make a soft cloud about 0.4 m across at 0.1 s and 0.6 m at 0.3 s, centred about 15 cm ahead of the muzzle, rolling up about 15 cm/s. The cloud now lives 3.5 s indoors and 2.1 s outdoors (was 2.3 and 1.15).
  - Barrel thread: after a shot, a thin ribbon rises from the muzzle and the ejection port for 2 s (one shot) up to 4 s (a fast string; barrel heat cools over 8 s). It rises about 15 cm/s, is 0.7â€“1.5 cm thin, stays straight for the first ~0.4 s and then small eddies curl it into loops (8 cm sideways over 2.6 s in the test). It fades along its length, and the next shot blows it away. Built as a chain of nodes per strand (`FLFSmokeSim::FeedThread`) drawn as thin camera-facing cards along it (`ThreadCards`, same material with `Thread` = 1).
  - Indoor or outdoor: the level can say (the range manager does), otherwise the smoke subsystem probes at the shot: a roof plus walls on at least 5 of 8 sides means indoor. The roof height also sets a haze layer: smoke stops rising 45 cm under the ceiling and gathers there, while some haze hangs around the lane.
  - Lighting: `M_GunSmoke` is now two-sided foliage, so smoke lit from behind (a lamp beyond it) glows as well as smoke lit from the front. Its colour comes from the lights (warm under sodium lamps, white in the weapon light).
  - Muzzle flash: the bodycam shutter now follows the light (outdoor day 2 ms, indoor lights 8 ms, night 33 ms), and the fireball shows only when the rolling-shutter band covers the muzzle's own rows: about 1 shot in 8 by day, 1 in 3 under the range lights, every shot at night. The flash light still lights whatever rows caught it for one frame.
  - Brass: polished brass material (`M_Brass`), ejection (210, 280, âˆ’60) cm/s Â±18% so cases arc about 0.35 m up and land 1.5â€“2 m right, 20% kick back past the lens, a bouncy physical material, and the cases stay on the floor (the oldest goes past 80) instead of vanishing after 6 s.
  - Recoil framing against the videos: our handgun flip peaks at 39 ms and is back on the sight picture by about 0.12 s, settled by 0.25 s; the videos show a return in 0.15â€“0.25 s. No change. Hands sit at about 60â€“68% of frame height when aimed (the videos: lower third); left as is because the B sight view must not change.
  - Rebuild the materials with `Scripts/rebuild_gun_smoke.py` (M_GunSmoke and M_Brass). Before/after captures: `Saved/Batch_smoke2/`.
- **Smoke playtest fix (2026-12-08, Jack: "smoke trail lingers for too long and still looks pixelated and not fluid"):**
  - Pixelation was the bodycam lens pass, not the smoke. The barrel distortion magnifies the middle of the picture about 1.33Ã— (to keep the corners in frame), and that fetch was a point sample (`SceneTextureLookup(..., false)`). So every fourth pixel or so near the centre was a doubled copy of its neighbour: thin smoke strands came out stair-stepped and shimmered as they moved, and the footage smear then thickened it into mush. Measured near the centre, the weakest of the four pixel phases had 0.53Ã— the average edge strength (doubled pixels); it is now 0.91Ã— (even).
  - `M_BodycamLens` now resamples with a Catmull-Rom bicubic (5 bilinear taps per colour), and its sharpen and near-blur taps are filtered too. `M_FootageLook` no longer pulls an 8Ã—8 block to one flat value where the block holds a visible gradient (smoke, a light's falloff); flat dark areas keep the encoder blocking. `M_GunSmoke` has Responsive AA on, and the thread's texture comes from each pixel's world position, not one value per card.
  - Lifetimes: the barrel thread runs 0.25 s (one shot) to 0.9 s (a fast string), each point living 0.8 s (was 2â€“4 s and 2.6 s). The wisp is 0.3 s with 0.7 s puffs (was 0.8 and 0.9). The cloud lives 2.5 s indoors and 1.4 s outdoors (was 3.5 and 2.1). In game the trail is gone 1.25 s after one shot and 2.0 s after a five-shot string (was 5 s and 6+ s). Test `LiveFeed.Weapon.Smoke.TrailLife`.
  - The camera itself still renders the centre at ~1/1.33 of screen resolution (the price of the lens). If it is still too soft, raising `r.ScreenPercentage` to ~133 removes that at about 1.8Ã— the pixel cost.
  - Captures: `Saved/Smoke2/` (`before/`, `after/`, the comparison sheets, `cause_lens_vs_noPP.png` = the same thread with and without the post-process).
- Drawn as lit translucent cards (one instanced mesh, sorted back to front) with a soft fade against walls. Smoke is faint under the range lights and glows in the weapon light at night. It appears in the shot's own frame; the flash stays a single frame.
- Deviation from the brief: the puffs are simulated on the CPU, not as Niagara GPU sprites, because Niagara systems can't be built by script here. A few hundred puffs cost very little. The card opacity is carried in each card's Z scale, because per-instance custom data read as 0 in this translucent material.
- All values are estimates. Screenshots: `Saved/GunSmoke/`.

### Weapon handling: `Source/LiveFeed/Weapon/` (full details and sources in its `README.md`)

- No crosshair. Shots leave the rifle's `Muzzle` socket along the real barrel, and the server validates them (origin, angle, cyclic rate).
- Recoil comes from real ballistics: M855 from a 16" carbine gives 6.37 NÂ·s and 5.6 J. Muzzle rise is 1.5Â° (estimate), recovery 170 ms, rearward 2 cm. A fixed 1 kHz spring simulation makes strings of shots stack up.
- Hold sway is band-limited noise (posture, arm drift, tremor), a breathing cycle and a heartbeat; long aimed holds tire the arms. Moving raises it, crouching lowers it, and sprinting builds exertion.
- Muzzle flash: 2.2 ms at 2200 K, as a 30 fps rolling-shutter bodycam captures it. The flash shows for one or two frames and lights only the rows that were exposing, then auto-exposure dips. 18% of shots get a secondary flash.
- Semi-auto by default: one shot per click. Set `bSemiAuto` off in a weapon profile for full-auto at 800 rpm.
- Tests: `Automation RunTests LiveFeed` (48 tests on main, 50 on the gasp branch with `LiveFeed.Bodycam.GASP.OfficerOnSampleLocomotion` and `.AimedJog`; all passing: 6 rifle, 11 pistol, 8 smoke, 1 muzzle-flash odds, 1 range bullet holes, 4 reload, 2 obstruction, 1 lens, 8 ballistics, 2 test suspect, 2 moving while aimed, 1 exposure meter, 1 MetaHuman pose). MetaHuman (2026-12-08): the player's body and the range suspect show MH_Officer (`Content/MetaHumans/`, 424 MB, kept out of git; without it the mannequin shows as before). The mannequin still drives everything (animation, the gun on its HandGrip_R socket, arm and finger IK, crouch, physics bodies, hits, ragdoll) and is hidden. `ULFMetaHumanPoseComponent` puts every shared bone (80) on the mannequin's position with the mannequin's motion from its reference pose, stretches the upper arm, forearm, thigh and shin (and their twist bones) along their length to the mannequin's segments, and keeps MetaHuman-only bones on their parents; the clothes mesh follows it (the assembled body has no skin under the clothes). Player: duty uniform material on body and clothes, head hidden as before; the hands are exactly where the mannequin's were (same grip), no torso in the chest-camera view (`Saved/MHArms/sheet5.png`, mannequin left). Suspect: the MetaHuman's own blueprint (`BP_MH_Officer`) draws it, its body, clothes and face as leader-pose followers of the posed meshes, so its hair and beard render as set up there (`Saved/MHArms/sheet_sus10.png`: 5 m, hit reaction, face, ragdoll). Settings: `MetaHumanBodyMesh`, `MetaHumanOutfitMesh`, `MetaHumanBodyScale` (DA_Bodycam); the suspect's `MetaHuman*` properties. Weapon light at night (2026-12-08): the exposure meter is centre-weighted for subjects beyond ~1.5-4 m (`MeterCentreWeight` 20, Gaussian 0.12 of the frame height at 0.42 down) and whole-frame for near surfaces (traced each tick), and counts the top 3% (`MeterLowPercent` 97 / `MeterHighPercent` 99.9). Lane target at 3.4-7.4 m: paper clipped 3-18% -> 0%, silhouette-to-paper contrast 0.1-0.2 -> 0.8-1.0 stops; day and near-wall frames unchanged (`Saved/Night/`). Captures need a visible game window: minimised, the auto exposure never adapts. Close range (2026-12-08, "up close it is super bright… it should not be so solid"): the light's near field is limited (`FlashlightNearFieldCm` 60: both beams scale by d²/(d²+60²) from a trace along the beam), the dirty-lens bloom input is capped (`BloomPreFilterMax` 8, which removed the frame-filling white glow), `MaxEV100` is 18 (DA_Bodycam had 11, so AE could not stop down for a lit wall), and a near surface is metered over a wider window (`MeterNearLowPercent` 90 / `MeterNearHighPercent` 98, blended to 97/99.9 between `MeterNearCm` and `MeterFarCm`). Wall at 0.5 m: hotspot median 244 -> 169, texture (Laplacian std) 0.29 -> 1.62, whole-frame near-white glow 11% -> 2%, clipped about 5-7% of the beam; 1 m: clipped 17% -> 9% of the beam; target at 3.4-15 m still 0.73-0.9 stops; day frames unchanged (`Saved/Night/close_range_compare.png`, `final_before/`, `g_after1/`). Moving with the gun aimed (2026-12-08): sprint + aim is an aimed jog (`AimedJogSpeed` 230 cm/s, no state flicker), and moving adds only slow, 3 Hz low-passed sway, not tremor buzz (in-game gun yaw jerk 1.83 â†’ 0.56 deg/frameÂ² sprinting, 1.53 â†’ 0.49 walking; `Saved/RunADS/`).
- **Known issue (hands owner):** the animated rifle pose (`ABP_TP_Rifle`) points the barrel about 16Â° away from where you look. Shots go where the barrel points, so they land off view-centre. The rifle pose needs to shoulder or aim the gun along the control rotation.

### Ballistics (2026-12-08): `Source/LiveFeed/Weapon/LFBallistics.*`

- Bullets are projectiles now, not an instant trace. `ULFBallisticsSubsystem` (one per world, server side) flies each one in 2 ms steps with gravity and quadratic drag (k = Â½ÏÂ·CdÂ·A/m). 9 mm 124 gr: 350 â†’ 326 m/s and 11 cm of drop at 50 m. 5.56 M855: 913 â†’ 828 m/s and 6.5 cm at 100 m. Ammunition comes from the weapon profile (`BulletDiameterMm`, `DragCoefficient`, `CoreHardness`, `TumbleFactor`, new in "1 Ballistics"), so a rifle profile works as is.
- In a material, energy falls as dE/dx = âˆ’a(1 + E/Eref). That is a cutting term plus a speed-squared term (the Poncelet form), scaled by frontal area, core hardness and, in flesh, tumbling. Per-material resistance, skin thickness, ricochet angle and deflection are in one table in `LFBallistics.cpp`. For the 9 mm:

  | Material | What happens |
  |---|---|
  | Drywall stud wall (two panels) | Goes through, 347 â†’ 307 m/s |
  | Solid wood door (4.4 cm) | Goes through, keeps 71% of its energy. 25 cm of timber stops it; the 5.56 goes through |
  | Car body (two 0.8 mm skins) | Goes through, 347 â†’ 231 m/s |
  | Glass pane | Goes through, keeps 81% of its energy, turned about 2Â° |
  | Concrete | Stops, with a 1.7 mm crater (the 5.56 goes deeper) |
  | Steel | Stops |
  | Flesh | Torso 25 cm: goes through at 252 m/s and does 34 damage. Gel: stops at 65 cm (5.56: 57 cm) |
  | Rubber berm | Stops in about 27 cm |

- **Ricochet** happens below a critical grazing angle for each material: concrete 15Â°, steel 35Â°, sheet metal 20Â°, glass 8Â°, wood 6Â°, drywall 3Â°. It is certain below half that angle. The bullet leaves flatter, with scatter and less energy, and is deformed afterwards (more drag, more resistance). It can ricochet at most 3 times.
- **How thick something is:** the subsystem traces the hit component backwards from 2, 5, 12, 30 â€¦ 400 cm beyond the hit point and takes the first far face it finds. Walls, car bodies and panes are treated as skins: a body thicker than two skins costs two skins. Tag an actor or component `LF_Mat_<Material>` (for example `LF_Mat_Glass`) to set its material. Otherwise the material is taken from the range target, then the pawn, then the physical material name, then keywords in the material name; anything else counts as concrete.
- **Damage:** point damage is energy left in the body Ã— the material's `DamagePerJoule` (flesh 0.15). Each actor is damaged once per bullet, so a paper target and its backer make one hole. Physics bodies are pushed by the momentum the bullet loses.
- **Effects:** each entry, exit and ricochet is multicast (`MulticastImpactFX`). It plays:
  - debris per material: a white gypsum cloud for drywall (a new pale "powder" dust actor), glitter for glass, a small spark for sheet metal, chips for concrete, a faint mist for flesh;
  - a bullet mark from `M_ImpactDecal`, a deferred decal whose dynamic instance sets the hole, rim, ragged edge, glass cracks and a metal ring for each material. Exit holes are bigger; ricochets leave a stretched scuff. The newest 160 marks stay.
- Rebuild the decal with `Scripts/create_range_assets.py`.
- Tests (8): `LiveFeed.Ballistics.*` covers flight, drywall, concrete, wood door and rifle, car body and glass, flesh and gel, ricochet by angle, and a real world (the tagged walls through physics traces, plus one hole per bullet in a paper target).
- **Known:** runtime-spawned engine cubes did not show in the bodycam capture, although they had collision and the bullets hit them. Range surfaces show the marks.

### Test suspect (2026-12-08): `Source/LiveFeed/Range/LFTestSuspect.*`

- The range manager spawns one in lane 4 at 6 m, facing the firing line. Turn it off or move it with `bSpawnTestSuspect`, `SuspectLocation` and `SuspectYaw`.
- It is a mannequin (`SKM_Manny_Simple` playing `MM_Idle`) with no AI, and it never shoots back.
- **Health and damage:** 100 health. Damage is the bullet's (LFBallistics point damage), Ã—4 in the head and neck and Ã—0.6 in the arms and legs. A 9 mm takes 4 chest hits or 1 head shot.
- **Hit reaction:** only the part that was hit goes physical, starting from its root bone. The parts are head and neck (from the neck), one arm (from the upper arm), one leg (from the thigh), or the upper body (from the lowest spine bone with a body).
  - Physical animation motors pull that part back towards the idle pose while an impulse at the struck bone swings it.
  - After 0.08 s it blends back to animation over 0.55 s. The pelvis stays animated, so the suspect stays standing.
- **Measured in game:**
  - Arm hit: the hand swings 14 cm with the bullet within 0.1 s and is back by 0.35 s; the head does not move.
  - Head shot: full ragdoll that falls backwards. The pelvis goes from 94 to 17 cm, lying on the floor 2 s later.
  - Chest hit: the flinch was small (2 cm at the head), so the upper-body push was raised Ã—2.2 afterwards. That change has not been measured.
- **Death:** full ragdoll, pushed by the killing shot. The reset key (`ResetTargets`) stands it up again with full health.
- Networking: health and death are replicated; the reactions and the ragdoll are multicast and cosmetic.
- Tests (2):
  - `LiveFeed.Range.Suspect.HitReactionsAndRagdoll` checks regions, damage multipliers, which bodies go physical, the reaction ending, the ragdoll and revive.
  - `LiveFeed.Range.Suspect.ShotWithBullets` checks that real bullets hit a body bone, a 9 mm goes through the chest, and it dies after 2â€“4 chest hits.
  - Physics does not step in a hand-made test world, so the swing and the fall are checked in the game. Captures are in `Saved/Suspect/`.

### Real bodycam reference: `BWC_REFERENCE.md`

- Six real Chicago PD Axon Body 3 clips (kept outside the repo, in `C:\Dev\BWC_Reference`) were measured frame by frame.
- Walking camera pitch already matches real footage (game 12Â°/s, real 11.4Â°/s). Torso twist was missing and has been added from the recorded mocap.
- The burned-in overlay now copies the real layout: date, time and UTC offset, then model and serial, with no REC or battery.
- No usable own-gun muzzle flash was found in these clips, so the flash still uses its literature values.
- Second pass, tuned to the measured values:
  - walk 115 cm/s with a 74 cm step (1.55 steps/s; real median 1.5), crouch 77 cm/s, sprint unchanged
  - stride roll Â±3Â° (varied Â±30% per stride) plus 0.6Â° jitter per step
  - standing sway 0.4Â° RMS
  - Motion Blur 1.0 (full 1/30 s night shutter)
  - brightening adapt speed 8, so a weapon light on a near wall blows white for about 3 frames
  - overlay line 2 changed to `LFC-2  SN 07-4417`
- Microphone numbers for the audio pass are in `BWC_REFERENCE.md`: 150 Hz high-pass, âˆ’10 dB above 3 kHz, 15.5 kHz cutoff, limiter at âˆ’2 dBFS, and 41â€“120 s of silent pre-event video.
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
| `Scripts/create_range_assets.py` | Builds the range, target, bullet-hole, smoke and uniform materials, `M_DutyPistol`, `M_LF9` and DA_GunSmoke |
| `Scripts/import_lf9.py` | Imports the LF-9 (`Import/Pistol/SKM_LF9.glb`) and gives each part its `M_LF9` instance |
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
- A static mesh component added to the character itself was never drawn (registered, visible, right place). The laser dot lives on a small spawned actor of its own instead.
- A material's pre-skinned position works only in the vertex shader: pass it through a vertex interpolator, or the material fails to compile and the default grey shows.
- Sockets can't be added to a skeletal mesh from UE Python (`SocketName` is read-only): put marker bones in the mesh instead; `DoesSocketExist`/`GetSocketLocation` find bones too.
- Hold sway applied about the grip is invisible in sight view (the sights barely move against the target); it has to turn the gun about the shoulders.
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
| `2f6b0bd` | Aimed arms: lower elbows (`AimElbowDrop`, `AimGunDropCm`) |
| `32cfdaa` | Visibility: arm hold and uniform, faster underdamped recoil with camera flinch, impact dust, hole rings, laser module |
| `396f3de` | Gun sits in the hand, sight view (B), arms pulled in, footage look, aim lag and movement sway |
| `38eb6e7` | Real pistol materials (polymer frame, nitride slide, edge wear, stippled grip), trigger finger and thumbs on the gun |
| `4e646cd` | LF-9 pistol in the hands, fingers wrap the grip, visible hold shake, sight-view parity, 80% less smoke |
| `cdf9532` | Low chest-cam aim, reload in front of the chest, range infinite magazines |
| `5d89b38` | Fluid curl-noise smoke, gun 35 cm from the lens, 28% steadier aim, reload with a separate magazine you see go in |
| `2be0e01` | Gun pulls back and tips up at walls; breathing cycle, post-sprint and arm fatigue |
| `60d14ca` | Sprint cadence and swing from the reference clips, near-field lens softness, night look |
| `96005fc` | GASP migration plan (`Docs/GASP_Migration_Plan.md`) |
| `de53f19` | Smoke v2: muzzle bloom, barrel thread, haze under the ceiling, enclosure probe, back-lit smoke, shutter-dependent fireball, brass that stays |

## In progress / next

1. **Game Animation Sample (GASP): the officer runs on it on the `gasp` branch (2026-12-08). Main is unchanged until Jack has played it.**
   - Switch: close Unreal, run `C:\Dev\LiveFeed_TryGASP.bat` (copies of both scripts are in `Scripts/`). Back: `C:\Dev\LiveFeed_BackToMain.bat`. They check out the branch, move the 2,030 sample packages in or out (`Scripts/migrate_gasp.py`; stash in `C:\Dev\LiveFeed_GASPContent`), build, and make `BP_LFOfficer_GASP` (`Scripts/create_gasp_officer.py`). The sample content and the made Blueprint are git-ignored.
   - `BP_LFOfficer_GASP` is GASP's `SandboxCharacter_CMC` reparented onto `ALFBodycamCharacter` with `bExternalLocomotion`. GASP's anim graph and movement logic drive the legs, pelvis and torso; LiveFeed feeds it walk/sprint/crouch wishes (`SyncExternalLocomotion`), its speed tables (walk 125, sprint 600 cm/s) and keeps its input mapping and cameras off. The game mode picks it when it exists (`-NoGASP` plays the old body).
   - On top: the bodycam on `spine_05` (chest follow pitch 1.0, yaw/roll 0.65/0.45, x0.55 at a sprint; LiveFeed's own walk layers at 0.2), the torso turned back to the aim over spine_01-05 (GASP's root offset lets the hips lag), and the existing pistol arm IK in `ULFBodyMeshComponent`. The grip socket is copied onto GASP's mesh at runtime.
   - Measured against `BWC_REFERENCE.md`: walk 1.74 steps/s, 1-5 Hz sway pitch/yaw/roll 0.85/1.12/0.56 deg RMS (real 1.5; 0.96/1.23/0.62); sprint 3.53 steps/s, 83 deg/s turn rate, 16.9 deg pitch p2p (real 3.75-4; 80-110; about 18-24). Details and what is left: `Docs/GASP_Migration_Plan.md`.
   - Running aimed (2026-12-08, Jack's items 3-5): sprint + aim is an aimed jog on the sample's run gait at 230 cm/s; the chest is kept upright and square to the gun, the jog's dropped hips are lifted (feet kept planted), and the support hand holds a fixed grip. Camera running 91 -> 120 cm (standing 127), gun steady in the frame (19-21 cm/s, was 140), support-hand slip 0.2 cm (was 3), gun back in place after a swing. Settings `ExternalTorsoUpright*`, `ExternalTorsoFaceAim*`, `ExternalHipLift`, `ExternalAimedJogSpeeds`, `ExternalSupportHandOnGun`. Details: the plan doc, `Saved/GaspRun/fix4_sheet.png`. Releasing the aim mid-run goes straight back to the full sprint (600 cm/s here, 450 on the old body). The branch has everything on main (merged up to `03ca5e3`); MH_Officer is the body here too (the same pose-copy component follows the sample's mesh, whose bones have the same names). Check run: `Saved/GaspRun/merged_sheet.png`. Hands and aim (2026-12-08, Jack: "the hands are all screwed up now", gun "a little too left"): on GASP the aimed sights were placed from the head, which sits ~5 cm left of and ~9 cm higher above the chest lens than on the old body, so the gun sat left and 9 cm low and the arms reached down with the wrists bent; and the fixed support grip was measured on the old skeleton, whose hand bones point differently. The chest-camera aim now places the sights from the lens on both bodies (`AimGunLateralCm` 0 = centred, `AimSightBelowLensCm` 3), and the support grip is turned onto the body's own hand bones (`ExternalSupportHandSkeleton`). Rear sight in the frame: GASP 5 cm left / 10 cm low -> centred / 2 cm low; old body 0.9 -> 0.2 cm low. `Saved/GaspRun/aim_hands_sheet.png`. Test `LiveFeed.Bodycam.AimGunCentred`; the MetaHuman test now checks every fingertip.
   - MetaHuman arms later: the arm layer runs in `ULFBodyMeshComponent::FinalizeBoneTransform` on whichever body mesh it is; see the plan doc.
2. **Gun mechanics: first version done (2026-12-07).** Next:
   - fix the 16Â° rifle-pose offset (hands owner)
   - measure a real rifle muzzle flash from the Syracuse PD and NJ OAG footage listed in the clips README
   - re-check exposure and saturation against `BWC_REFERENCE.md` once the motel map has street and practical lights
   - get a measured AR-15 muzzle-rise figure: our 1.5Â° is an estimate, and the coordinator's Mantis 0.15Â° is unverified
   - add gunshot audio with bodycam microphone clipping
   - add a shotgun profile (Gemini numbers are in the README)
   - add bullet impacts and decals
   - GASP note: GASP's animation Blueprint has no rifle layer. Bringing in its body means either a layered upper-body rifle pose on top of GASP locomotion, or keeping the current Manny and `ABP_TP_Rifle`. Decide with the hands owner.
3. Later: the Bluebird motel blockout, rain and wetness, audio (bodycam mic clipping and AGC), and practical lights.
