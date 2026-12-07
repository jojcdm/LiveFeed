# Bluebird Motor Inn blockout

The two-storey L, corner stair, fourteen turquoise doors, two guest sedans, pickup and practical-light palette are [S] from the [art handoff](../../ArtRef/Bluebird_Motor_Inn_Handoff_Pack.md). Use the exterior master for the silhouette. The extra wing in the elevated concept is a perspective inconsistency.

**Survey convention [E].** Every coordinate, dimension, angle and quantity in the survey, tables and diagram below is an estimated blockout value [E], including each component of a tuple. All lengths are metres. Origin is the southwest parcel corner. X increases east, Y north, Z up. Rectangles use southwest and northeast grid corners. Wall grid lines run through wall centres. Exterior walls are 0.20 thick, partitions 0.10. Put finish faces half a wall thickness off the grid. Ground finished floor is Z=0, upper floor Z=3.20, ceilings 2.70 above finished floor. The room labels 101–106 and 201–206 are [S] from the [plate manifest](../../ArtRef/Bluebird_Motor_Inn_Handoff_Pack.md).

```
                   N ↑                         E →
          fenced rear service alley
          ┌────┬────┬────┬────┬────┐
          │ C  │ A  │ B  │ D  │ E  │ north bar
          ├────┼─┬──┴────┴────┴────┘
          │ F  │S│==== courtyard gallery
          ├────┤:│
          │ G  │:│    sedan    pickup
          ├────┤:│          sedan
          │ H  │:│        parking
          └────┘     entry ↑    sign
                     highway
```

## Enclosure schedule [E]

Parcel 42 × 38. North bar (2,26)–(32,34), 30 × 8. West return (2,8)–(8,26), 6 × 18. Enclosed footprint 348 m². Each north bay is 6 × 8. Each return bay is 6 × 6. Repeat exterior grid upstairs. Entries face south on the bar and east on the return, except as specified.

| Bay | Southwest to northeast | Ground use | Upper use |
|---|---|---|---|
| C | (2,26)–(8,34) | laundry | linen store |
| A | (8,26)–(14,34) | office | staff records |
| B | (14,26)–(20,34) | 101 | 201 |
| D | (20,26)–(26,34) | 102 | 202, ajar reference room |
| E | (26,26)–(32,34) | 103 | 203 |
| F | (2,20)–(8,26) | 104 | 204 |
| G | (2,14)–(8,20) | 105 | 205 |
| H | (2,8)–(8,14) | 106 | 206 |

For guest bays use local coordinates u along the facade (east on bar, north on return), v inward (north on bar, west on return). Local origin is the facade end with the lower world X or Y. Both guest templates have front door centre u=1.10 and window centre u=3.95. Doors 0.95 × 2.10, hinge low-u jamb, swing inward. Windows 1.80 × 1.15, sill 0.90. Patch the upper G window with cardboard. Bathroom occupies u=3.60–6.00, v=depth−2.40 to depth, footprint 2.40 × 2.40. Bathroom door centred u=4.65 on its front wall, 0.80 × 2.05, swings into bath. Remaining L-shaped area is the sleeping room. Bed 1.45 × 2.00 against low-u wall beyond the entry swing. Dresser and CRT against high-u wall ahead of bath. No rear guest openings.

Split A at Y=31 on both floors into a 6 × 5 front room and 6 × 3 back room, centred communicating door at X=11. Ground A has courtyard entry at X=12.8 and office window at X=10.0, same sizes as guest openings. Counter and glazed pass-through run along Y=29.6 from X=8.4 to 11.4. Upper A uses a plain staff door at X=12.8 and identical window. Both C floors are single 6 × 8 rooms, connected to A by a plain service door at (8,32.5). Ground C also opens to alley at (5,34), outward push-bar door. Ground laundry and office entries complete the turquoise door count. All unspecified service openings 1.00 × 2.10. No other openings.

## Circulation and exterior dress [E]

Ground paths and upper gallery span (8,24)–(32,26) and (8,8)–(10,26). Keep 1.50 clear on gallery, outer rail 1.10 high. Stair occupies (10,19.2)–(12.4,24). Ascend north from Z=0 using 16 equal rises of 0.20 and 15 goings of 0.32, meeting the gallery at Y=24. Base landing 2.40 × 1.50 south of flight, top landing 2.40 × 2.00 within gallery. Keep office entry and ground circulation clear beside flight. Rear alley (2,34)–(35,38) joins an east service lane (32,8)–(35,34). Fence along north boundary. Laundry carts 0.80 × 1.20 at (7,36) and (9,36).

Lot (10,2)–(32,19), 22 × 17. Spawn on foot (19,3,0), yaw toward north, offset from guest traffic. Sedans centred (15,9) and (23,10), pickup (28,15), all pointing north. Dumpster (31,19), vending pair against east end wall at (32.6,28) and (32.6,29.3). For encounter collision, parked vehicles and dumpster use solid blockout hulls, carts and curtains provide visual screening only. Verify these scene reads from chest height: spawn sees the lit sign and gallery rail, office window frames the ledger, the ajar upper D door frames the CRT, and the alley bend hides the lot behind the east wall.

| Practical | Placement and exposure check |
|---|---|
| Fluorescent | Ceiling of every bathroom, 2.55 above floor. Caged gallery tubes at X=13,22,31 along Y=25, Z=5.75. Keep walking surface legible during flicker. |
| Sodium | Lot pole (26,5,6) and alley pole (30,36,5). Asphalt reflects amber; rear laundry doorway stays readable. |
| Neon | Vacancy sign (30,3,4), face north toward court. Red edge visible through upper D curtains. |
| CRT | Upper D dresser, screen centre 1.05 above floor. Static lights the wall behind the set. Office back-room desk lamp provides a separate warm pool. |

In graybox, walk from spawn to every guest threshold, up the stair, through staff storage and around the service lane. Check the landing at both elevations with the existing player capsule. Room 202 uses the shipped plate series in place of the conflicting door 81 in the concept sequence [S]. [Art handoff](../../ArtRef/Bluebird_Motor_Inn_Handoff_Pack.md)
