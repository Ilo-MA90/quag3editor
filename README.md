# Quagmire 3: engine and level editor

A new game engine for Quagmire 3, written from scratch in C++ with SDL2, with the level editor built in.
It is separate from the Sammy port: nothing in `emu/` or `switch/` is used or changed.

The Mac app opens in the editor. Press **P** to play the level you are editing, and **Esc** to go back.

## Sammy's look

The level is drawn at Sammy's own 640 x 480 with Sammy's own art, taken from the original game's resources and
built into the program (`src/sammy_art.inc`, made by `tools/make_sammy_art.py`):
the robot and all its frames (rolling, setting off, turning round, jumping, ducking, throwing, rotor),
the level backgrounds (10, picked per level with **K**), the status bar (health, gas, lives, rocks),
the teleporter domes (start and goal), the floor pad (teleporter pads), the fuel can and the rocks.
Floors are drawn in Sammy's thin platform style (black, white, black, two rows of colour, black) along any slope or curve;
goal floors are green. The status bar covers y 396-447, as in Sammy, so floors belong above it.

## Enemies, health, score and lives

All of Sammy's enemy types can be placed (Enemies tool, **N**: pick one in the picture palette, click to place it;
on a floor it stands on the floor, a bat hangs under the floor above where you click). **X** turns it round,
**9 / 0** and **- / =** change its two settings (the panel says what they do for that enemy).

Each enemy runs Sammy's own routine for its type, translated line by line from the original game's code
(`src/enemies.cpp`), 30 times a second as in Sammy, with Sammy's own records, frames and numbers. They were checked
against recordings of the original game, tick by tick: spikes, red bird, hopper, somersaulter, dog, knight, wizard
and gas thief match exactly; the others match until the moment the original rolls a random number (bats choosing
a direction, a launcher deciding to fire), which no two runs share.

| Enemy | Does | Settings |
| --- | --- | --- |
| Red bird | walks to and fro; a rock stuns it for 142 frames (100 points) | walk length |
| Bat | hangs under a floor, wakes and flutters towards Sammy; a rock knocks it down (1,500) | |
| Spikes | spring up on a timer; deadly | timer start, spring at |
| Hopper | jumps at Sammy when he is on its floor; each rock hit makes it hurt less | damage, jump |
| Gun turret | aims at Sammy in 7 directions and fires; destroyed after its hits | hits |
| Thrower | pops up and throws a rock that bounces along floors; deadly | delay |
| Icicle | shakes, then falls (3 sizes, up to 90 damage) | shake speed |
| Wizard | flies across and back, turns away from rocks thrown at it; deadly to touch | hits, speed |
| Gas thief | flies at Sammy when he has gas and steals it, takes it to its nest; hit it and it comes back to kill | |
| Spear man | walks its floor and throws itself like a spear when Sammy is level with it | |
| Shadow | dashes along its floor; drops an item when destroyed | hits, item |
| Dog | patrols, charges when Sammy is on its floor (10 a bite); hitting it costs 500 points | speed |
| Somersaulter | flips along its floor | flips each way |
| Launcher | fires balls that home in; every hit knocks off one of its blocks | blocks right, blocks left |
| Mine | explodes when touched or hit | 1 = small (halves health) |
| Pad creature | rises from its pad and homes in on Sammy, bouncing off floors | top speed |
| Lancer | thrusts its lance to the left; sinks away after its hits | hits |
| Snake | slithers along and trips Sammy up | colour |
| Knight | patrols, looks round, throws axes (boomerangs after it is hit) | |
| Bomber | flies over and drops bombs that explode on floors | |
| Red demon | appears near Sammy and throws homing fire | hits, fire speed |
| Nest flyers | little flyers come out of a nest | range, nest picture |
| Electric beam | a beam between two posts switches on and off; deadly; it knocks down bats | beam length, posts |

Health is 131 and Sammy has 3 lives; each enemy does its own damage as in Sammy (the red bird 2 every second frame,
spikes and beams kill outright). At 0 health (or falling off) Sammy loses a life and reappears at the start 45 frames
later; the enemies carry on. Points as in Sammy, shown on the status bar; extra lives at 10,000 and 20,000 points.
Items that enemies drop do what they do in Sammy (health, rocks, a life, points, fuel...).

Not in Quagmire 3 yet: Sammy's ladders and lifts (enemies that bounce off ladders or ride lifts in Sammy behave as if
there were none), Sammy's other platform styles (wood, metal, neon, stone) and sounds.
The boost item has no Sammy picture, so it uses Sammy's potion bottle for now.

## Play-test controls (Sammy's own Mac defaults)

| Key / mouse | Does |
| --- | --- |
| A / D | roll left / right (arrow keys also work) |
| Space | jump |
| S | duck |
| W | up (climbs with the rotor; ladders and portals later) |
| Q | rotor on/off (needs gas) |
| Pointer height | aim, as in Sammy: 17 steps, level in the middle of the screen, higher aims up |
| Click | throw a rock |
| R / Esc | restart / back to editing |

Rocks work exactly as in Sammy (measured in the original): Sammy carries 10 (the blue dots), each throw uses one,
and up to 5 can be in the air. A rock leaves his hand 10 frames after the click and moves every second frame:
across by 8 minus the aim steps, up or down by the aim steps, falling 1 pixel faster every 5 moves. So a level
throw arcs down like a cannonball and a throw straight up slows and falls back. Rocks stop when they hit a floor.

A game controller also works: stick or D-pad to move, A/B jump, X/Y rotor, right stick aims, shoulder buttons fire.
The Switch game will get its own controller layout later.

## Movement (agreed in the Physics Lab)

- On flat ground Sammy rolls at his base speed (2 px per frame) and hops about 48 px, as in Sammy.
- Downhill builds speed up to 4x base; on flat ground extra speed fades over 3 s; uphill is up to 60% slower.
- A jump keeps Sammy's speed, so faster means further. A jump pressed up to 3 frames after leaving a ramp lip still counts.
- Boost item: top speed for 6 s. Fuel can: +450 gas (tank 655). **Q** turns the rotor on or off, **W** climbs with it.
- Teleporter pads come in numbered pairs: roll onto one and you come out of the other, with the same speed and direction.
- Floors are solid from below and behind, so Sammy bumps his head on them and stops against walls.

The numbers can be changed without rebuilding: edit `Documents/Quagmire 3/physics.txt` and press P again.

## Editor keys

| Key | Does |
| --- | --- |
| V F S O B U T E | tools: select, floor, start, goal, boost, fuel, pads, erase |
| P / Shift P | play from Sammy's start / from the mouse pointer |
| Esc | stop playing, or cancel what you are doing |
| Enter, double-click, right-click | finish the floor being drawn |
| M | smooth the selected floor into a curve |
| Arrows (Shift) | nudge the selection 1 px (10 px) |
| Delete | remove the selection |
| G | snap to a 10 px grid on/off |
| L | show the last test's path on/off |
| Cmd Z / Shift Cmd Z | undo / redo |
| Cmd S, Cmd N | save, new level |
| [ and ] | previous / next level |
| R | rename the level |
| K | next background |
| N | enemies (picture palette) |
| X | turn the selected enemy round |
| 9 / 0, - / = | the selected enemy's two settings |

Drawing floors: click for corners, drag for curves (or click a few corners and press M).
Double-click a floor with the select tool to add a bend point, then drag it.

## Level files

Levels are saved in `Documents/Quagmire 3/Levels`, one text file per level, sorted by the number at the start of the
file name. The first time the app runs it copies the sample levels there. The format is plain text:

```
quagmire3-level 1
name The Drop
background 1
start 52 60
floor 30,70 96,70 118,200 ...
floor goal 480,240 560,240
item boost 140 318
item fuel 200 398
pad 1 170 410
pad 1 470 410
enemy 3 500 323 left 1 45        (Sammy's type number, top-left of its box, facing, its two settings)
```

The level area is Sammy's 640 x 480 screen.

## Building

- Mac app: GitHub Actions workflow **Build Quagmire 3 for Mac** (`.github/workflows/quagmire3-mac.yml`), run by hand.
  It builds, runs the self-test, makes `Quagmire 3.app` with SDL2 inside, and uploads `Quagmire 3.dmg` as the
  artifact **Quagmire3-Mac**.
- By hand on a Mac or Linux machine with SDL2: `make`, then `./quagmire3`. `make test` runs the self-test.

## Self-test

`quagmire3 --selftest <levels folder>` plays the sample levels with scripted buttons and checks:
the flat hop distance, The Drop's 5-frame jump window and the hard version's 2-frame window (both as in the
Physics Lab), the boost gap, speed on hills, the pad maze (including its trap pad), the rotor, rocks (three throws compared step by step with the original), the 10-rock limit, ducking, the red bird (walk, damage, stun), spikes, losing a life, and a long play-test of every enemy type.

## Files

- `src/world.*` levels, the level file format, Sammy's movement
- `src/app.cpp` the editor, play-test, files and controls
- `src/gfx.*` drawing (lines, shapes, text); `src/font_atlas.inc` is Liberation Sans (SIL Open Font License)
- `src/selftest.cpp` the self-test
- `levels/` sample levels; `tools/make_samples.py` writes them
- `mac/` app icon, Info.plist and the script that makes the app
