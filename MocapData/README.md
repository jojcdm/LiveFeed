# Motion capture data

## Source

`CMU/*.bvh` come from the **CMU Graphics Lab Motion Capture Database**
(http://mocap.cs.cmu.edu), in the BVH conversion by Bruce Hahne (cgspeed,
"cmuconvert-daz" release). The data was created with funding from
NSF EIA-0196217.

> The data used in this project was obtained from mocap.cs.cmu.edu.

## Terms (summary of the CMU database's stated use policy)

- Free to use for any purpose, including commercially sold products
  (games, films, etc.), with or without modification.
- You may **not** resell or redistribute the motion data itself as a
  product, in original or converted form.
- Acknowledge the CMU Graphics Lab in credits; the line above is the
  wording they ask for.

Treat these files as data only. Nothing from the download is executed.

## Clips used

| Gait | Clips |
|---|---|
| walk | 07_01–03, 07_06, 07_07, 08_01–03, 16_15, 16_16, 16_21, 16_22, 16_31, 16_32 |
| slow walk | 07_04 |
| brisk walk | 07_12 |
| run / jog | 09_01–06, 16_35, 16_36 |
| creeping walk | 77_29, 77_30, 77_32 |

## How it is used

`Scripts/extract_cmu_chest_strides.py` (plain Python 3 + numpy) does the following:

1. Runs forward kinematics for the upper thorax (`Spine1`) and a chest-mount
   point 14 cm below and 11 cm in front of it.
2. Finds heel strikes.
3. Cuts the motion into strides. A stride runs from a left strike to the next
   left strike.
4. Writes each stride's motion relative to the smoothed walking path. Each
   stride has 48 samples of up/right/forward (cm) and pitch/yaw/roll (deg).

The output is `Content/LiveFeed/Data/ChestStrides.json` (79 strides).
`ULFBodycamRigComponent` plays a random real stride for the current gait and
speed, locked to the game's footfalls. Re-run the script after changing the
clips.
