#!/usr/bin/env python3
"""Write the sample levels in levels/ (the Physics Lab levels plus teleporter and rotor examples)."""
import math, os, sys
out = sys.argv[1]
def arc(cx, cy, r, a0, a1, n):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]
def join(*parts):
    o = []
    for p in parts:
        for q in p:
            if not o or abs(o[-1][0] - q[0]) > 1e-6 or abs(o[-1][1] - q[1]) > 1e-6: o.append(q)
    return o
def n(v): return str(int(round(v))) if abs(v - round(v)) < 0.05 else '%.1f' % v
EXIT = []
def floor(pts, goal=False):
    # goal=True: this floor gets the level's exit teleporter, 25 px in from its far end
    if goal: EXIT.append((pts[-1][0] - 25, pts[-1][1]))
    return 'floor' + ''.join(' %s,%s' % (n(x), n(y)) for x, y in pts)
def write(fn, name, start, floors, items=(), pads=(), bg=1, enemies=(), ladders=(), exit=None, lifts=(), extra=(), tiles=1):
    if exit: EXIT.append(exit)
    L = ['quagmire3-level 1', 'name ' + name] + (['background %d' % bg] if bg != 1 else []) + ['start %s %s' % (n(start[0]), n(start[1]))]
    if EXIT: L.append('exit %s %s' % (n(EXIT[-1][0]), n(EXIT[-1][1]))); EXIT.clear()
    L += floors
    L += ['item %s %s %s' % (t, n(x), n(y)) for t, x, y in items] + ['pad %d %s %s' % (p, n(x), n(y)) for p, x, y in pads]
    L += ['enemy %d %s %s %s %d %d' % (t, n(x), n(y), f, *ps) for t, x, y, f, ps in enemies]
    L += ['ladder %s %s %s' % (n(x), n(a), n(b)) for x, a, b in ladders]
    L += ['lift %s %s %s %s %d %d %d' % (n(x), n(y), d, w, sp, lo, hi) for x, y, d, w, sp, lo, hi in lifts]
    L += list(extra)
    if tiles != 1: L.insert(3, 'tiles %d' % tiles)
    open(os.path.join(out, fn), 'w').write('\n'.join(L) + '\n')
# The Drop: a long smooth slope builds speed; Sammy flies off its flat end and needs a jump on the edge to reach the goal
drop = [(30, 100), (90, 100)] + [(90 + 210 * i / 21, 100 + 170 * (1 - math.cos(math.pi * i / 21)) / 2) for i in range(1, 22)] + [(330, 270)]
os.makedirs(os.path.join(out, 'momentum'), exist_ok=True)   # (these three need momentum on: not installed as samples)
write('momentum/001 The Drop.q3l', 'The Drop', (52, 90), [floor(drop), floor([(540, 262), (620, 262)], True)])
write('momentum/002 The Drop - Hard.q3l', 'The Drop: Hard', (52, 90), [floor(drop), floor([(560, 262), (630, 262)], True)])
write('momentum/003 Boost Gap.q3l', 'Boost Gap', (40, 320), [floor([(20, 330), (300, 330)]), floor([(420, 330), (620, 330)], True)], items=[('boost', 140, 318)], bg=2)
hills = [(x, 290 - 40 * math.sin((x - 20) / 95) - 25 * math.sin((x - 20) / 41)) for x in range(20, 571, 10)]
write("004 Hills.q3l", "Hills", (40, 260), [floor(hills + [(635, hills[-1][1])], True), floor([(0, 390), (640, 390)])], bg=3)
# teleporter maze: four ledges you can't jump between; rolling right takes you through the pads to the goal
write('005 Pad Maze.q3l', 'Pad Maze', (40, 370), [
    floor([(20, 380), (200, 380)]), floor([(440, 380), (620, 380)]), floor([(20, 250), (200, 250)]), floor([(440, 250), (620, 250)]),
    floor([(230, 100), (410, 100)], True)],
    # 1-4 lead to the goal; 5 is a trap whose partner hangs over the pit, so jump over it
    bg=4, pads=[(1, 170, 380), (1, 470, 380), (2, 590, 380), (2, 50, 250), (3, 170, 250), (3, 470, 250), (4, 590, 250), (4, 260, 100),
          (5, 110, 250), (5, 320, 330)])
# rotor: a fuel can, and a goal ledge too high to jump to
write('006 Up and Over.q3l', 'Up and Over', (40, 370), [floor([(20, 380), (620, 380)]), floor([(440, 150), (620, 150)], True)], items=[('fuel', 200, 370)], bg=5)
# a code lock and a sign: the lock's right code makes the pillar in front of the exit go away
write('015 The Code.q3l', 'The Code', (50, 360),
      [floor([(20, 370), (620, 370)])],
      exit=(595, 370), bg=3, tiles=2,
      extra=['wall 545 260 370 pillar', 'sign 70 370 2 Press the buttons (Q) in the right order.|The code changes every time you play.',
             'lock 150 370 2 2 1,2 wall 1'])
# a bar across a pit (jump, Q puts the arm up to catch it, A / D along it, Space lets go)
write('016 Hang On.q3l', 'Hang On', (50, 300),
      [floor([(20, 310), (250, 310)]), floor([(420, 310), (620, 310)])],
      exit=(595, 310), bg=4, tiles=3,
      extra=['bar 225 445 245', 'sign 80 310 3 At the pit, jump and press Q: your arm|catches the bar. A / D along it, Space to drop.'])
print(sorted(os.listdir(out)))
# enemies (all running Sammy's own routines). y is the top of the enemy's box: on a floor it sits at floor y + Sammy's offset.
write('007 Bird Walk.q3l', 'Bird Walk', (40, 340), [floor([(20, 350), (620, 350)]), floor([(100, 200), (540, 200)]), floor([(560, 120), (630, 120)], True)],
      enemies=[(3, 500, 323, 'left', (1, 45)), (3, 120, 173, 'right', (1, 40))], bg=6)
G = 380
write('008 Bat Cave.q3l', 'Bat Cave', (40, G - 10), [floor([(20, G), (530, G)]), floor([(150, 250), (500, 250)]), floor([(555, G), (620, G)], True)],
      enemies=[(7, 200, 256, 'right', (1, 1)), (7, 300, 256, 'right', (1, 1)), (7, 420, 256, 'right', (1, 1)),
               (8, 230, G - 3, 'right', (10, 40)), (8, 380, G - 3, 'right', (5, 30)), (1, 300, 240, 'right', (1, 8))], bg=7)
write('009 Patrols.q3l', 'Patrols', (40, G - 10), [floor([(20, G), (530, G)]), floor([(40, 290), (300, 290)]), floor([(340, 290), (600, 290)]), floor([(555, G), (620, G)], True)],
      enemies=[(22, 300, G - 15, 'left', (1, 2)), (15, 150, 258, 'right', (6, -6)), (18, 400, 284, 'left', (1, 1)), (19, 450, G - 38, 'left', (1, 1))], bg=8)
write('010 Sky Raiders.q3l', 'Sky Raiders', (40, G - 10), [floor([(20, G), (530, G)]), floor([(200, 260), (440, 260)]), floor([(555, G), (620, G)], True)],
      items=[('fuel', 150, G - 10)],
      enemies=[(5, 600, 150, 'left', (2, 5)), (24, 0, 60, 'left', (1, 0)), (17, 300, 253, 'left', (1, 1)), (21, 480, 0, 'right', (1, 4)),
               (21, 520, 0, 'left', (1, 6)), (16, 320, 100, 'right', (2, 10))], bg=9)
write('011 Contraptions.q3l', 'Contraptions', (40, G - 10), [floor([(20, G), (530, G)]), floor([(60, 250), (580, 250)]), floor([(555, G), (620, G)], True)],
      enemies=[(4, 120, G - 47, 'right', (150, 1)), (11, 420, G - 32, 'right', (1, 1)), (13, 300, 238, 'right', (2, 2)),
               (9, 330, G - 5, 'right', (2, 0)), (20, 560, 180, 'left', (5, 180)), (2, 250, G - 23, 'left', (1, 50))], bg=10)
write('012 Odd Folk.q3l', 'Odd Folk', (40, G - 10), [floor([(20, G), (530, G)]), floor([(60, 250), (580, 250)]), floor([(555, G), (620, G)], True)],
      enemies=[(14, 500, 207, 'left', (5, 5)), (23, 120, 220, 'right', (2, 12)), (12, 300, 218, 'right', (3, 3)), (6, 600, G - 9, 'right', (30, 2)),
               (1, 380, G - 10, 'left', (1, 12))], bg=3)
# lifts: one carries Sammy across a gap, then a wide one takes him up to the exit ledge. As in Sammy, he rolls onto a lift
# from a floor level with it, but leaving one he drops: each floor he gets off onto is a little lower than the lift
write('014 Going Up.q3l', 'Going Up', (60, 360), [floor([(30, 370), (110, 370)]), floor([(350, 380), (460, 380)]), floor([(520, 135), (630, 135)])],
      lifts=[(130, 370, 'across', 'narrow', 1, 100, 360), (455, 300, 'updown', 'wide', -1, 110, 386)], exit=(595, 135), bg=2)
# a code lock and a sign: the lock's right code makes the pillar in front of the exit go away
write('015 The Code.q3l', 'The Code', (50, 360),
      [floor([(20, 370), (620, 370)])],
      exit=(595, 370), bg=3, tiles=2,
      extra=['wall 545 260 370 pillar', 'sign 70 370 2 Press the buttons (Q) in the right order.|The code changes every time you play.',
             'lock 150 370 2 2 1,2 wall 1'])
# a bar across a pit (jump, Q puts the arm up to catch it, A / D along it, Space lets go)
write('016 Hang On.q3l', 'Hang On', (50, 300),
      [floor([(20, 310), (250, 310)]), floor([(420, 310), (620, 310)])],
      exit=(595, 310), bg=4, tiles=3,
      extra=['bar 225 445 245', 'sign 80 310 3 At the pit, jump and press Q: your arm|catches the bar. A / D along it, Space to drop.'])
print(sorted(os.listdir(out)))

# Up the Ladder: like Sammy's first level - a ladder up to the top floor, the exit at its far end
write('013 Up the Ladder.q3l', 'Up the Ladder', (60, 340), [floor([(30, 350), (600, 350)]), floor([(30, 100), (600, 100)])],
      ladders=[(550, 100, 350)], exit=(70, 100), enemies=[(3, 300, 73, 'left', (1, 45))])
