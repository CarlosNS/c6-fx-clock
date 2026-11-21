// "El escultor" (full screen, native): the daily steps goal as a sculpture, in the style of Greek red-figure
// pottery. Inside a temple framed by a Greek key, a sculptor in his work tunic carves a statue out of a block
// of marble with mallet and chisel, up on a scaffold that comes down as the work does: every 10 % of the goal
// the figure comes a stretch further out of the stone, from the top down (the fresh cut still rough). At
// 100 % the statue stands on a pedestal, finished, with a gold olive crown, a red glow behind it and laurel
// leaves falling, and the sculptor sits worn out against a column. The percentage on a ribbon, the time, and
// a bar with the steps. No words: nothing to translate.
//
// The scene (background, sculptor) is pixel art at half resolution, doubled; the statue is the only thing at
// the panel's full resolution, from a museum photo (tools/sculpt/: the art, how it is made, the sources).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "control.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "fx.h"
#include "fx_sculpt_art.h"
#include "gfx.h"
#include "steps.h"
#include "ui.h"
#include "ui_fonts.h"

#define W FW  // native: 410 x 502
#define H FH
#define AW SC_BG_W  // the pixel art: 205 x 251, each pixel 2 x 2 on the panel
#define AH SC_BG_H
#define SW (SC_ST_W / 2)  // the statue's box in art pixels (64 x 104)
#define SH (SC_ST_H / 2)
#define SUELO 226         // the floor, in art pixels

static inline uint16_t C(uint32_t v) { return rgb565(v >> 16, (v >> 8) & 255, v & 255); }

typedef struct {
    float x, y, vx, vy, life;
} bit_t;
typedef struct {
    float x, y, vy, vx, r, vr;
} leaf_t;
EXT_RAM_BSS_ATTR static bit_t s_chips[40];
EXT_RAM_BSS_ATTR static leaf_t s_leaves[14];
static int s_nchips, s_phase;
static float s_T, s_cycle, s_wait = 0.5f;
static uint8_t *s_glow;  // PSRAM: the apotheosis glow, per art pixel (0..255)

static uint32_t hsh(int x, int y) { return ((uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663)) % 100; }
static float frand(float a, float b) { return a + (fx_rand() % 10000) * (b - a) / 10000.0f; }

// art-pixel drawing: one art pixel is 2 x 2 on the panel
static inline void apx(uint16_t *fb, int x, int y, uint16_t c)
{
    if ((unsigned)x >= AW || (unsigned)y >= AH) return;
    uint16_t *p = fb + (y * 2) * W + x * 2;
    p[0] = p[1] = p[W] = p[W + 1] = c;
}
static void arect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++) apx(fb, xx, yy, c);
}
static void sprite(uint16_t *fb, int i, int x, int y)
{
    const sc_sprite_t *s = &SC_SPRITES[i];
    for (int yy = 0; yy < s->h; yy++)
        for (int xx = 0; xx < s->w; xx++) {
            uint16_t c = s->px[yy * s->w + xx];
            if (c) apx(fb, x + xx, y + yy, c);
        }
}

static void leaf_new(leaf_t *l)
{
    *l = (leaf_t){frand(20, AW - 20), frand(-30, -4), frand(14, 26), frand(-6, 6), frand(0, 6.28f), frand(-3, 3)};
}

void sculpt_enter(void)
{
    if (!s_glow) {
        s_glow = heap_caps_malloc(AW * AH, MALLOC_CAP_SPIRAM);
        if (s_glow)
            for (int y = 0; y < AH; y++)
                for (int x = 0; x < AW; x++) {
                    float d = sqrtf((float)((x - 88) * (x - 88) + (y - 150) * (y - 150))) / 100;
                    s_glow[y * AW + x] = d >= 1 ? 0 : (uint8_t)(255 * (1 - d) * (1 - d));
                }
    }
    for (int i = 0; i < 14; i++) leaf_new(&s_leaves[i]);
    s_nchips = 0;
}

// The background, doubled, with the glow behind the statue when it is finished
static void background(uint16_t *fb, bool glow, float pulse)
{
    const uint16_t red = rgb565(214, 60, 40);
    for (int y = 0; y < AH; y++) {
        uint16_t row[W];
        const uint16_t *src = SC_BG + y * AW;
        for (int x = 0; x < AW; x++) {
            uint16_t c = src[x];
            if (glow && s_glow) {
                int g = ((int)(s_glow[y * AW + x] * pulse) + ((x + y) & 1) * 9 + (y & 2) * 2) >> 4;  // dithered: no rings
                if (g) c = gfx_blend(c, red, g > 12 ? 12 : g);
            }
            row[2 * x] = row[2 * x + 1] = c;
        }
        memcpy(fb + (2 * y) * W, row, sizeof(row));
        memcpy(fb + (2 * y + 1) * W, row, sizeof(row));
    }
}

// The statue at full resolution: above the carving line the statue; a rough band just above it (the
// fresh cut); the block's chipped edge at the line; the rough block below
static void statue(uint16_t *fb, int stx, int sty, int tramo, bool done)
{
    const int NW = SC_ST_W, NH = SC_ST_H, line = done ? NH : NH * tramo / 10;
    const uint16_t *st = done ? SC_ESTATUA_ORO : SC_ESTATUA;
    const uint8_t *sa = done ? SC_ESTATUA_ORO_A : SC_ESTATUA_A;
    for (int y = 0; y < NH; y++) {
        int Y = sty * 2 + y;
        if ((unsigned)Y >= H) continue;
        uint16_t *row = fb + Y * W + stx * 2;
        for (int x = 0; x < NW; x++) {
            int i = y * NW + x, a = 0;
            uint16_t c = 0;
            if (y < line) {
                if (sa[i]) {
                    c = st[i], a = sa[i];
                    if (!done && line - y < 14 && hsh(x >> 1, y >> 1) < 50) c = SC_BLOQUE[i], a = 255;
                }
            } else if (y - line < 6 && tramo > 0 && hsh(x >> 1, y >> 1) < 45) {
                if (sa[i]) c = st[i], a = sa[i];
            } else {
                c = SC_BLOQUE[i], a = 255;
            }
            if (a >= 240) row[x] = c;
            else if (a > 16) row[x] = gfx_blend(row[x], c, a >> 4);
        }
    }
}

static void scaffold(uint16_t *fb, int x, int alto)
{
    if (alto <= 0) return;
    const int y = SUELO - alto;
    const uint16_t d = C(0x6b4a2f), dd = C(0x5a3b25);
    for (int k = 0; k < 2; k++) {
        int lx = x + 2 + k * 22;
        for (int i = 0; i < alto; i++) {
            apx(fb, (int)(lx - i * 0.12f), y + i, d);
            apx(fb, (int)(lx + 1 - i * 0.12f), y + i, d);
            apx(fb, (int)(lx + 3 + i * 0.12f), y + i, dd);
        }
    }
    for (int yy = y + 10; yy < SUELO - 4; yy += 12) arect(fb, x + 1, yy, 26, 1, dd);
    arect(fb, x - 2, y, 32, 3, C(0x8a5f3c));
    arect(fb, x - 2, y, 32, 1, C(0xa87a52));
}

static void thousands(char *b, size_t n, int v)
{
    if (v >= 1000) snprintf(b, n, "%d.%03d", v / 1000, v % 1000);
    else snprintf(b, n, "%d", v);
}

void sculpt_render(uint16_t *fb, uint32_t t, uint32_t dt)
{
    (void)t;
    int dx_, dy_;
    app_take_drag(&dx_, &dy_);
    // dt follows the per-face speed: its default, 75 %, is the prototype's pace
    const float fdt = (dt > 100 ? 100 : dt) / 1000.0f * (1 / 0.75f);
    s_T += fdt;
    const int goal = g_app.step_goal > 0 ? g_app.step_goal : 10000, st = steps_today();
    const int pct = (int)((int64_t)st * 100 / goal), tramo = pct >= 100 ? 10 : pct / 10;
    const bool done = tramo >= 10;

    background(fb, done, 0.75f + 0.25f * sinf(s_T * 1.6f));

    const int cx = done ? 88 : 90, stx = cx - SW / 2, sty = done ? SUELO - 22 - SH : SUELO - 6 - SH;
    const uint16_t crema = C(0xf1d3b3), piedraM = C(0xcf9a82), piedraO = C(0xa2634f);
    if (done) {  // the pedestal
        int x = cx - 34, y = sty + SH;
        arect(fb, x + 2, y, 64, 4, crema), arect(fb, x + 6, y + 4, 56, 14, piedraM);
        for (int i = 0; i < 6; i++) arect(fb, x + 10 + i * 9, y + 5, 2, 12, piedraO);
        arect(fb, x, y + 18, 68, 4, crema), arect(fb, x, y + 22, 68, 1, piedraO);
    } else {     // a low base under the block
        arect(fb, cx - 32, SUELO - 6, 64, 6, piedraM), arect(fb, cx - 32, SUELO - 6, 64, 1, crema);
    }
    statue(fb, stx, sty, tramo, done);

    if (!done) {
        // the chisel sits 43 px above his feet: the scaffold brings it to the carving line
        int line = sty + SH * tramo / 10, alto = SUELO - (line + 43);
        alto = alto < 0 ? 0 : alto > 80 ? 80 : alto;
        scaffold(fb, 126, alto);
        // the mallet: wound up, coming down, striking (a pause of its own before each blow)
        s_cycle += fdt;
        float dur = s_phase == 0 ? s_wait : s_phase == 1 ? 0.07f : 0.22f;
        if (s_cycle >= dur) {
            s_cycle = 0;
            s_phase = (s_phase + 1) % 3;
            if (s_phase == 2)
                for (int i = 0; i < 5 && s_nchips < 40; i++)
                    s_chips[s_nchips++] = (bit_t){stx + SW + 1.0f, SUELO - alto - 43.0f, frand(-10, 30), frand(-50, -15), 1.3f};
            if (s_phase == 0) s_wait = frand(0.35f, 0.8f);
        }
        sprite(fb, s_phase, stx + SW - 10, SUELO - alto - 78);
    } else {
        // worn out against the column: breathing hard, now and then wiping his brow
        int f = fmodf(s_T, 7) < 1.4f ? 2 : ((int)(s_T / 0.5f) & 1);
        const int x0 = 121, y0 = SUELO - 54;
        sprite(fb, 3 + f, x0, y0);
        float g = fmodf(s_T * 0.9f, 1);
        apx(fb, x0 + 50, (int)(y0 + 12 + g * 7), rgb565(159, 208, 255));
        arect(fb, x0 + 2, SUELO - 3, 7, 3, C(0x40221a)), arect(fb, x0 + 8, SUELO - 2, 7, 2, C(0x6b4a2f));
        // laurel leaves falling, gold
        const uint16_t oro = C(0xf2b33d), oroC = C(0xffe08a);
        for (int i = 0; i < 14; i++) {
            leaf_t *l = &s_leaves[i];
            l->y += l->vy * fdt;
            l->x += (l->vx + sinf(s_T * 2 + l->r) * 8) * fdt;
            l->r += l->vr * fdt;
            int c = cosf(l->r) > 0 ? 1 : -1;
            apx(fb, (int)l->x, (int)l->y, oro), apx(fb, (int)l->x + c, (int)l->y - 1, oroC), apx(fb, (int)l->x - c, (int)l->y + 1, oro);
            if (l->y > AH) leaf_new(l);
        }
        // glints on the polished marble
        for (int k = 0; k < 6; k++) {
            float tt = fmodf(s_T * 0.7f + k * 0.37f, 1);
            if (tt >= 0.25f) continue;
            int gx = stx * 2 + 40 + (k * 29) % 50, gy = sty * 2 + 30 + (k * 41) % 120, al = (int)(16 * sinf(tt / 0.25f * 3.14159f));
            uint16_t w = rgb565(255, 248, 230);
            for (int k2 = -3; k2 <= 4; k2++) {
                if ((unsigned)(gy + k2) < H) fb[(gy + k2) * W + gx] = gfx_blend(fb[(gy + k2) * W + gx], w, al);
                if ((unsigned)(gx + k2) < W) fb[gy * W + gx + k2] = gfx_blend(fb[gy * W + gx + k2], w, al);
            }
        }
    }
    // stone chips: fly off the block, bounce once and lie on the floor a while
    const uint16_t chip = C(0xe9c3a8);
    for (int i = 0; i < s_nchips;) {
        bit_t *b = &s_chips[i];
        b->vy += 160 * fdt;
        b->x += b->vx * fdt;
        b->y += b->vy * fdt;
        if (b->y > SUELO - 1) b->y = SUELO - 1, b->vx *= 0.5f, b->vy = 0;
        b->life -= fdt * 0.4f;
        if (b->life <= 0) {
            *b = s_chips[--s_nchips];
            continue;
        }
        apx(fb, (int)b->x, (int)b->y, chip);
        i++;
    }

    // The words, at full resolution: the percentage on the ribbon, the time, the steps in the bar
    ui_begin(fb);
    char buf[32], n1[12], n2[12];
    snprintf(buf, sizeof(buf), "%d %%", pct > 999 ? 999 : pct);
    ui_print_c(&ui_jersey, 2, W / 2, 74 - ui_line_h(&ui_jersey, 2) / 2, buf, done ? C(0xffe08a) : crema, false);
    if (done)  // two little laurel sprigs on the ribbon
        for (int s = -1; s <= 1; s += 2)
            for (int i = 0; i < 5; i++) {
                int x = W / 2 + s * (44 + i * 7), y = 72 + (i > 2 ? i - 2 : 2 - i) * 2;
                gfx_aa_capsule(fb, x * 16, (y - 3) * 16, (x - s * 2) * 16, (y - 6) * 16, 36, C(0xf2b33d), 16);
                gfx_aa_capsule(fb, x * 16, (y + 3) * 16, (x - s * 2) * 16, (y + 6) * 16, 36, C(0xf2b33d), 16);
            }
    clock_hhmm(buf, true);
    ui_print_c(&ui_jersey, 5, W / 2, 132 - ui_line_h(&ui_jersey, 5) / 2, buf, crema, false);
    // the bar: filled to the steps, a light line on top
    float f = goal ? (float)st / goal : 0;
    f = f > 1 ? 1 : f;
    int fw = ((int)(230 * f)) & ~1;
    uint16_t fill = done ? C(0xc23b28) : C(0xb84a33), hi = rgb565(255, 200, 160);
    for (int y = 170; y < 188; y++)
        for (int x = 90; x < 90 + fw; x++) fb[y * W + x] = y < 172 ? gfx_blend(fill, hi, 4) : fill;
    thousands(n1, sizeof(n1), st), thousands(n2, sizeof(n2), goal);
    snprintf(buf, sizeof(buf), "%s / %s", n1, n2);
    ui_print_c(&ui_vt, 1, W / 2, 179 - ui_line_h(&ui_vt, 1) / 2, buf, crema, false);
}
