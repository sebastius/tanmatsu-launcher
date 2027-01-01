import json, numpy as np, math, sys
V = json.load(open('vec.json'))
U = 4  # units per screen pixel
def q(p): return (int(round(p[0] * U)), int(round(p[1] * U)))
# merge line paths that meet end to end and run on straight
lines = [list(map(tuple, l)) for l in V['lines']]
def key(p): return (round(p[0] * 2), round(p[1] * 2))
from collections import defaultdict
ends = defaultdict(list)
for i, l in enumerate(lines):
    ends[key(l[0])].append((i, 0)); ends[key(l[-1])].append((i, 1))
alive = [True] * len(lines)
def dirv(l, e):
    a, b = (l[0], l[min(2, len(l) - 1)]) if e == 0 else (l[-1], l[max(-3, -len(l))])
    v = np.subtract(b, a); n = np.linalg.norm(v); return v / n if n else v
changed = True
while changed:
    changed = False
    for k, lst in list(ends.items()):
        lst[:] = [(i, e) for i, e in lst if alive[i]]
        best = None
        for x in range(len(lst)):
            for y in range(x + 1, len(lst)):
                (i, ei), (j, ej) = lst[x], lst[y]
                if i == j: continue
                c = -np.dot(dirv(lines[i], ei), dirv(lines[j], ej))
                if c > 0.7 and (best is None or c > best[0]): best = (c, lst[x], lst[y])
        if best:
            _, (i, ei), (j, ej) = best
            a = lines[i] if ei == 1 else lines[i][::-1]
            b = lines[j] if ej == 0 else lines[j][::-1]
            lines[i] = a + b[1:]; alive[j] = False
            lst.remove((i, ei)); lst.remove((j, ej))
            # re-register the new ends of i
            for kk in (key(lines[i][0]), key(lines[i][-1])):
                ends[kk] = [(ii, ee) for ii, ee in ends[kk] if ii not in (i, j)]
            ends[key(lines[i][0])].append((i, 0)); ends[key(lines[i][-1])].append((i, 1))
            changed = True
lines = [l for l, a in zip(lines, alive) if a]
def encode(paths):
    out = bytearray()
    for p in paths:
        pts = [q(p[0])]
        for pt in p[1:]:
            t = q(pt); lx, ly = pts[-1]
            n = max(1, math.ceil(max(abs(t[0] - lx), abs(t[1] - ly)) / 127))
            for s in range(1, n + 1):
                pts.append((lx + round((t[0] - lx) * s / n), ly + round((t[1] - ly) * s / n)))
        pts = [pts[0]] + [p2 for p1, p2 in zip(pts, pts[1:]) if p1 != p2]
        if len(pts) < 2: continue
        out += len(pts).to_bytes(2, 'little') + pts[0][0].to_bytes(2, 'little', signed=True) + pts[0][1].to_bytes(2, 'little', signed=True)
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            out += (bx - ax).to_bytes(1, 'little', signed=True) + (by - ay).to_bytes(1, 'little', signed=True)
    return out
P = encode([p + [p[0]] for p in V['polys']]); L = encode(lines)
print('lines', len(lines), 'poly bytes', len(P), 'line bytes', len(L), file=sys.stderr)
def arr(name, b):
    s = 'static const uint8_t %s[%d] = {\n' % (name, len(b))
    for i in range(0, len(b), 24): s += '    ' + ', '.join(str(x) for x in b[i:i + 24]) + ',\n'
    return s + '};\n'
src = '''// The WHY2025 badge's front panel art for the "Front" background: the moon, its rings and the wireframe head from the
// front panel's silkscreen (MIT licence, Team:Badge, source/Hardware/Frontpanel), laid out for a 720 x 720 screen, with
// the parts the display hides completed. Generated; paths are a point count (uint16), a start point (int16 x, y) and
// steps (int8 dx, dy), in quarters of a pixel.
#pragma once
#include <stdint.h>

#define WHY_FRONT_UNITS 4
#define WHY_FRONT_SIZE  720
'''
src += '// Filled with the even-odd rule\n' + arr('why_front_fill', P) + '// Drawn as lines\n' + arr('why_front_lines', L)
open(sys.argv[1], 'w').write(src)
