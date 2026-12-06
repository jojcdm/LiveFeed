# Bluebird Motor Inn — Art Direction, Asset Manifest & UE5 Camera Handoff

Drop this document into **Claude Code** (for Unreal Engine 5 camera, post-process, and audio implementation) or a new **Gemini / Google AI Studio** chat (to continue generating or re-rendering 4K assets with full continuity).

## 1. Project & World Lock

* **Project:** Bodycam-perspective tactical shooter in **Unreal Engine 5**.

* **Setting:** *Bluebird Motor Inn* — a run-down, L-shaped, two-floor roadside motor inn in the rural American Southwest, \~2:00 AM, light rain.

* **Visual Direction:** Indistinguishable from raw real-world photography / police body-worn camera footage. Practical lighting only (flickering green-yellow fluorescents, sodium-vapor lamps, half-dead neon sign, CRT static, weapon-mounted flashlight). Muted, slightly desaturated palette. Not stylized, not CGI-looking, not a polished video game screenshot.

* **3D Pipeline:** Gemini outputs are used as 2D visual targets, MetaHuman/weapon reference sheets, and flat Unreal textures/decals. High-detail 3D meshes and close-up PBR surfaces (with normal/roughness maps) come from **Megascans** and **MetaHuman** inside Unreal.

* **Asset Hygiene:** Save all keepers into a shared `ArtRef/` folder and tag them as AI-generated in the asset tracker.

* **HUD Overlay Rule:** Use the generated HUD image for layout reference only—rebuild the final overlay in Unreal UMG as live text so the clock ticks in real time.

## 2. Master Prompt Blocks (Use Verbatim)

### Style Block

*Append to the end of every **Environment Concept Art** and **Bodycam Frame** prompt. Omit from Reference Sheets, Decals, Signs, Seamless Textures, and HUD Overlays.*

```
STYLE: indistinguishable from a real photograph. Photorealistic, 4K, extremely high detail: visible surface wear, grime, scuffs, peeling paint, water stains, dust, fingerprints, frayed fabric, cracked plastic. Physically accurate lighting from practical sources only (sodium-vapor street lamps, flickering fluorescent tubes, neon signage, TV glow, flashlight), deep realistic shadows, wet asphalt reflections. Setting: a run-down two-floor roadside motor inn in the rural American Southwest, around 2 AM, light rain. Muted, slightly desaturated colors with sickly green-yellow fluorescent casts. No people unless asked. No text, logos or brand names except where the prompt asks. Not stylized, not CGI-looking, not a video game screenshot.

```

### Camera Block

*Prepend to every **Bodycam Frame Target** prompt (always paired with an environment reference image and the Style Block at the end).*

```
CAMERA: a single still frame from a chest-mounted police body-worn camera. Very wide 120-degree lens with strong barrel distortion bending straight lines near the edges, heavy vignette, slight chromatic aberration fringes at the corners, small-sensor digital noise in the shadows, blown-out highlights around every light source, crushed blacks, mild motion blur and rolling-shutter skew from movement, over-sharpened edges, slight video compression artifacts. Camera height is mid-chest, angled slightly upward. In the top-right corner, a small burned-in white monospace overlay with a thin black outline reads: "LF-CAM 04  2026-12-05  02:14:37  UNIT 4417".

```

### Sheet Block

*Prepend to every **Character** and **Weapon Reference Sheet** prompt. Do NOT add the Style Block.*

```
SHEET: a professional 3D-modeling reference sheet. Photorealistic, 4K, extremely detailed materials (fabric weave, stitching, worn edges, scratches on metal, scuffed boots). Even, shadowless studio lighting on a flat neutral mid-gray background. Orthographic views, same scale, evenly spaced, left to right: front, left side, back, three-quarter. Full body visible from head to feet, A-pose, arms 30 degrees from the body, neutral expression. No text, no logos, no real agency names or patches, no background objects.

```

## 3. Completed Asset Manifest & Key Decisions

All images generated in the initial Gemini chat were produced at chat preview resolution (`1376×768` for 16:9; `1024×1024` for 1:1). See **Section 5** for getting native 4K finals.

### A. Environment Concept Art (16:9, Style Block)

| Asset | Suggested `ArtRef/` Filename | Status & Continuity Notes | 
| ----- | ----- | ----- | 
| 1\. Exterior establishing shot | `env_01_exterior_establishing.jpg` | **Master building anchor.** L-shaped two-floor motel, 14 peeling turquoise doors, corner concrete stairwell, "BLUEBIRD MOTOR INN" / flickering "VACANCY" sign, two sedans + dark pickup, glowing ice & soda machines, dumpster. | 
| 2\. Upper walkway | `env_02_upper_walkway.jpg` | Second-floor walkway, rusted railing right, turquoise doors left, cardboard-patched broken window, plastic chair, caged lamp. | 
| 3\. Motel room interior | `env_03_motel_room.jpg` | Lived-in room: unmade floral bed, crooked nightstand lamp, static CRT TV, red neon gap in curtains, takeout clutter, overturned chair, cash/duffel on dresser, fluorescent bathroom doorway. | 
| 4\. Front office | `env_04_front_office.jpg` | Scratched laminate counter, bell & ledger, brass key board, bulletproof glass pass-through, brochures, soda vending machine, half-open back room with desk lamp. | 
| 5\. Concrete stairwell | `env_05_stairwell.jpg` | Looking up narrow exterior concrete stairs, rust-stained steps, pipe handrail, graffiti on cinder block, caged landing bulb. | 
| 6\. Back alley & service area | `env_06_back_alley.jpg` | AC units, chain-link fence with torn privacy slats, propped-open laundry room, stacked linen carts, leaking pipe puddle, push-bar exit door, sodium street lamp. | 

### B. Exterior 6-Angle Continuity Pack (16:9, Style Block, anchored to `env_01`)

| Angle | Suggested `ArtRef/` Filename | Notes | 
| ----- | ----- | ----- | 
| Angle 1: Stairwell base | `ext_angle_01_stairwell_base.jpg` | Re-rolled from foot of left concrete stairwell looking across courtyard toward ice/soda machines and right wing. | 
| Angle 2: Far-right oblique | `ext_angle_02_right_oblique.jpg` | From overflowing dumpster & pickup looking left toward stairwell and Bluebird sign. | 
| Angle 3: Elevated 2nd-floor | `ext_angle_03_elevated_overview.jpg` | High-angle overview of lot. *Note: introduces an extra foreground wing on the left—re-roll if strict L-shape geometry is needed.* | 
| Angle 4: Low-angle courtyard | `ext_angle_04_low_courtyard.jpg` | Low over cracked puddles looking past sedan/pickup toward glowing machines and ajar door. | 
| Angle 5: Reverse walkway view | `ext_angle_05_reverse_highway.jpg` | Under ground-floor overhang looking out past parked cars toward sign and desert highway. | 
| Angle 6: Straight-on right wing | `ext_angle_06_right_wing_front.jpg` | Direct elevation of right wing doors, AC units, sedan, pickup, and desert mesa behind. | 

### C. Bodycam Frame Targets & 6-Angle Continuity Sequence (16:9, Camera + Style Blocks)

* **Frame A (`bodycam_A_walkway.jpg`):** Upper exterior walkway approach, matte black carbine low-ready, flashlight beam cutting through drizzle toward open door.

* **Frame B (`bodycam_B_room_entry_v2.jpg`):** *Refined for realism* — replaced animated-looking rifle/bare hand with worn matte-black carbine and black-gloved hand, harsh flashlight blowout on far wall, dark bathroom doorway right.

* **Frame C (`bodycam_C_parking_standoff_v2.jpg`):** *Refined for realism* — raw low-light bodycam frame crouched behind wet patrol car hood, wet tactical gloves + handgun, puddle neon reflections, hooded silhouette in lit doorway.

* **6-Angle Continuity Bodycam Sequence:**

  1. `bodycam_seq_01_stairwell_ascent.jpg` — Ascending wet exterior stairs, rifle low-ready.

  2. `bodycam_seq_02_walkway_corner.jpg` — Pie-ing the inner L-corner of the upper walkway.

  3. `bodycam_seq_03_door_threshold.jpg` — Threshold check at ajar door 81 looking into the Frame B room.

  4. `bodycam_seq_04_clearing_bathroom.jpg` — Deeper inside Frame B room pivoting right into dark bathroom doorway.

  5. `bodycam_seq_05_flank_pickup.jpg` — Low flanking position beside wet dark pickup aiming toward courtyard.

  6. `bodycam_seq_06_reverse_cover_sedan.jpg` — Reverse cover behind old sedan looking toward Bluebird sign & highway.

### D. Character & Weapon Reference Sheets (16:9, Sheet Block Only)

| Asset | Suggested `ArtRef/` Filename | Status & Fixes Applied | 
| ----- | ----- | ----- | 
| Player officer | `sheet_player_officer.jpg` | Early 30s male tactical officer, dark navy rolled-sleeve shirt, black plate carrier, mid-chest bodycam, blank gray name tape/patch, thigh holster, gloves, no helmet. | 
| Suspect 1: The lookout | `sheet_suspect_01_lookout.jpg` | Wiry 20s male, faded gray hoodie (hood down), dirty white tank top, ripped black jeans, bandaged hand, digital watch, buzz cut. | 
| Suspect 2: The enforcer | `sheet_suspect_02_enforcer_v2.jpg` | **Fixed:** Black ballistic vest now consistently worn *over* the brown stained work jacket across all 4 orthographic views. | 
| Suspect 3: The shooter | `sheet_suspect_03_shooter.jpg` | Lean 30s female, black windbreaker, dark cargo pants, chest rig (2 mag pouches), fingerless gloves, rolled balaclava beanie, eyebrow scar. | 
| Weapons sheet | `sheet_weapons_v2.jpg` | **Fixed:** Clean left-side, right-side, top-down, and three-quarter views for both the 14.5" matte-black carbine (with red-dot sight on every view) and polymer pistol (slide red-dot + underbarrel light). No real brands/serials. | 

### E. Decals, Signs, Seamless Textures & HUD Overlay (No Style/Sheet Block)

| Asset | Aspect | Suggested `ArtRef/` Filename | Status & Notes | 
| ----- | ----- | ----- | ----- | 
| Motel sign face | 16:9 | `tex_motel_sign_face.jpg` | Flat orthographic faded turquoise/cream sheet metal, bluebird silhouette, "Bluebird MOTOR INN", "VACANCY", rust & bullet dings. | 
| Room number plates | 1:1 | `tex_room_numbers_v2.jpg` | **Fixed:** Strict 4×3 grid on pure flat black with exact numbers `101–106` and `201–206` (no duplicates). | 
| Wall posters & notices | 1:1 | `tex_wall_posters_grid.jpg` | 6 weathered paper items isolated on flat black (No Smoking, checkout rules, missing cat flyer, pizza menu, 1990s desert poster, exit diagram). | 
| Grime & graffiti decals | 1:1 | `tex_grime_decals_grid.jpg` | 3×3 isolated decals on pure flat white (water stain, rust drip, cigarette burns, muddy boot prints, coffee rings, scuffs, 2 abstract tags, cracked plaster). | 
| Seamless carpet | 1:1 | `tex_tile_carpet_1980s.jpg` | Stained burgundy/brown 1980s geometric motel carpet. | 
| Seamless cinder block | 1:1 | `tex_tile_turquoise_cinderblock.jpg` | Cracked, peeling turquoise-painted cinder block with rust stains. | 
| Seamless wood paneling | 1:1 | `tex_tile_wood_paneling.jpg` | Scratched, water-stained 1970s motel wood wall paneling. | 
| Seamless ceiling tiles | 1:1 | `tex_tile_ceiling_tiles.jpg` | Water-stained acoustic drop ceiling tiles with rusted grid. | 
| Seamless linoleum | 1:1 | `tex_tile_scuffed_linoleum.jpg` | Worn speckled beige motel linoleum with heel scuffs. | 
| Bodycam HUD overlay | 16:9 | `ui_bodycam_overlay_mockup.jpg` | Pure flat black layout guide: top-left red REC dot + battery icon; top-right 2-line white monospace ID & timestamp. Rebuild as live UMG text in Unreal. | 

## 4. Real Bodycam Footage Analysis & UE5 Camera/Audio Spec

Calibrated frame-by-frame from two publicly released police bodycam clips:

1. **Indoor Hotel Hallway & Room Clearing:** Daytona Beach Police Dept. (Axon Body 3, `1080p`, corridor approach, threshold clearing, room interior, audio acoustics).

2. **Outdoor Night Parking Lot & Foot Pursuit:** Bakersfield Police Dept. (`1080p`, nighttime low-light exposure, dirty-lens streak flare, full sprint bounce, flashlight hotspot, live gunshot audio clipping).

### Key Real-World Takeaways for UE5

* **Dirty-lens diagonal streak flare is the #1 nighttime realism cue:** Skin oil/grime on real BWC glass turns bright night point lights into \~45° diagonal streaks plus milky veiling glare that lifts shadow blacks.

* **Chest-mount arm/weapon occlusion:** Because the camera sits on the sternum (\~1.32 m), raised arms, hands, and reloads cross the *upper and middle thirds* of the frame—not tucked cleanly into the bottom corner like a standard FPS.

* **Slow night shutter (\~1/30 s):** Fast turns and sprints at night smear distant lights into curved J-shaped light trails.

* **Real MEMS gunshot audio:** Bodycam mics clip gunshots flat into dry, thin mid-range "pop/crack" snaps (\~800 Hz–4 kHz, almost zero sub-bass boom), immediately followed by \~0.3–0.5 s of AGC gain ducking.

* **Optional future calibration:** The only two Bluebird-specific edge cases not covered in these two clips are (1) night raindrops sitting directly on the tiny fixed-focus lens and (2) pitch-black room clearing lit *solely* by a rifle-mounted flashlight.

### Combined Unreal Engine 5 Settings Table (Paste into Claude Code)

| Effect | Observed value (Clips 1 & 2) | Suggested Unreal setting | 
| ----- | ----- | ----- | 
| Horizontal FOV | \~122°–130° (16:9 crop of 143°–160° diag) | `CameraComponent.FieldOfView = 124.0` | 
| Barrel distortion | Strong outer-20% arch on doorframes, walls & canopies | Post-Process Material: Brown-Conrady `k1 = -0.25`, UV scale `1.09` | 
| Night lens streak & glare | \~45° diagonal oil-smear streaks + milky veiling glare on bright lights | `BloomMethod = Convolution` using custom **diagonal-streak dirty-lens kernel** (`BloomIntensity = 1.1`, `BloomThreshold = 0.75`) + `LensFlareIntensity = 0.3` | 
| Vignette & CA | Mild-moderate corner falloff (\~0.40); subtle purple/cyan edge fringes | `VignetteIntensity = 0.40`, `SceneFringeIntensity = 0.75`, `ChromaticAberrationStartOffset = 0.35` | 
| Chest mount & occlusion | \~1.32 m height, +6° pitch; arms/weapons cross upper/mid frame | Attach camera to torso/sternum socket (`Z = 132 cm`, `Pitch = +6°`); attach flashlight to weapon/hand, not camera center | 
| Walk / sprint / lean motion | Walk: 1.9 Hz, ±2.5° roll; Sprint: 3.0 Hz, ±16° roll, ±8° pitch; Lean: ±15° roll; 0.25 s settle | Velocity-driven procedural `CameraShake` (blend `1.9 Hz` walk to `3.0 Hz` sprint) + `SpringArm.CameraRotationLagSpeed = 13.0` | 
| Auto-exposure | \~0.5 s bright-adapt / \~1.0 s dark-adapt; hard flat white highlight clip | `AutoExposureMethod = Histogram`, `SpeedUp = 1.7`, `SpeedDown = 0.9`, `MinEV100 = -2.5`, `MaxEV100 = 8.5` | 
| Night shutter smear | Slow \~1/30 s night feel; curved light trails on sprinting & fast turns | `MotionBlurAmount = 0.65` (night/dark) / `0.40` (lit interior), `MotionBlurMax = 6.0` | 
| Night softness & dark NR | Soft past \~5 m; blotchy CMOS noise + H.264 shadow mush on asphalt | `r.ScreenPercentage = 85`, `FilmGrainIntensity = 0.40` (luminance-masked to shadows), `FilmToe = 0.68`, PP `UnsharpMask` (`0.25`) | 
| Mixed-light white balance | Fluorescent yellow-green, LED cool-white, sodium amber; muted sat | `ColorSaturation = (0.88, 0.88, 0.88)`; distinct practical temps (`3800 K` + green tint fluorescents, `2400 K` sodium, `5800 K` flashlight) | 
| Overlay layout | Top-right, 2 lines, white monospace + 1–2 px black outline, \~2.8% height | UMG Canvas Top-Right (`Margin 3.5%`), monospace `~30 pt` @1080p (`~60 pt` @4K) with `1.5 px` black outline | 
| Audio & gunshot clipping | Thin MEMS EQ, flat dry gunshot "pops" + 0.35 s AGC duck, belt/panting/radio foley | Master Submix: `HighPass = 130 Hz`, `LowPass = 8.0 kHz`, Hard Limiter (`Threshold = -8 dB`, `Ratio = 25:1`, `Release = 350 ms`) + soft-clip saturation on gunshots; Audio Volumes (`RT60 = 0.25 s` rooms, `0.50 s` walkways, `0.10 s` + slapback lot); chest-attached breathing/gear/radio layer | 

## 5. How to Get Native 4K Images

The Gemini chat interface outputs preview-sized images (`1376×768` for 16:9, `1024×1024` for 1:1) with a visible watermark. To get **true 4K** finals for Unreal:

1. **Native 4K generation (no watermark — recommended for final textures & key art):**

   * Open **Google AI Studio** (`https://aistudio.google.com`).

   * Select **Nano Banana Pro** (or the newest Gemini image generation model).

   * In the right-hand settings panel, set **Resolution** to **4K** and **Aspect Ratio** to **16:9** (concepts/sheets/sign/HUD) or **1:1** (decals/grids/seamless textures).

   * Upload your favorite keeper image from this chat as a visual reference, then paste the matching prompt + block from Section 2 so it regenerates at native 4K while preserving the exact layout and continuity.

2. **Exact-pixel 4K upscaling (keeps your current keepers 100% identical):**

   * Download the keeper `.jpg` files from this chat and run a 3×–4× upscale in a local/desktop AI upscaler such as **Upscayl** (free, open-source, uses Real-ESRGAN), **Topaz Photo AI**, or **Magnific**.

   * Resize/crop to `3840×2160` (16:9) or `4096×4096` (1:1). This works especially well for the seamless surface textures, room number plates, grime decals, and character/weapon sheets where you don't want any layout drift.

   * For decals/plates/posters on flat black or white backgrounds, remove the background to true alpha transparency in **Photopea** (free web editor) or **GIMP** and export as `.png` before importing into Unreal.