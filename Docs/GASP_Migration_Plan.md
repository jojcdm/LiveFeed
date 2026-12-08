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

## Decisions needed before steps 3 to 5

- **Who owns the player character.** HANDOFF notes another agent on the body and hands, and Jack's MetaHuman-arms step works on the same character.
- **Where the arms come from.** Either from GASP's mesh with a pistol layer, or LiveFeed's arms as now.
