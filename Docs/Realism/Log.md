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
