# Hyperrealism pass: the range in bodycam view (plan, 2026-12-08)

## Where it stands

- **Rendering:** Lumen GI and reflections with hardware ray tracing, virtual shadow maps, and TSR at full resolution.
- **Camera pipeline:** the bodycam look is already built (sensor noise, compression smear, chromatic aberration, vignette, near-field blur, exposure metering).
- **Biggest gap:** the range's surfaces are procedural and textureless (`M_RangeSurface`: world-space noise plus block seams). Walls, floor, baffles, benches and targets all read as smooth CG. In bodycam footage, surface texture is what makes a frame read as "real".

## Ranked by visual impact (bodycam view, range scene)

| # | Change | Why it matters | Needed from Jack | Cost on the RTX 4080 laptop |
|---|---|---|---|---|
| 1 | **Scanned surfaces** (Fab / Quixel Megascans): painted cinder block, sealed concrete floor with scuffs and rubber marks, rubber baffles, plywood, steel. Nanite meshes for the trims and debris. | Every pixel of the frame is surface. Real albedo, roughness and normal variation is the single biggest jump. | Add about 8–12 free Megascans surfaces and a few 3D assets (brass, debris, cardboard) to his Fab library. Then "Add to project" in Unreal, or tell me the names and I'll wire them in. | Low. Virtual textures and Nanite; about 1–2 GB disk. |
| 2 | **Real-world lighting** for an indoor range: fluorescent and LED fixtures with IES profiles, correct lumens, light falloff, and slight flicker on one tube; Lumen final-gather quality up; emissive fixture panels. | Lighting decides whether materials look real. Ranges are harsh overhead light with dark lanes. | Nothing. Optionally a photo of a real range he knows. | Medium. Lumen quality 2 costs about 1–2 ms. |
| 3 | **Gear and uniform materials:** gloves (in progress), a real fabric weave and normal for the sleeves, a duty belt, watch and cuff detail in view. Gun: wear on edges, fingerprints and dust on the slide, a roughness map. | Hands and gun are in every aimed frame, closest to the lens. | Optional: a Fab glove or tactical gear mesh he likes. | Low. |
| 4 | **Sensor and compression realism, tuned against real footage:** rolling shutter on fast turns, H.264 macroblocking in motion, highlight bloom and smear on fixtures, auto-exposure hunting. | Real BWC footage is defined by its artifacts. Ours are generic until they're matched clip by clip. | The NJ shot timestamps and clips he already has (from Gemini), for side-by-side matching. | Low. Post-process only. |
| 5 | **Dirt and wear pass:** decals for scuffs, rubber marks, brass on the floor, target paper scraps, oil stains, chipped paint at the edges of the stall dividers. | Breaks up repetition; real ranges are never clean. | The same Megascans decal packs (free). | Very low. |
| 6 | **Air in the room:** low volumetric fog with smoke lingering after shots, catching the light shafts; dust motes near the lights. | Depth and atmosphere; gun smoke already exists, but has nothing to sit in. | Nothing. | Medium: about 1–1.5 ms at the fog grid we'd use. |
| 7 | **The suspect and targets:** MetaHuman suspect in real clothes (not the default garment), skin shading at range distance; target paper with print texture and hole tearing. | People are where the eye goes. | Pick an outfit from MetaHuman Creator's library, or a Fab clothing asset. | Medium. Grooms cost; already in. |
| 8 | **Lens imperfections, matched to an Axon/Motorola lens:** barrel distortion profile, a dirty-lens smudge texture, slight softness toward the corners, a purple-fringe CA profile. | Small but constant; it ties every frame together. | Nothing. | Very low. |

Suggested order: 1 → 2 → 3 (gloves first, then the rest) → 5 → 4 → 6 → 8 → 7. Steps 1 and 2 together are most of the visible gain.

## How we'll check it

For each step:
- Capture fixed shots: the booth aim view, a downrange wide shot, a close wall at 0.5 m with the light, and a run-and-turn.
- Compare them side by side against real range bodycam stills.
- Keep the frame time under 16.7 ms at 1080p on the 4080 laptop: 60 fps game, 30 fps bodycam look.
