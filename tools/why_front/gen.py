# Builds the WHY2025 front panel background: the real silkscreen art (MIT, Team:Badge) recomposed for a square
# screen, with the parts hidden behind the display completed: the moon, its rings and the top of the head.
import json, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

K = 28  # pixels per mm while drawing (4x the screen scale of 7 px/mm)
S = 7
OUT = 720
CLIP = (40.0, 35.0, 109.95, 105.0)  # the art is cut away inside this rectangle (the display)
MOON = (53.67, 39.74, 21.6)
RINGS = [(53.19, 39.53, 23.26), (53.31, 39.93, 27.58), (53.23, 39.58, 36.80)]
LW = 0.17  # line width of the art, mm

P = json.load(open("silk.json"))
BW, BH = 92, 150  # board canvas from (29, 26)


def to_px(x, y):
    return ((x - 29) * K, (y - 26) * K)


silk = Image.new("L", (BW * K, BH * K), 0)
d = ImageDraw.Draw(silk)
for pts in P:
    d.polygon([to_px(x, y) for x, y in pts], fill=255)
a = np.array(silk) > 127
H, W = a.shape
yy, xx = np.mgrid[0:H, 0:W]
bx = xx / K + 29
by = yy / K + 26
frame = (((bx > 37.6) & (bx < 38.25) & (by > 28.5) & (by < 107.4)) | ((bx > 111.65) & (bx < 112.3) & (by > 28.5) & (by < 107.4))
         | ((by > 28.55) & (by < 29.2) & (bx > 37.5) & (bx < 112.4)) | ((by > 106.7) & (by < 107.35) & (bx > 37.5) & (bx < 112.4))
         | ((bx > 99) & (bx < 111.6) & (by > 29.3) & (by < 34.9)))  # the window and its buttons
text = (bx < 77) & (by > 167)
dots = np.hypot(bx - 117.5, by - 172.5) < 2.2
art = a & ~frame & ~text & ~dots


def runs(v):
    dd = np.diff(np.r_[0, v.astype(int), 0]); s = np.nonzero(dd == 1)[0]; e = np.nonzero(dd == -1)[0]
    return list(zip(s, e))


def bridge(art, lo, hi, a0, a1, horizontal):
    # Fill the gap the window frame leaves where it crossed the art: join runs on both sides of the band
    A = art if horizontal else art.T
    i0 = int(np.floor((lo - (26 if horizontal else 29)) * K)) - 1
    i1 = int(np.ceil((hi - (26 if horizontal else 29)) * K)) + 1
    j0 = int((a0 - (29 if horizontal else 26)) * K); j1 = int((a1 - (29 if horizontal else 26)) * K)
    above = A[i0, j0:j1]; below = A[i1, j0:j1]
    both = above & below
    A[i0:i1 + 1, j0:j1] |= both[None, :]
    ra = [((s + e) / 2, e - s) for s, e in runs(above) if e - s < 0.5 * K]
    rb = [((s + e) / 2, e - s) for s, e in runs(below) if e - s < 0.5 * K]
    img = Image.fromarray((A[i0:i1 + 1, j0:j1] * 255).astype(np.uint8))
    dr = ImageDraw.Draw(img)
    used = set()
    for ca, wa in ra:
        if not rb:
            break
        j = int(np.argmin([abs(cb - ca) for cb, _ in rb]))
        cb, wb = rb[j]
        if abs(cb - ca) < 0.8 * K:
            dr.line([(ca, 0), (cb, i1 - i0)], fill=255, width=max(1, int(round((wa + wb) / 2))))
    A[i0:i1 + 1, j0:j1] = np.array(img) > 127
    return A if horizontal else A.T


art = bridge(art, 28.55, 29.2, 37.5, 99.0, True)
art = bridge(art, 106.7, 107.35, 37.5, 112.4, True)
art = bridge(art, 37.6, 38.25, 28.5, 107.4, False)
art = bridge(art, 111.65, 112.3, 35.0, 107.4, False)
inside_clip = (bx > CLIP[0]) & (bx < CLIP[2]) & (by > CLIP[1]) & (by < CLIP[3])

# ---- Completion layer, in board coordinates, drawn only inside the clip ----
comp = Image.new("L", (BW * K, BH * K), 0)
cd = ImageDraw.Draw(comp)
rng = np.random.default_rng(2025)


LINES = []


def line(pts, w=LW):
    LINES.append(([(float(x), float(y)) for x, y in pts], w))
    cd.line([to_px(x, y) for x, y in pts], fill=255, width=max(1, int(round(w * K))), joint="curve")



# The moon: a white disc with dark maria, craters with bright rims, darker towards the left limb
mx, my, mr = MOON
moon = Image.new("L", (BW * K, BH * K), 0)
md = ImageDraw.Draw(moon)
X0, Y0 = to_px(mx - mr, my - mr)
X1, Y1 = to_px(mx + mr, my + mr)
md.ellipse((X0, Y0, X1, Y1), fill=255)
mm = np.array(moon) > 127
# smooth noise for the maria
def noise(scale, seed):
    g = np.random.default_rng(seed).random((int(BH / scale) + 3, int(BW / scale) + 3))
    im = Image.fromarray((g * 255).astype(np.uint8)).resize((BW * K, BH * K), Image.BICUBIC)
    return np.array(im) / 255.0
n = 0.45 * noise(5, 1) + 0.35 * noise(2.0, 2) + 0.2 * noise(0.8, 3)
rr = np.hypot(bx - mx, by - my) / mr
limb = np.clip((-(bx - mx) / mr), 0, 1)  # darker to the left
dark = (n + 0.62 * limb ** 1.3 + 0.2 * rr ** 4) > 0.64
body = mm & ~dark
body &= ~((rr > 0.955) & (rr < 0.985))  # a thin dark line inside the rim
mimg = Image.fromarray((body * 255).astype(np.uint8))
mdraw = ImageDraw.Draw(mimg)
for i in range(160):
    rad = mr * np.sqrt(rng.random()) * 0.95
    ang = rng.random() * 2 * np.pi
    cx, cy = mx + rad * np.cos(ang), my + rad * np.sin(ang)
    size = (0.2 + 1.8 * rng.random() ** 3)
    fore = np.sqrt(max(0.08, 1 - (rad / mr) ** 2))  # squashed towards the limb
    a1, a2 = size, size * fore
    t = np.linspace(0, 2 * np.pi, 60)
    ca, sa = np.cos(ang), np.sin(ang)
    ex = cx + a2 * np.cos(t) * ca - a1 * np.sin(t) * sa
    ey = cy + a2 * np.cos(t) * sa + a1 * np.sin(t) * ca
    poly = [to_px(x, y) for x, y in zip(ex, ey)]
    mdraw.polygon(poly, fill=0)
    inner = [to_px(cx + 0.72 * (x - cx) + 0.12 * size * ca, cy + 0.72 * (y - cy) + 0.12 * size * sa) for x, y in zip(ex, ey)]
    mdraw.line(inner + inner[:1], fill=255, width=max(2, int(0.13 * K)))
moon_arr = (np.array(mimg) > 127) & mm

# ---- The top of the head: a patch between the cut edges and a new silhouette ----
def crossings_row(y, x0, x1):
    r = a[int(round((y - 26) * K)), int((x0 - 29) * K):int((x1 - 29) * K)].astype(int)
    dd = np.diff(np.r_[0, r, 0]); s = np.nonzero(dd == 1)[0]; e = np.nonzero(dd == -1)[0]
    return [x0 + (si + ei - 1) / 2 / K for si, ei in zip(s, e)]
def crossings_col(x, y0, y1):
    r = a[int((y0 - 26) * K):int((y1 - 26) * K), int(round((x - 29) * K))].astype(int)
    dd = np.diff(np.r_[0, r, 0]); s = np.nonzero(dd == 1)[0]; e = np.nonzero(dd == -1)[0]
    return [y0 + (si + ei - 1) / 2 / K for si, ei in zip(s, e)]
def direction(px, py, outward):
    # principal direction of the art near a crossing, pointing into the cut
    m = art & (np.hypot(bx - px, by - py) < 0.9)
    m &= ((bx - px) * outward[0] + (by - py) * outward[1]) > 0.05
    if m.sum() < 8:
        return (-outward[0], -outward[1])
    X = bx[m] - px; Y = by[m] - py
    c = np.cov(np.vstack([X, Y])); w, v = np.linalg.eigh(c); dv = v[:, 1]
    if dv[0] * outward[0] + dv[1] * outward[1] > 0:
        dv = -dv
    return (dv[0], dv[1])

yb, xr = CLIP[3] + 0.12, CLIP[2] + 0.12
bottom = crossings_row(yb, 76, CLIP[2])
right = crossings_col(xr, 73.5, CLIP[3])
F = (bottom[0], CLIP[3])          # the forehead outline at the cut
T = (CLIP[2], right[0])           # the crown outline at the cut
C = (CLIP[2], CLIP[3])
dF = (-0.06, -0.998); dT = (-0.9998, -0.02)
# silhouette: a cubic from F (going up along the forehead) to T (arriving along the crown)
L1, L2 = 17.0, 17.0
S0 = np.array(F); S1 = S0 + L1 * np.array(dF); S3 = np.array(T); S2 = S3 + L2 * np.array(dT)
def sil(t):
    t = np.asarray(t)[..., None]
    return (1 - t) ** 3 * S0 + 3 * (1 - t) ** 2 * t * S1 + 3 * (1 - t) * t ** 2 * S2 + t ** 3 * S3
TQ = 0.42
Q = sil(TQ)
def left(v):   return sil(TQ * v)               # F -> Q
def top(u):    return sil(TQ + (1 - TQ) * u)    # Q -> T
def bot(u):    return (1 - u)[..., None] * np.array(F) + u[..., None] * np.array(C)
def rgt(v):    return (1 - v)[..., None] * np.array(C) + v[..., None] * np.array(T)
def coons(u, v):
    u = np.asarray(u, float); v = np.asarray(v, float)
    Lc = (1 - v)[..., None] * bot(u) + v[..., None] * top(u) + (1 - u)[..., None] * left(v) + u[..., None] * rgt(v)
    B = ((1 - u) * (1 - v))[..., None] * np.array(F) + (u * (1 - v))[..., None] * np.array(C) \
        + ((1 - u) * v)[..., None] * Q + (u * v)[..., None] * np.array(T)
    return Lc - B

def blend_start(path, p0, d0, n=0.4):
    # start the path at p0 heading d0, easing into the patch's own course
    path = np.array(path); m = len(path); j = max(2, int(m * n))
    own = path[3] - path[0]; own /= (np.linalg.norm(own) + 1e-9)
    d0 = 0.5 * np.array(d0) + 0.5 * own; d0 /= (np.linalg.norm(d0) + 1e-9)
    p3 = path[j]; t3 = path[min(j + 1, m - 1)] - path[j - 1]; t3 /= (np.linalg.norm(t3) + 1e-9)
    L = np.linalg.norm(p3 - p0) / 3
    t = np.linspace(0, 1, j + 1)[:, None]
    b = (1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * (p0 + L * np.array(d0)) + 3 * (1 - t) * t ** 2 * (p3 - L * t3) + t ** 3 * p3
    return np.vstack([b, path[j + 1:]])

ts = np.linspace(0, 1, 200)
# lines coming up through the bottom cut run to the silhouette
for x in bottom[1:]:
    u = (x - F[0]) / (C[0] - F[0])
    path = coons(np.full_like(ts, u), ts)
    d0 = direction(x, yb, (0, 1))
    line(blend_start(path, np.array([x, CLIP[3]]), d0))
# lines coming in through the right cut run to the forehead outline
for y in right[1:]:
    v = (C[1] - y) / (C[1] - T[1])
    path = coons(1 - ts, np.full_like(ts, v))
    d0 = np.array(direction(xr, y, (1, 0)))
    if d0[0] > -0.5:  # not heading into the patch: a crossing line picked up, not this one
        d0 = path[3] - path[0]
    line(blend_start(path, np.array([CLIP[2], y]), d0))
# the outline itself, doubled like the originals
tt = np.linspace(0, 1, 300)
s = sil(tt)
line(s, 0.2)
nrm = np.stack([-(np.gradient(s[:, 1])), np.gradient(s[:, 0])], 1); nrm /= np.linalg.norm(nrm, axis=1)[:, None]
for off in (0.35, 0.7):
    line(s + off * nrm, 0.15)

comp_arr = np.array(comp) > 127
head_region = None
# keep the completion inside the clip; rings stay off the moon disc
comp_arr &= inside_clip
ring_mask = np.hypot(bx - mx, by - my) > mr + 0.6
ring_only = Image.new("L", (BW * K, BH * K), 0)
rd = ImageDraw.Draw(ring_only)
for cx, cy, r in RINGS:
    R0 = to_px(cx - r, cy - r); R1 = to_px(cx + r, cy + r)
    rd.ellipse((*R0, *R1), outline=255, width=int(0.16 * K))
ring_arr = (np.array(ring_only) > 127) & inside_clip & ring_mask
# the head patch without the rings
head_arr = comp_arr & ~(np.array(ring_only) > 127)

# let the original's edge run on a little into the new part (smoothly varying lengths), so no straight seam shows
def smooth1d(n, sd, step_mm=0.8):
    pts = np.random.default_rng(sd).random(int(n / (step_mm * K)) + 3)
    return np.interp(np.arange(n) / (step_mm * K), np.arange(len(pts)), pts)
iy = int(round((CLIP[1] - 26) * K)); ix = int(round((CLIP[0] - 29) * K))
ext = np.zeros_like(a)
lens = (0.2 + smooth1d(W, 7)) * 1.6 * K
for x in np.nonzero(art[iy - 2, :])[0]:
    ext[iy - 2:iy + int(lens[x]), x] = True
lens = (0.2 + smooth1d(H, 8)) * 1.6 * K
for y in np.nonzero(art[:, ix - 2])[0]:
    ext[y, ix - 2:ix + int(lens[y])] = True
ext &= mm & (np.hypot(bx - mx, by - my) < mr * 0.99)
# the new texture begins where the run-on ends
startx = np.zeros_like(a)
ly = iy + ((0.2 + smooth1d(W, 7)) * 1.6 * K).astype(int)
lx = ix + ((0.2 + smooth1d(H, 8)) * 1.6 * K).astype(int)
startx = (yy >= ly[None, :]) & (xx >= lx[:, None])
moon_part = (moon_arr & startx & inside_clip) | ext
top_layer = art | ring_arr | moon_part  # moon, rings
head_layer = art | head_arr

# ---- Compose the screen ----
# moon layer: board (30, 27) at the top left; head layer: board right edge at the screen's right edge
def place(layer_mask, region, dx_mm, dy_mm):
    m = layer_mask & region
    img = Image.fromarray((m * 255).astype(np.uint8))
    # board mm -> screen px at 4x: (x - 29) * K = canvas px; screen4 = (x - x0) * K
    return img, dx_mm, dy_mm

screen = Image.new("L", (OUT * 4, OUT * 4), 0)
top_region = (by < 80) & (bx < 99.5)
head_region = (by > 72) & (bx > 68)
# board x for screen x = 0: 30 (moon layer); head layer board x for screen right edge: 121
def paste(mask, x0, y0):
    img = Image.fromarray((mask * 255).astype(np.uint8))
    ox = int(round((29 - x0) * K)); oy = int(round((26 - y0) * K))
    screen.paste(img, (ox, oy), img)
paste(top_layer & top_region, 30.0, 27.0)
HX0 = 121 - OUT / S
HY0 = 74.0 - 140 / S
paste(head_layer & head_region, HX0, HY0)
screen.save("frontbg4x.png")
out = screen.resize((OUT, OUT), Image.BOX)
out.save("frontbg.png")
print("F", F, "T", T, "dF", dF, "dT", dT, "bottom", len(bottom), "right", len(right))

# ---- For the screen behind the window: everything inside the clip, in board mm ----
import pickle
ring_lines = []
for cx, cy, r in RINGS:
    t = np.linspace(0, 2 * np.pi, 2000)
    ring_lines.append(list(zip(cx + r * np.cos(t), cy + r * np.sin(t))))
pickle.dump({"art": art, "moon": moon_part & inside_clip, "K": K, "origin": (29, 26), "clip": CLIP, "moon_circle": MOON,
             "head_lines": [l for l, w in LINES], "ring_lines": ring_lines}, open("window.pkl", "wb"))
