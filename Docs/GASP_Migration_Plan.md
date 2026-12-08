# Game Animation Sample (GASP) â†’ LiveFeed: migration plan

Checked 2026-12-08. GASP is at `C:\Dev\GASP` and is built for **UE 5.8**, the same engine version as LiveFeed.

## What the full-body character needs

Starting point: `/Game/Blueprints/SandboxCharacter_CMC` (the CharacterMovementComponent version, not the Mover one).

| | Packages | Size |
|---|---|---|
| Hard references only (what it needs to load and run) | 2,030 | 2.05 GB |
| Plus soft references (alternative skins: Echo, Paragon, MetaHuman Kellan, UE4/UE5 mannequins) | 2,861 | 4.70 GB |

Hard references by folder:

| Folder | Packages |
|---|---|
| `Characters/UEFN_Mannequin` (the motion-matching animations and their databases) | 1,591 (1.97 GB) |
| `Audio/Foley` | 272 |
| `Blueprints/Data` | 42 |
| `Blueprints/Cameras` | 22 |
| `Levels/LevelPrototyping` | 21 |
| Other `Blueprints/` (anim BP, traversal, smart objects, movement modes, notifies) | about 60 |

- **No path collides with LiveFeed's own content.** GASP uses `Characters/UE5_Mannequins` and `Characters/UEFN_Mannequin`; LiveFeed has `Characters/Mannequins`.
- The lists are in `Saved/gasp/deps_hard.json` and `Saved/gasp/deps.json`. The scripts that made them are `Saved/gasp/deps_hard.py` and `deps.py`, run against `GASP.uproject`.

### Plugins it pulls in

Found from the script references of the hard-reference set:

- PoseSearch (motion matching) and BlendStack
- Chooser and ProxyTable
- MotionWarping
- AnimationWarping
- AnimationLocomotionLibrary
- Mover and NetworkPrediction. The shared Blueprints reference Mover classes even when you use the CMC character.
- GameplayCameras
- SmartObjects, GameplayInteractions and StateTree
- CurveExpression
- DrawDebugLibrary
- MovieSceneAnimMixer
- ControlRig and PBIK (foot placement)
- ACL (animation compression)

### Config it needs

- About 25 `DDCvar.*` data-driven console variables, in `[/Script/Engine.DataDrivenConsoleVariableSettings]`. Examples:
  - `DDCvar.LocomotionSetupCMC`
  - `DDCvar.FootPlacementMode`
  - `DDCVar.NewGameplayCameraSystem.Enable`
- GASP's gameplay tags (`DefaultGameplayTags.ini`).
- GASP's collision channels (Traversable and others) from `DefaultEngine.ini`.
- Its input mapping (`IMC_Sandbox`).

## Plan

Steps 1 and 2 are mechanical and reversible. Steps 3 to 5 change the player character.

1. **Bring it in on a `gasp` branch.**
   - Enable the plugins.
   - Merge the DDCvars, tags and collision channels.
   - Copy the 2,030 hard-reference packages from `C:\Dev\GASP\Content` using a script (`python Scripts/migrate_gasp.py in`; `out` stashes it again).
   - Keep the copied content **out of git**, the same way `Content/Fab` and `Content/Megascans` are. It is Epic sample content and 2 GB of LFS, and anyone can re-copy it with the script.
2. **Verify.**
   - A commandlet loads `SandboxCharacter_CMC` and its anim BP with no missing classes.
   - A test spawns it in a bare world and walks it, checking that the pose-search database picks poses.
3. **Officer on GASP locomotion.**
   - Duplicate the character Blueprint as `BP_LFOfficer_GASP` and reparent it onto `ALFBodycamCharacter`.
   - Add a C++ switch, `bExternalLocomotion`. When it is on, LiveFeed does not override the gait speeds, acceleration or the legs of its own body mesh.
   - The bodycam attaches to the chest bone (`spine_05`), and the procedural camera layers drop to about 0.2 (a light layer only).
   - GASP's own camera and camera rig are turned off, and the head is hidden.
4. **Upper body.**
   - GASP's anim BP has no pistol layer. The current pistol hold (arm IK posed in C++ on LiveFeed's body mesh) has to sit on top of GASP's lower body.
   - That means either a layered blend per bone from `spine_03` up in the anim graph, or keeping LiveFeed's arms mesh as it is today and using GASP only for the legs and torso.
   - Anim-graph edits are editor work.
5. **Tune.**
   - Gait speeds come from the motion-matching data, so re-measure the chest camera against `BWC_REFERENCE.md`: walk 1.5 steps/s, sprint 3.75 steps/s, and the swing.

## Status on the `gasp` branch (2026-12-08)

Jack approved steps 1-4 on a branch, with LiveFeed owning the player character. Main stays as it was until Jack has played it.

### Switching

| | |
|---|---|
| To the branch | Close Unreal, run `C:\Dev\LiveFeed_TryGASP.bat` |
| Back to main | Close Unreal, run `C:\Dev\LiveFeed_BackToMain.bat` |

Both refuse to run with Unreal open or with uncommitted changes. TryGASP checks out `gasp`, copies the sample content in (2 GB, from `C:\Dev\GASP` the first time, then from the stash `C:\Dev\LiveFeed_GASPContent`), builds, and makes `BP_LFOfficer_GASP`. BackToMain moves the content and the made Blueprint to the stash, checks out `main` and builds.

### What was done

1. **Steps 1-2** (`ab6e357`): 25 plugins, GASP's DDCvars and gameplay tags, its trace channels in slots 1-3 (LiveFeed's unused template `Projectile` channel moved to slot 4), the copy script. `SandboxCharacter_CMC` and its anim BP load with no missing classes.
2. **Step 3, officer on GASP locomotion.** `Scripts/create_gasp_officer.py` duplicates the sample character as `/Game/LiveFeed/GASP/BP_LFOfficer_GASP` and reparents it onto `ALFBodycamCharacter` with `bExternalLocomotion` on. The reparent keeps the sample's mesh (`SKM_UEFN_Mannequin`) and anim graph; its mesh component becomes `ULFBodyMeshComponent`.
   - `ALFBodycamCharacter::SyncExternalLocomotion` (every tick): fills the Blueprint's `CharacterInputState` (walk unless sprinting, always strafe so the body faces the aim, crouch, no aim) by the fields' authored names; on first use sets its `WalkSpeeds`/`SprintSpeeds`/`CrouchSpeeds` from `DA_Bodycam` (`ExternalWalkSpeeds` and so on) and lowers the movement component's `MinAnalogWalkSpeed` (150, which floored the walk); removes the sample's `IMC_Sandbox` mapping; deactivates its spring-arm cameras and GameplayCamera component (`DDCVar.NewGameplayCameraSystem.Enable` is also off on the branch).
   - LiveFeed leaves the mesh, anim class and gait speeds alone (`BeginPlay`, `UpdateMovementSpeed`, `SetupPistol`).
   - The game mode spawns `BP_LFOfficer_GASP` when it exists; `-NoGASP` on the command line plays the old body.
   - Bodycam: the chest-bone mount uses `ExternalChestBone` (`spine_05`) and `ExternalCalibrationPose` (`M_Neutral_Stand_Idle_Loop`). The animation now moves the chest, so LiveFeed's own walk layers (recorded twist, stride rock, sprint swing, standing sway) are scaled by `ExternalLayerScale` 0.2 and the crouch offset is the animation's.
3. **Step 4, arms on top.** The pistol arm IK, fingers and grip stay in `ULFBodyMeshComponent::FinalizeBoneTransform`, on top of the sample's pose (no pistol pose in its anim BP). Added `FaceTorsoToAim`: GASP's root-bone offset lets the body lag a turn and then turn in place; the lag is undone in equal parts over spine_01-05, so the hips stay planted and the torso, arms and chest camera face the aim. The grip socket (`HandGrip_R`) is copied from LiveFeed's body mesh onto the sample's mesh at runtime (UE Python cannot add sockets; same bone conventions).

### Measured against `BWC_REFERENCE.md` (1280x720, fixed 60 fps, 6 s walk and 6 s sprint on the range)

| | Real footage | Main (procedural) | gasp branch, sample defaults | gasp branch, tuned |
|---|---|---|---|---|
| Walk speed | | 115 cm/s | 200 cm/s | 125 cm/s |
| Walk cadence | 1.5 steps/s (1.25-1.75) | 1.55 | 2.11 | 1.74 |
| Walk sway, 1-5 Hz RMS pitch / yaw / roll | 0.96 / 1.23 / 0.62 deg | | 1.01 / 2.68 / 1.44 | 0.85 / 1.12 / 0.56 |
| Sprint speed | | 450 cm/s | 700 cm/s | 600 cm/s |
| Sprint cadence | 3.75-4.0 steps/s | 3.64 | 4.03 | 3.53 |
| Sprint camera turn rate RMS | 80-110 deg/s | 95 | 263 | 83 |
| Sprint pitch swing | about 18-24 deg p2p | 14.3 | 33 | 16.9 |

Tuning: `ExternalChestYawFollow` 0.65, `ExternalChestRollFollow` 0.45, `ExternalSprintChestFollow` 0.55 (pitch keeps `ChestRotationFollow` 1.0). The sample's walk clips keep their own cadence (1.74 steps/s at 125 and at 150 cm/s), so slower walking does not lower it further.

### Running with the pistol aimed (2026-12-08)

Jack's notes: the arms moved everywhere when running aimed, the gun did not come back to the right place after swinging the aim, and the camera was too low when running. Measured in a scripted run (aim, sprint forward, swing the aim 45 deg each way, straighten, stop; `Saved/GaspRun/`, sheet `fix4_sheet.png`):

| | Old body (main) | gasp before | gasp now |
|---|---|---|---|
| Speed, sprint held with the gun aimed | 230 cm/s | 470-600 (the sample's sprint) | 230 |
| Chest camera height, standing / running | 131 / 129 cm | 128 / 91 | 127 / 120 |
| Camera pitch while running | | -15 to -51 deg | about -3 |
| Camera turned off the aim while running | | | 13.6 -> 0 deg |
| Gun grip in the camera frame, standing -> running (fwd, right, up cm) | (36, 2, -11) -> (32, 2, -14) | (36, -4, -21) -> (23, 11, -5) | (36, -5, -19) -> (32, -5, -17) |
| Gun grip motion in the frame while running | 42 cm/s | 140 | 19-21 |
| Support hand slip on the gun (sd) | 0.2-0.4 cm | 2.4-3.8 | 0.1-0.3 |
| Gun back in place after the swing | | | within 1 cm, 0.5 deg |

What changed:
- **Aimed jog.** Sprint with the gun aimed asks the sample for its run gait, not its sprint, at `ExternalAimedJogSpeeds` (230, 210, 190 cm/s; set as the Blueprint's `RunSpeeds`).
- **Chest upright** (`FaceTorsoToAim`): the chest's tilt beyond the calibration idle's (the sprint pitched it 25-51 deg forward) is taken out over spine_01-05: `ExternalTorsoUpright` 0.65, `ExternalTorsoUprightAimed` 0.95.
- **Chest square to the gun:** the run cycle turns the shoulders about 20 deg off the direction of travel, which turned the chest camera 13.6 deg away from where the gun points (the gun sat 11 cm right in the frame and swung 5-7 cm with the stride). That turn is taken out too: `ExternalTorsoFaceAim` 0.6, `ExternalTorsoFaceAimAimed` 1.0.
- **Hips lifted** (`LiftHips`): the sample's run, slowed to a jog, carries the hips 15 cm under standing height. `ExternalHipLift` 0.7 of that is taken back (pelvis 74 -> 84 cm, standing 89), the legs re-solved so the feet stay where the animation put them, never past the legs' reach. A real aimed jog does bend the knees, so the camera is still 7 cm under standing.
- **Support hand fixed on the gun:** the sample's arms swing with the stride and the support hand copied that swing. On this body it now holds the pistol idle's grip (`ExternalSupportHandOnGun`, measured from `ABP_TP_Pistol`, where it is constant).

Test: `LiveFeed.Bodycam.GASP.AimedJog` (gait wishes and speeds; then the sample's `M_Neutral_Run_Loop_F` through LiveFeed's layers against the same frames with them off: chest turn over the cycle 44.5 -> 0 deg, tilt 25.2 -> 1.3 deg, hips raised, feet unmoved, one support grip).

### Known gaps

- The UEFN mannequin's legs keep its tan material; `UniformMaterial` only colours the upper-body sections. A uniform for this mesh (or the MetaHuman body) is needed.
- Sprint cadence 3.53 is just under the real 3.75-4; 650 cm/s would raise it, at a faster sprint.
- A view snap of 150 deg or more in one frame (only scripts do this) leaves the body turned for a frame, and the lens is inside the torso for that frame.
- Rifle: on the branch the rifle has no animated grip (its anim BP would replace the sample's graph). The pistol is the default weapon.
- Traversal (vaulting) and the sample's foley sounds are untested; jumping uses LiveFeed's input.

### MetaHuman arms (MH_Officer) later

The arm layer is not tied to the sample's mesh: it runs in `ULFBodyMeshComponent::FinalizeBoneTransform` on whatever skeletal mesh that component carries, and needs only the UE5 bone names (`upperarm_*`, `lowerarm_*`, `hand_*`, `clavicle_*`, `spine_01-05`, fingers) and the `HandGrip_R` socket on `hand_r` (copied at runtime if missing). To swap in MetaHuman arms:

1. Give the character a visible MetaHuman body as the mesh (or a second `ULFBodyMeshComponent` that follows the sample's mesh with a retarget-pose-from-mesh anim BP, keeping the sample's mesh hidden but ticking).
2. Keep `bExternalLocomotion` on; the arm IK, `FaceTorsoToAim` and the chest camera then run on the MetaHuman skeleton, whose body bones use the same names.
3. Re-measure `PistolNeutralChest`/`ExternalCalibrationPose` for the new chest if the lens height changes.

## Decisions needed before steps 3 to 5

- **Who owns the player character.** HANDOFF notes another agent on the body and hands, and Jack's MetaHuman-arms step works on the same character.
- **Where the arms come from.** Either from GASP's mesh with a pistol layer, or LiveFeed's arms as now.
