import json, numpy as np
from PIL import Image, ImageDraw
V = json.load(open("window.json")); S = json.load(open("silk.json"))
PX = 720 / 71.93; CX, CY = 75, 70
k = 4  # supersample
def scr(x, y): return (((x - CX) * PX + 360) * k, ((y - CY) * PX + 360) * k)
# screen alone
def screen_img():
    acc = np.zeros((720 * k, 720 * k), bool)
    for p in V["polys"]:
        t = Image.new("1", acc.shape[::-1], 0); ImageDraw.Draw(t).polygon([scr(*q) for q in p], fill=1); acc ^= np.array(t)
    im = Image.fromarray((acc * 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    for l in V["lines"]: d.line([scr(*q) for q in l], fill=255, width=k)
    return im.resize((720, 720), Image.BOX)
sc = screen_img(); sc.save("window_screen.png")
# the badge: panel art with the screen in its window (screen tinted green to tell them apart)
B = 6  # px per mm for the overview
W, H = int(92 * B), int(150 * B)
pan = Image.new("L", (W * 2, H * 2), 0); d = ImageDraw.Draw(pan)
for p in S: d.polygon([((x - 29) * B * 2, (y - 26) * B * 2) for x, y in p], fill=255)
pan = pan.resize((W, H), Image.BOX).convert("RGB")
half = 71.93 / 2
x0 = int(round((CX - half - 29) * B)); y0 = int(round((CY - half - 26) * B)); n = int(round(71.93 * B))
s2 = sc.resize((n, n), Image.BOX)
a = np.array(s2) / 255.0
col = np.zeros((n, n, 3)); col[..., 0] = 10 + 90 * a; col[..., 1] = 30 + 225 * a; col[..., 2] = 20 + 110 * a
pan.paste(Image.fromarray(col.astype(np.uint8)), (x0, y0))
pan.crop((0, 0, W, int(115 * B))).save("window_badge.png")
