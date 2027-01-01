import numpy as np, json
from PIL import Image
from skimage import measure, morphology
from skan import Skeleton
m = np.array(Image.open('frontbg4x.png')) > 127
H, W = m.shape; Sc = 4
yy, xx = np.mgrid[0:H, 0:W]
mcx, mcy, mr = (53.67 - 30) * 7 * Sc, (39.74 - 27) * 7 * Sc, 21.6 * 7 * Sc
inmoon = np.hypot(xx - mcx, yy - mcy) < mr + 0.5 * 7 * Sc
# filled moon: contours (even-odd)
moonm = m & inmoon
cs = measure.find_contours(np.pad(moonm, 1).astype(float), 0.5)
polys = []
for c in cs:
    a = measure.approximate_polygon(c, 0.35 * Sc) - 1
    if len(a) >= 3 and (np.ptp(a[:, 0]) > Sc * 0.6 or np.ptp(a[:, 1]) > Sc * 0.6):
        polys.append([(float(x) / Sc, float(y) / Sc) for y, x in a])
# line art: skeleton polylines
lm = m & ~inmoon
sk = morphology.skeletonize(lm)
S = Skeleton(sk)
lines = []
for i in range(S.n_paths):
    c = S.path_coordinates(i)
    if len(c) < 2: continue
    a = measure.approximate_polygon(c.astype(float), 0.3 * Sc)
    lines.append([(float(x) / Sc, float(y) / Sc) for y, x in a])
np_ = sum(len(p) for p in polys); nl = sum(len(l) for l in lines)
print('moon polys', len(polys), 'pts', np_, '| lines', len(lines), 'pts', nl)
json.dump({'polys': polys, 'lines': lines}, open('vec.json', 'w'))
# preview render
from PIL import ImageDraw
im = Image.new('L', (720 * 2, 720 * 2), 0)
# even-odd fill: xor each polygon
acc = np.zeros((1440, 1440), bool)
for p in polys:
    t = Image.new('1', (1440, 1440), 0); ImageDraw.Draw(t).polygon([(x * 2, y * 2) for x, y in p], fill=1)
    acc ^= np.array(t)
im = Image.fromarray((acc * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
for l in lines: d.line([(x * 2, y * 2) for x, y in l], fill=255, width=2)
im.resize((720, 720), Image.BOX).save('vecprev.png')
