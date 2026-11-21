"""El escultor, phase 4 (take 3): the statue from a real photo, at the panel's full resolution (twice the
detail of the pixel-art scene round it). The Getty "Statue of a Victorious Youth" (photo CC0, J. Paul Getty
Museum) is cut out of its grey background; its shading, smoothed so the bronze's patina does not turn into
noise, becomes warm marble; it stands in a rock that hides its broken ankles, and the olive crown it was
putting on is painted back (marble, or gold for the apotheosis). Also the rough block, at the same scale.
Writes estatua.png, estatua_oro.png and bloque.png, 128 x 208."""
from PIL import Image, ImageFilter, ImageDraw
import math, os, random

OUT = os.path.dirname(os.path.abspath(__file__))
IMG = os.path.join(OUT, "img")
SRC = os.path.join(OUT, "fotos", "atleta_victorioso_getty.jpg")
SRC_FEET = os.path.join(OUT, "fotos", "diadumeno_met.jpg")   # the Met Diadoumenos (photo CC0): its feet
W, H = 128, 208
STOPS = [(0.0, (70, 38, 30)), (0.25, (138, 88, 70)), (0.5, (196, 148, 122)), (0.72, (228, 192, 164)), (0.9, (246, 222, 198)), (1.0, (255, 242, 226))]
GOLD = [(120, 70, 18), (190, 128, 36), (236, 186, 72), (255, 230, 140)]
ROCK = [(86, 52, 42), (120, 80, 64), (156, 112, 92), (188, 146, 120)]


def ramp(v):
    v = min(max(v, 0), 1)
    for (a, ca), (b, cb) in zip(STOPS, STOPS[1:]):
        if v <= b:
            t = (v - a) / (b - a)
            return tuple(round(ca[i] + (cb[i] - ca[i]) * t) for i in range(3))
    return STOPS[-1][1]


def cutout():
    im = Image.open(SRC).convert("RGB")
    w, h = im.size
    p = im.load()
    mask = Image.new("L", (w, h), 0)
    m = mask.load()
    for y in range(h):
        l = [p[x, y] for x in range(0, 30)] + [p[x, y] for x in range(w - 30, w)]
        bg = [sorted(c[i] for c in l)[len(l) // 2] for i in range(3)]
        for x in range(w):
            r, g, b = p[x, y]
            d = abs(r - bg[0]) + abs(g - bg[1]) + abs(b - bg[2])
            m[x, y] = 255 if d > 46 or max(r, g, b) - min(r, g, b) > 22 else 0
    mask = mask.filter(ImageFilter.MedianFilter(7))
    m = mask.load()
    for y in range(int(h * 0.86), h):          # the steel rod under the statue
        for x in range(w):
            r, g, b = p[x, y]
            if max(r, g, b) - min(r, g, b) < 14:
                m[x, y] = 0
    # fill the holes (patina the colour of the background): whatever the outside cannot reach is figure
    filled = mask.copy()
    pad = Image.new("L", (w + 2, h + 2), 0)
    pad.paste(filled, (1, 1))
    ImageDraw.floodfill(pad, (0, 0), 128)
    pp = pad.load()
    m = mask.load()
    for y in range(h):
        for x in range(w):
            if pp[x + 1, y + 1] != 128:
                m[x, y] = 255
    box = mask.getbbox()
    return im.crop(box), mask.crop(box)


# the Diadoumenos' feet, traced by hand on the photo (they touch the tree-trunk support and the plinth,
# both the same marble, so they cannot be cut out by colour): front foot, flat; back foot, heel up
FEET = {
    "front": dict(poly=[(447, 975), (493, 975), (500, 1015), (514, 1048), (522, 1078), (516, 1094), (470, 1097), (430, 1094), (410, 1086),
                        (414, 1072), (437, 1058), (444, 1030)], ankle=(447, 493, 975)),
    "back": dict(poly=[(590, 950), (638, 950), (646, 985), (668, 1012), (698, 1032), (704, 1048), (690, 1052), (660, 1040), (628, 1020),
                       (604, 1004), (592, 985)], ankle=(590, 638, 950)),
}


def foot(name, ankle_w, vt=None):
    """one foot, as marble, scaled so its ankle is ankle_w px wide; returns the image and the ankle's left x"""
    im = Image.open(SRC_FEET).convert("RGB")
    f = FEET[name]
    m = Image.new("L", im.size, 0)
    ImageDraw.Draw(m).polygon(f["poly"], fill=255)
    box = m.getbbox()
    im, m = im.crop(box), m.crop(box)
    k = ankle_w / (f["ankle"][1] - f["ankle"][0])
    w, h = max(1, round(im.width * k)), max(1, round(im.height * k))
    lum = im.convert("L").filter(ImageFilter.GaussianBlur(3)).resize((w, h), Image.LANCZOS)
    a = m.filter(ImageFilter.GaussianBlur(1.5)).resize((w, h), Image.LANCZOS)
    L, A = lum.load(), a.load()
    vals = sorted(L[x, y] for y in range(h) for x in range(w) if A[x, y] > 128)
    lo, hi = vals[len(vals) // 20], vals[len(vals) * 19 // 20]
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    q = out.load()
    V = {}
    for y in range(h):
        for x in range(w):
            if A[x, y] > 20:
                V[x, y] = 0.22 + 0.78 * min(max((L[x, y] - lo) / max(1, hi - lo), 0), 1) ** 0.8
    if vt is not None and V:                    # the same tone as the leg it joins (its top rows)
        top = [v for (x, y), v in V.items() if y < h * 0.25]
        shift = vt - sum(top) / len(top)
        V = {k: v + shift for k, v in V.items()}
    for (x, y), v in V.items():
        q[x, y] = ramp(v) + (A[x, y],)
    return out, round((f["ankle"][0] - box[0]) * k)


def statue(gold=False):
    im, mask = cutout()
    th = 160                                    # the figure down to the broken ankles; feet and plinth below
    tw = round(im.width * th / im.height)
    # smooth the patina away before reducing, keep the big forms of the body
    lum = im.convert("L").filter(ImageFilter.GaussianBlur(5)).resize((tw, th), Image.LANCZOS)
    det = im.convert("L").filter(ImageFilter.GaussianBlur(2)).resize((tw, th), Image.LANCZOS)
    a = mask.filter(ImageFilter.GaussianBlur(1.2)).resize((tw, th), Image.LANCZOS)
    L, D, A = lum.load(), det.load(), a.load()
    vals = sorted(L[x, y] for y in range(th) for x in range(tw) if A[x, y] > 128)
    lo, hi = vals[len(vals) // 25], vals[len(vals) * 24 // 25]
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    q = out.load()
    ox, oy = (W - tw) // 2 + 4, 4
    VF = {}
    for y in range(th):
        for x in range(tw):
            al = A[x, y]
            if al < 20:
                continue
            v = (0.75 * L[x, y] + 0.25 * D[x, y] - lo) / max(1, hi - lo)
            v = 0.18 + 0.82 * min(max(v, 0), 1) ** 0.75
            # light from the upper left, as in the rest of the scene: a little more on the left
            v += (0.5 - x / tw) * 0.10
            if y > th * 0.7:                     # patina blotches on the shins: no black holes
                v = max(v, 0.34)
            VF[ox + x, oy + y] = v
            q[ox + x, oy + y] = ramp(v) + (al,)
    # little holes left in the legs (patina cut out with the background): fill them from the sides
    for y in range(oy + int(th * 0.6), oy + th):
        for x in range(2, W - 2):
            if q[x, y][3] < 128:
                lft = [q[x - k, y] for k in (1, 2, 3) if x - k >= 0 and q[x - k, y][3] > 200]
                rgt = [q[x + k, y] for k in (1, 2, 3) if x + k < W and q[x + k, y][3] > 200]
                if lft and rgt:
                    c = [(lft[0][i] + rgt[0][i]) // 2 for i in range(3)]
                    q[x, y] = tuple(c) + (255,)
                    VF[x, y] = VF.get((x - 1, y), 0.5)
    d = ImageDraw.Draw(out)
    # the feet from the Diadoumenos, under each ankle: find the two legs on the figure's last rows
    # each leg, from the bottom up, until it is at least 6 px wide: that is where its foot goes (the
    # broken tips below are covered by the foot)
    def runs_at(y):
        rs = []
        for x in range(W):
            if q[x, y][3] > 128:
                if rs and x == rs[-1][1] + 1:
                    rs[-1][1] = x
                else:
                    rs.append([x, x])
        return rs
    legs = []
    bottom = oy + th - 1
    for side in (0, 1):
        for y in range(bottom, bottom - 40, -1):
            rs = [r for r in runs_at(y) if r[1] - r[0] >= 5]
            if len(rs) >= 2:
                legs.append((rs[0] if side == 0 else rs[-1], y))
                break
            if len(rs) == 1 and y < bottom - 25:
                legs.append((rs[0], y))
                break
    plinth_top = 0
    placed = []
    for ((x0, x1), y), name in zip(legs, ("front", "back")):
        aw = x1 - x0 + 2
        near = [VF[x, yy] for yy in range(y - 6, y) for x in range(x0, x1 + 1) if (x, yy) in VF]
        fim, ax = foot(name, aw, sum(near) / len(near) if near else None)
        fx, fy = round((x0 + x1) / 2 - ax - aw / 2), y - 2
        placed.append((fim, fx, fy))
        plinth_top = max(plinth_top, fy + fim.height - 3)
    # a round marble plinth like the Diadoumenos', lit from the left
    py0, ph, cx0, rx = plinth_top - 4, 22, W // 2 + 2, 52
    random.seed(5)
    for y in range(py0, min(H, py0 + ph + 12)):
        for x in range(cx0 - rx, cx0 + rx + 1):
            u = (x - cx0) / rx
            if abs(u) > 1:
                continue
            ey = math.sqrt(1 - u * u) * 7                         # the ellipse of the top face
            if y < py0 + 7 - ey:
                continue
            top = y < py0 + 7 + ey
            if not top and y > py0 + ph + ey:
                continue
            v = (0.82 - 0.25 * (u + 1) / 2) if top else (0.66 - 0.42 * (u + 1) / 2) * (1 - 0.15 * (y - py0) / ph)
            v += random.uniform(-0.03, 0.03)
            if not top and abs(y - (py0 + 7 + ey + 4)) < 1:     # a moulding round the side
                v -= 0.12
            if q[x, y][3] < 200:                                 # not over the legs
                q[x, y] = ramp(v) + (255,)
    for fim, fx, fy in placed:                                   # the feet, standing on the plinth
        out.alpha_composite(fim, (fx, fy))
    q = out.load()                                                # (compositing replaced the pixels)
    # the olive crown on his head
    hp = [(x, y) for y in range(oy, oy + 34) for x in range(W) if q[x, y][3] > 128]
    top = min(y for x, y in hp)
    row = [x for x, y in hp if y == top + 10]
    hx = (min(row) + max(row)) / 2
    hy = top + 7
    C = GOLD if gold else [ramp(0.42), ramp(0.6), ramp(0.8), ramp(0.95)]
    for i in range(15):
        a2 = math.pi * 0.95 + i / 14 * math.pi * 1.1
        x, y = hx + math.cos(a2) * 11, hy + math.sin(a2) * 4.4 + 2
        ang = a2 + math.pi / 2 + (0.5 if i % 2 else -0.5)
        pts = [(x + math.cos(ang) * 3.4, y + math.sin(ang) * 3.4 * 0.7), (x - math.sin(ang) * 1.5, y + math.cos(ang) * 1.5),
               (x - math.cos(ang) * 3.4, y - math.sin(ang) * 3.4 * 0.7), (x + math.sin(ang) * 1.5, y - math.cos(ang) * 1.5)]
        d.polygon(pts, fill=C[0] + (255,))
        d.polygon([(px + (0.6 if j % 2 else 0), py - 0.5) for j, (px, py) in enumerate(pts)], fill=(C[2] if i % 2 else C[3]) + (255,))
    return out


def block():
    """the rough block at the same scale: lit from the left, the right face in shade, grain, marks, cracks"""
    random.seed(11)
    im = Image.new("RGB", (W, H))
    p = im.load()
    side = 104
    for y in range(H):
        for x in range(W):
            base = 0.62 if x < side else 0.40
            if x < 10:
                base += 0.08
            if y < 3:
                base = 0.82
            p[x, y] = ramp(base + random.uniform(-0.07, 0.07))
    im = im.filter(ImageFilter.GaussianBlur(0.7))
    p = im.load()
    for _ in range(140):                         # point-chisel marks
        x, y = random.randrange(3, side - 6), random.randrange(6, H - 6)
        for t in range(5):
            c = p[x + t, y + t // 2]
            p[x + t, y + t // 2] = tuple(int(v * 0.78) for v in c)
    for (x, y, L, dx) in ((20, 40, 34, 1), (80, 96, 40, -1), (40, 140, 30, 1), (60, 16, 20, 1), (108, 60, 40, -1)):
        for t in range(L):
            X, Y = x + round(math.sin(t * 0.3) * 3) + (t // 8) * dx, y + t
            if 0 <= X < W and 0 <= Y < H:
                p[X, Y] = ramp(0.2)
                if X + 1 < W:
                    p[X + 1, Y] = ramp(0.75)
    for y in range(H):
        p[side, y] = ramp(0.25)
    return im.convert("RGBA")


if __name__ == "__main__":
    a, b, c = statue(False), statue(True), block()
    a.save(os.path.join(IMG, "estatua.png")), b.save(os.path.join(IMG, "estatua_oro.png")), c.save(os.path.join(IMG, "bloque.png"))
    sheet = Image.new("RGB", (3 * 136 * 2, 216 * 2), (13, 6, 6))
    for i, im in enumerate((c, a, b)):
        big = im.resize((W * 2, H * 2), Image.NEAREST)
        sheet.paste(big, (i * 136 * 2 + 8, 8), big)
    sheet.save(os.path.join(IMG, "estatua_hoja.png"))
    print("ok")
