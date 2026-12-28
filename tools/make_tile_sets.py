# Quagmire 3: more platform looks. Each new tile set is one of Sammy's five, recoloured (the pixel art kept exactly:
# its shapes, outlines and shading), and goes into src/quagmire_art.inc as sheets tiles6, tiles7 ... (between the
# markers below, so running this again replaces them). Run from the repository's top: python3 tools/make_tile_sets.py
import re, colorsys, numpy as np, sys
SAMMY = 'src/sammy_art.inc'; OUT = 'src/quagmire_art.inc'
def sheets(path):
    t = open(path).read(); out = {}
    for m in re.finditer(r'\{"(\w+)",\s*(\d+),\s*(\d+),\s*(\w+),\s*(\d+)u\}', t):
        name, w, h, arr = m[1], int(m[2]), int(m[3]), m[4]
        body = re.search(r'%s\[\d+\]\s*=\s*\{(.*?)\};' % arr, t, re.S)
        if not body: continue
        v = [int(x) for x in re.sub(r'//[^\n]*', '', body[1]).replace('\n', ' ').split(',') if x.strip()]
        px = []
        for k in range(0, len(v) - 4, 5): px += [v[k + 1:k + 5]] * v[k]
        out[name] = np.array(px[:w * h], np.uint8).reshape(h, w, 4)
    return out
# (source set, name, what each colour becomes): hue in 0-1, how much of the old saturation stays (or a fixed one for the
# greys), and a lift to brightness. Black and white outlines stay as they are.
LOOKS = [   # (source set, name, its first colour, its second): pass-through floors and pillars take the first, solid floors
            #  and rails the second, as Sammy's own sets have two colours (so you can tell which floors stop rocks)
  (1, 'Rust',      (0.06, 0.80, 0.95), (0.58, 0.35, 0.85)),
  (2, 'Sandstone', (0.11, 0.45, 1.05), (0.03, 0.60, 0.85)),
  (3, 'Ice',       (0.52, 0.40, 1.15), (0.62, 0.75, 0.95)),
  (4, 'Gold',      (0.13, 0.90, 1.05), (0.58, 0.15, 1.10)),
  (2, 'Moss',      (0.28, 0.65, 0.90), (0.09, 0.30, 0.80)),
  (5, 'Crimson',   (0.98, 0.85, 0.85), (0.12, 0.20, 1.10)),
  (3, 'Amethyst',  (0.78, 0.75, 0.95), (0.47, 0.60, 1.00)),
]
def region(x, y):                     # which colour a pixel of the sheet takes: 0 the first, 1 the second
    if y < 24 and 29 <= x < 58: return 1                         # the solid floor pieces
    if 82 <= x < 106: return 1                                   # the rail
    return 0
def recolour(a, first, second):
    o = a.copy()
    for y in range(a.shape[0]):
        for x in range(a.shape[1]):
            r, g, b, al = (int(c) for c in a[y, x])
            if al == 0: continue
            h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if v < 0.08 or (s < 0.06 and v > 0.96): continue          # (the outlines)
            hue, sat, val = (first, second)[region(x, y)]
            s2 = sat * (0.55 + 0.45 * v) if s < 0.12 else min(1, 0.25 * s + 0.75 * sat)
            r2, g2, b2 = colorsys.hsv_to_rgb(hue, s2, min(1, v * val))
            o[y, x, :3] = [round(r2 * 255), round(g2 * 255), round(b2 * 255)]
    return o
# ---- (Quagmire 3) seven more, bolder: recoloured the same way, then given a texture over the coloured pixels ----
TEXTURED = [   # (source set, name, first colour, second colour, texture)
  (2, 'Marble',   (0.10, 0.06, 1.25), (0.60, 0.22, 0.95), 'marble'),
  (1, 'Lava',     (0.02, 0.35, 0.45), (0.07, 0.45, 0.40), 'lava'),
  (4, 'Circuit',  (0.48, 0.70, 0.45), (0.85, 0.60, 0.45), 'circuit'),
  (2, 'Checker',  (0.00, 0.00, 1.00), (0.00, 0.75, 0.85), 'checker'),
  (5, 'Bamboo',   (0.22, 0.70, 1.00), (0.12, 0.55, 0.90), 'bamboo'),
  (3, 'Crystal',  (0.55, 0.45, 1.10), (0.83, 0.45, 1.05), 'crystal'),
  (1, 'Rivets',   (0.58, 0.10, 0.95), (0.08, 0.55, 0.80), 'rivets'),
]
def _h(x, y, k=0):                          # a fixed pseudo-random number 0-1 for a pixel
    n = (x * 73856093) ^ (y * 19349663) ^ (k * 83492791); n = (n ^ (n >> 13)) * 1274126177 & 0xffffffff
    return (n & 0xffff) / 65535.0
def _scale(c, f): return [max(0, min(255, round(v * f))) for v in c]
def _mix(c, d, k): return [round(c[i] * (1 - k) + d[i] * k) for i in range(3)]
def texture(o, src, kind):
    import math
    for y in range(o.shape[0]):
        for x in range(o.shape[1]):
            r, g, b, al = (int(v) for v in src[y, x])
            if al == 0: continue
            h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            if v < 0.08 or (s < 0.06 and v > 0.96): continue          # (the outlines stay)
            c = [int(v2) for v2 in o[y, x, :3]]; reg = region(x, y)
            if kind == 'marble':
                w = math.sin(x * 0.55 + y * 1.7 + 4 * _h(x // 4, y // 3, 1))
                c = _scale(c, 0.62) if abs(w) < 0.22 else _scale(c, 0.95 + 0.1 * _h(x, y))
            elif kind == 'lava':
                crack = abs(math.sin(x * 0.42 + 3.0 * math.sin(y * 0.9 + x * 0.13))) < 0.2 or _h(x, y, 2) > 0.94
                if crack: c = _mix([255, 120 + int(90 * _h(x, y, 3)), 20], c, 0.15)
            elif kind == 'circuit':
                if x % 6 == 0 or (y % 4 == 2 and x % 6 < 4): c = [80, 255, 230] if reg == 0 else [255, 110, 220]
                elif (x % 6, y % 4) == (3, 0): c = [255, 255, 160]
            elif kind == 'checker':
                c = _scale(c, 0.45) if ((x // 4) + (y // 2)) % 2 else _mix(c, [255, 255, 255], 0.35)
            elif kind == 'bamboo':
                if x % 7 == 0: c = _scale(c, 0.55)
                elif x % 7 == 1: c = _scale(c, 1.25)
                elif y % 8 == 2: c = _scale(c, 1.12)
            elif kind == 'crystal':
                c = _scale(c, (0.75, 1.0, 1.25)[((x + 2 * y) // 3) % 3])
                if _h(x, y, 4) > 0.93: c = [255, 255, 255]
            elif kind == 'rivets':
                plate = (x % 16 == 0) if x < 58 else (y % 14 == 0)            # (the seams between plates)
                rivet = (x % 8 == 4 and y % 8 in (2, 3)) if x < 58 else (x % 8 == 4 and y % 7 == 3)
                if plate: c = _scale(c, 0.4)
                elif rivet: c = [250, 250, 240]
                else: c = _scale(c, 0.9 + 0.2 * _h(x // 2, y, 5))
            o[y, x, :3] = c
    return o

def rle(a):
    flat = [tuple(p) for p in a.reshape(-1, 4)]; out = []; i = 0
    while i < len(flat):
        j = i
        while j < len(flat) and j - i < 255 and flat[j] == flat[i]: j += 1
        out += [j - i, *flat[i]]; i = j
    return out
# ---- Quagmire 3's own small pictures, drawn here as text (one letter a colour; '.' clear) ----
PAL = {'k': (8, 8, 10), 'y': (255, 206, 40), 'Y': (255, 246, 160), 'o': (176, 118, 16), 'g': (140, 140, 148), 'G': (210, 212, 220),
       'd': (70, 70, 78), 'r': (214, 30, 30), 'w': (246, 246, 240), 'e': (60, 200, 70), 'E': (190, 255, 170), 'b': (40, 40, 46)}
def pic(rows):
    h, w = len(rows), max(len(r) for r in rows); a = np.zeros((h, w, 4), np.uint8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch in PAL: a[y, x] = (*PAL[ch], 255)
    return a
KEY = ['.kkkk........',            # the key (13 x 7): a ring, its shaft and two teeth
       'kyYyyk.......',
       'kYk.kykkkkkkk',
       'ky...yyyyyyYk',
       'kyk.kyokkoyok',
       'koyyok.k.kok.',
       '.kkkk...k.k..']
PADLOCK = ['..kkkkk..',           # the lock on a locked wall (9 x 12)
           '.kGgggGk.',
           '.kg...gk.',
           '.kg...gk.',
           'kkkkkkkkk',
           'kyYyyyyok',
           'kyyykyyok',
           'kyykkkyok',
           'kyyykyyok',
           'kyyykyyok',
           'koooooook',
           'kkkkkkkkk']
TARGET = ['....kkkkkk....',        # a target (14 x 14), then the same lit (struck)
          '..kkrrrrrrkk..',
          '.krrwwwwwwrrk.',
          '.krwwrrrrwwrk.',
          'krrwrrwwrrwrrk',
          'krwwrwwwwrwwrk',
          'krwrrwrrwrrwrk',
          'krwrrwrrwrrwrk',
          'krwwrwwwwrwwrk',
          'krrwrrwwrrwrrk',
          '.krwwrrrrwwrk.',
          '.krrwwwwwwrrk.',
          '..kkrrrrrrkk..',
          '....kkkkkk....']
HUB = ['...kkkkkkk...',            # the carousel's middle (13 x 13): a bolted hub
       '..kdgggggdk..',
       '.kdgGGGGGgdk.',
       'kdgGGgggGGgdk',
       'kgGGgdddgGGgk',
       'kgGgdkkkdgGgk',
       'kgGgdkGkdgGgk',
       'kgGgdkkkdgGgk',
       'kgGGgdddgGGgk',
       'kdgGGgggGGgdk',
       '.kdgGGGGGgdk.',
       '..kdgggggdk..',
       '...kkkkkkk...']
def sprites(S):
    out = [('key', 'the key', pic(KEY)), ('padlock', 'a locked wall\'s lock', pic(PADLOCK)), ('hub', 'the carousel\'s hub', pic(HUB))]
    t0 = pic(TARGET); lit = t0.copy()
    for y in range(lit.shape[0]):
        for x in range(lit.shape[1]):
            c = tuple(lit[y, x, :3])
            if c == PAL['r']: lit[y, x, :3] = PAL['e']
            elif c == PAL['w']: lit[y, x, :3] = PAL['E']
    out.append(('target', 'a target, and lit', np.concatenate([t0, lit], axis=1)))
    n = S['ninja'].copy(); m = {(238, 238, 232): (236, 186, 48), (135, 137, 139): (166, 112, 22), (105, 48, 137): (34, 30, 30), (55, 25, 75): (12, 10, 10)}
    for y in range(n.shape[0]):
        for x in range(n.shape[1]):
            c = tuple(int(v) for v in n[y, x, :3])
            if not n[y, x, 3] or c not in m: continue
            legs = y % 40 >= 24 and c in ((238, 238, 232), (135, 137, 139))      # (his legs dark, so he reads as gold-clad)
            n[y, x, :3] = ((58, 46, 30) if c == (238, 238, 232) else (30, 24, 16)) if legs else m[c]
    out.append(('ninjag', 'the gold ninja (the ninja, recoloured)', n))
    # Hum-Bot: the first Quagmire's robot (its sheet is laid out frame for frame as Sammy's) and its lives icon, its yellow
    # border rusty red as Quagmire 3's (tools/art: the first Quagmire's pictures 137 and 132, with their masks)
    from PIL import Image
    import os
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'art')
    hb = np.array(Image.open(os.path.join(here, 'humbot_robot.png')).convert('RGBA'), np.uint8)
    hb[hb[:, :, 3] == 0] = 0
    out.append(('hbot', 'Hum-Bot, the first Quagmire\'s robot', hb))
    mi = np.array(Image.open(os.path.join(here, 'humbot_misc.png')).convert('RGBA'), np.uint8)[0:32, 4:29].copy()
    mi[mi[:, :, 3] == 0] = 0
    yellow = (mi[:, :, 0] > 200) & (mi[:, :, 1] > 200) & (mi[:, :, 2] < 80) & (mi[:, :, 3] > 0)
    mi[yellow, 0], mi[yellow, 1], mi[yellow, 2] = 168, 58, 36
    out.append(('hbicon', 'Hum-Bot in the lives counter', mi))
    return out

if __name__ == '__main__':
    S = sheets(SAMMY); made = []
    for k, (src, name, c1, c2) in enumerate(LOOKS):
        made.append(('tiles%d' % (6 + k), name, recolour(S['tiles%d' % src], c1, c2)))
    for k, (src, name, c1, c2, kind) in enumerate(TEXTURED):
        made.append(('tiles%d' % (6 + len(LOOKS) + k), name, texture(recolour(S['tiles%d' % src], c1, c2), S['tiles%d' % src], kind)))
    made += sprites(sheets(OUT))
    if '--preview' in sys.argv:
        np.save('/tmp/tilesets.npy', np.stack([S['tiles%d' % n] for n in range(1, 6)] + [m[2] for m in made if m[0].startswith('tiles')])); sys.exit()
    t = open(OUT).read()
    t = re.sub(r'\n// \(tile sets begin\).*?// \(tile sets end\)\n', '\n', t, flags=re.S)
    block = ['', '// (tile sets begin) Quagmire 3\'s own platform looks, made by tools/make_tile_sets.py from Sammy\'s five']
    for nm, label, a in made:
        v = rle(a); block.append('// %s' % label); block.append('static const unsigned char kQuagArt_%s[%d] = {' % (nm, len(v)))
        for i in range(0, len(v), 40): block.append('  ' + ','.join(map(str, v[i:i + 40])) + ',')
        block.append('};')
    block.append('// (tile sets end)')
    i = t.index('static const ArtSheet kQuagArtSheets[]'); t = t[:i] + '\n'.join(block) + '\n' + t[i:]
    m = re.search(r'static const ArtSheet kQuagArtSheets\[\] = \{(.*?)\};\nstatic const int kQuagArtCount = (\d+);', t, re.S)
    ents = [e for e in re.findall(r'\{"\w+",[^}]*\}', m[1]) if not re.match(r'\{"(tiles\d+|key|padlock|hub|target|ninjag|hbot|hbicon)"', e)]
    for nm, label, a in made: ents.append('{"%s", %d, %d, kQuagArt_%s, %du}' % (nm, a.shape[1], a.shape[0], nm, len(rle(a))))
    t = t[:m.start()] + 'static const ArtSheet kQuagArtSheets[] = { ' + ',\n    '.join(ents) + ' };\nstatic const int kQuagArtCount = %d;' % len(ents) + t[m.end():]
    open(OUT, 'w').write(t)
    print('made:', ', '.join(nm for nm, label, _ in made))
