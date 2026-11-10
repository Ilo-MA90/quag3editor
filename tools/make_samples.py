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
def floor(pts, goal=False): return 'floor' + (' goal' if goal else '') + ''.join(' %s,%s' % (n(x), n(y)) for x, y in pts)
def write(fn, name, start, floors, items=(), pads=()):
    L = ['quagmire3-level 1', 'name ' + name, 'start %s %s' % (n(start[0]), n(start[1]))] + floors
    L += ['item %s %s %s' % (t, n(x), n(y)) for t, x, y in items] + ['pad %d %s %s' % (p, n(x), n(y)) for p, x, y in pads]
    open(os.path.join(out, fn), 'w').write('\n'.join(L) + '\n')
drop = join([(30, 70), (96, 70)], arc(96, 92, 22, -90, 0, 8), [(118, 200)], arc(178, 200, 60, 180, 90, 14), [(196, 260)], arc(196, 200, 60, 90, 60, 6))
write('001 The Drop.q3l', 'The Drop', (52, 60), [floor(drop), floor([(480, 240), (560, 240)], True)])
write('002 The Drop - Hard.q3l', 'The Drop: Hard', (52, 60), [floor(drop), floor([(440, 240), (500, 240)], True)])
write('003 Boost Gap.q3l', 'Boost Gap', (40, 320), [floor([(20, 330), (300, 330)]), floor([(420, 330), (620, 330)], True)], items=[('boost', 140, 318)])
hills = [(x, 330 - 40 * math.sin((x - 20) / 95) - 25 * math.sin((x - 20) / 41)) for x in range(20, 571, 10)]
write('004 Hills.q3l', 'Hills', (40, 300), [floor(hills), floor([(0, 470), (640, 470)]), floor([(hills[-1][0], hills[-1][1] + 1), (635, hills[-1][1] + 1)], True)])
# teleporter maze: four ledges you can't jump between; rolling right takes you through the pads to the goal
write('005 Pad Maze.q3l', 'Pad Maze', (40, 400), [
    floor([(20, 410), (200, 410)]), floor([(440, 410), (620, 410)]), floor([(20, 250), (200, 250)]), floor([(440, 250), (620, 250)]),
    floor([(230, 100), (410, 100)], True)],
    # 1-4 lead to the goal; 5 is a trap whose partner hangs over the pit, so jump over it
    pads=[(1, 170, 410), (1, 470, 410), (2, 590, 410), (2, 50, 250), (3, 170, 250), (3, 470, 250), (4, 590, 250), (4, 260, 100),
          (5, 110, 250), (5, 320, 330)])
# rotor: a fuel can, and a goal ledge too high to jump to
write('006 Up and Over.q3l', 'Up and Over', (40, 400), [floor([(20, 410), (620, 410)]), floor([(440, 150), (620, 150)], True)], items=[('fuel', 200, 398)])
print(sorted(os.listdir(out)))
