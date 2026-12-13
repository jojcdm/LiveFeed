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

