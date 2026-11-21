"""El escultor, phase 3: the sculptor in pixel art, red-figure pottery style.
Each figure is drawn 4x larger with smooth shapes and shading, then reduced, snapped to the palette and
outlined in dark (the black ground of a vase). Writes PNG sprites and a contact sheet."""
from PIL import Image, ImageDraw
import math, os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "img")
S = 4  # drawing scale

K = (13, 6, 6)
LN = (36, 10, 8)
SKIN = [(116, 42, 28), (160, 70, 44), (198, 102, 66), (226, 142, 100), (244, 184, 140)]   # dark .. light
CLOTH = [(78, 18, 14), (112, 30, 22), (146, 42, 30), (182, 66, 46)]
HAIR = [(40, 12, 9), (70, 24, 17), (104, 42, 30)]
WOOD = [(64, 34, 20), (98, 58, 34), (138, 88, 54), (172, 120, 78)]
IRON = [(80, 84, 96), (132, 138, 150), (190, 196, 206)]
PALETTE = [LN] + SKIN + CLOTH + HAIR + WOOD + IRON


class Fig:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def P(self, pts):
        return [(x * S, y * S) for (x, y) in pts]

    def poly(self, pts, c):
        self.d.polygon(self.P(pts), fill=c + (255,))

    def ell(self, cx, cy, rx, ry, c):
        self.d.ellipse([(cx - rx) * S, (cy - ry) * S, (cx + rx) * S, (cy + ry) * S], fill=c + (255,))

    def line(self, pts, c, w=1.0):
        self.d.line(self.P(pts), fill=c + (255,), width=max(1, round(w * S)))

    def limb(self, a, b, r0, r1, c):
        (ax, ay), (bx, by) = a, b
        dx, dy = bx - ax, by - ay
        L = math.hypot(dx, dy) or 1
        nx, ny = -dy / L, dx / L
        self.poly([(ax + nx * r0, ay + ny * r0), (bx + nx * r1, by + ny * r1), (bx - nx * r1, by - ny * r1), (ax - nx * r0, ay - ny * r0)], c)
        self.ell(ax, ay, r0, r0, c)
        self.ell(bx, by, r1, r1, c)

    def slimb(self, a, b, r0, r1, ramp, k=2, line=False):
        """a limb shaded as a cylinder lit from the upper left: dark body, mid, light strip; line: a dark
        contour round it first (the inner contour of red-figure painting)"""
        if line:
            self.limb(a, b, r0 + 1.0, r1 + 1.0, LN)
        self.limb(a, b, r0, r1, ramp[k - 1])
        off = lambda p, d: (p[0] - d * 0.7, p[1] - d * 0.5)
        self.limb(off(a, r0 * 0.25), off(b, r1 * 0.25), r0 * 0.78, r1 * 0.78, ramp[k])
        self.limb(off(a, r0 * 0.55), off(b, r1 * 0.55), r0 * 0.32, r1 * 0.32, ramp[k + 1])

    def finish(self):
        """reduce, snap to the palette, outline"""
        small = self.im.resize((self.w, self.h), Image.BOX)
        out = Image.new("RGBA", (self.w, self.h), (0, 0, 0, 0))
        p, q = small.load(), out.load()
        for y in range(self.h):
            for x in range(self.w):
                r, g, b, a = p[x, y]
                if a < 110:
                    continue
                r, g, b = r * 255 // a, g * 255 // a, b * 255 // a  # un-premultiply the box filter's edge
                c = min(PALETTE, key=lambda c: (c[0] - r) ** 2 * 3 + (c[1] - g) ** 2 * 4 + (c[2] - b) ** 2 * 2)
                q[x, y] = c + (255,)
        src = out.copy()
        sp = src.load()
        for y in range(self.h):
            for x in range(self.w):
                if sp[x, y][3] == 0:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    X, Y = x + dx, y + dy
                    if not (0 <= X < self.w and 0 <= Y < self.h) or sp[X, Y][3] == 0:
                        q[x, y] = LN + (255,)
                        break
        return out


def head(f, cx, cy, tilt=0.0, shut=False, open_mouth=False):
    """in profile facing left: skull, brow, straight Greek nose, full curly beard, hair bound by a band"""
    c, s = math.cos(tilt), math.sin(tilt)
    R = lambda x, y: (cx + x * c - y * s, cy + x * s + y * c)
    f.poly([R(x, y) for (x, y) in [(-4.6, -3), (-3, -5.6), (1.5, -6.4), (5, -4.6), (5.8, 0), (4.2, 4.4), (0.4, 6.4), (-3.6, 4.6), (-4.6, 2), (-6.2, 0.9), (-4.6, -1)]], SKIN[2])
    f.poly([R(x, y) for (x, y) in [(-1, -6.2), (1.5, -6.4), (5, -4.6), (5.8, 0), (4.2, 4.4), (2.5, 2)]], SKIN[1])          # shade on the back of the head
    f.poly([R(x, y) for (x, y) in [(-4.4, -2.6), (-3, -4.8), (-1, -5.2), (-3.4, -2.2)]], SKIN[3])                           # brow in the light
    # beard and moustache: from the cheek down to a point, curling
    f.poly([R(x, y) for (x, y) in [(-4.4, 2.2), (-3, 1.6), (0.5, 1.2), (3.4, 2.4), (3.2, 6), (0.6, 9.2), (-2.6, 9), (-4.6, 6.4)]], HAIR[0])
    for (x, y) in [(-2.6, 4), (0, 5.4), (-1.4, 7.4), (1.6, 7.2), (-3.4, 6.2)]:
        f.ell(*R(x, y), 0.7, 0.7, HAIR[2])
    # hair: a mass of curls over the skull, a band across the forehead
    f.poly([R(x, y) for (x, y) in [(-4.4, -3.4), (-3.4, -6.4), (0, -7.8), (4.4, -6.6), (6.6, -3), (6.2, 1.8), (3.6, 2.4), (3.2, -1.2), (-0.8, -3.2)]], HAIR[1])
    for (x, y) in [(-2.4, -6.2), (0.6, -6.8), (3.4, -5.8), (5.4, -3.4), (5.4, -0.2), (-0.6, -4.6), (2.6, -3.2)]:
        f.ell(*R(x, y), 0.9, 0.9, HAIR[2])
    f.line([R(-4.2, -3.4), R(0, -4.6), R(4.8, -4.2)], CLOTH[2], 0.9)
    # ear, eye, mouth
    f.ell(*R(2.2, 0.4), 0.9, 1.3, SKIN[1])
    if shut:
        f.line([R(-3.4, -1.2), R(-2, -1.0)], LN, 0.6)
    else:
        f.ell(*R(-2.8, -1.4), 0.55, 0.55, LN)
        f.line([R(-3.6, -2.4), R(-1.8, -2.6)], HAIR[0], 0.5)
    if open_mouth:
        f.ell(*R(-3.6, 2.6), 0.7, 0.9, LN)


def sandal(f, x, y, d=-1):
    """foot in a sandal, toes pointing to d (-1 left)"""
    f.poly([(x - 1.6 * d, y - 2.4), (x + 4 * d, y - 0.8), (x + 4.4 * d, y), (x - 2.2 * d, y)], SKIN[2])
    f.line([(x - 2.4 * d, y + 0.2), (x + 4.6 * d, y + 0.2)], WOOD[0], 0.8)                   # sole
    f.line([(x - 0.4 * d, y - 2.2), (x + 1.8 * d, y - 0.6)], WOOD[1], 0.6)                   # straps
    f.line([(x - 1.4 * d, y - 4.5), (x - 1.2 * d, y - 2.4)], WOOD[1], 0.6)


def mallet(f, hand, ang):
    """a sculptor's round wooden mallet: short handle, heavy barrel head"""
    hx, hy = hand
    ca, sa = math.cos(ang), math.sin(ang)
    ex, ey = hx + ca * 8, hy + sa * 8
    f.line([(hx - ca * 1.5, hy - sa * 1.5), (ex, ey)], WOOD[1], 1.3)
    nx, ny = -sa, ca
    pts = [(ex + nx * 3.8 - ca * 2.6, ey + ny * 3.8 - sa * 2.6), (ex + nx * 4.2 + ca * 2.6, ey + ny * 4.2 + sa * 2.6),
           (ex - nx * 4.2 + ca * 2.6, ey - ny * 4.2 + sa * 2.6), (ex - nx * 3.8 - ca * 2.6, ey - ny * 3.8 - sa * 2.6)]
    f.poly(pts, WOOD[1])
    f.poly([pts[0], pts[1], ((pts[1][0] + pts[2][0]) / 2, (pts[1][1] + pts[2][1]) / 2), ((pts[0][0] + pts[3][0]) / 2, (pts[0][1] + pts[3][1]) / 2)], WOOD[2])
    f.line([pts[0], pts[1]], WOOD[3], 0.6)


def body_working(f, hip, sh, chest_lit=True):
    """torso in profile facing left, wearing the exomis over the far (left) shoulder: the near shoulder
    and the chest are bare. hip, sh: the hip joint and the near shoulder joint"""
    hx, hy = hip
    sx, sy = sh
    # bare torso: chest forward (left), back to the right
    f.poly([(hx - 7, hy), (hx + 6, hy), (sx + 8, sy + 2), (sx + 5, sy - 2.6), (sx - 4, sy - 3), (sx - 9, sy + 2.4), (sx - 9.6, sy + 9), (hx - 7.6, hy - 6)], SKIN[2])
    f.poly([(hx + 1, hy), (hx + 6, hy), (sx + 8, sy + 2), (sx + 5, sy - 2.6), (sx + 1, sy + 6)], SKIN[1])          # back in shade
    f.poly([(sx - 8.6, sy + 2.6), (sx - 5, sy - 2), (sx - 2, sy + 2), (sx - 5.6, sy + 8.6)], SKIN[3])              # chest in the light
    f.line([(sx - 9.2, sy + 8.8), (sx - 3.4, sy + 9.8)], SKIN[0], 0.7)                                             # under the pectoral
    f.line([(hx - 7.4, hy - 6.4), (hx - 4, hy - 6)], SKIN[1], 0.6)
    for k in range(3):                                                                                              # belly
        f.line([(hx - 6 + k * 0.3, hy - 4.6 + k * 1.6), (hx - 4.4 + k * 0.3, hy - 4.4 + k * 1.6)], SKIN[1], 0.5)
    # the exomis: from the far shoulder diagonally down across the back to the waist, then the skirt
    f.poly([(sx + 8, sy + 2), (sx + 5, sy - 2.6), (sx + 2, sy - 2.4), (hx - 2, hy - 7), (hx - 7.6, hy - 1), (hx + 7, hy - 1)], CLOTH[2])
    f.poly([(sx + 8, sy + 2), (sx + 3, sy + 2), (hx + 2, hy - 2), (hx + 7, hy - 1)], CLOTH[1])
    skirt = [(hx - 7.6, hy - 1.6), (hx + 6.8, hy - 1.6), (hx + 8.4, hy + 9.6), (hx - 9.4, hy + 9.2)]
    f.poly(skirt, CLOTH[2])
    f.poly([(hx + 1, hy - 1.6), (hx + 6.8, hy - 1.6), (hx + 8.4, hy + 9.6), (hx + 2.4, hy + 9.6)], CLOTH[1])
    f.poly([(hx - 7.6, hy - 1.6), (hx - 3.4, hy - 1.6), (hx - 4.4, hy + 9.4), (hx - 9.4, hy + 9.2)], CLOTH[3])
    for x0 in (-6, -2.5, 1, 4.5):                                                                                   # folds of the skirt
        f.line([(hx + x0, hy + 0.4), (hx + x0 * 1.15, hy + 9.2)], CLOTH[0], 0.6)
    f.line([(hx - 8, hy - 1.4), (hx + 7, hy - 1.8)], WOOD[0], 1.1)                                                  # belt: a leather cord
    f.line([(hx - 9.4, hy + 9.4), (hx + 8.4, hy + 9.8)], CLOTH[0], 0.7)                                             # hem


def working(phase):
    """phase 0: mallet up behind the head, 1: coming down, 2: striking the chisel"""
    f = Fig(60, 80)
    fy = 78
    hip = (36, 47)
    # far leg (his left, behind): set back and straight, in shade
    f.slimb((hip[0] + 2, hip[1] + 1), (hip[0] + 6, 63), 4.0, 3.0, SKIN, 1)
    f.slimb((hip[0] + 6, 63), (hip[0] + 9, fy - 2.4), 3.0, 2.0, SKIN, 1)
    sandal(f, hip[0] + 10, fy)
    # far arm (left): reaching forward, holding the chisel against the stone, behind the body
    lean = [-1.2, 0, 1.6][phase]
    sh = (hip[0] - 1 + lean, 27)
    fsh = (sh[0] + 3, sh[1] + 0.5)
    # (as strong as the other one: at this size an arm drawn darker and thinner reads as a stick)
    elb, wr = (sh[0] - 6, sh[1] + 10), (sh[0] - 16, sh[1] + 8)
    f.slimb(fsh, elb, 3.6, 3.0, SKIN, 2, True)
    f.slimb(elb, wr, 3.0, 2.4, SKIN, 2, True)
    f.slimb(fsh, elb, 3.6, 3.0, SKIN, 2)
    f.ell(elb[0] + 0.6, elb[1] - 1.2, 1.4, 1.0, SKIN[3])                                        # light on the forearm
    f.line([(wr[0] - 1, wr[1]), (wr[0] - 9, wr[1] - 0.6)], LN, 2.2)                              # the chisel, with its outline
    f.line([(wr[0] - 1, wr[1]), (wr[0] - 9, wr[1] - 0.6)], IRON[1], 1.4)
    f.line([(wr[0] - 1, wr[1] - 0.5), (wr[0] - 9, wr[1] - 1.1)], IRON[2], 0.5)
    f.ell(wr[0] - 0.4, wr[1], 2.6, 2.4, LN)                                                      # the fist round it
    f.ell(wr[0] - 0.4, wr[1], 2.0, 1.9, SKIN[2])
    f.ell(wr[0] - 1.0, wr[1] - 0.8, 0.9, 0.7, SKIN[3])
    # near leg (right): forward, knee a little bent, foot planted
    f.slimb((hip[0] - 2, hip[1] + 1), (hip[0] - 9, 60), 4.3, 3.2, SKIN, 2, True)            # thigh forward
    f.slimb((hip[0] - 9, 60), (hip[0] - 8, fy - 2.4), 3.2, 2.1, SKIN, 2, True)              # shin back under: knee bent
    f.slimb((hip[0] - 2, hip[1] + 1), (hip[0] - 9, 60), 4.3, 3.2, SKIN, 2)
    f.ell(hip[0] - 9.4, 60, 1.3, 1.3, SKIN[3])                                                 # knee
    f.line([(hip[0] - 7, 66), (hip[0] - 6, 71)], SKIN[1], 0.6)                                 # calf
    sandal(f, hip[0] - 8, fy)
    body_working(f, hip, sh)
    head(f, sh[0] - 2.4, sh[1] - 8.6, tilt=[-0.1, 0, 0.12][phase])
    # near arm (right) with the mallet: from behind the head down onto the chisel's end
    shx, shy = sh[0] + 1, sh[1] + 1
    elbow = [(shx + 7, shy - 7), (shx + 1, shy - 10), (shx - 7, shy + 1)][phase]      # 0: wound up behind the head
    hand = [(shx + 9, shy - 15), (shx - 7, shy - 16), (shx - 15, shy + 5)][phase]
    ang = [-1.2, -2.6, 2.6][phase]
    f.ell(shx, shy, 4.4, 4.4, LN)
    f.ell(shx, shy, 3.8, 3.8, SKIN[2])                                                          # deltoid
    f.slimb((shx, shy), elbow, 3.6, 3.0, SKIN, 2, True)
    f.slimb(elbow, hand, 3.0, 2.2, SKIN, 2, True)
    f.slimb((shx, shy), elbow, 3.6, 3.0, SKIN, 2)
    mallet(f, hand, ang)
    f.ell(*hand, 1.8, 1.8, SKIN[2])                                                             # fist over the handle
    return f.finish()


def seated(frame):
    """worn out on the floor, his back against the column (to his right): 0, 1 breathing, 2 wiping his brow"""
    f = Fig(64, 56)
    fy = 54
    br = 0.8 if frame == 1 else 0
    hip = (44, fy - 6)
    # far leg: knee raised
    f.slimb((hip[0] - 1, hip[1] - 1), (hip[0] - 13, hip[1] - 12), 3.6, 3.0, SKIN, 1)
    f.slimb((hip[0] - 13, hip[1] - 12), (hip[0] - 20, fy - 3), 3.0, 2.1, SKIN, 1)
    sandal(f, hip[0] - 21, fy)
    # near leg: stretched out along the floor
    f.slimb((hip[0] - 1, hip[1] + 1), (hip[0] - 16, fy - 3.4), 4.0, 3.2, SKIN, 2, True)
    f.slimb((hip[0] - 16, fy - 3.4), (hip[0] - 31, fy - 2.6), 3.2, 2.2, SKIN, 2, True)
    f.slimb((hip[0] - 1, hip[1] + 1), (hip[0] - 16, fy - 3.4), 4.0, 3.2, SKIN, 2)
    f.ell(hip[0] - 16, fy - 4.4, 1.2, 1.0, SKIN[3])
    sandal(f, hip[0] - 33, fy)
    # torso slumped back against the column, the exomis gone slack
    sh = (hip[0] + 4, hip[1] - 19 + br)
    body_working(f, (hip[0] + 1, hip[1] - 3), sh)
    head(f, sh[0] + 0.5, sh[1] - 8.4, tilt=0.42, shut=True, open_mouth=True)
    shx, shy = sh[0] + 1, sh[1] + 1
    f.ell(shx, shy, 3.2, 3.2, SKIN[2])
    if frame == 2:   # forearm drawn across the brow
        f.slimb((shx, shy), (shx - 7, shy - 5), 3.2, 2.6, SKIN, 2, True)
        f.slimb((shx - 7, shy - 5), (shx + 1, shy - 13), 2.6, 2.0, SKIN, 2, True)
        f.slimb((shx, shy), (shx - 7, shy - 5), 3.2, 2.6, SKIN, 2)
    else:            # arm resting over the raised knee, hand hanging
        f.slimb((shx, shy), (shx - 8, shy + 7), 3.2, 2.6, SKIN, 2, True)
        f.slimb((shx - 8, shy + 7), (shx - 16, shy + 5), 2.6, 2.0, SKIN, 2, True)
        f.slimb((shx, shy), (shx - 8, shy + 7), 3.2, 2.6, SKIN, 2)
        f.ell(shx - 17, shy + 6, 1.6, 1.8, SKIN[2])
    return f.finish()


if __name__ == "__main__":
    work = [working(i) for i in range(3)]
    sit = [seated(i) for i in range(3)]
    for i, im in enumerate(work):
        im.save(os.path.join(OUT, f"esc_trabaja{i}.png"))
    for i, im in enumerate(sit):
        im.save(os.path.join(OUT, f"esc_sentado{i}.png"))
    Z = 5
    frames = work + sit
    sheet = Image.new("RGB", (6 * 66 * Z, 84 * Z), K)
    for i, im in enumerate(frames):
        big = im.resize((im.width * Z, im.height * Z), Image.NEAREST)
        sheet.paste(big, (i * 66 * Z, (84 - im.height) * Z), big)
    sheet.save(os.path.join(OUT, "esc_hoja.png"))
    print("ok")


# ---------------------------------------------------------------- the background (205 x 251, doubled on the watch)
AW, AH, RC, BW = 205, 251, 60, 9       # canvas, the screen's corner radius and the frame band at art scale
SUELO = 226
TERRA = [(60, 16, 11), (96, 28, 19), (142, 44, 30), (186, 74, 50), (222, 122, 86)]   # clay, dark .. light
GOLD = [(150, 96, 30), (212, 150, 52), (242, 196, 92)]


def fondo():
    im = Image.new("RGB", (AW, AH), K)
    p = im.load()

    def px(x, y, c):
        x, y = round(x), round(y)
        if 0 <= x < AW and 0 <= y < AH:
            p[x, y] = c

    def rect(x, y, w, h, c):
        for yy in range(round(y), round(y + h)):
            for xx in range(round(x), round(x + w)):
                px(xx, yy, c)

    # the back wall: courses of dark stone, barely there, so the scene has depth without stealing the light
    for y in range(104, SUELO, 9):
        for x in range(14, AW - 14):
            px(x, y, (19, 7, 5))
        off = 0 if (y // 9) % 2 else 11
        for x in range(14 + off, AW - 14, 22):
            for yy in range(y, min(y + 9, SUELO)):
                px(x, yy, (19, 7, 5))
    # architrave across the columns
    rect(14, 96, AW - 28, 4, TERRA[0]), rect(14, 96, AW - 28, 1, TERRA[1])
    # floor: the stylobate, a stone step with its lit edge, and paving in perspective
    rect(10, SUELO, AW - 20, 3, TERRA[2]), rect(10, SUELO, AW - 20, 1, TERRA[3])
    rect(10, SUELO + 3, AW - 20, 4, TERRA[1])
    for x in range(14, AW - 14, 14):
        px(x, SUELO + 1, TERRA[1]), px(x, SUELO + 2, TERRA[1])

    # Doric columns, lit a little on the side facing the middle (the statue)
    def columna(x0, lit_right):
        top, bot, w = 100, SUELO, 15
        rect(x0 - 3, top, w + 6, 3, TERRA[1]), rect(x0 - 3, top, w + 6, 1, TERRA[2])                  # abacus
        for i in range(4):                                                                             # echinus: a cushion
            rect(x0 - 2 + i * 0.5, top + 3 + i, w + 4 - i, 1, TERRA[1] if i < 2 else TERRA[0])
        for y in range(top + 7, bot):
            t = (y - top) / (bot - top)
            ent = round(0.8 * math.sin(t * math.pi))                                                   # entasis: a slight swell
            for x in range(-ent, w + ent):
                f = x / (w - 1)
                lf = f if lit_right else 1 - f
                k = 0 if lf < 0.25 else 1 if lf < 0.62 else 2 if lf < 0.86 else 1
                col = TERRA[k]
                if (x + ent) % 3 == 0:                                                                 # flutes
                    col = TERRA[max(k - 1, 0)]
                px(x0 + x, y, col)
        rect(x0 - 2, bot - 3, w + 4, 3, TERRA[1]), rect(x0 - 2, bot - 3, w + 4, 1, TERRA[2])          # base
    columna(19, True)
    columna(AW - 34, False)

    # Greek key along the four straight sides
    def key_unit(x, y, rot, c, cl):
        """one unit of the meander, 9 x 7, drawn in band coordinates (u along, v across)"""
        U = [(0, 0), (0, 1), (0, 2), (0, 3), (0, 4), (0, 5), (0, 6), (1, 0), (2, 0), (3, 0), (4, 0), (5, 0), (6, 0), (6, 1), (6, 2), (6, 3), (6, 4),
             (5, 4), (4, 4), (3, 4), (3, 3), (3, 2), (1, 6), (2, 6), (3, 6), (4, 6), (5, 6), (6, 6), (7, 6), (8, 6)]
        for (u, v) in U:
            if rot == 0: X, Y = x + u, y + v
            elif rot == 1: X, Y = x + u, y + 6 - v
            elif rot == 2: X, Y = x + v, y + u
            else: X, Y = x + 6 - v, y + u
            px(X, Y, cl if (u, v) in ((0, 0), (1, 0), (2, 0), (0, 1)) else c)

    def band_h(x0, x1, y, rot):
        for x in range(x0, x1):
            px(x, y, TERRA[2]), px(x, y + BW - 1, TERRA[2])
        n = (x1 - x0) // 9
        start = x0 + ((x1 - x0) - n * 9) // 2
        for i in range(n):
            key_unit(start + i * 9, y + 1, rot, TERRA[3], TERRA[4])

    def band_v(x, y0, y1, rot):
        for y in range(y0, y1):
            px(x, y, TERRA[2]), px(x + BW - 1, y, TERRA[2])
        n = (y1 - y0) // 9
        start = y0 + ((y1 - y0) - n * 9) // 2
        for i in range(n):
            key_unit(x + 1, start + i * 9, rot, TERRA[3], TERRA[4])
    band_h(RC, AW - RC, 2, 0)
    band_h(RC, AW - RC, AH - 2 - BW, 1)
    band_v(2, RC, AH - RC, 2)
    band_v(AW - 2 - BW, RC, AH - RC, 3)

    # the corners: the band follows the curve (two lines and a row of beads), a palmette on the diagonal
    def corner(cx, cy, sx, sy):
        for t10 in range(0, 901):
            a = math.radians(t10 / 10)
            ca, sa = math.cos(a), math.sin(a)
            px(cx + sx * ca * (RC - 2), cy + sy * sa * (RC - 2), TERRA[2])
            px(cx + sx * ca * (RC - 1 - BW), cy + sy * sa * (RC - 1 - BW), TERRA[2])
            if t10 % 45 == 0:
                r = RC - 2 - BW / 2
                for (dx, dy, c) in ((0, 0, TERRA[3]), (1, 0, TERRA[3]), (0, 1, TERRA[3]), (1, 1, TERRA[2]), (0, -1, TERRA[4])):
                    px(cx + sx * ca * r + dx, cy + sy * sa * r + dy, c)
        # palmette (anthemion) pointing into the corner: a fan of petals over volutes
        d = math.sqrt(0.5) * (RC - 2 - BW / 2)
        bx, by = cx + sx * d, cy + sy * d
        base = math.atan2(sy, sx)
        for i in range(-3, 4):
            an = base + i * 0.28
            L = 14 - abs(i) * 1.6
            for r in range(2, int(L) + 1):
                w = 1 if r < L - 2 else 0
                for k in range(-w, w + 1):
                    px(bx + math.cos(an) * r - math.sin(an) * k * 0.6, by + math.sin(an) * r + math.cos(an) * k * 0.6, TERRA[3] if r < L - 1 else TERRA[4])
        for side in (-1, 1):  # two volutes curling away
            for t in range(0, 40):
                a2 = base + math.pi + side * (1.2 + t * 0.12)
                r = 6.5 - t * 0.13
                px(bx + math.cos(a2) * r - math.cos(base) * 2, by + math.sin(a2) * r - math.sin(base) * 2, TERRA[3])
        for yy in range(-2, 3):
            for xx in range(-2, 3):
                if xx * xx + yy * yy <= 5:
                    px(bx + xx, by + yy, TERRA[4] if xx + yy < 1 else TERRA[3])
    corner(RC, RC, -1, -1)
    corner(AW - 1 - RC, RC, 1, -1)
    corner(RC, AH - 1 - RC, -1, 1)
    corner(AW - 1 - RC, AH - 1 - RC, 1, 1)

    # the ribbon for the percentage, and the frame of the steps bar
    rx0, rx1, ry0, ry1 = 66, 139, 30, 44
    for y in range(ry0 + 3, ry1 + 4):            # tails, folded behind
        for x in range(rx0 - 9, rx0):
            if abs(y - (ry0 + ry1 + 6) / 2) <= (x - (rx0 - 9)) * 0.9 + 3 or x > rx0 - 5:
                px(x, y, TERRA[0])
        for x in range(rx1, rx1 + 9):
            if abs(y - (ry0 + ry1 + 6) / 2) <= ((rx1 + 8) - x) * 0.9 + 3 or x < rx1 + 4:
                px(x, y, TERRA[0])
    rect(rx0, ry0, rx1 - rx0, ry1 - ry0, TERRA[2])
    rect(rx0, ry0, rx1 - rx0, 1, TERRA[4]), rect(rx0, ry0 + 1, rx1 - rx0, 1, TERRA[3])
    rect(rx0, ry1 - 1, rx1 - rx0, 1, TERRA[1])
    bx0, bx1, by0, by1 = 44, 161, 84, 95
    rect(bx0 - 1, by0 - 1, bx1 - bx0 + 2, by1 - by0 + 2, TERRA[2])
    rect(bx0, by0, bx1 - bx0, by1 - by0, (28, 8, 6))
    return im


if __name__ == "__main__":
    bg = fondo()
    bg.save(os.path.join(OUT, "esc_fondo.png"))
    bg.resize((AW * 2, AH * 2), Image.NEAREST).save(os.path.join(OUT, "esc_fondo_x2.png"))
