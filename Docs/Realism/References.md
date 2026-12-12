# Realism loop: references

Benchmarks for lighting, exposure and camera behaviour only. Nothing from them ships: no assets, maps, UI or branding are copied, and no frames of real people are committed here.

## Real bodycam footage (first authority)

Kept outside the repo in `C:\Dev\BWC_Reference` (six Chicago PD releases published by COPA, and Jack's screen recordings in `batch2`). Contact sheets for the testers are in `Saved/Playtest/RealismRefs/real_bwc/` (git-ignored). Measurements are in `BWC_REFERENCE.md`.

What the frames show, scene by scene:

| Scene | What real footage does |
|---|---|
| Night street and alley (clips 02, 03, 05) | The ground is readable mid grey-brown under sodium light, not black. The sky is near black with a slight violet cast. The background is full of small light sources: street lights in a row, lit windows, parked cars, headlights. Bright lights have a round glow and a long thin diagonal streak from the dirty lens cover. |
| Hand-held light at night | A soft cool pool on the ground, brighter than its surroundings but not the only light in the frame. Near objects clip. |
| Indoors, lamps and daylight (clip 01) | Warm walls, smooth painted plaster, strong contrast against windows that blow out to white. Deep but not crushed furniture. Rooms are full of things: frames, clocks, switches, cables, clutter. |
| Indoors, fluorescent or LED (clip 04) | Neutral to slightly green grey, soft shadows, low contrast, ceiling lights clipped. |
| People | Dark uniforms keep fold detail. Skin is slightly waxy from compression. Everyone wears shoes, belts, radios. |
| Camera | Strong barrel distortion, no dark round vignette. Anything within about 30 cm is soft. H.264 blocks in motion and in dark areas. |
| Overlay | Two white lines at the top right. Ours keeps the layout, never the maker's name or logo. |

## Commercial benchmark: "Bodycam" (Reissad Studio, UE5)

- Store page and press stills: https://store.steampowered.com/app/2406770/Bodycam/
- Developer articles: https://80.lv/articles/developing-a-game-with-realistic-graphics-in-unreal-engine/ and https://80.lv/articles/an-update-on-bodycam-a-hyperrealistic-ue5-powered-shooter-game/

What makes its stills read as photographs, in terms of lighting only:

- One strong motivated light source per frame (a window, a row of tubes), with real bounce filling the rest. Windows clip to white and bleed.
- Dense clutter and layered dirt. No large plain surface.
- Hands and weapon in near-silhouette with soft speculars, never evenly lit.
- It uses a heavy round vignette, strong colour fringing and edge blur. **We don't follow that**: real bodycam frames don't show it and Jack's look target is crisp.

## Stills in the project

`ArtRef/bodycam`, `ArtRef/environments` (Jack's art direction for the Bluebird) and `Incoming/Reference/Night` (phone and DSLR photos of motels and a wet lot).
