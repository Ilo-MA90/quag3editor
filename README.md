# Quagmire 3: engine and level editor

A new game engine for Quagmire 3, written from scratch in C++ with SDL2, with the level editor built in.
It is separate from the Sammy port: nothing in `emu/` or `switch/` is used or changed.

The Mac app opens in the editor. Press **P** to play the level you are editing, and **Esc** to go back.

## Play-test controls (Sammy's own Mac defaults)

| Key / mouse | Does |
| --- | --- |
| A / D | roll left / right (arrow keys also work) |
| Space | jump |
| S | duck |
| W | up (climbs with the rotor; ladders and portals later) |
| Q | rotor on/off (needs gas) |
| Pointer height | aim, as in Sammy: 17 steps, level in the middle of the screen, higher aims up |
| Click | fire: 8 px per frame, up to 5 shots in the air, shots stop at floors |
| R / Esc | restart / back to editing |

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

Drawing floors: click for corners, drag for curves (or click a few corners and press M).
Double-click a floor with the select tool to add a bend point, then drag it.

## Level files

Levels are saved in `Documents/Quagmire 3/Levels`, one text file per level, sorted by the number at the start of the
file name. The first time the app runs it copies the sample levels there. The format is plain text:

```
quagmire3-level 1
name The Drop
start 52 60
floor 30,70 96,70 118,200 ...
floor goal 480,240 560,240
item boost 140 318
item fuel 200 398
pad 1 170 410
pad 1 470 410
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
Physics Lab), the boost gap, speed on hills, the pad maze (including its trap pad), the rotor, aiming and shots, and ducking.

## Files

- `src/world.*` levels, the level file format, Sammy's movement
- `src/app.cpp` the editor, play-test, files and controls
- `src/gfx.*` drawing (lines, shapes, text); `src/font_atlas.inc` is Liberation Sans (SIL Open Font License)
- `src/selftest.cpp` the self-test
- `levels/` sample levels; `tools/make_samples.py` writes them
- `mac/` app icon, Info.plist and the script that makes the app
