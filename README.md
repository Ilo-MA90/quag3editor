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

Health is 131 and Sammy has 3 lives to spare, as in Sammy (the game ends when he loses one with none left); each
enemy does its own damage as in Sammy (the red bird 2 every second frame, spikes and beams kill outright). At 0 health
he dies as soon as he is standing: he falls apart, a life is lost, and he appears at the start again with 10 rocks
(gas is kept). Falling off the bottom drains his health 7 a tick until he dies. The enemies carry on throughout.
Points as in Sammy, shown on the status bar; extra lives at 10,000 and 20,000 points.
Items, as in Sammy, are picked up with **Q**: stand still over one (it has to be right under his middle) and he
bends down for it. Items that enemies drop do what they do in Sammy (health, rocks, a life, points, fuel...).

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
| Q | pick up the item he is standing over; otherwise rotor on/off (needs gas) |
| Pointer height | aim, as in Sammy: 17 steps, level in the middle of the screen, higher aims up |
| Click | throw a rock (while standing with his arm up) |
| R / Esc | restart / back to editing |

As in Sammy, standing still with rocks he raises his arm and it follows the pointer; any move key first lowers the
arm (one tick), so tap-jumping from a standstill needs the key held a moment, just like the original.
Rocks work exactly as in Sammy (checked against the original): Sammy carries 10 (the blue dots), each throw uses
one, and up to 5 can be in the air. The rock starts by his hand (where depends on the aim) and moves every tick,
across and up or down by Sammy's table for the aim, falling 1 pixel faster every 5 moves (rounded). So a level throw
arcs down like a cannonball, and a throw straight up slows and falls back - and a rock coming back down on Sammy
kills him, as in the original. Rocks fly through floors and vanish off the screen.

A game controller also works: stick or D-pad to move, A/B jump, X/Y rotor, right stick aims, shoulder buttons fire.
The Switch game will get its own controller layout later.

## Movement

Sammy's own code is translated from the original game, in the original's order each tick (mouse button, keys let go,
keys held, the death check, Sammy's state machine, the enemies, the rotor, rocks, the aim): his box, his pictures and
how each picture moves the box, 30 ticks a second (2 Mac ticks), and all his states that Quagmire 3 levels can reach
(appearing, standing, setting off, rolling, stopping, turning, jumping, falling, landing, ducking, aiming, throwing,
picking up, the rotor, the shrug, dying). The enemies use the Mac's own random numbers, as in the original.

It has been checked tick by tick against recordings of the original game: scripted runs and random-key runs on
several levels (about 9,000 ticks), comparing Sammy's box, picture, state, facing, rotor, jumps, falls and health
from falls, every rock, and every enemy. They match exactly. (Things Quagmire 3 levels don't have yet - lifts, poles,
tracks, terminals, portals - aren't covered; they will be checked the same way when they are added.)

Floors are platforms as in Sammy: he lands on them from above, passes up through them, and stops at an end and
drops off it.

Quagmire 3 adds, on top (none of these change anything on flat floors without the boost):
- Sloping and curved floors: his wheel follows the surface. Downhill builds speed up to 4x his 4 px a tick; on flat
  ground extra speed fades over 3 s; uphill is up to 60% slower. A rise steeper than he can climb stops him.
- Fast enough, he flies off the end of a floor instead of stopping, at the floor's angle, and keeps his speed in the
  air. A jump at speed goes further; landing on a downhill slope turns the fall into speed instead of damage.
- Jump grace: a jump pressed up to 3 frames after going over an edge still counts (`jump_grace 0` turns it off,
  which is exactly Sammy).
- Boost item: top speed for 6 s. Fuel can: +450 gas (tank 655). **Q** starts the rotor (hold it a moment), **W**
  climbs, **S** sinks, A/D fly across; it folds when the gas runs out.
- Teleporter pads come in numbered pairs: roll onto one and you come out of the other.

The Quagmire 3 numbers can be changed without rebuilding: edit `Documents/Quagmire 3/physics.txt` and press P again.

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
start 52 90
floor 30,100 90,100 100,100.9 ...
floor goal 540,262 620,262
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
the rolling hop (56 px long, 19 px high, as recorded in the original), The Drop's 6-frame jump window and the hard
version's 2-frame window, the boost gap, speed on hills, the pad maze (including its trap pad), the rotor, rocks (three throws compared step by step with the original), the 10-rock limit, ducking, the red bird (walk, damage, stun), spikes, losing a life, and a long play-test of every enemy type.

## Files

- `src/sammy.cpp` Sammy's movement, translated from the original, plus the Quagmire 3 additions
- `src/world.*` levels, the level file format, items, pads, rocks
- `src/app.cpp` the editor, play-test, files and controls
- `src/gfx.*` drawing (lines, shapes, text); `src/font_atlas.inc` is Liberation Sans (SIL Open Font License)
- `src/selftest.cpp` the self-test
- `levels/` sample levels; `tools/make_samples.py` writes them
- `mac/` app icon, Info.plist and the script that makes the app
