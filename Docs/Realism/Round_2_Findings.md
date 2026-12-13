# Round 2: everything the strict testers found (2026-12-12)

The bar this time: a AAA game with true photorealism, judged close up. 100 = cannot be told from real footage, 80 = top AAA release, 50 = decent indie game.
Three testers who built none of it: [environment](Round_2_Environment.md), [shooting](Round_2_Shooting.md), [physics](Round_2_Physics.md). Where, why and how to fix is in those files, under the same ID.

| Area | Score | Findings |
|---|---|---|
| Environment | 34 | 122 |
| Shooting | 19 | 89 |
| Physics | 18 | 85 |
| **Overall (plain average)** | **24** | **296** |

Round 0 scored 34 against a softer bar and without close-ups, so the two numbers cannot be compared. Round 1 was never scored.
Severity: 5 = instantly says "game" (37), 4 = obvious on a normal look (106), 3 = seen when near (124), 2 = seen when inspected (29).

## The causes that explain the most

1. Room 205's wall model was solid all through: gun turned into the lens, no shot landed, weapon light dimmed to nothing. **Fixed during the round.**
2. A bullet through a hand did no harm to the body behind it. **Fixed during the round.**
3. The "white" texture of porcelain, curtains, sheets and plastics is very likely a grey stone slab (`DefaultDiffuse`).
4. The living suspect does not block the officer, and nothing loose in the world can move.
5. The gun's torn outline hides sights, slide and lock-back; huge sleeves hide the rest.
6. Cars draw without their colour and probably with a distant detail level.
7. Flash is a flat star, the flash light bleaches rooms, hits leave no visible mark on cloth.

## All findings, worst first

| # | ID | Severity | What is wrong | State |
|---|---|---|---|---|
| 1 | P2-01 | 5 | The officer walks straight through a living man. Speed stays 125 cm/s all the way. | open |
| 2 | S2-01 | 5 | In room 205 the officer aims his pistol into his own lens. Muzzle, barrel and weapon light face the player for the whole room. | fixed, seen in game |
| 3 | E2-01 | 5 | Room curtains carry slab joints and cracks. They look like corrugated concrete panels. | open |
| 4 | E2-02 | 5 | Toilet, seat, sink and tub are beige stone with joint lines. The sink has cracks fanning from the drain. | open |
| 5 | S2-02 | 5 | Flash, bang, recoil and case all play, but the server throws the bullet away. Nothing in the room can be hit. | fixed, seen in game |
| 6 | P2-02 | 5 | The lens goes inside his hoodie: hollow cloth, an open waistband and plain black for 8 frames. | open |
| 7 | E2-03 | 5 | Rain streaks fall inside the closed room and the bathroom. | open |
| 8 | S2-03 | 5 | What the trace probably starts inside: the room's wall mesh has one solid box round it (comment in `Scripts/lf_collision.py`) and the profile `IgnoreOnlyPawn`, which still blocks view traces. **(guess, strong)** | fixed, seen in game |
| 9 | P2-03 | 5 | Feet never leave the floor on any hit. No step, no stagger, no shift of weight. | open |
| 10 | E2-04 | 5 | Product print is mirror-reversed. The clock's "12:00" reads "00:51". | open |
| 11 | E2-05 | 5 | All the cars are the same off-white, though the script asks for navy, red, beige and green. | open |
| 12 | S2-04 | 5 | Trunk hits behind a hand count as hand hits (see the lead). | fixed in code; he now falls after 3 hits |
| 13 | P2-04 | 5 | After the fatal hit he folds to a deep squat and balances there for about 0.7 s, dead, on both feet. | open |
| 14 | E2-06 | 5 | Car detail is broken shards: tailgate badge and handle, mirror, grille slats, door handles as black rectangles. | open |
| 15 | S2-05 | 5 | No visible result on his body after five hits: no hole in the cloth, no stain, no mist, no jump of the fabric. Only a tiny white speck near the belt. | open |
| 16 | P2-05 | 5 | He then tips over in slow motion. Shot to floor takes about 2 s. | open |
| 17 | E2-07 | 5 | The bin is a black faceted bucket with white paper "rocks" hovering over a black hole. | open |
| 18 | S2-06 | 5 | The flame is a flat cream paper star with 5 to 9 hard points, like a comic-book "bang". | open |
| 19 | E2-08 | 5 | The spent-brass bucket is full of flat shards lying on a smooth brown dome. | open |
| 20 | P2-06 | 5 | Three rounds into the dead body: no jolt, no cloth movement, nothing. | open |
| 21 | E2-09 | 5 | The soda machine's whole front print is upside down. | open |
| 22 | S2-07 | 5 | The gun has a torn, blocky outline that crawls from frame to frame. The hands beside it are smooth. | open |
| 23 | P2-07 | 5 | Walking into the body throws the lower leg up to the officer's thigh. It ends standing upright beside his knee. | open |
| 24 | E2-10 | 5 | The quilt is covered in lens-shaped blisters that ignore the flower print. Reads as embossed rubber. | open |
| 25 | S2-08 | 5 | No magazine is ever visible. None drops, none comes up in the hand, none goes in. | open |
| 26 | E2-11 | 5 | The desert reads as snow. It is brighter than the sky above it (grey 41 against 31) and ends in a ruler-straight edge. | open |
| 27 | P2-08 | 5 | The officer's speed does not change at all while wading through a body. | open |
| 28 | S2-09 | 5 | Two huge swollen sleeves fill the lower half of the picture and hide the grip. They look like inflated rubber. | open |
| 29 | E2-12 | 5 | Far buildings are plain boxes with flat white window rectangles. | open |
| 30 | P2-09 | 5 | A standing jump of 127 cm with 1.02 s in the air. | open |
| 31 | S2-10 | 5 | At the block column the gun is out of sight, the flash comes from the bottom edge, the picture nearly whites out, and all 3 rounds are refused. | aim fixed, film again |
| 32 | P2-10 | 5 | Not one loose prop in the world moves. Bottles, litter, chair, boxes, bin and phone are fixed. | open |
| 33 | S2-11 | 5 | Two rounds at the booth divider: full flash, no hole, no dust. Refused at 76 and 78 deg. | aim fixed, film again |
| 34 | P2-11 | 5 | Door 205 stands open while the officer is still outside. It opens on distance, with no hand and no push. | open |
| 35 | S2-12 | 5 | Five shots go off in the same small room and he does not blink, duck, turn or raise his hands. | open |
| 36 | P2-12 | 5 | Stairs taken at full walking speed: 16.7 cm up every 5 to 6 frames. That is about 5.4 steps a second. | open |
| 37 | S2-13 | 5 | Indoors the flash turns the picture into a blank white sheet. Wall pattern, sleeves and gun vanish. | open |
| 38 | E2-13 | 4 | Almost no visible rain outside: a few long scratches near lamps, none in the weapon beam. | open |
| 39 | E2-14 | 4 | Street and lot lamp heads float. The pole narrows to a point and no arm is visible, even in a brightened crop. | open |
| 40 | E2-15 | 4 | Nothing ever clips. Tubes, lamps and the beam centre stop at 245-250. | open |
| 41 | E2-16 | 4 | The shower curtain shows the slab grid and looks like stone cloth. | open |
| 42 | E2-17 | 4 | Pillows and sheet show joints and grit. The sheet looks like sand dunes. | open |
| 43 | E2-18 | 4 | The floor towel is a flat square with rope-like tubes on it, some with saw-tooth edges. | open |
| 44 | P2-13 | 4 | His head snaps from hanging down to up and sideways in 3 frames, about 60 to 90 degrees. | open |
| 45 | S2-14 | 4 | The two tile shots never fired: no shot in the log, no flash, no sign of an empty gun. | open |
| 46 | E2-19 | 4 | The room's heater unit is a stone block with joints and speckle. | open |
| 47 | P2-14 | 4 | The lot man dies sitting folded up and stays that way. | open |
| 48 | E2-20 | 4 | Painted wall, ceiling and door in the bathroom are large cracked slabs. | open |
| 49 | S2-15 | 4 | Many shots blink twice. Two frames after the flash the whole picture, sky included, turns brighter for one frame. | open |
| 50 | E2-21 | 4 | Microwave and mini fridge look carved from concrete. | open |
| 51 | P2-15 | 4 | That seated body is flat on its back after one walking bump. | open |
| 52 | S2-16 | 4 | In the dark the room keeps glowing orange for about 8 frames after a 1-frame flash. | open |
| 53 | E2-22 | 4 | The room curtain's hem is a row of saw teeth. | open |
| 54 | P2-16 | 4 | The dead man's head is held in the air on a stiff neck beside the bed. | open |
| 55 | S2-17 | 4 | The flash burns the floor and target white, but gun, hands and sleeves stay a black cut-out. | open |
| 56 | E2-23 | 4 | The same flame-shaped orange rust appears three times on the dumpster. | open |
| 57 | P2-17 | 4 | The final pose is a bridge: hip and thigh arched up, one leg floating with a shadow gap, only the shoe tip down. | open |
| 58 | E2-24 | 4 | Headlights are opaque black patches. | open |
| 59 | S2-18 | 4 | A 9 mm hit on steel over 20 m away makes a glowing ball bigger than the muzzle flash, then blobs of fire. | open |
| 60 | E2-25 | 4 | "Wet" paint is patches of glitter. No drops, no runs. | open |
| 61 | P2-18 | 4 | The body keeps creeping for seconds and stops only because a 7.0 s timer freezes it. | open |
| 62 | S2-19 | 4 | After 6 fast rounds the air is clear. | open |
| 63 | E2-26 | 4 | Trees are lollipops: round crowns of separate floating leaves, one kind, evenly spaced. | open |
| 64 | P2-19 | 4 | One leg slowly straightens by itself on the floor for about 2 s. | open |
| 65 | E2-27 | 4 | Scrub is one pale plastic grass fountain that does not sit in the ground. | open |
| 66 | S2-20 | 4 | The barrel smoke is a solid pale worm with a bright tip. | open |
| 67 | E2-28 | 4 | Puddles are small ragged black blots with cut-out edges. | open |
| 68 | P2-20 | 4 | No hand ever goes out to meet the floor. | open |
| 69 | S2-21 | 4 | Camera kick is the same on each shot: 4.5, 4.9, 4.7, 4.5 px, then straight back. No build-up over 6 rounds. | open |
| 70 | E2-29 | 4 | Asphalt looks like wrinkled leather with a plastic sheen. | open |
| 71 | P2-21 | 4 | No impact at the end. Head and shoulder arrive softly, with no knock and no small bounce. | open |
| 72 | S2-22 | 4 | The muzzle climbs 6 to 9 px, then settles. The profile says 9 degrees. | open |
| 73 | E2-30 | 4 | The doors are cracked plaster, not painted steel or wood. | open |
| 74 | E2-31 | 4 | Open door 205 is a wall-thick slab of cracked green plaster. | open |
| 75 | P2-22 | 4 | Shot in the head with his hands up, he falls with the arms still raised. | open |
| 76 | S2-23 | 4 | Arms, wrists and cuffs do not react. Only the gun slips a little. | open |
| 77 | E2-32 | 4 | TV static is a regular diagonal dot grid. | open |
| 78 | S2-24 | 4 | The slide never reads as moving. Frames after the shot show a closed gun with a grey broken block on top. | open |
| 79 | P2-23 | 4 | Every wound gets the same answer: both hands to the belly, trunk straight ahead. | open |
| 80 | E2-33 | 4 | The bathroom mirror frame is 97.5% black although a light strip hangs above. | open |
| 81 | S2-25 | 4 | The locked-open slide can hardly be told from a closed one. | open |
| 82 | E2-34 | 4 | The mirror shows a blurred, headless officer shape. | open |
| 83 | P2-24 | 4 | Bent over and hit, he stays in one pose for 4 s. His upper body drifts about 2 to 3 cm. | open |
| 84 | E2-35 | 4 | The bullet trap is black (87% and 68% of the frame). Brightened, it is a smooth grey sheet. | open |
| 85 | S2-26 | 4 | No sight picture: no notch, no post, no dots. The gun is a black tooth that covers the target. | open |
| 86 | P2-25 | 4 | After two chest hits he stands folded and quite still for 0.6 s. | open |
| 87 | E2-36 | 4 | Overhead baffles are a checkerboard of foam squares with stepped, torn edges and gaps. | open |
| 88 | S2-27 | 4 | "Sight in" changes nothing. Plain aiming already uses the sight view. | open |
| 89 | P2-26 | 4 | The sprint camera turns less than half as fast as real running footage (table above). | open |
| 90 | E2-37 | 4 | Cartons are solid blocks with a dark unreadable smear for a label. | open |
| 91 | E2-38 | 4 | Lane dividers repeat the same white chips, straight scratches and grey patches in the same places. | open |
| 92 | S2-28 | 4 | Holster and draw show no hand and no gun, only a sweep of light on the bench. | open |
| 93 | P2-27 | 4 | The bob is a clean wave with almost no shake above 4 Hz (table above). | open |
| 94 | E2-39 | 4 | Targets are spotless and identical: no holes, staples or tape. | open |
| 95 | S2-29 | 4 | The gun hangs still, tilted left, for about 1.3 s. | open |
| 96 | P2-28 | 4 | Landing from 1.27 m gives one 3 degree dip in one frame, then a slow drift back. | open |
| 97 | E2-40 | 4 | Step noses are wavy, as if melted, with the same damage on every step. | open |
| 98 | S2-30 | 4 | The left hand comes in from the RIGHT of the gun, open and empty, then jumps through the right forearm in about 4 frames. | open |
| 99 | E2-41 | 4 | The stair side wall tiles plainly: matching vertical dark bands and a horizontal seam. | open |
| 100 | P2-29 | 4 | Sprinting into a block wall: 600 to 0 cm/s in 2 to 3 frames, no hands, no rebound. | open |
| 101 | E2-42 | 4 | The light at the feet is a small white disc with almost nothing around it. | open |
| 102 | S2-31 | 4 | During the reload close to the wall, gun and hands are gone and the picture stays empty for about 2 s. | open |
| 103 | P2-30 | 4 | After the key is let go he walks on at 100 cm/s for 0.35 s, then drops 100, 33, 0 in two frames. | open |
| 104 | E2-43 | 4 | Near the lamp, the lit shade is darker (grey 101) than the wall behind it (189). | open |
| 105 | S2-32 | 4 | The third reload shows only the left arm leaving for under a second and coming back. The gun stays still, no magazine shows. | open |
| 106 | E2-44 | 4 | The weapon light makes no visible difference: the room looks the same with it off and on. | fixed with S2-03 |
| 107 | P2-31 | 4 | A sprint loses its last 416 cm/s in about 2 frames. Part of this is the booth post. | open |
| 108 | S2-33 | 4 | Aiming up, the right sleeve tears into spikes and ribbons across the gun, with black shards in the air. | open |
| 109 | E2-45 | 4 | The carpet is a regular black lattice with no pile and no wear. | open |
| 110 | P2-32 | 4 | He floats over the waist-high bench in a plain jump, 105 cm up, without touching it. | open |
| 111 | S2-34 | 4 | Two rounds at the tyre are logged only as hits on the ground behind it. No hole, no hiss, no sag. | open |
| 112 | P2-33 | 4 | In that jump the view goes into the hanging lane number 4 and is past it a frame later. | open |
| 113 | S2-35 | 4 | A bullet into the wet puddle raises a brown dust cloud. No splash, no ring. | open |
| 114 | P2-34 | 4 | Walking into the paper target stops him dead. Paper, card and thin legs do not move. | open |
| 115 | S2-36 | 4 | The soda machine is Concrete to the bullet: pale chips, no hole found, light still on. | open |
| 116 | P2-35 | 4 | A boot steps among the cases and none moves. | open |
| 117 | S2-37 | 4 | The car window shatters in the log, but before and after look the same. No crazing, no rim of crumbs, no pile. | open |
| 118 | P2-36 | 4 | Walking, sprinting, jumping and hitting a wall, no arm or hand ever enters the picture. | open |
| 119 | S2-38 | 4 | Two rounds through the motel window show no crack and no clear hole, only one tiny pale dot. The curtain behind does not move. | open |
| 120 | P2-37 | 4 | Near a wall the arms vanish and the gun stands alone for a moment. Then all is gone while its light stays on. | open |
| 121 | S2-39 | 4 | After 7 rounds in pale sheet metal no hole can be found. The gun may hide some. | open |
| 122 | P2-38 | 4 | His own thigh swells to nearly half the picture as the leg steps up onto the body. | open |
| 123 | S2-40 | 4 | Three rounds into the edge of door 102: a few chips, no visible hole or splinter. | open |
| 124 | P2-39 | 4 | Stepping sideways, the thigh stretches into a long wide wedge. | open |
| 125 | S2-41 | 4 | Floor hits leave a mark of 5 to 10 px, close to invisible. On asphalt none could be found. | open |
| 126 | P2-40 | 4 | Looking down shows a smooth black dome with small feet under it. No vest edge, belt or pouch. | open |
| 127 | S2-42 | 4 | Two rounds through the ceiling tile (entry and exit in the log) leave a grey smudge and no hole. | open |
| 128 | P2-41 | 4 | The officer stands with his boot inside the dead man's crotch and thigh. | open |
| 129 | S2-43 | 4 | The dust puff is a round dark smudge, unlit inside the weapon light, floating beyond the hole for over 20 frames. | open |
| 130 | P2-42 | 4 | The boot passes into the shin and calf before the leg starts to move. | open |
| 131 | S2-44 | 4 | He answers a chest hit by folding his arms, upright and quiet. Shots 2 to 5 barely change the pose. | open |
| 132 | P2-43 | 4 | The pillow is shot and keeps its exact shape. No dent, no puff, no shake. | open |
| 133 | S2-45 | 4 | With five holes in him he ends up calm and idle. | open |
| 134 | S2-46 | 4 | Shots into the floor at his feet get no reaction. | open |
| 135 | P2-44 | 4 | The shower curtain takes a string of shots and hangs the same after it, with no ripple to be seen. | open |
| 136 | P2-45 | 4 | A few crumbs fly, then the mirror is whole apart from a small mark above the gun. | open |
| 137 | P2-46 | 4 | The toilet is shot and shows no break. Nothing chips off, and no water runs. | open |
| 138 | P2-47 | 4 | Pushing along the bed moves nothing: no slide, no dent in quilt or mattress. | open |
| 139 | P2-48 | 4 | Two drawstrings stick stiffly out of the chest, standing or lying. | open |
| 140 | P2-49 | 4 | The hoodie does not sag. On a lying man the hem stands up as a rigid ring. | open |
| 141 | P2-50 | 4 | Crouching and standing up both take about 0.4 s and look like one move played backwards. | open |
| 142 | P2-51 | 4 | Crouched, the right knee shows a patch of bare skin through the trousers. | open |
| 143 | P2-52 | 4 | A man killed by a head shot has no wound on the face or in the hair. | open |
| 144 | E2-46 | 3 | Outside wall stains are crisp nested rings, like map contours. | open |
| 145 | E2-47 | 3 | The room's ceiling stains have the same contour rings and stop dead at tile edges. | open |
| 146 | E2-48 | 3 | One ceiling stain shape repeats on the range and ignores the tile joints. | open |
| 147 | E2-49 | 3 | Peeled wallpaper is grey felt with a crisp outline and loose curls floating off it. | open |
| 148 | E2-50 | 3 | Wood panelling repeats the same orange scratches on each board. | open |
| 149 | E2-51 | 3 | Dresser fronts have streaked, stretched grain. | open |
| 150 | E2-52 | 3 | The painting is blurred and its frame is blotchy brown camouflage. | open |
| 151 | E2-53 | 3 | The telephone keypad is blank. | open |
| 152 | E2-54 | 3 | The bright TV throws no visible light on the dresser or bag. | open |
| 153 | E2-55 | 3 | Wall tile joints are black and too thick, and every tile is perfectly flat and equal. | open |
| 154 | E2-56 | 3 | Floor tiles look like embossed leather in the beam. | open |
| 155 | E2-57 | 3 | The toilet bowl is a black hole with no water seen. | open |
| 156 | E2-58 | 3 | No shower head, tap or overflow is seen at the tub. | open |
| 157 | E2-59 | 3 | Shadow edges in the bathroom are coarse speckle. | open |
| 158 | E2-60 | 3 | The table cuts into the heater. | open |
| 159 | E2-61 | 3 | The bin bag is a black blob with gold foil glints. | open |
| 160 | E2-62 | 3 | Hangers are identical and the shelf is empty. | open |
| 161 | E2-63 | 3 | Floor litter has no contact shadow. | open |
| 162 | E2-64 | 3 | The mattress edge is jagged and the quilt's corner is pulled into a spike. | open |
| 163 | S2-47 | 3 | A large black column cuts through the picture when aiming up. | open |
| 164 | E2-65 | 3 | The smoke detector is a plain disc. | open |
| 165 | S2-48 | 3 | Chips are the same small white squares on asphalt, door and soda machine, and fade in about 5 frames. | open |
| 166 | E2-66 | 3 | Wheel arches are visibly polygonal. | open |
| 167 | S2-49 | 3 | Sparks are long, straight, even lines, some thicker than the case. | open |
| 168 | E2-67 | 3 | The tyre does not flatten, and wheel and disc are clean. | open |
| 169 | E2-68 | 3 | One car's front and rear plates differ in colour and ageing. The state name is cut at the top. | open |
| 170 | S2-50 | 3 | Some paper holes read as black blobs about 3 cm wide (estimated from the picture). | open |
| 171 | E2-69 | 3 | The front plate hangs below the bumper. | open |
| 172 | S2-51 | 3 | One slanted tear of about 6 x 3 cm looks like a cut-out. | open |
| 173 | E2-70 | 3 | The interior is pale, empty and untextured. | open |
| 174 | S2-52 | 3 | The paper does not visibly move when hit. | open |
| 175 | E2-71 | 3 | Paint is dull grey up close with no lamp reflections. | open |
| 176 | E2-72 | 3 | The mirror's shadow on the pickup door is saw-toothed. | open |
| 177 | S2-53 | 3 | About 16 paper hits in the log, about 6 to 7 separate holes to be seen. | open |
| 178 | E2-73 | 3 | The rear wiper is broken fragments. | open |
| 179 | S2-54 | 3 | In each fast string two of the rounds hit the ceiling baffle instead of the paper at 7 m. | open |
| 180 | E2-74 | 3 | No lane or edge markings are visible on the road. | open |
| 181 | E2-75 | 3 | The road kerb is a flat black ribbon. | open |
| 182 | S2-55 | 3 | He shields his face whenever the gun points downrange, also when it is aimed at the paper beside him. | open |
| 183 | P2-53 | 3 | Walking roll is half that of real walks (table above). | open |
| 184 | E2-76 | 3 | The lot shows no cracks, patches, drains or rubbish in the wide view. | open |
| 185 | S2-56 | 3 | The first shot has no flame and a grey, untextured case. Later shots have both. | open |
| 186 | E2-77 | 3 | Parking lines fade evenly. | open |
| 187 | P2-54 | 3 | Left-right swing is half that of real walks, though part of the real figure is steering. | open |
| 188 | S2-57 | 3 | Single orange pixels glitter on glove and slide in the flash frame. | open |
| 189 | E2-78 | 3 | The gas station is a box on posts with no pumps visible. | open |
| 190 | P2-55 | 3 | Full take-off speed on the first frame, with no knee bend. | open |
| 191 | E2-79 | 3 | The diner's sign says open 24 hours but the building is dark, and the bright sign lights nothing. | open |
| 192 | S2-58 | 3 | Flash shadows have a peppered, dithered rim. | open |
| 193 | P2-56 | 3 | Near the top of the jump the view barely turns: 1 to 4 pixels a frame. | open |
| 194 | E2-80 | 3 | The sky is smeared purple blotches. | open |
| 195 | S2-59 | 3 | The flash lights a hard-edged disc of floor. The range behind it stays black. | open |
| 196 | E2-81 | 3 | The ice machine is a concrete box with a flat sticker. | open |
| 197 | P2-57 | 3 | A 180 deg/s turn starts at full speed within one frame, like a tripod head. | open |
| 198 | S2-60 | 3 | The flame changes size about five-fold from shot to shot. | open |
| 199 | E2-82 | 3 | Soda lettering is pixelated and the front is dead flat. | open |
| 200 | P2-58 | 3 | Sweeping across 70 degrees, arms and gun keep their place in the picture like a sticker. | open |
| 201 | E2-83 | 3 | Outdoor heater units are speckled stone boxes with joint lines. | open |
| 202 | S2-61 | 3 | The gun cuts the flame off with a hard edge, so the spikes seem to grow out of the back of the slide. | open |
| 203 | E2-84 | 3 | Window blinds repeat the same dark missing band. | open |
| 204 | P2-59 | 3 | Arms and gun go from out of view to a full aim in 3 frames. | open |
| 205 | S2-62 | 3 | Pale ghost outlines hang round the arms in the frame after the flash. | open |
| 206 | E2-85 | 3 | The walkway is clean two-tone checker paving, bone dry beside a storm. | open |
| 207 | P2-60 | 3 | A lean is a smooth camera tilt of about 18 degrees that eases to a stop. Nothing settles while it is held. | open |
| 208 | S2-63 | 3 | In the open lot the flash barely lights anything: the mean moves by 0 to 6 grey levels. The rain does not light up. | open |
| 209 | E2-86 | 3 | Wall lamps are featureless white discs. | open |
| 210 | E2-87 | 3 | Hand-rail pieces end in mid-air or overlap. | open |
| 211 | P2-61 | 3 | At a wall the lens ends about 15 cm from the blocks, and sliding along it costs no speed: 115 cm/s. | open |
| 212 | S2-64 | 3 | Smoke in front of the muzzle is never lit by the next shot. | open |
| 213 | E2-88 | 3 | Bright white slots show along the deck edge between the balusters. | open |
| 214 | P2-62 | 3 | Under the walkway the jump is cut off at +90 cm instead of +127. He seems to hit the slab above, and the picture shows no knock. | open |
| 215 | S2-65 | 3 | The case is a plain tube, with no rim, groove or open mouth. At about 30 px it shows. | open |
| 216 | E2-89 | 3 | Treads do not meet the side beam and leave a ragged fringe. | open |
| 217 | P2-63 | 3 | The planted boot moves about 35 pixels more than the floor under it over 10 frames. Allowing for height, the slip is about 5 cm (low confidence). | open |
| 218 | E2-90 | 3 | An orange stain ends in a straight rectangular edge. | open |
| 219 | S2-66 | 3 | Each case takes nearly the same arc, up and right, seen flat at nearly the same place. | open |
| 220 | E2-91 | 3 | The back lot is empty and black with one blurred pale blob. | open |
| 221 | P2-64 | 3 | He walks at 125 cm/s. The C++ default is 115, which the stride rate was tuned to. | open |
| 222 | S2-67 | 3 | The case sticks half out of the port in the flash frame while the slide is still shut. | open |
| 223 | E2-92 | 3 | Rubbish bags have hard white squares on them and the card scrap is a flat rectangle. | open |
| 224 | S2-68 | 3 | After about 19 rounds only 3 to 4 faint new cases can be found. None lies on mat or bench. | open |
| 225 | P2-65 | 3 | Sideways 115 cm/s and backwards 100 are nearly as fast as forwards. | open |
| 226 | E2-93 | 3 | The motel sign's lettering cannot be read and its supports are crude. | open |
| 227 | E2-94 | 3 | The bench looks like raw fibreboard and its brace floats, touching no leg. | open |
| 228 | S2-69 | 3 | The gun goes from out of sight to full aim in about 4 frames, about 0.13 s. | open |
| 229 | P2-66 | 3 | Sprint reaches 600 cm/s. The C++ default is 450. | open |
| 230 | E2-95 | 3 | Two pale ribbed tubes lean by the bench with no caps, label or print. | open |
| 231 | S2-70 | 3 | At low ready nothing of gun or hands is in view. | open |
| 232 | P2-67 | 3 | For 2.5 s the standing man keeps one pose and one face. | open |
| 233 | E2-96 | 3 | Notices have rows of dashes for text, and one notice appears twice. | open |
| 234 | S2-71 | 3 | The trigger finger stands off the gun in an "OK" ring for the whole reload. | open |
| 235 | E2-97 | 3 | Block wall pits look like worms. In raking light they and the joints stand out from the wall. | open |
| 236 | P2-68 | 3 | The blood pool is a flat dark blob with a hard edge behind the head. | open |
| 237 | E2-98 | 3 | The extinguisher has no label, gauge or pin, and a square strap round a round body. | open |
| 238 | S2-72 | 3 | Empty and tactical reload are the same movement, about 0.4 s apart. | open |
| 239 | P2-69 | 3 | The pool belongs to the spot where he first lay. Move him and no smear or new blood follows. | open |
| 240 | E2-99 | 3 | The door closer's arm is not joined to its body. | open |
| 241 | S2-73 | 3 | After the reload the gun snaps to full aim within 4 frames. | open |
| 242 | E2-100 | 3 | A thick black line runs up the room corner like a cable. | open |
| 243 | P2-70 | 3 | Blood does not agree with itself. First the whole hood is red-brown with torn white edges, then the front looks clean. | open |
| 244 | E2-101 | 3 | Shelf brackets are thin cards with floating orange discs for bolts. | open |
| 245 | S2-74 | 3 | Glove fingers look like one shiny moulded piece. | open |
| 246 | P2-71 | 3 | The wound dot appears at full size in one frame, then turns pale pink. | open |
| 247 | E2-102 | 3 | Divider foot plates are bright loose cards lying on the mat. | open |
| 248 | S2-75 | 3 | The cuff is a smooth inflated ring with no edge, button or stitching. | open |
| 249 | P2-72 | 3 | The dead man's shoes hover above the floor with a gap in the shadow. | open |
| 250 | E2-103 | 3 | Side wall panels have a leather grain and hover without a mount. | open |
| 251 | S2-76 | 3 | The slide jumps between black and near white with the light, like bare plastic. | open |
| 252 | E2-104 | 3 | White comet-shaped scratches repeat over the panels. | open |
| 253 | P2-73 | 3 | The skin under the collar is a flat, square-cut piece that does not follow the neck. | open |
| 254 | E2-105 | 3 | The floor is nearly clean: some black specks, hardly any brass. | open |
| 255 | S2-77 | 3 | The crack falls into a hole: 30 to 100 ms after it the level is 20 to 27 dB down, then it comes back up. | open |
| 256 | P2-74 | 3 | When his head tips forward, the edge of the beard floats off the jaw as its own fringe. | open |
| 257 | E2-106 | 3 | The same oil stain shape recurs down the range. | open |
| 258 | S2-78 | 3 | The same recordings come back: those shots match at 0.89 to 0.98. There are 8 recordings per space. | open |
| 259 | E2-107 | 3 | Target stands are blotchy clean board with no joints or damage. | open |
| 260 | P2-75 | 3 | In the fast drop the hair breaks up into speckle. | open |
| 261 | S2-79 | 3 | Paper, rubber berm and flesh have no hit sound. Five rounds through a man are silent. | open |
| 262 | E2-108 | 3 | With the lamps off, the weapon light is a flat dim patch without a hot centre. | open |
| 263 | P2-76 | 3 | Walking into a car: 125 to 0 cm/s, and the car does not rock. He then creeps sideways at about 2 cm/s. | open |
| 264 | P2-77 | 3 | Hitting the bench at walking speed is a dead stop in one frame. | open |
| 265 | P2-78 | 3 | The door swing is a fixed 0.5 s curve to 80 degrees. No bounce, no closing, and it passes through the officer while it moves. | open |
| 266 | P2-79 | 3 | An officer walks into the room and the man inside does not start or turn. | open |
| 267 | P2-80 | 3 | Lamp, TV and phone cannot be knocked over. | open |
| 268 | E2-109 | 2 | A pale halo follows the boot on the mat. | open |
| 269 | S2-80 | 2 | The spinning case is tack sharp in the air. | open |
| 270 | E2-110 | 2 | A dark outline runs round bright objects. | open |
| 271 | S2-81 | 2 | The cases placed by the level are nearly black, so new ones look foreign beside them. | open |
| 272 | E2-111 | 2 | Carpet runners are flat pictures without thickness. | open |
| 273 | E2-112 | 2 | The cabinet has no hinges, dents or stickers. | open |
| 274 | S2-82 | 2 | A case flies across the suspect without touching him. | open |
| 275 | E2-113 | 2 | The EXIT sign hangs over a door marked "RANGE CONTROL". | open |
| 276 | S2-83 | 2 | The view changes its angle while aiming, as if the body camera swapped its lens. | open |
| 277 | E2-114 | 2 | Distance lines are even yellow tape, unnumbered and unworn, and run under the stands. | open |
| 278 | S2-84 | 2 | The weapon light swings over wall and ceiling while the gun on screen seems still. | open |
| 279 | E2-115 | 2 | A notice says the lane 2 target carrier is out of order, but the range has no carriers. | open |
| 280 | P2-81 | 2 | The dropped magazine ignores the officer, so boots pass through it. | open |
| 281 | E2-116 | 2 | A dark smear of one height runs along the wall foot. | open |
| 282 | S2-85 | 2 | A bright triangular gap between the forearms shows the floor, as if the officer had no body. | open |
| 283 | E2-117 | 2 | Ceiling lamps ignore the tile grid. | open |
| 284 | P2-82 | 2 | Pushed against the rail he slides 14 cm sideways off the post. In the jump he is set back 15 cm. | open |
| 285 | S2-86 | 2 | The weapon light's lens is a flat white rectangle with jagged ends and no glare, though it points into the camera. | open |
| 286 | E2-118 | 2 | Switched-off lamp lenses look tan-pink. | open |
| 287 | P2-83 | 2 | Crouched, his collision is only 96 cm high. He holds that for seconds with no strain in the picture. | open |
| 288 | S2-87 | 2 | Nearly every shot peaks at exactly 0.79. | open |
| 289 | E2-119 | 2 | The walkway tube has four mirror-symmetric blotches and no conduit. | open |
| 290 | E2-120 | 2 | Door hinges are flat brown rectangles and the number plate is a rust blot. | open |
| 291 | P2-84 | 2 | Every dead face ends with the same half-shut lids. | open |
| 292 | S2-88 | 2 | Drywall, glass, sheet metal, steel and wood have one hit recording each, only changed in pitch by 5%. | open |
| 293 | E2-121 | 2 | The lamp base has no bolts, cover plate or wet line. | open |
| 294 | P2-85 | 2 | After a killing the standing view is as calm as before (0.6 to 0.9 deg/s). | open |
| 295 | S2-89 | 2 | A shot triggers one recording and a trigger reset at volume 0.03. There is no slide sound of its own. | open |
| 296 | E2-122 | 2 | Roof edge and walkway ceiling are blank planes. | open |
