# Realism loop: log

Every round: the bot plays the range and the motel, a new tester scores the captures against real bodycam footage (100 = passes as real, 50 = obviously a game), fixers work on the list, and the bot plays again. Work is on the local branch `realism-loop`.

## Scores

| Category | R0 |
|---|---|
| Lighting & exposure | 46 |
| Materials & textures | 36 |
| Geometry & set dressing | 31 |
| Characters (suspect) | 20 |
| Hands, gun & animation | 28 |
| Physics, ragdoll & ballistics | 36 |
| Camera motion | 57 |
| Lens & sensor | 64 |
| VFX | 38 |
| Audio | 8 (from code; the recording failed) |
| Overlay & performance | 76 |
| **Overall** | **34** |

## Round 0 (baseline, 2026-12-11)

- Captured at `6dbc4f8` plus the capture harness (`0fbdfa3`). Findings: `Round_0_Findings.md` (59).

## Round 1 (2026-12-12): built, captured, not scored yet

Commits `ebdeb2a` (fixes) and `f035487` (before/after shots in `shots/`). Jack paused the loop before the round 1 tester finished.

Done: exposure, grain and the burned-in overlay; lamp glow (a pass before the bloom, since UE 5.8 ignores the bloom pre-filter settings); clothed suspect who
crumples once; sleeves, trousers, boots, navy shirt, muzzle flame, reload framing; the street and sky beyond the lot, rain, room 205 and its bathroom;
range walls, floor, ceiling, clutter and impact marks; gunshots, steps and background beds (measured, not listened to).

Frame rate in the bot's run: range average 78 fps, lowest 54. Motel average 77, lowest 58, measured before its last material fixes.

### Where round 2 starts

1. Score round 1: new tester on `Saved/Playtest/Realism_R1` (previous score 34), writing `Round_1_Findings.md`. The motel's `perf.txt` was not recorded.
2. Known flaws to check first: stepped outline on the pistol slide (not the mesh: it is clean CAD; the gloves beside it are smooth); no diagonal lamp
   streak; rain streaks too thick and too few; horizontal banding on the motel's outside walls; a thin spike at the suspect's collar; his last pose on the
   range looks propped up; no wounds seen yet; the car too white in the weapon light.
3. The second suspect's head is off (`lf.SuspectSecondFace 0`): no hair, brick-red skin.
4. Not run since the changes: the automation tests (`Automation RunTests LiveFeed`).
5. Unfinished by their fixers (cut off): sound (weapon handling, cloth, breathing), motel exterior, room 205 and range lists.

Lessons: check every game log for "Failed to compile" after a material change (the script's exit code is not enough); set the "NoCollision" profile before saving a
map (`Scripts/lf_collision.py`).

## Changes by another agent (2026-12-12, 11:00 to 18:53), reviewed 18:59

Its own numbering, R2 to R9. No trace of an R7. Only R2 was filmed in the game; R4 to R9 were built and reloaded but never seen in it.

| Pass | What changed |
|---|---|
| R2 | Motel wall banding fixed (noise stretched on upright faces); finer, shorter, more numerous rain that pivots on each drop; stronger diagonal lamp streak |
| R3 | Tried to open the blocked door of room 205, twice; failed, and its changes were put back |
| R4 | Smooth highlight roll-off; small chest shift at rest; breathing sounds follow the chest |
| R5 | Room 205: new bedspread, sheet, pillows and shower curtain (151k triangles in all) |
| R6 | Room 205: new walls (7k to 42k vertices), notice and no-smoking sign |
| R8 | New wet-ground material for lot, stripes and decks, dry patches under cars; per-car paint gloss |
| R9 | Range: light diffusers, divider panels, rubber mat, steel feet and bolts (`-LFNoR9` turns the finishes off) |

Frame rate, R2 before and after: range 81 to 83 fps, motel 71 to 69.

**Room 205 can't be entered (round 1 bug, not this agent's).** The player stops at x 1589.8 against `SM_R205_Room_Walls`. `motel_room205.py` makes the
walls and trim ignore the player (`walk=1`), but that setting is lost when the map loads, like the sky dome's was; `lf_collision.hold` only covers
"no collision". The round 1 bot log shows it too (stuck at x 1580.8).

Careful: `import_room205.py`, `create_textures4k.py`, `create_motel_map.py` and friends don't know R5, R6 and R8 and would overwrite them. Their import scripts are kept
in `Scripts/handoff_r5_r9/` (the R6 mesh sources only in `Saved/R6Reviews`). Two changed instances are in git-ignored `Content/Textures4K/Motel`; originals in `Saved/R8Reviews`.

## Round 2 test (2026-12-12 evening)

Bar raised to "AAA game with true photorealism, judged close up". Environment 34, shooting 19, physics 18, **overall 24**; 296 findings in [Round_2_Findings.md](Round_2_Findings.md).

- New: the test bot reads its route from `Scripts/playtest_routes/*.txt` (format in `_format.txt`); `Scripts/route_sheets.py` makes the contact sheets. Tours: `range_env`, `motel_env`, `range_shoot`, `motel_shoot`, `range_move`, `motel_room`, `range_extra`, `motel_extra`.
- Fixed while testing: door 205 (walkable), room 205's solid walls (shots, aim, weapon light), hits through a hand, the suspect's second hand dropping early. The game logs `camera inside <part>` if a level part is solid where the player stands.
- The other agent's R2-R9 changes were filmed and measured: kept. Range 87 fps average (68 lowest), motel 73 (43 lowest, round 2 lowest was 59 before: look into it). The new bedspread's pattern reads as blisters (E2-10): redo, not undo.
- Automation tests: 67 of 67 pass (`Automation RunTests LiveFeed`).


## Round 2 fixes and first look at round 3 (2026-12-13, 03:10 to 05:00)

Three fixers on the owner's notes (textures, gun tilt, flash, bodies, wounds, blood, materials, new things in the maps). **Round 3 is not scored yet**: the weekly usage limit left no room for strict testers.

Checked on film: gun upright in both aims (the 13.5 deg cant was a setting), flash without a star, falls in 0.6 to 1.1 s lying loose, buckling on a leg hit with a hand to the wound, trouser stain and pool, hands to a belly wound, mirror, window, wallpaper and tile breaking, no rain indoors, no stone look.
Blood strands were bright, angular and pink under the weapon light: darkened (`M_Blood`) and curved (`LFBlood.cpp`).

Frame rate (fixer's runs): motel views 91 fps, range views 105 at 1080p; room 205 shootout at 720p 70.5 average, 59.6 lowest (round 2 lowest: 43).

Decisions
- **MegaLights: off.** 86.5 to 104.8 fps in the same views, but white sparkles along door and window edges. Worth another try if those can be cured.
- **Textures: 4K close up, 2K elsewhere, no 8K** (12 GB card). Wrong materials were the bigger problem.
- **Gaussian splats: parked.** They don't relight under the weapon light; perhaps later as a far backdrop.
- **Accumulation depth of field and exposure pumping: not tried yet.**

Open, worst first
1. The gun's outline is torn while it moves (TSR; FXAA cured it but made the background shimmer).
2. Bullets pass through tyres; sheet metal shows a pale chip instead of a dark hole; wood, concrete and car glass marks are weak.
3. Not seen on film: him limping while he walks (the test passes), the stain growing on his top, a dead body moving when shot.
4. The weapon light's hot spot burns out near surfaces. Cuffs are bulky near the lens. Soda lettering is jagged. Hard-edged rust patch on the stair wall. Asphalt crack repeats every 4.3 m.
5. Walking camera swing is about half of the real clips'.
6. `create_textures4k.py` doesn't know the new door and asphalt values. Run `place_extra_props.py` again after a map rebuild.
7. Boots moving a body, multiplayer and sound by ear: unchecked.

Check routes: `range_wounds`, `range_limp`, `range_stain`.

## Round 3: test and fixes (2026-12-13 to 2026-12-14)

Scores: environment 50, shooting 40, bodies and physics 35, overall 42 (round 2: 24). Findings in `Round_3_*.md`.
Aiming down sights, with its zoom, is an accepted exception (see `Loop.md`).

Fixed and seen on film
- **Guns:** hands stay on the gun, sights true at 7 and 25 m, reload stays in frame, tyres stop bullets and take a mark, posts and railings count as steel.
- **Bodies:** hand on the real wound, sinks to his knees, limps after a leg hit, lies unevenly, thicker and longer blood strands, stain grows.
- **Maps:** navy car nose, stair, diner, gas station, trees, lot patch, room 205 bed, bathroom, lamp, range end and props. New: `place_round3.py`, `place_round4.py`.
- **Weapon light:** wider spill, softer on a person (`FlashlightPersonNearFieldCm`).
- **Bot:** pictures come from the live frame, so saw-tooth edges caused by the capture are gone.

Another agent's passes (R10 to R13), compared on film
- Kept: cloth weave, range walls, stair wall, wallpaper, bathroom paint, hit sounds, flash variation, smoke (no visible difference; now on every map).
- Replaced or off: its blood drops and pool (`lf.Impact12Blood 0`), the motel's outside stucco, the west end wall.

Open
1. A falling body needs up to 2.8 s to lie still (target 1 s). Boots on a body, wall run and jump reactions not filmed.
2. Dust gain changed after the last film. Puddle hit never filmed.
3. The navy car's badge and boot handle were once drawn as crude triangles; cause not found.
4. Car seats plain; far tubes not checked for flicker; E3-18, 40, 41, 42 skipped.
5. After a map rebuild run `place_round3.py`, then `place_round4.py`.

## Round 4 test (2026-12-15, stricter testers)

Scores: environment 51, shooting 38, bodies and physics 32, **overall 40** (round 3: 42). Severity 5: 3 findings, severity 4: 28. Findings in `Round_4_*.md`.
Round 4 fixes take only the severity 4 and 5 findings, because the weekly usage is nearly spent.
