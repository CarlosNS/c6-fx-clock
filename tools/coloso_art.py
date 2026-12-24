"""Makes the picture behind "Coloso" (face 14): src/coloso.z and src/fx_coloso_art.h.

The scene (a colossal hourglass half buried in the dunes, seen from the ground by a tilted camera) is ray
traced here, because the watch would take far too long, and stored as maps of the whole screen, one byte
per pixel, that let fx_coloso.c draw it for any minute of the hour:
    empty   brightness with no sand in the glass
    sand    brightness deep in the sand
    first   sand level at which a pixel starts to show sand (255: never)
    full    lower bulb: level at which the sand reaches the glass there; 0 in the upper bulb
then 64 x 64 of blue noise, which turns brightness into grains. The maps are stored as differences from the
pixel above and deflated (the watch inflates them with the code in its ROM).

    python tools/coloso_art.py      # needs numpy
"""
import math
import os
import re
import zlib

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 410, 502
# Metres; the hourglass axis is the y axis
D, EYE, F, PITCH, YAW, ROLL = 46, .8, 300, .50, -.30, .20
R, RN, HN, HT, SL = 25, .8, 47, 135, .42
LIGHT_Y, MAN_X, MAN_Z = 16, -3.7, -D + 10.5
TOP0, TOP1 = 4, 27
QL, QU, UBASE = 8, 3, HN - 9  # levels are stored as top * QL and (level - UBASE) * QU
cr, sr, cp, sp, cy, sy = (f(a) for a in (ROLL, PITCH, YAW) for f in (math.cos, math.sin))
FW = np.array([sy * cp, sp, cy * cp])
RT = np.array([cy, 0, -sy])
UP = np.array([-sy * sp, cp, -cy * sp])


def smooth(a, b, x):
    x = np.clip((x - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def rad(h):
    h = np.asarray(h, float)
    s = np.where(h < HN, np.sin(np.pi * (.3 + .7 * h / HN)), np.sin(np.pi * .93 * (h - HN) / (HT - HN)))
    return np.where((h < 0) | (h > HT), 0, RN + (R - RN) * np.maximum(0, s) ** 1.15)


def hash2(x, y):
    m = 0xffffffff
    h = (x.astype(np.int64) * 374761393 + y.astype(np.int64) * 668265263) & m
    h = ((h ^ h >> 13) * 1274126177) & m
    return (h ^ h >> 16) / 4294967296


def noise(x, y):
    i, j = np.floor(x), np.floor(y)
    a, b = x - i, y - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return ((hash2(i, j) * (1 - a) + hash2(i + 1, j) * a) * (1 - b)
            + (hash2(i, j + 1) * (1 - a) + hash2(i + 1, j + 1) * a) * b)


def dune(x, z):
    return (.55 * np.sin(x * .13 + z * .06 + 1) * np.sin(z * .17 + .6) + .5 * (noise(x * .16 + 9, z * .2) - .5)
            + .035 * np.sin(z * 3.3 + x * .7 + 3 * noise(x * .4, z * .4)))


def project(x, y, z):
    p = np.array([x, y - EYE, z + D])
    d, a, b = p @ FW, p @ RT, p @ UP
    a, b = a / d * F, b / d * F
    return W / 2 + a * cr + b * sr, H / 2 - (b * cr - a * sr), F / d


def glass(t, d, front):
    """What the glass adds where a ray crosses it: bright only where it turns away from the eye."""
    x, z, h = d[:, 0] * t, -D + d[:, 2] * t, EYE + d[:, 1] * t
    r, e = np.hypot(x, z), .05
    dr = (rad(h + e) - rad(h - e)) / (2 * e)
    nv = np.abs((x / r * d[:, 0] + z / r * d[:, 2] - dr * d[:, 1]) / np.hypot(1, dr))
    fr = (1 - np.clip(nv, 0, 1)) ** 3.2
    return (.85 if front else .3) * fr * (.35 + .65 * np.exp(-np.abs(h - HN * .6) / 32)) * (1 - smooth(HN + 8, HT * .8, h))


def render():
    py, px = np.mgrid[0:H, 0:W] + .5
    u, v = (px.ravel() - W / 2) / F, (H / 2 - py.ravel()) / F
    a, b = u * cr - v * sr, u * sr + v * cr
    d = FW + a[:, None] * RT + b[:, None] * UP
    d /= np.linalg.norm(d, axis=1)[:, None]
    n = len(d)
    empty, sand = np.zeros(n), np.zeros(n)
    first, full = np.full(n, 1e9), np.full(n, 1e9)
    # the ground
    tg = np.full(n, 1e9)
    g = np.where(d[:, 1] < -.002)[0]
    t = -EYE / d[g, 1]
    for _ in range(5):
        t = np.maximum(.5, (dune(d[g, 0] * t, -D + d[g, 2] * t) - EYE) / d[g, 1])
    tg[g] = t
    # the glass: walk each ray through it and note every crossing
    A = d[:, 0] ** 2 + d[:, 2] ** 2
    B = -D * d[:, 2]
    q = B * B - A * (D * D - R * R)
    tc = -B / A
    near, yc = np.hypot(d[:, 0] * tc, -D + d[:, 2] * tc), EYE + d[:, 1] * tc
    haze = lambda hz: np.where((tc > 0) & (tg > tc - R) & (hz > tc - 3), np.where(yc < HN, 1, np.exp(-(yc - HN) / 7))
                               * (.20 * np.exp(-near / 3.2) + .13 * np.exp(-near / 11)) * np.where(yc < 0, .6, 1), 0)
    s = np.sqrt(np.maximum(q, 0))
    t0, t1 = (-B - s) / A, np.minimum((-B + s) / A, tg)
    ok = (q > 0) & (t0 < t1)
    N = 400
    dt = np.where(ok, (t1 - t0) / N, 0)
    inside, seen_low, seen_up = np.zeros(n, bool), np.zeros(n, bool), np.zeros(n, bool)
    deep_low, deep_up = np.zeros(n), np.zeros(n)
    low1, low2, up1 = np.full(n, 1e9), np.full(n, 1e9), np.full(n, 1e9)
    for i in range(N + 1):
        t = t0 + dt * i
        x, z, h = d[:, 0] * t, -D + d[:, 2] * t, EYE + d[:, 1] * t
        r = np.hypot(x, z)
        now = ok & (h > 0) & (r < rad(h))
        ch = np.where(now != inside)[0]
        if len(ch):
            c = np.where(now[ch], glass(t[ch], d[ch], True), glass(t[ch], d[ch], False))
            grit = .86 + .28 * noise(np.arctan2(x[ch], z[ch]) * 26, h[ch] * 1.4)
            into = now[ch]
            lo, hi = into & (h[ch] < HN) & ~seen_low[ch], into & (h[ch] >= HN) & ~seen_up[ch]
            hz = haze(t)[ch]
            k = ch[lo]
            deep_low[k] = (empty[ch] + c + hz + (.17 + .12 * (1 - r[ch] / R)) * grit)[lo]
            low2[k], seen_low[k] = (h + SL * np.sqrt(r * r + 1.2))[k], True
            k = ch[hi]
            deep_up[k] = (empty[ch] + c + hz + (.12 + .6 * np.exp(-(h[ch] - HN) / 9)) * grit
                          * (1 - smooth(HN + 6, HT * .75, h[ch])))[hi]
            up1[k], seen_up[k] = (h - .5 * np.sqrt(r * r + 1))[k], True
            empty[ch] += c
            inside = now
        k = now & (h < HN)
        low1[k] = np.minimum(low1[k], (h + SL * np.sqrt(r * r + 1.2))[k])
    is_low = seen_low & (low1 < TOP1 + 1)
    is_up = seen_up & ~is_low
    sand[is_low], first[is_low], full[is_low] = deep_low[is_low], low1[is_low], low2[is_low]
    sand[is_up], first[is_up] = deep_up[is_up], up1[is_up]
    # the dunes, lit from inside the glass, with his shadow
    x, z = d[g, 0] * tg[g], -D + d[g, 2] * tg[g]
    y, e = dune(x, z), .12
    nx, nz = (dune(x - e, z) - dune(x + e, z)) / (2 * e), (dune(x, z - e) - dune(x, z + e)) / (2 * e)
    lx, ly, lz = -x, LIGHT_Y - y, -z
    l = np.sqrt(lx * lx + ly * ly + lz * lz)
    nl = np.clip((nx * lx + ly + nz * lz) / l / np.sqrt(nx * nx + 1 + nz * nz), 0, 1)
    L = np.clip(2.6 * nl ** 1.25 * np.exp(-(l - 20) / 17), 0, 1) * (.85 + .3 * noise(x * 3, z * 5))
    foot = dune(np.array([MAN_X]), np.array([MAN_Z]))[0]
    dx, dz = MAN_X - x, MAN_Z - z
    k = (dx * lx + dz * lz) / (lx * lx + lz * lz)
    off, hh = np.hypot(dx - lx * k, dz - lz * k), y + ly * k - foot
    shade = .92 * (1 - smooth(.16, .30 + k * .5, off)) * (1 - smooth(1.6, 1.85, hh))
    L *= 1 - np.where((k > 0) & (k < .5) & (hh < 1.85), shade, 0)
    empty[g] += L
    empty += haze(1e9)
    b8 = lambda v: np.clip(np.round(v * 127), 0, 127).astype(np.uint8) * 2  # 7 bits: the 8th only costs flash
    f8 = np.where(is_low, np.clip(np.round(low1 * QL), 1, 254), np.where(is_up, np.clip(np.round((up1 - UBASE) * QU), 1, 254), 255))
    u8 = np.where(is_low, np.clip(np.round(low2 * QL), 1, 255), np.where(is_up, 0, 255))
    return [m.reshape(H, W).astype(np.uint8) for m in (b8(empty), b8(sand), f8, u8)], foot


def levels():
    """The sand of each minute: height of the heap, level above, and the lowest point of the falling thread."""
    def vol(up, l):
        h = np.arange(HN if up else 0, HT if up else HN, .5)[:, None]
        r = np.arange(.25, R, .5)[None, :]
        inn = r < rad(h)
        surf = l + .5 * np.sqrt(r * r + 1) if up else l - SL * np.sqrt(r * r + 1.2)
        return (r * (inn & (h < surf))).sum()

    def solve(up, v):
        a, b = (HN - 9, HT) if up else (0, HN)
        for _ in range(18):
            m = (a + b) / 2
            a, b = (m, b) if vol(up, m) < v else (a, m)
        return (a + b) / 2
    v0, v1 = vol(False, TOP0), vol(False, TOP1)
    low, upp, land = [], [], []
    q = np.arange(0, R, .5)
    for m in range(60):
        top = solve(False, v0 + (v1 - v0) * m / 60)
        low.append(round(top * QL))
        upp.append(min(254, max(0, round((solve(True, max(1, (v1 - v0) * (1 - m / 60))) - UBASE) * QU))))
        at = HN
        for h in np.arange(HN, 0, -.2):
            y = h + (EYE - h) * q / D
            if ((q < rad(y)) & (y < top - SL * np.sqrt(q * q + 1.2))).any():
                break
            at = h
        land.append(round(at * 5))
    return low, upp, land


def blue_noise(n=64):
    yy, xx = np.mgrid[0:n, 0:n]
    e = hash2(np.arange(n * n), np.full(n * n, 5)).reshape(n, n) * 1e-3
    dx, dy = np.minimum(xx, n - xx), np.minimum(yy, n - yy)
    k = np.exp(-(dx * dx + dy * dy) / 4.2) * (dx <= 6) * (dy <= 6)
    out = np.zeros((n, n), np.uint8)
    for i in range(n * n):
        p = np.unravel_index(np.argmin(e), e.shape)
        out[p] = i * 256 // (n * n)
        e += np.roll(k, p, (0, 1))
        e[p] = 1e9
    return out


# Thin digits, one stroke each, in a 10 x 16 box (SVG paths)
DIGITS = ["M5 0C1.4 0 0 3.6 0 8s1.4 8 5 8 5-3.6 5-8-1.4-8-5-8", "M1.5 3L5.6 0V16",
          "M.4 4.4C.4 1.7 2.3 0 5 0s4.5 1.7 4.5 4.3C9.5 8.2 3 11.4 .2 16H10",
          "M.8 2.6C1.7 1 3.1 0 5 0c2.6 0 4.3 1.5 4.3 3.8S7.5 7.5 4.3 7.5C8 7.5 9.9 9.2 9.9 11.7S7.9 16 5 16C2.7 16 1 15 .1 13",
          "M7.6 16V0L0 11.4H10",
          "M9 0H1.7L.9 7.3C2 6.5 3.3 6.1 4.7 6.1 7.9 6.1 9.9 8.1 9.9 11S7.8 16 4.8 16C2.7 16 1 15.1 .1 13.3",
          "M8.6 1C7.8 .3 6.7 0 5.6 0 2 0 .1 3.7 .1 9.2 .1 13.6 1.9 16 5.1 16 8 16 9.9 14 9.9 11.1S8 6.4 5.2 6.4C2.7 6.4 .8 7.9 .1 10.2",
          "M0 0H10C6.5 4.4 4 9.7 3.4 16",
          "M5 7.3C2.5 7.3 .8 5.9 .8 3.7S2.5 0 5 0s4.2 1.5 4.2 3.7S7.5 7.3 5 7.3C2 7.3 0 9 0 11.7S2 16 5 16s5-1.7 5-4.3S8 7.3 5 7.3",
          "M1.4 15C2.2 15.7 3.3 16 4.4 16 8 16 9.9 12.3 9.9 6.8 9.9 2.4 8.1 0 4.9 0 2 0 .1 2 .1 4.9S2 9.6 4.8 9.6C7.3 9.6 9.2 8.1 9.9 5.8",
          "M2 8H8"]


def flatten(path):
    """An SVG path (M L H V C S and c s) as a line of points."""
    tok = re.findall(r"[A-Za-z]|-?(?:\d+\.?\d*|\.\d+)", path)
    out, i, cmd, x, y, cx, cy_ = [], 0, "", 0.0, 0.0, 0.0, 0.0
    while i < len(tok):
        if tok[i].isalpha():
            cmd, i = tok[i], i + 1
        k = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4}[cmd.upper()]
        v, i = [float(t) for t in tok[i:i + k]], i + k
        if cmd.islower():
            v = [c + (y if j & 1 else x) for j, c in enumerate(v)]
        if cmd in "ML":
            x, y = v
        elif cmd == "H":
            x = v[0]
        elif cmd == "V":
            y = v[0]
        else:
            if cmd in "Ss":
                v = [2 * x - cx, 2 * y - cy_] + v
            for n in range(1, 7):
                t, u = n / 6, 1 - n / 6
                out.append([u ** 3 * a + 3 * u * u * t * b + 3 * u * t * t * c + t ** 3 * e
                            for a, b, c, e in ((x, v[0], v[2], v[4]), (y, v[1], v[3], v[5]))])
            cx, cy_, x, y = v[2], v[3], v[4], v[5]
            continue
        cx, cy_ = x, y
        out.append([x, y])
    return [(round(a * 10), round(b * 10)) for a, b in out]


def main():
    maps, foot = render()
    data = b"".join(np.diff(m, axis=0, prepend=np.zeros((1, W), np.uint8)).astype(np.uint8).tobytes() for m in maps)
    data += blue_noise().tobytes()
    z = zlib.compress(data, 9)
    open(os.path.join(ROOT, "src", "coloso.z"), "wb").write(z)
    low, upp, land = levels()
    fx, fy, fs = project(MAN_X, foot, MAN_Z)
    row = lambda name, v: f"static const uint8_t {name}[60] = {{{', '.join(map(str, v))}}};\n"
    pt = lambda n, v: f"static const float {n}[3] = {{{', '.join(f'{c:.6f}f' for c in v)}}};\n"
    with open(os.path.join(ROOT, "src", "fx_coloso_art.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Made by tools/coloso_art.py: do not edit. The scene's numbers that go with coloso.z\n#pragma once\n#include <stdint.h>\n\n")
        f.write(f"#define CO_RAW {len(data)}  // bytes of coloso.z once inflated\n#define CO_NECK {HN}.0f  // metres\n#define CO_QL {QL}\n")
        f.write("// Sand level of each minute (units of the maps): the heap below, what is left above, and the lowest\n// point of the falling thread that the heap does not hide (1/5 m)\n")
        f.write(row("CO_LOW", low) + row("CO_UP", upp) + row("CO_LAND", land))
        f.write("// A point h metres up the axis: screen = (A + B h) / (z of the same), x and y in panel pixels\n")
        # homogeneous line: p(h) = p0 + h * UP_world, seen by the camera
        p0, v = np.array([0, -EYE, D]), np.array([0, 1, 0])
        hom = lambda p: np.array([W / 2 * (p @ FW) + F * ((p @ RT) * cr + (p @ UP) * sr),
                                  H / 2 * (p @ FW) - F * ((p @ UP) * cr - (p @ RT) * sr), p @ FW])
        f.write(pt("CO_AX0", hom(p0)) + pt("CO_AX1", hom(v)))
        f.write(f"// The man: his feet, pixels per metre, and the camera's tilt\n#define CO_MANX {fx:.3f}f\n#define CO_MANY {fy + 1:.3f}f\n"
                f"#define CO_MANS {fs:.4f}f\n#define CO_ROLLC {cr:.6f}f\n#define CO_ROLLS {sr:.6f}f\n")
        f.write("// Digits 0-9 and a dash, as lines through these points (1/10 of a 10 x 16 box); CO_DIG0: where each starts\n")
        lines = [flatten(d) for d in DIGITS]
        at = np.cumsum([0] + [len(l) for l in lines])
        f.write(f"static const uint16_t CO_DIG0[12] = {{{', '.join(map(str, at))}}};\nstatic const uint8_t CO_DIG[{at[-1]}][2] = {{\n")
        for l in lines:
            f.write("    " + ", ".join(f"{{{a}, {b}}}" for a, b in l) + ",\n")
        f.write("};\n")
    print(f"coloso.z {len(z) // 1024} KB (from {len(data) // 1024} KB); man at {fx:.0f},{fy:.0f}, {fs:.1f} px/m")
    print("levels", low[0], low[30], low[59], "/", upp[0], upp[30], upp[59], "land", land[0], land[59])


if __name__ == "__main__":
    main()
