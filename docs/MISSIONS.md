# Stunt Island missions

This file describes the goal conditions of the 32 contest stunts in Stunt
Island. It covers how each stunt decides between success and failure and
what the player actually has to do. The last part documents the binary
`.SET` format the scripts are stored in.

## Where the scripts live

Each stunt is a scene file in `SETS/*.SET`. `RES/SCENES.RES` holds
byte-identical copies of the 32 contest scenes, stored in contest order
(scenes 1–32 below follow that order and the manual's chapter 4). The
game's own tool `TYPESET.EXE` (run by `PRINTSET.BAT` and `SETINFO.BAT`)
prints a set as text. It has to run in the game directory, because it
looks up prop names in `RES/` and `*.BIN`.

`tools/dump-set.py` decodes the same data without DOS:

```sh
tools/dump-set.py ../StuntIsl/SETS/STALL.SET
```

Its output follows TYPESET's wording. Across all 36 sets it reproduces
TYPESET's 3279 condition and action lines, with two exceptions: props are
printed as `#N`, and sounds as resource IDs. The names of both come from
the shape and sound resources, not from the `.SET` file.

## The event model

A scene is a list of props (planes, vehicles, cameras, buildings, invisible
trigger volumes) and a list of up to 64 events. The manual's chapter 6
explains the editor; in short, each event is:

- **IF** one trigger: never, *A hits B*, *A crashes*, *N seconds have
  elapsed* (since the take started), or *weapon count = N*. A and B can be
  any prop, or the wildcards *Any Object* and *Any Weapon*.
- **AND** up to two qualifiers: before/after a time, event #N has or
  hasn't happened, flag #N `=` or `<>` a value, and the player plane's
  speed `<` or `>` a value in mph.
- **THEN** up to eight actions, run in order: award money, play a sound,
  cut to a camera, set the time of day, finish the take with a reason,
  change a prop's attribute (shape, position, orientation, speed, movement
  method, visibility, collideability, …), wait, start or stop recording,
  stop, kill, or explode a prop, fade the screen, and set or modify a flag.
- A **One Shot** event fires once per take; without it, the event fires
  every time its condition holds again.

The *finish* action ends the take with one of 13 reasons: success, general
failure, too high, too low, off to the right, off to the left, too far
away, too close, too early, too late, missed mark, hospital (the pilot was
hurt), and crash OK (a crash the pilot walked away from).

### How the built-in stunts use it

The game has no goal types. Every goal is built from collisions with
invisible trigger props:

- **Windows** are flat rectangles that register a collision when something
  passes through. Their prop names give the size in feet, for example
  `00500X00250` (500 wide, 250 high, vertical), `hz 6000X6000`
  (horizontal), or `36000X36000` (a wall across the whole map). A window
  pitched by 90° lies flat, and one rolled by 90° swaps width and height.
- **Spheres** are named by radius, for example `Sphere 00010r`. Small ones
  are attached to the player plane or to a moving target, so a *sphere hits
  sphere* event means "these two points came within the sum of the radii".
- A huge window beyond the target means "you flew past it". A horizontal
  window above or below the course enforces a ceiling or a floor. Paired
  windows to either side of a gate give "off to the left/right".

The stunts also share a set of flag conventions:

- **Flag 0** is the goal flag. It becomes 1 (or a step counter) when the
  stunt succeeds, and most failure events require `flag #0 = 0`.
- **Flag 15** is the take-ending flag. It is 0 while the take is running.
  The failure events set it (to 1, -1, -2, -3, 2) so that only the first
  failure finishes the take. Flying into a prop with a pending
  hospital outcome sets it to -128, and a separate event a second later
  finishes with *hospital*.
- Other flags (1, 2, 5, 10, 12) are per-stunt step counters.

Almost every stunt carries the same three standard failure events:

- the player plane crashes → *hospital*
- the first shot fired, in stunts without a weapon goal → *general
  failure* (weapon stunts set a high ammunition limit instead)
- a time limit → *too late*

The score combines the event's *award* with the set's first take bonus,
crash penalty, take penalty and take limit, which are stored in the set
header.

## Contest stunts

| # | Set | Stunt | Plane | Award | First take bonus | Crash penalty | Take penalty | Max takes |
|---:|---|---|---|---:|---:|---:|---:|---:|
| 1 | TAKEOFF | Take off and shoot a Zero | P-38 | 1500 | 220 | 180 | 90 | 10 |
| 2 | LNDBRDGE | Land on the Golden Gate | Cessna 172 | 1800 | 150 | 270 | 150 | 4 |
| 3 | BARNSTRM | Fly through a barn | Fokker DR.1 | 2400 | 600 | 390 | 240 | 8 |
| 4 | ALCATRAZ | Pick up a convict | Sopwith Camel | 2100 | 150 | 360 | 210 | 6 |
| 5 | BLNCTCH | Catch a balloon | P-38 | 1800 | 150 | 210 | 150 | 6 |
| 6 | CASTLE | Catapult from the castle | Hang glider | 1800 | 150 | 300 | 90 | 6 |
| 7 | BURGER | Park at the hamburger stand | Piper Cherokee | 2400 | 150 | 420 | 270 | 6 |
| 8 | FORMATN | Shoot planes out of formation | P-51D | 2400 (+1500) | 600 | 390 | 180 | 7 |
| 9 | MIDAIR | Crash into a 747's engine | F4U Corsair | 2100 | 450 | 480 | 150 | 9 |
| 10 | METEOR | Meteor into a hotel | Boulder | 2700 | 600 | 1260 | 600 | 3 |
| 11 | STOPJEEP | Blast a jeep | Zero | 2400 | 600 | 330 | 240 | 6 |
| 12 | DUCK | Bomber duck | Duck | 3300 | 300 | 270 | 330 | 6 |
| 13 | LANDBLD | Land on a building | Pitts Special | 2100 | 300 | 390 | 180 | 8 |
| 14 | SAVEUN | Save the U.N. | F4U Corsair | 2400 | 450 | 300 | 210 | 10 |
| 15 | HIGHWAY | Hit the renegade caterer | Sopwith Camel | 2100 | 300 | 390 | 180 | 6 |
| 16 | TRAINTNL | Beat a train out of a tunnel | Fokker DR.1 | 1950 | 410 | 360 | 180 | 6 |
| 17 | STOPARMR | Stop the armored truck | Pitts Special | 2700 | 270 | 360 | 270 | 10 |
| 18 | AQUEDUCT | Weave through the aqueduct | Pitts Special | 3000 | 750 | 450 | 270 | 6 |
| 19 | BILLBRD | Crash through a billboard | Piper Cherokee | 2250 | 370 | 240 | 90 | 7 |
| 20 | JENNYFB | Fly inverted past a Jenny | Curtiss Jenny | 3600 | 750 | 480 | 360 | 7 |
| 21 | GOALPOST | Land a paraglider on a goalpost | Paraglider | 2700 | 750 | 180 | 120 | 8 |
| 22 | TOWERBLL | Hit the bull's-eye with a wing | Curtiss Jenny | 3600 | 750 | 420 | 300 | 5 |
| 23 | TRAIN | Land on a moving train | Sopwith Triplane | 4500 | 900 | 450 | 270 | 8 |
| 24 | UN | Escape from the U.N. | Paraglider | 3300 | 750 | 150 | 270 | 6 |
| 25 | JUNGLE | Bomb the SAM site | F4U Corsair | 3300 | 750 | 210 | 70 | 10 |
| 26 | BALLOON | Land on top of a balloon | Paraglider | 3000 | 600 | 150 | 300 | 6 |
| 27 | STALL | Recover from a stall | Spitfire | 4500 / 1500 | 1050 | 450 | 300 | 4 |
| 28 | OBSTACLE | Slalom through the towers | Bristol Bulldog | 8400 | 900 | 1050 | 1200 | 10 |
| 29 | FASTBRDG | Fly under two bridges | F-16C | 9000 | 1500 | 2400 | 1500 | 4 |
| 30 | CITYRDAR | Bomb the three radar sites | A-6E Intruder | 2800 | 900 | 1050 | 1200 | 6 |
| 31 | PULLOUT | Pull out of a dive | Pitts Special | 3750 | 1130 | 450 | 360 | 8 |
| 32 | FASTTURN | Fly between skyscrapers | MiG-29 | 9000 | 1500 | 2400 | 1500 | 4 |

The stunt titles are my short descriptions. The award is the amount the
success event pays out. The other four columns come from the set header
and agree with the manual. Prop numbers below (`#12`) are the ones the set
designer and TYPESET show. Unless noted, each stunt also has the standard
crash, weapon and time-limit failures described above.

Altitudes are in feet, as the set designer shows them. Ground and water
level are about 0 ft, so vehicles on a road sit at 2–8 ft. A prop's
altitude is its center: a vertical 500 × 250 ft window at 125 ft reaches
from the ground to 250 ft. Sizes are given as in the prop name, so a
"10 ft sphere" is `Sphere 00010r`. Props attached to another prop move
with it; their offsets ("4 ft below the plane") are relative to that
prop. Distances such as "about 7,000 ft ahead" are measured from the
player's starting point.

### 1. TAKEOFF: Take off and shoot a Zero

Take off under attack and shoot down the Zero that is bombing the
airfield, without climbing above 200 ft.

- **Start:** P-38 on the runway (3 ft), standing still.
- **Goal:** any of your bullets hits the 20 ft sphere #37 centered on the
  attacking Zero (#36, at 184 ft and 170 mph, 1,900 ft away). The Zero
  explodes.
- **Fails:** the map-wide horizontal window #9 at 200 ft → *too high*;
  flying into the burning Zero on the ground (#35, 4 ft) or into one of
  the bombs falling from 2500–6500 ft onto the runway (#12–#20) →
  *hospital*; 40 rounds fired without a hit → *general failure*.

### 2. LNDBRDGE: Land on the Golden Gate

Land the Cessna on the bridge deck and come to a stop.

- **Start:** 1000 ft, 140 mph.
- **Goal:** touch the horizontal 6000 × 1500 ft window #34 at 215 ft,
  which is the deck surface, at under 5 mph.
- **Fails:** the vertical windows #31/#32 along the sides of the deck →
  *off to the right/left*; overrunning into window #33, or not reaching
  the approach window #30 within 90 s → *too late*; touching any other
  object → *crash OK*.

### 3. BARNSTRM: Fly through a barn

Fly through the open barn doors while three combines pass in front of the
barn. Touching the ground is not allowed.

- **Start:** 300 ft, 120 mph, about 2,900 ft from the barn.
- **Goal:** pass the 30 × 15 ft window #12 in the barn's doorway, centered
  10 ft above the ground (so about 2–17 ft).
- **Fails:** hitting one of the three combines (#15–#17, driving at about
  26 mph in front of the barn) → *hospital*; the 5 ft sphere #9 on the
  tail (4 ft behind the plane) touching the horizontal 1000 × 1000 ft
  window #22 at 3 ft around the barn → *general failure*, which is the
  no-landing rule; 360 s → *too late*.

### 4. ALCATRAZ: Pick up a convict

Snatch an escaping convict off Alcatraz with a hook, at speed.

- **Start:** 500 ft, 120 mph, about 11,700 ft out.
- **Goal:** the plane's 2 ft hook sphere (#12, 4 ft below and 3 ft behind
  the plane) meets the 2 ft sphere #13 4 ft above the convict (#11, who
  stands at 170 ft) at over 110 mph. The convict then attaches to the
  plane and rides along.
- **Fails:** coming in too low hits the 10 ft sphere #15, 8 ft below the
  convict → *general failure*; passing window #14 without the pickup →
  *missed mark*; 360 s → *too late*.

### 5. BLNCTCH: Catch a balloon

Hook the hot air balloon of the man fleeing the festival, tow it to the
castle, let it go, and shoot it down.

- **Start:** 2000 ft, 200 mph. The balloons hang at 1820–2100 ft about
  19,000 ft ahead.
- **Step 1:** fly into the 10 ft sphere #9, 48 ft below balloon #21
  (which hangs at 2000 ft), so just under its basket. The balloon is now
  towed (flag 0 = 1).
- **Step 2:** reach the 1500 ft sphere #22 centered at 2561 ft over the
  castle. The balloon is released and slowly rises (flag 0 = 2).
- **Goal:** shoot the balloon while flag 0 = 2.
- **Fails:** touching any of the other balloons (#10–#20), or hitting the
  envelope of the target balloon (spheres #23/#24, 22 ft and 10 ft above
  #21) before the catch → *general failure*; the released balloon rising
  into the horizontal window #26 at 3250 ft → *too late*; 30 shots without
  success → *general failure*.

### 6. CASTLE: Catapult from the castle

Glide down from the castle and get launched by its catapult.

- **Start:** hang glider at 1400 ft, 30 mph, about 3,000 ft from the
  castle.
- **Goal:** the glider's 6 ft sphere (#20, centered on it) reaches the
  catapult's 3 ft sphere (#19) at 764 ft. The catapult fires the glider
  off at 60 mph.
- **Fails:** window #11 → *off to the left*; window #12 → *too close*; the
  horizontal window #13 at 850 ft → *missed mark*; the horizontal window
  #24 at 744 ft, 20 ft below the catapult → *too low*; 560 s → *too
  late*.

### 7. BURGER: Park at the hamburger stand

Land on the street and taxi into a parking spot at the hamburger stand.

- **Start:** 430 ft, 120 mph, about 7,000 ft from the stand.
- **Goal:** the 10 × 10 ft window in the parking spot (#11, centered 6 ft
  above the street) touches the 6 ft sphere 6 ft behind your plane (#12)
  at under 2 mph.
- **Fails:** touching any of the parked vehicles (#13–#25, 2–7 ft) →
  *hospital*; 100 s → *too late*.

### 8. FORMATN: Shoot planes out of formation

Shoot the five enemy bombers out of a mixed formation without hitting the
two friendly planes in it.

- **Start:** P-51D at 2500 ft, 270 mph. The formation flies at 2000 ft and
  150 mph, about 4,300 ft ahead.
- **Goal:** each enemy (Bf 110s #12–#14, Ju 88s #16–#17) that takes a hit
  adds 1 to flag 1. Flag 1 = 5 wins. Finishing within 40 s pays an extra
  $1500.
- **Fails:** hitting the friendly Bf 110 #11 or Ju 88 #15, the two
  formation leaders the others follow → *general failure*; ramming any
  plane → *hospital*; 180 s → *too late*; 100 shots → *general failure*.

### 9. MIDAIR: Crash into a 747's engine

Ram the 747's outer right engine in mid-air.

- **Start:** Corsair at 1200 ft, 150 mph. The 747 (#11) starts at 17 ft,
  moving at 200 mph, about 23,800 ft away.
- **Goal:** hit the 8 ft sphere #13 on the outer right engine, 91 ft out
  to the side of the 747's center and 13 ft below it. An explosion
  sequence follows.
- **Fails:** hitting the 747 anywhere else → *hospital*; flying past it
  into window #22, which travels 639 ft ahead of the 747 → *missed mark*;
  240 s → *too late*.

### 10. METEOR: Meteor into a hotel

You fly a boulder. Hit the hotel at meteor speed.

- **Start:** boulder at 10,000 ft, 1020 mph, pitched 36° down, about
  10,100 ft from the hotel.
- **Goal:** hit the hotel (#11, base at 29 ft) at over 1000 mph. It
  explodes, smokes and is replaced by ruins.
- **Fails:** crashing into anything else → *hospital*; 180 s → *too late*.

### 11. STOPJEEP: Blast a jeep

Pick the jeep out of a convoy and shoot it.

- **Start:** Zero at 500 ft, 200 mph. The convoy is on the road about
  6,700 ft ahead.
- **Goal:** any shot hits the jeep (#11, 57 mph).
- **Fails:** shooting the schoolbus (#15) → *general failure*; hitting the
  armored truck, crate truck or monster truck (#12–#14) before the jeep →
  *missed mark*; 35 s without hitting the jeep → *missed mark*; 30 shots
  → *general failure*.

### 12. DUCK: Bomber duck

As a duck, drop an egg on the police car so that it skids into the gas
truck.

- **Start:** duck at 180 ft, 70 mph, about 6,400 ft from the police car.
- **Goal:** an egg hits the police car (#11, on the road at 2 ft) or the
  horizontal 30 × 15 ft patch of road 19 ft in front of it (#23). The car
  skids into the gas truck (#22) and both explode.
- **Fails:** an egg landing on the patch 24 ft behind the car (#24) → *too
  early*; an egg hitting the gas truck first → *too late*; the duck or the
  car passing window #17 without a hit → *missed mark*; 7 eggs →
  *general failure*.

### 13. LANDBLD: Land on a building

Land on the roof of the light blue building and stop there.

- **Start:** Pitts at 900 ft, 120 mph, about 4,900 ft from the building.
- **Goal:** come to rest (under 1 mph) on one of the horizontal
  120 × 60 ft roof windows #11–#13 at 555 ft.
- **Fails:** rolling over the edge into the vertical windows #14 (550 ft)
  or #15/#16 (615 ft) → *too far away*; 300 s → *too late*. Flag 12 notes
  a touchdown above 3 mph.

### 14. SAVEUN: Save the U.N.

A convoy is heading for the U.N. building, with two Zeros covering it.
Stop the lead vehicles and get rid of the escort.

- **Start:** Corsair at 750 ft, 200 mph. Two Zeros (#18/#19) follow
  360 ft ahead of you.
- Flying through window #9 (3000 × 1000 ft, centered at 700 ft, about
  2,800 ft ahead) starts the convoy.
- **Part A:** shoot inside the 25 ft sphere #10 between the two lead
  Humvees (attached to Humvee #11, 6 ft above and 19 ft to the side of
  it).
- **Part B:** fly through the 500 × 500 ft window #17, centered at 240 ft
  (so below about 490 ft), which makes the two Zeros collide.
- **Goal:** with both parts done, the hard right turn around the U.N.
  through window #20 (167 ft wide, 500 ft high, from the ground up)
  completes the stunt.
- **Fails:** hitting the other Humvees (#13/#14) or trucks (#15/#16)
  before part A → *missed mark*; reaching window #21 unfinished → *missed
  mark*; 120 s → *too late*; 20 shots → *general failure*.

### 15. HIGHWAY: Hit the renegade caterer

Knock the catering truck off the highway with your plane, then fly on.

- **Start:** Camel at 197 ft, 90 mph. The truck (#10) drives at 35 mph
  about 1,200 ft ahead.
- **Goal:** the 5 ft sphere just under the nose (#15, 3 ft below and 3 ft
  ahead of the plane's center) hits the catering truck. The truck flips
  and explodes. Flying through window #16 (1000 × 250 ft, centered at
  120 ft) afterwards completes the stunt. The manual asks for a hit on the
  truck's right side; the script only checks that the sphere touches it.
- **Fails:** window #16 before the hit → *too far away*; dipping three
  times into the horizontal 1000 × 1000 ft window #17 at 1 ft, i.e.
  touching the road → *too low*; 60 s without the hit → *too late*;
  hitting anything else → *crash OK*.

### 16. TRAINTNL: Beat a train out of a tunnel

Fly into the tunnel over the oncoming train and out the far end.

- **Start:** Fokker at 34 ft, 100 mph, already lined up with the tunnel
  about 4,000 ft ahead. The train comes the other way at 30 mph.
- The Amtrak locomotive passing the 60 × 60 ft tunnel portal window #38
  (centered at 30 ft) sets flag 2 = 1. The plane passing the 75 ft sphere
  #39 inside the tunnel (32 ft), where it meets the train, sets
  flag 2 = 2.
- **Goal:** leave through window #38 with flag 2 = 2.
- **Fails:** entering too soon (portal window #37 before flag 2 = 1) →
  *too early*; touching the train → *hospital*; the horizontal windows
  #31/#32 at 1 ft, i.e. touching the ground → *too low*.

### 17. STOPARMR: Stop the armored truck

Land on the road in front of the armored truck so the truck and the police
behind it stop.

- **Start:** Pitts at 500 ft, 80 mph. The armored truck (#10) and the two
  police cars (#11/#13) drive at 70 mph about 8,300 ft ahead.
- **Goal:** touch the 10 × 10 ft window #17 on the road, which travels
  with the truck at a distance of 100 ft (at the truck's height, 8 ft).
- **Fails:** the truck reaching window #25 (30 × 30 ft, centered at 10 ft)
  first → *too late*; hitting anything, or crashing →
  *crash OK*.

### 18. AQUEDUCT: Weave through the aqueduct

Fly back and forth through the arches of the aqueduct along a set path.

- **Start:** Pitts at 363 ft, 180 mph, about 3,100 ft from the aqueduct.
- A gate is moved to the next arch each time you cross the aqueduct
  (windows #25–#32, tracked in flag 1). Each crossing has to go through
  the 60 × 60 ft arch opening #22 (centered at 50 ft, so 20–80 ft). The
  250 × 62 ft windows #21/#23 at the neighbouring arches (centered at
  47–48 ft) give *too early*/*too late*, and passing #24 without going
  through the opening gives *missed mark*.
- **Goal:** the final window #34.

### 19. BILLBRD: Crash through a billboard

Fly low along the road past the trucks, then through the billboard.

- **Start:** Cherokee at 124 ft, 90 mph. Six rigs drive at 60 mph along
  the road ahead, the first about 1,700 ft away; the billboard is about
  24,700 ft away.
- **Course:** pass the 25 ft spheres #31–#36 in order (flag 2 counts
  1–6). Each sits 30 ft beside one of the rigs, at road level, and moves
  with it. Reaching any of the check windows (#27–#30, #37, #38, each
  120 ft behind a rig) without the matching sphere → *missed mark*.
- **Ceiling:** the horizontal windows #9, #10, #19 and #39 at 46 ft →
  *too high*. Hitting a truck → *hospital*.
- **Goal:** pass the 5 ft sphere #40 at 23 ft, just in front of the
  billboard (flag 10), then hit the billboard (#11, at 21 ft). Hitting the
  billboard from any other approach → *hospital*.

### 20. JENNYFB: Fly inverted past a Jenny

Fly upside down just above another Jenny, canopy to canopy.

- **Start:** 860 ft, 100 mph. The other Jenny (#11) flies at 780 ft and
  40 mph, about 6,400 ft ahead.
- **Goal:** one of the 3 ft spheres 7 ft above your plane (#12 on the
  center line, #13/#14 out on the wings) meets the 3 ft sphere 6 ft above
  the other Jenny (#15). Since both spheres sit on top of their plane,
  they only meet when you fly inverted just above the other Jenny.
- **Fails:** colliding → *hospital*; window #21, which flies 140 ft ahead
  of the other Jenny → *missed mark*; 560 s → *too late*.

### 21. GOALPOST: Land a paraglider on a goalpost

Set the paraglider down on the stadium goalpost.

- **Start:** paraglider at 4000 ft, about 3,800 ft from the stadium.
- **Goal:** the 3 ft sphere on top of the goalpost (#11, at 14 ft) meets
  your 3 ft sphere (#12, 4 ft below you) at under 8 mph.
- **Consolation:** windows #14–#16 near the post (1000 ft wide, from the
  ground up to 3000 ft) pay $100 each.
- **Fails:** the horizontal window #17 at 9 ft, i.e. landing anywhere
  else in the stadium area → *missed mark*; 360 s → *too late*.

### 22. TOWERBLL: Hit the bull's-eye with a wing

Touch the bull's-eye on the tower with your wingtip.

- **Start:** Jenny at 633 ft, 90 mph, about 6,300 ft from Coit Tower (#11,
  base at 176 ft).
- The 25 ft sphere 120 ft above the plane (#14) passing through the 200 ft
  sphere #15 (centered at 90 ft, at the foot of the tower) sets flag 1.
  This checks the approach.
- **Goal:** the wingtip sphere (#13, 3 ft, 11 ft out to the side) hits the
  bull's-eye (#12, at 344 ft) with flag 1 = 1.
- **Fails:** hitting the tower → *hospital*; window #19, 500 ft beyond the
  bull's-eye → *missed mark*; 360 s → *too late*.

### 23. TRAIN: Land on a moving train

Land the Triplane on a flatcar of a moving train and ride along.

- **Start:** 242 ft, 90 mph. The train drives at 64 mph about 2,500 ft
  ahead.
- **Goal:** the 2 ft sphere under the plane (#22, 1 ft below and 3 ft
  behind its center) touches the 30 × 7 ft horizontal landing area #23
  5 ft above Box Car #6 (#16), the car in front of the caboose, at under
  75 mph. The plane is then attached to the train. The award comes when
  the train carries it to the finish point (window #39, 13 ft behind the
  car, hitting sphere #40 on the plane).
- **Fails:** touching any car or pole (the phone poles stand 23 ft high
  along the track) → *hospital*; the horizontal windows #19/#20 at 1 ft →
  *too low*; 560 s → *too late*.

### 24. UN: Escape from the U.N.

Paraglide from the U.N. building onto the hovercraft on the river.

- **Start:** paraglider at 540 ft on the U.N. building. The hovercraft
  (#11, at 12 ft) moves at 30 mph about 1,300 ft away.
- **Goal:** your 2 ft sphere (#12, 4 ft below you) enters one of the three
  10 ft spheres on the hovercraft deck (#14 at the stern, #15 and #16
  forward), which sets flag 0 = 1. The paraglider then seeks the
  hovercraft and stops on it when it touches the 2 ft sphere inside the
  landing sphere (#20–#22).
- **Fails:** the horizontal window #17 at 2 ft, i.e. landing in the water →
  *too far away*; windows #18/#19 → *off to the right/left*; hitting the
  hovercraft's body (#11) instead of a landing sphere → *general
  failure*; 240 s → *too late*. The manual mentions a speed limit, but
  the script has no speed check.

### 25. JUNGLE: Bomb the SAM site

Bomb the radar of a jungle missile site and get out between its missiles.

- **Start:** Corsair at 500 ft, 180 mph, about 7,500 ft from the radar.
- Flying through window #21 (the "X" on the approach, 500 × 500 ft from
  500 to 1000 ft) launches the SAMs.
- **Goal:** a bomb hits the radar (#11, at 20 ft). Then fly out through
  window #9.
- **Fails:** window #9 or #23 at the wrong time → *missed mark*; window
  #25 under the "X" (1000 × 500 ft, from the ground to 500 ft) → *too
  low*; 60 s → *too late*; 10 bombs → *general failure*. Each bomb on a
  camouflage tent costs $50.

### 26. BALLOON: Land on top of a balloon

Land the paraglider on top of a hot air balloon.

- **Start:** paraglider at 3330 ft. The balloon (#11) floats at 960 ft and
  6 mph.
- **Goal:** the 10 ft sphere 42 ft above the balloon (#13, on top of the
  envelope) meets your 2 ft sphere (#17, 3 ft below you) at under 13 mph.
- **Fails:** the same touch at over 13 mph → *general failure*; the
  horizontal window #12, at the same height on top of the balloon and
  6000 ft across, i.e. dropping past the balloon → *missed mark*; 360 s →
  *too late*.

### 27. STALL: Recover from a stall

The Spitfire starts in a stall. Survive.

- **Start:** 880 ft, 90 mph, nose pointing straight up (89°).
- Each pass through the map-wide horizontal window #12 at 300 ft adds 1
  to flag 1. Two passes, that is falling through 300 ft and climbing back
  above it, win **$4500**.
- Alternatively, staying alive for 70 s wins **$1500**.
- **Fails:** only the crash.

### 28. OBSTACLE: Slalom through the towers

Weave through a course of gates between towers.

- **Start:** Bulldog at 215 ft, 150 mph, about 2,500 ft from the first
  gate.
- **Course:** fly through the 500 × 250 ft gates #21–#25 in order
  (from the ground up to 250 ft; flag 0 counts 1–5). Some gates set off a
  smoke marker.
- **Goal:** window #9 with flag 0 = 5.
- **Fails:** windows #19/#20 → *off to the right/left*; the horizontal
  window #27 at 520 ft → *too high*; the horizontal window #26 at 0 ft →
  *too low*; hitting anything → *crash OK*.

### 29. FASTBRDG: Fly under two bridges

Pass under both bridges in the F-16 at supersonic speed.

- **Start:** 5000 ft, 1100 mph, about 17,800 ft from the first bridge.
- **Goal:** go through both 500 × 125 ft windows #11 and #12 under the
  bridges (centered at 0 ft, so they reach about 62 ft above the water)
  at over 1000 mph (flag 1 = 2).
- **Fails:** 560 s → *too late*.

### 30. CITYRDAR: Bomb the three radar sites

Bomb three radar transmitters in the city without hitting the cathedral.

- **Start:** A-6E at 510 ft, 200 mph. Radars #18 and #17 (48 ft) are about
  10,100 and 10,600 ft ahead, radar #11 (50 ft) about 12,000 ft ahead,
  next to the cathedral (#10, 97 ft).
- **Goal:** destroy radars #18 and #17, then pass window #23. Destroy
  radar #11 and pass window #24. Window #23 without the first two →
  *missed mark*.
- **Fails:** a bomb on the cathedral → *missed mark*; the map-wide
  horizontal window #16 at 1000 ft → *too high*; about 21.5 s after
  hitting radar #11 without success → *too late*; hitting anything →
  *crash OK*; 7 bombs → *general failure*.

### 31. PULLOUT: Pull out of a dive

Dive at the ground, pull out low, then turn hard right around the U.N.

- **Start:** Pitts at 1710 ft, 90 mph, pointing straight down.
- **Goal:** pass through the 200 ft sphere #16 centered on the ground
  directly below the start, so below about 200 ft; then the 500 × 125 ft
  window #18 (centered at 0 ft, about 62 ft high); then window #19 after
  the turn.
- **Fails:** missing the sphere (window #17) → *missed mark*; the 6000 ft
  high windows #20–#22 (centered at 3060–3070 ft, so their lower edge is
  at 60–70 ft) → *too high*, which acts as a ceiling for the turn;
  windows #12–#15 → *off to the right/left* or *too far away*; 560 s →
  *too late*.

### 32. FASTTURN: Fly between skyscrapers

Thread the MiG between skyscrapers at over 1000 mph.

- **Start:** 800 ft, 400 mph, about 11,700 ft from the first gate.
- **Goal:** pass the five gates #11–#15 at over 1000 mph (flag 1 = 5).
  The first is 500 × 500 ft, the other four 250 ft wide; all reach from
  the ground up to 500 ft. Each gate taken at over 1200 mph pays an
  extra $100.
- **Fails:** 560 s → *too late*.

## Demonstration sets

These four sets are not contest stunts. None of them has a finish or an
award event.

- **CTRY** (crash into the silo): a scripted film scene in which a Jenny
  hits a silo.
- **LAND** (land at a small airport): three camera events.
- **PLANES** (planes on parade): 48 events that move planes past the
  camera.
- **TOD** (change the time of day): 27 events that advance the clock in
  10-minute steps.

## The .SET file format

All values are little-endian. The layout was confirmed against TYPESET's
output for every set. The header field offsets are from Neil Halelamien's
notes (see below); the event encoding is my own decoding.

```
0x00  0x54 bytes   header
0x54  67 × N       event slots, N = byte 0x53
...   64 × M       props, until end of file
```

### Header

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | 0x19 | Scene name, NUL-terminated. Stale bytes from older names can follow the NUL. |
| 0x27 | 1 | Recording setting |
| 0x28 | 2 | First take bonus ($) |
| 0x2A | 2 | Crash penalty ($) |
| 0x2C | 1 | Equipment bits |
| 0x2E | 2 | Time of day: fraction of a day after 12:00 noon, in 1/65536 |
| 0x31 | 1 | Default camera |
| 0x32 | 1 | Weapon: 0 none, 1 gun, 2 missile, 3 bomb |
| 0x33 | 1 | Maximum takes (99 in the demo sets) |
| 0x34 | 2 | Take penalty ($) |
| 0x52 | 1 | Always 8 in the shipped sets |
| 0x53 | 1 | Number of event slots |

### Event slot (67 bytes)

```
+0   5 bytes   IF
+5   3 bytes   AND #1
+8   3 bytes   AND #2
+11  8 × 7     THEN actions
```

An all-zero slot is an unused event. TYPESET skips those, but they keep
their number, so event numbers have gaps.

Object references are one byte holding the prop number minus 1. Times
are counted in 1/50 s ticks.

**IF** (`kind a b x 0`):

| kind | Meaning | Operands |
|---|---|---|
| 0 | never | |
| 1 | *a* hits *b* | object refs; 0xFE = Any Weapon, 0xFF = Any Object |
| 2 | *a* crashes | object ref |
| 3 | *t* seconds have elapsed | `a b` = u16 ticks |
| 4 | weapon count = *n* | `a b` = u16 |

Bit 7 of byte 3 (*x*) is set when the event is **not** One Shot.

**AND** (`kind p q`):

| kind | Meaning | Operands |
|---|---|---|
| 0 | nothing | |
| 1 / 2 | it's before / after *t* seconds | `p q` = u16 ticks |
| 3 / 4 | event #*n* has / hasn't happened | `p q` = u16 event number |
| 5 / 6 | flag #*p* `=` / `<>` *q* | *q* signed byte |
| 7 / 8 | plane's speed `<` / `>` *v* mph | `p q` = u16, about 12.02 units per mph |

**THEN** (`kind obj attr value:i32`):

| kind | Action | Operands |
|---|---|---|
| 0 | do nothing | |
| 1 | award $ | value, signed 16-bit (JUNGLE uses -50) |
| 2 | play sound | u16 sound resource ID, then a mode byte (bit 7 loop, bit 4 channel 2, bits 2–3 volume − 1), then a byte with 1 = tape only, 2 = pilot only |
| 3 | cut to | obj |
| 4 | set time of day | low 16 bits = fraction of a day, counted from 12:00 noon |
| 5 | finish | reason 0–12, in the order listed in *The event model* |
| 6 | change attribute | obj, attr (table below), value |
| 7 | wait | ticks |
| 8 / 9 | start / stop recording | |
| 10 / 11 / 12 | stop / kill / explode | obj |
| 13 | fade to | value % |
| 14 / 15 | set flag / modify flag by | attr = flag number, value = signed byte |
| 16 | stop recording if autoediting | |

In actions, object 0xFF is the *1st Object* and 0xFE the *2nd Object* of
the triggering collision.

**Change attributes.** Angles use 65536 units per full turn, and the
*anim* variants are rates in those units per tick (16-bit signed).
Positions and altitude are 16.16 fixed point in units of 10 ft.

| attr | Name | Encoding |
|---|---|---|
| 0 | shape | shape resource ID |
| 1 / 3 | WE / SN position | feet = value / 6553.6 + 100000 |
| 2 | altitude | feet = −value / 6553.6 (negative is up) |
| 4 / 5 | roll / pitch | angle |
| 6 | yaw | angle, negated |
| 7 / 8 / 9 | roll / pitch / yaw anim | rate (yaw negated) |
| 10 / 11 | heading pitch / yaw | angle (yaw negated) |
| 12 / 13 | heading pitch / yaw anim | rate (yaw negated) |
| 14 | speed | about 12.02 units per mph |
| 15 | acceleration | about 3.844 units per mph/s |
| 16 | zoom | one sample only: 0xC000 is shown as −1.5 |
| 17 | watch obj | obj, 0xFFFF = none |
| 18 | method | 0 Face, 1 Free, 2 Seek, 3 Spot, 4 Follow, 5 Attach |
| 19 | method obj | obj |
| 20 | visibility | bit 1 of the prop flag word |
| 21 | collideability | bit 3 of the prop flag word |
| 22 | auto zoom | not used in the shipped sets |
| 23 | distance | about 51.2 units per foot |

### Props (64 bytes)

Each prop starts with its u16 slot number (prop number − 1). Prop 1 is
always the player's craft and prop 2 the spotter plane. The slot numbers
have gaps, which is why the prop numbers in the stunts above skip. Neil Halelamien's notes describe the prop flag bytes and the
fixed-point positions. The prop's display name comes from its shape
resource, which is why the decoder shows only numbers.
[set.txt](formats/set.txt) lists every field of the prop record.

## Sources and credits

- The game's own `TYPESET.EXE` was the reference decoder. Its unpacked
  string table (`\1O hits \2O`, `change \1o's \2v to \x`, the finish
  reasons, …) gives the order of every enumeration above.
- Neil Halelamien's 2004 notes on the `.SET` header and props, in the
  [SIDev archive](https://armknechted.com/sicentral/sifiles/SIDev_Dec2021.zip)
  on [Stunt Island Central](https://armknechted.com/sicentral/newpage/hacksi.html).
  Those notes do not cover events.
- The manual (`Stunt_Island.pdf`), chapter 4 for the contest scenes and
  chapter 6 for the event editor.
