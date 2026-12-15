# Realism loop: how a round works

Each round: the bot plays both levels (`Scripts/realism_round.ps1`), a fresh tester compares the captures with real footage and writes `Round_<N>_Findings.md`, a set of fixers each take one area, then everything is rebuilt and played again. Scores, fixes and commits per round are in `Log.md`.

## When the game passes (set 2026-12-13)

Each round a fresh tester, harsher than the last, scores the game as a photorealistic AAA title. It passes when, **two rounds in a row**:

- overall is at least 85 of 100,
- every category (environment, shooting, bodies and physics) is at least 80,
- no finding of severity 4 or 5 is open (5 = breaks the illusion at once, 4 = plain to any viewer, 3 = seen when looking, 2 = small, 1 = nitpick).

**Accepted exception (owner, 2026-12-13):** aiming down sights, with its move to the eye line and zoom, stays and has priority. It is the only thing that may differ from a real body camera. Testers judge how well it works (clear sights, shots land where they point), not that it exists.

**The bar is frozen at round 4 (owner, 2026-12-15).** Every later scoring round uses round 4's rubric exactly: the same three categories (environment, shooting, bodies and physics), the same sub-areas, the same severity scale and the same strictness as `Round_4_Environment.md`, `Round_4_Shooting.md` and `Round_4_Physics.md`. Each round still gets fresh testers. Give each one its round 4 file as the rubric, and tell it to be exactly as strict as round 4, never harsher, so that scores can be compared and rise as fixes land. The pass mark above is unchanged.

The loop stops early only if two rounds together gain under 2 points, with a list of what blocks it. Every fix is checked on film in the game, not only compiled.
Testers score what the frames show, never what was promised. Scores are reported as given.

## Rules for fixers

1. **Goal:** a viewer should take a frame, a clip or the sound for real department bodycam footage. Real footage is the authority (`References.md`, `BWC_REFERENCE.md`, `Saved/Playtest/RealismRefs/real_bwc`). Don't copy any other game's assets, maps, UI or look.
2. **Jack's decided look stays:** crisp high shutter with near-zero motion blur, no foreground depth of field, strong fisheye (K1 0.48), chromatic aberration at the edges only, cool desaturated grade, crushed blacks, grain. No lifted black level. Keep the tested values (exposure bias, aim cant 13.5 degrees with 45% in sight view, SightViewFOV 98, muzzle light level, walk 1.5 steps/s, sprint 3.75 steps/s) unless the footage proves one wrong, and then say so in your report. The overlay never imitates a real maker's name or logo.
3. **Own your files.** Edit only the files listed for your area. Where a shared file has to change (`LFBodycamSettings.h`, `LFBodycamCharacter.*`), make small local edits with a fresh read just before each one, and never reformat or revert what you didn't write.
4. **One Unreal at a time.** Always go through `Scripts/lf_tool.sh` from Git Bash (`build`, `py <script>`, `capture <name> <range|motel>`). It waits for the others. Never start, stop or kill Unreal or a build in any other way. Keep each use short, batch your changes, and expect to wait. If the build fails in a file you don't own, wait two minutes and try again.
5. **Assets are made by scripts** in `Scripts/`, so they can be rebuilt. `DA_Bodycam` stores overrides: changing a default in `LFBodycamSettings.h` does nothing if the asset already stores that property. Check the asset's value with a short Python script and set it there too.
6. **No downloads, purchases or sign-ins.** Use what's on the disk (project content, engine content, `Content/Textures4K`, `Content/Fab`, `Content/Audio`, `Content/MetaHumans`, `Content/CitySampleVehicles`) or make it procedurally. List anything that would really need a file from Jack.
7. **No git.** Don't commit, stash, switch branch, reset or push. The lead commits. Don't delete or overwrite files that git doesn't track, other than ones you made yourself.
8. **Check your own work** in a capture before you report it: open the frames, compare with round N-1 and the real footage. If a change looks worse, take it out. Name captures `wip_<area>` and delete your own older ones.
9. **Looks come first (owner, 2026-12-13):** when picture quality and speed pull apart, take the better picture as long as it stays playable: aim for 60 fps at 1280x720 on this laptop (RTX 4080 mobile) on mains power, and say what each costly change costs. Frame rates measured on battery don't count; write down which it was.
