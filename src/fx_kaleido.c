// "Caleidoscopio" (full screen, native): pieces of glass inside a tube, multiplied by mirrors on true black.
// Finishes: gold line work (Art Deco), clear crystal with a faint rainbow edge, mother-of-pearl, ink (one
// hue) and dark jewels with gold leading. Three mirrors tile the whole screen with triangles; two make a
// round mandala of 3..12 sectors. The pieces settle toward the side the mirrors see: where the wrist tips
// them (the accelerometer) or, with the watch lying flat, gently on their own, and turning the tube makes
// them tumble. Each minute has its own mandala (the time is the seed): when it changes the tube makes half a
// turn and the pieces become the next minute's. Dragging round the centre turns the tube; a tap shakes it.
// The time, in thin digits, sits on a soft black lens, plain, or cut out in black.
//
// How it stays fast: the pieces are drawn each frame into a small texture that covers only what the mirrors
// see (one wedge, or one triangle) at about the screen's own scale, and a table built when the settings
// change says which texture pixel every screen pixel shows, so the mirrors cost one lookup per pixel (with
// three mirrors each row is a few straight runs instead, and no table is read). Pieces are convex polygons
// drawn row by row in fixed point: each row's span comes from the edges, the signed distance to the outline
// gives anti-aliased fill and outline at once, and the interior of the span is plain fill. They are drawn
// band by band in internal RAM, and while this core draws the next texture the other core copies the
// previous one through the mirrors (this one joins it when done). Texture index 0 is a black pixel that
// stands for "outside the viewer" and the core of the lens behind the time.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "clock.h"
#include "control.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "fonts.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "fx.h"
#include "gfx.h"
#include "lcd.h"

#define W FW  // native: 410 x 502 px, the whole screen
#define H FH
#define RC 124.0f       // radius of the tube's chamber, in chamber units
#define MAXP 58
#define MAXV 16
#define TEX_MAX 65534   // texture pixels (indices 1..TEX_MAX; 0 is the black "outside" pixel)
#define PI_F 3.14159265f

typedef struct {
    float x, y, vx, vy, a, va, s;     // chamber units, in the tube's frame
    float fs;                          // the previous minute's size (during a change)
    uint8_t ci, fci, nv, fnv;
    bool from;
    float px[MAXV], py[MAXV];          // outline, in units of s
    float fpx[MAXV], fpy[MAXV];        // the previous minute's outline
} piece_t;

typedef struct {
    float f[3][3], fa[3];   // fill colour and opacity at t = 0, tm, 1 (t runs across the piece)
    float st[3][3], sa;     // outline colour at t = 0, tm, 1 and its opacity
    float tm, hw;           // middle stop; half the outline width (texture px)
    bool add, fringe;       // additive light (gold, crystal, pearl) or opaque paint; rainbow edge
} paint_t;

EXT_RAM_BSS_ATTR static piece_t s_p[MAXP];
static int s_n, s_type = -1, s_key = -1;
static uint16_t *s_lut, *s_tex;     // PSRAM: W*H entries; the texture being drawn (TEX_MAX + 1 pixels)
// Two textures: while this core draws the pieces into one, the other core copies the one drawn in the
// previous frame through the mirrors (the screen shows the pieces one frame late, which nobody can see)
static uint16_t *s_texb[2];
static int s_w;
static TaskHandle_t s_worker;
static SemaphoreHandle_t s_go, s_done;
static uint16_t *volatile s_job_fb;
static const uint16_t *volatile s_job_tex;
static int s_tw, s_th, s_built = -1;
#define RING_MAX 40000
#define RUN_MAX 12000
// With three mirrors every triangle of the screen shows the texture moved, turned or flipped, so along a row
// the texture position advances by a fixed step: each row is a few runs, and the copy reads no table
typedef struct {
    int16_t n;              // n < 0: a black run of -n pixels
    int32_t u, v, du, dv;   // texture position (16.16) of the first pixel and its step
} run_t;
static run_t *s_runs;               // PSRAM
static uint16_t *s_rowrun;          // PSRAM: first run of each row (H + 1 entries)
static int s_nruns = -1;            // -1: use the table
static uint32_t *s_ring;            // PSRAM: the lens rim, pixel index | dimming << 24
static int s_nring;
#define KEY() (g_app.kl_tube | g_app.kl_sect << 2 | (!g_app.kl_refl) << 6 | (!g_app.kl_view) << 7 | g_app.kl_grav << 8 | g_app.kl_time << 9 | g_app.kl_tstyle << 11)
static float s_X0, s_Y0, s_kt;      // texture = (canonical chamber point - (X0, Y0)) * kt
static float s_tube, s_tubeV, s_phi, s_T, s_trans = -1, s_hwscale;
static uint32_t s_rs;
static bool s_was;
static float s_la, s_moved;
static int64_t s_t0;

static float rnd(void)
{
    uint32_t t = (s_rs += 0x6D2B79F5u);
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (float)((t ^ (t >> 14)) >> 8) / 16777216.0f;
}


// ---- piece outlines (always made convex: the rasterizer needs it) ----
static int hull(float *x, float *y, int n)
{
    // monotone chain; sorted by x then y
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && (x[j] < x[j - 1] || (x[j] == x[j - 1] && y[j] < y[j - 1])); j--) {
            float t = x[j]; x[j] = x[j - 1]; x[j - 1] = t;
            t = y[j]; y[j] = y[j - 1]; y[j - 1] = t;
        }
    float hx[2 * MAXV], hy[2 * MAXV];
#define CROSS(i) ((hx[k - 1] - hx[k - 2]) * (y[i] - hy[k - 2]) - (hy[k - 1] - hy[k - 2]) * (x[i] - hx[k - 2]))
    int k = 0;
    for (int i = 0; i < n; i++) {  // lower half
        while (k >= 2 && CROSS(i) <= 0) k--;
        hx[k] = x[i]; hy[k] = y[i]; k++;
    }
    for (int i = n - 2, lo = k + 1; i >= 0; i--) {  // upper half
        while (k >= lo && CROSS(i) <= 0) k--;
        hx[k] = x[i]; hy[k] = y[i]; k++;
    }
    k--;  // the last point is the first one again
#undef CROSS
    if (k > MAXV) k = MAXV;
    for (int i = 0; i < k; i++) { x[i] = hx[i]; y[i] = hy[i]; }
    return k;
}

static int make_shape(int type, float *x, float *y)
{
    int n = 0;
    if (type == 0) {  // a thin shard: a sliver triangle or a long kite
        float L = 0.8f + rnd() * 0.5f, w = 0.12f + rnd() * 0.3f;
        if (rnd() < 0.5f) {
            float r = rnd();
            x[0] = -L; y[0] = -w * r; x[1] = L; y[1] = 0; x[2] = -0.3f * L; y[2] = w; n = 3;
        } else {
            x[0] = -L; y[0] = 0; x[1] = 0; y[1] = -w; x[2] = L; y[2] = 0; x[3] = 0.15f; y[3] = w; n = 4;
        }
    } else if (type == 1) {  // a crystal: six corners at irregular angles and distances
        for (int k = 0; k < 6; k++) {
            float a = k * PI_F / 3 + (rnd() - 0.5f) * 0.7f, r = 0.55f + rnd() * 0.45f;
            x[k] = cosf(a) * r; y[k] = sinf(a) * r;
        }
        n = 6;
    } else if (type == 2 || type == 3) {  // a bead (round) or a drop of oil (oval)
        float rx = type == 2 ? 0.68f : 1.3f, ry = type == 2 ? 0.68f : 0.95f;
        for (int k = 0; k < 12; k++) { x[k] = cosf(k * PI_F / 6) * rx; y[k] = sinf(k * PI_F / 6) * ry; }
        n = 12;
    } else {  // a petal: two quadratic curves, tip at the top
        for (int k = 0; k < 6; k++) {
            float t = k / 6.0f, u = 1 - t;
            x[k] = 2 * u * t * 0.75f; y[k] = u * u * -1.1f + 2 * u * t * -0.1f + t * t * 0.9f;
            x[k + 6] = 2 * u * t * -0.75f; y[k + 6] = u * u * 0.9f + 2 * u * t * -0.1f + t * t * -1.1f;
        }
        n = 12;
    }
    return hull(x, y, n);
}

// ---- the set of pieces: from the minute (or at random) ----
static const int COUNT[3] = {20, 38, 58};
static const float SMIN[3] = {14, 15, 13}, SMAX[3] = {26, 28, 24};

static void gen(uint32_t seed, int n, int type, bool keep)
{
    s_rs = seed;
    int q = g_app.kl_num;
    for (int i = 0; i < n; i++) {
        piece_t *p = &s_p[i];
        float s = SMIN[q] + rnd() * (SMAX[q] - SMIN[q]), rr = sqrtf(rnd()) * (RC - s * 0.9f), a = rnd() * 2 * PI_F;
        float ang = rnd() * 2 * PI_F;
        int ci = (int)(rnd() * 6) % 6;
        if (keep) {
            p->from = true;
            p->fs = p->s; p->fci = p->ci; p->fnv = p->nv;
            memcpy(p->fpx, p->px, sizeof p->px);
            memcpy(p->fpy, p->py, sizeof p->py);
        } else {
            p->from = false;
            p->x = rr * cosf(a); p->y = rr * sinf(a);
            p->vx = p->vy = p->va = 0;
            p->a = ang;
        }
        p->s = s;
        p->ci = (uint8_t)ci;
        p->nv = (uint8_t)make_shape(type, p->px, p->py);
    }
    s_n = n;
    s_type = type;
}

static void shake(float v)
{
    for (int i = 0; i < s_n; i++) {
        s_p[i].vx += (rnd() - 0.5f) * 2 * v;
        s_p[i].vy += (rnd() - 0.5f) * 2 * v;
        s_p[i].va += (rnd() - 0.5f) * 6;
    }
}

static int minute_now(void) { return g_now.valid ? g_now.h * 60 + g_now.m : 0; }
static uint32_t seed_of(int m) { return 0x9E3779B1u ^ ((uint32_t)m * 2654435761u); }

static void refresh(void)
{
    int m = minute_now(), n = COUNT[g_app.kl_num], type = g_app.kl_piece;
    if (n != s_n || type != s_type) {
        s_key = m;
        gen(g_app.kl_min ? seed_of(m) : esp_random(), n, type, false);
        s_trans = -1;
    } else if (g_app.kl_min && m != s_key) {
        s_key = m;
        gen(seed_of(m), n, type, true);
        s_trans = 0;
        if (g_app.kl_grav && hypotf(g_app.grav_x, g_app.grav_y) > 150) shake(150);
    }
}

// ---- the table: which texture pixel each screen pixel shows ----
// The texture is stored in 8 x 8 tiles (64 pixels, 128 bytes): the mirrors read it in every direction (with
// three mirrors a screen row crosses it diagonally) and tiles keep neighbouring pixels in the same cache lines.
static inline __attribute__((always_inline)) int tex_row(int v) { return 1 + (((v >> 3) * (s_tw >> 3)) << 6) + ((v & 7) << 3); }
static inline __attribute__((always_inline)) int tex_col(int u) { return ((u >> 3) << 6) + (u & 7); }

static void build_lut(void)
{
    int tube = g_app.kl_tube, N = g_app.kl_sect, mir = !g_app.kl_refl, circ = !g_app.kl_view, grav = g_app.kl_grav;
    float cx = W / 2.0f, cy = H / 2.0f, Rv = circ ? 200 : 324, k, X1, Y1;
    float w = 2 * PI_F / N, Rt = circ ? 96 : 112, Rs = grav ? 78 : 118, off = grav ? 42 : 0;
    if (tube == 2) {
        k = Rv / RC;
        float half = RC * sinf(fminf(w / 2, PI_F / 2));
        s_X0 = 0; X1 = RC; s_Y0 = -half; Y1 = half;
    } else {
        k = Rt / Rs;
        s_X0 = off - Rs * 0.8660254f; X1 = off + Rs * 0.8660254f; s_Y0 = -Rs; Y1 = Rs * 0.5f;
    }
    float ts = sqrtf(TEX_MAX / ((X1 - s_X0) * (Y1 - s_Y0) * k * k));
    if (ts > 1) ts = 1;
    for (;; ts *= 0.98f) {  // whole tiles of 8 x 8
        s_kt = k * ts;
        s_tw = ((int)ceilf((X1 - s_X0) * s_kt) + 1 + 7) & ~7;
        s_th = ((int)ceilf((Y1 - s_Y0) * s_kt) + 1 + 7) & ~7;
        if (s_tw * s_th <= TEX_MAX) break;
    }
    s_hwscale = ts;  // outline widths are given in screen px
    // the three mirrors' triangle (screen px, centred), edges as inward-facing lines
    float ex[3], ey[3], enx[3], eny[3];
    for (int i = 0; i < 3; i++) {
        float a0 = -PI_F / 2 + i * 2 * PI_F / 3, a1 = -PI_F / 2 + (i + 1) * 2 * PI_F / 3;
        float ax = Rt * cosf(a0), ay = Rt * sinf(a0), bx = Rt * cosf(a1), by = Rt * sinf(a1);
        float nx = -(by - ay), ny = bx - ax, l = sqrtf(nx * nx + ny * ny);
        nx /= l; ny /= l;
        if (nx * -ax + ny * -ay < 0) { nx = -nx; ny = -ny; }
        ex[i] = ax; ey[i] = ay; enx[i] = nx; eny[i] = ny;
    }
    // the lens behind the time (see below): its core is black
    float lrx = 0, lry = 0;
    if (g_app.kl_time != 2 && g_app.kl_tstyle == 0) {
        const font_t *f = g_app.kl_time == 0 ? &font_thin_xl : &font_thin_m;
        float em = f->h / 0.70f;
        lrx = font_width(f, "00:00", g_app.kl_time == 0 ? 4 : 2) / 2.0f + em * 0.42f;
        lry = em * 0.62f;
    }
    bool runs = tube == 3 && s_runs && s_rowrun;
    int nr = 0;
    run_t *cur = NULL;
    float pu = 0, pv = 0;
    uint16_t *o = s_lut;
    for (int y = 0; y < H; y++) {
        if (runs) s_rowrun[y] = (uint16_t)nr;
        cur = NULL;
        for (int x = 0; x < W; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, r = sqrtf(dx * dx + dy * dy), qx, qy;
            bool black = (circ && r >= 200) || (lrx > 0 && (dx / lrx) * (dx / lrx) + (dy / lry) * (dy / lry) < 0.72f * 0.72f);
            if (black) {
                *o++ = 0;
                if (runs) {
                    if (cur && cur->n < 0) cur->n--;
                    else if (nr < RUN_MAX) { cur = &s_runs[nr++]; cur->n = -1; }
                    else runs = false;
                }
                continue;
            }
            if (tube == 2) {
                float a = atan2f(dy, dx) + PI_F / 2 + w / 2;
                a = fmodf(a, 2 * PI_F);
                if (a < 0) a += 2 * PI_F;
                float t;
                if (mir) { t = fmodf(a, 2 * w); if (t > w) t = 2 * w - t; }
                else t = fmodf(a, w);
                float an = t - w / 2, rs = fminf(r / k, RC - 1);
                qx = rs * cosf(an); qy = rs * sinf(an);
            } else {
                float px = dx, py = dy;
                for (int it = 0; it < 80; it++) {
                    bool ch = false;
                    for (int i = 0; i < 3; i++) {
                        float d = (px - ex[i]) * enx[i] + (py - ey[i]) * eny[i];
                        if (d < 0) { px -= 2 * d * enx[i]; py -= 2 * d * eny[i]; ch = true; }
                    }
                    if (!ch) break;
                }
                qx = off + px / k; qy = py / k;
            }
            float fu = fminf(fmaxf((qx - s_X0) * s_kt, 0), s_tw - 0.001f), fv = fminf(fmaxf((qy - s_Y0) * s_kt, 0), s_th - 0.001f);
            int u = (int)fu, v = (int)fv;
            *o++ = (uint16_t)(tex_row(v) + tex_col(u));
            if (runs) {
                bool join = false;
                if (cur && cur->n > 0) {
                    if (cur->n == 1) {
                        float du = fu - pu, dv = fv - pv;
                        if (fabsf(du) < 1.5f && fabsf(dv) < 1.5f) {
                            cur->du = (int32_t)(du * 65536);
                            cur->dv = (int32_t)(dv * 65536);
                            join = true;
                        }
                    } else {
                        float eu = (cur->u + (int64_t)cur->du * cur->n) / 65536.0f, ev = (cur->v + (int64_t)cur->dv * cur->n) / 65536.0f;
                        join = fabsf(eu - fu) < 0.02f && fabsf(ev - fv) < 0.02f;
                    }
                }
                if (join) cur->n++;
                else if (nr < RUN_MAX) {
                    cur = &s_runs[nr++];
                    cur->n = 1;
                    cur->u = (int32_t)(fu * 65536); cur->v = (int32_t)(fv * 65536); cur->du = cur->dv = 0;
                } else runs = false;
                pu = fu; pv = fv;
            }
        }
    }
    if (runs) s_rowrun[H] = (uint16_t)nr;
    s_nruns = runs ? nr : -1;
    // The rim of the lens behind the time is dimmed after the copy (its core shows the black pixel)
    s_nring = 0;
    if (g_app.kl_time != 2 && g_app.kl_tstyle == 0 && s_ring) {
        const font_t *f = g_app.kl_time == 0 ? &font_thin_xl : &font_thin_m;
        float em = f->h / 0.70f, rx = font_width(f, "00:00", g_app.kl_time == 0 ? 4 : 2) / 2.0f + em * 0.42f, ry = em * 0.62f;
        for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++)
            for (int x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry, r = sqrtf(u * u + v * v);
                if (r >= 1) continue;
                if (r < 0.72f) continue;
                int kk = (int)((1 - 0.96f * (1 - r) / 0.28f) * 256);
                if (kk < 256 && s_nring < RING_MAX) s_ring[s_nring++] = (uint32_t)(y * W + x) | (uint32_t)kk << 24;
            }
    }
    s_built = KEY();
}

// ---- finishes ----
static void hsl(float h, float s, float l, float *o)
{
    s /= 100; l /= 100;
    float a = s * fminf(l, 1 - l);
    for (int i = 0; i < 3; i++) {
        float n = i == 0 ? 0 : i == 1 ? 8 : 4, k = fmodf(n + h / 30, 12);
        o[i] = (l - a * fmaxf(-1, fminf(fminf(k - 3, 9 - k), 1))) * 255;
    }
}
static void set3(float *o, float r, float g, float b) { o[0] = r; o[1] = g; o[2] = b; }
static void shade3(float *o, const float *c, float f)
{
    for (int i = 0; i < 3; i++) o[i] = f > 1 ? c[i] + (255 - c[i]) * (f - 1) : c[i] * f;
}

static const uint8_t GEM[6][3] = {{0x12, 0x3a, 0x8c}, {0x0d, 0x5e, 0x45}, {0x7a, 0x14, 0x30},
                                  {0x3b, 0x1a, 0x6e}, {0x0f, 0x6f, 0x7a}, {0x7a, 0x52, 0x0f}};

static void paint_for(int art, int ci, paint_t *P)
{
    memset(P, 0, sizeof *P);
    P->tm = 0.5f;
    float hue = (float)g_app.kl_hue;
    switch (art) {
    default:  // gold: a faint warm glass, gold outlines
    case 0: {
        float fa = 0.05f + 0.04f * (ci % 3);
        for (int i = 0; i < 3; i++) { set3(P->f[i], 200, 150, 60); P->fa[i] = fa; }
        set3(P->st[0], 255, 240, 194); set3(P->st[1], 217, 168, 69); set3(P->st[2], 138, 100, 32);
        P->sa = 1; P->tm = 0.45f; P->hw = 0.85f; P->add = true;
        break;
    }
    case 1:  // crystal: almost clear, white edges with a rainbow fringe
        set3(P->f[0], 255, 255, 255); P->fa[0] = 0.26f;
        set3(P->f[1], 228, 235, 255); P->fa[1] = 0.145f;
        set3(P->f[2], 200, 215, 255); P->fa[2] = 0.03f;
        for (int i = 0; i < 3; i++) set3(P->st[i], 255, 255, 255);
        P->sa = 0.82f; P->hw = 0.7f; P->add = true; P->fringe = true;
        break;
    case 2: {  // mother-of-pearl: pastel light that drifts slowly through the hues
        float h = fmodf(hue + ci * 40 + s_T * 5, 360);
        hsl(h, 45, 88, P->f[0]); hsl(fmodf(h + 60, 360), 40, 70, P->f[1]); hsl(h, 45, 88, P->f[2]);
        P->fa[0] = 0.5f; P->fa[1] = 0.28f; P->fa[2] = 0.1f; P->tm = 0.6f;
        for (int i = 0; i < 3; i++) set3(P->st[i], 255, 252, 246);
        P->sa = 0.7f; P->hw = 0.65f; P->add = true;
        break;
    }
    case 3: {  // ink: one hue, from very dark to medium, light outlines
        hsl(hue, 62, 10 + (ci % 6) * 6, P->f[0]); hsl(hue, 70, 4 + (ci % 6) * 3, P->f[2]);
        for (int i = 0; i < 3; i++) P->f[1][i] = (P->f[0][i] + P->f[2][i]) / 2;
        P->fa[0] = P->fa[1] = P->fa[2] = 1;
        float s[3]; hsl(hue, 75, 72, s);
        for (int i = 0; i < 3; i++) memcpy(P->st[i], s, sizeof s);
        P->sa = 0.75f; P->hw = 0.65f;
        break;
    }
    case 4: {  // jewels: deep gem colours, gold leading
        float c[3] = {GEM[ci % 6][0], GEM[ci % 6][1], GEM[ci % 6][2]};
        shade3(P->f[0], c, 1.45f); memcpy(P->f[1], c, sizeof c); shade3(P->f[2], c, 0.35f);
        P->fa[0] = P->fa[1] = P->fa[2] = 1;
        set3(P->st[0], 246, 227, 161); set3(P->st[2], 138, 100, 32);
        for (int i = 0; i < 3; i++) P->st[1][i] = (P->st[0][i] + P->st[2][i]) / 2;
        P->sa = 1; P->hw = 1.2f;
        break;
    }
    }
    P->hw *= s_hwscale;
}

static void paint_mix(paint_t *a, const paint_t *b, float t)
{
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            a->f[i][j] += (b->f[i][j] - a->f[i][j]) * t;
            a->st[i][j] += (b->st[i][j] - a->st[i][j]) * t;
        }
        a->fa[i] += (b->fa[i] - a->fa[i]) * t;
    }
}

// ---- drawing one convex piece into the texture ----
// Floating point is slow here (a dependent operation every dozen cycles, division in software), so the
// spans are found with reciprocals worked out once per piece and the pixels are walked in 16.16 fixed point.
#define GSTEPS 32
#define FX16(v) ((int32_t)((v) * 65536.0f))
static inline __attribute__((always_inline)) int fceil(float v) { int i = (int)v; return (float)i < v ? i + 1 : i; }
static inline __attribute__((always_inline)) int ffloor(float v) { int i = (int)v; return (float)i > v ? i - 1 : i; }

// A piece ready to draw: its edges, its span of rows and columns, and its gradient as integer tables
typedef struct {
    int n, iy0, iy1, ix0b, ix1b;
    float nx[MAXV], ny[MAXV], c[MAXV], inv[MAXV];
    int32_t inx[MAXV];
    float m, mx, my, gdx, gdy, isc;
    int32_t H5, HF, DT;
    int sa256;
    uint8_t opaque, fringe;
    int16_t fl[GSTEPS][3], sl[GSTEPS][3], fa256[GSTEPS];
    uint16_t f565[GSTEPS];
} prep_t;
EXT_RAM_BSS_ATTR static prep_t s_prep[MAXP];

static bool prepare(prep_t *q, const float *vx, const float *vy, int n, float gdx, float gdy, float sc, const paint_t *P)
{
    float mx = 0, my = 0;
    for (int i = 0; i < n; i++) { mx += vx[i]; my += vy[i]; }
    mx /= n; my /= n;
    float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float ex_ = vx[j] - vx[i], ey_ = vy[j] - vy[i], L = sqrtf(ex_ * ex_ + ey_ * ey_), nx = 0, ny = 0, c = 1e9f;
        if (L >= 1e-4f) {
            float il = 1 / L;
            nx = ey_ * il; ny = -ex_ * il;
            if (nx * (mx - vx[i]) + ny * (my - vy[i]) > 0) { nx = -nx; ny = -ny; }
            c = nx * vx[i] + ny * vy[i];
        }
        q->nx[i] = nx; q->ny[i] = ny; q->c[i] = c;
        q->inv[i] = fabsf(nx) > 1e-5f ? 1 / nx : 0;
        q->inx[i] = FX16(nx);
        bx0 = fminf(bx0, vx[i]); bx1 = fmaxf(bx1, vx[i]); by0 = fminf(by0, vy[i]); by1 = fmaxf(by1, vy[i]);
    }
    float m = P->hw + (P->fringe ? 1.9f : 1.0f);
    int iy0 = ffloor(by0 - m), iy1 = fceil(by1 + m), ix0b = ffloor(bx0 - m), ix1b = fceil(bx1 + m);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > s_th - 1) iy1 = s_th - 1;
    if (ix0b < 0) ix0b = 0;
    if (ix1b > s_tw - 1) ix1b = s_tw - 1;
    if (iy0 > iy1 || ix0b > ix1b) return false;
    q->n = n; q->iy0 = iy0; q->iy1 = iy1; q->ix0b = ix0b; q->ix1b = ix1b;
    q->m = m; q->mx = mx; q->my = my; q->gdx = gdx; q->gdy = gdy; q->isc = 1 / sc;
    // The gradient across the piece in GSTEPS steps: fill (premultiplied by its opacity when it is light
    // that adds up) and outline, as 0..255 integers; and the fill packed, for opaque interiors
    float itm = 1 / P->tm, itm2 = 1 / (1 - P->tm);
    for (int k = 0; k < GSTEPS; k++) {
        float tt = k * (1.0f / (GSTEPS - 1));
        int i0 = tt < P->tm ? 0 : 1;
        float u = i0 ? (tt - P->tm) * itm2 : tt * itm, fa = P->fa[i0] + (P->fa[i0 + 1] - P->fa[i0]) * u;
        for (int j = 0; j < 3; j++) {
            float fc = P->f[i0][j] + (P->f[i0 + 1][j] - P->f[i0][j]) * u;
            q->fl[k][j] = (int16_t)(P->add ? fc * fa : fc);
            q->sl[k][j] = (int16_t)(P->st[i0][j] + (P->st[i0 + 1][j] - P->st[i0][j]) * u);
        }
        q->fa256[k] = (int16_t)(fa * 256);
        q->f565[k] = (uint16_t)((q->fl[k][0] >> 3) << 11 | (q->fl[k][1] >> 2) << 5 | (q->fl[k][2] >> 3));
    }
    q->sa256 = (int)(P->sa * 256);
    q->opaque = !P->add;
    q->fringe = P->fringe;
    q->H5 = FX16(P->hw + 0.5f);
    q->HF = FX16(P->hw + 1.9f);
    q->DT = FX16(gdx * q->isc * 0.5f * (GSTEPS - 1));
    return true;
}

// Draws rows y0..y1 of a prepared piece into a band of the texture held in internal RAM (`buf` holds the
// texture from index `base` on: a whole number of 8-row tiles, so it maps 1:1 onto the texture)
static IRAM_ATTR void raster_rows(const prep_t *qp, int y0, int y1, uint16_t *buf, int base)
{
    prep_t qq = *qp;  // into internal RAM: the other core streams the screen through the shared cache
    const prep_t *q = &qq;
    const int n = q->n, sa256 = q->sa256, opaque = q->opaque, fringe = q->fringe;
    const int32_t H5 = q->H5, HF = q->HF, DT = q->DT;
    // pixels at least this far inside every edge have neither outline nor fringe: plain fill
    const float mi = (fringe ? q->HF : q->H5) / 65536.0f + 0.5f;
    int32_t e[MAXV];
    for (int y = y0; y <= y1; y++) {
        float yc = y + 0.5f, xl = (float)q->ix0b, xr = (float)q->ix1b + 1, il = -1e9f, ir = 1e9f;
        bool skip = false, noin = false;
        for (int i = 0; i < n; i++) {
            float nx = q->nx[i], k = q->c[i] - q->ny[i] * yc;
            if (nx > 1e-5f) {
                float b = (k + q->m) * q->inv[i], bi = (k - mi) * q->inv[i];
                if (b < xr) xr = b;
                if (bi < ir) ir = bi;
            } else if (nx < -1e-5f) {
                float b = (k + q->m) * q->inv[i], bi = (k - mi) * q->inv[i];
                if (b > xl) xl = b;
                if (bi > il) il = bi;
            } else {
                if (-k > q->m) skip = true;
                if (-k > -mi) noin = true;
            }
        }
        if (skip) continue;
        int x0 = fceil(xl - 0.5f), x1 = ffloor(xr - 0.5f);
        if (x0 < q->ix0b) x0 = q->ix0b;
        if (x1 > q->ix1b) x1 = q->ix1b;
        if (x0 > x1) continue;
        int xi0 = noin ? x1 + 1 : fceil(il - 0.5f), xi1 = noin ? x1 : ffloor(ir - 0.5f);
        if (xi0 < x0) xi0 = x0;
        if (xi1 > x1) xi1 = x1;
        if (xi0 > xi1) { xi0 = x1 + 1; xi1 = x1; }
        float xc = x0 + 0.5f;
        for (int i = 0; i < n; i++) e[i] = FX16(q->nx[i] * xc + q->ny[i] * yc - q->c[i]);
        int32_t T = FX16((((xc - q->mx) * q->gdx + (yc - q->my) * q->gdy) * q->isc + 1) * 0.5f * (GSTEPS - 1));
        uint16_t *row = buf + (tex_row(y) - base);
        int x = x0;
        for (int seg = 0; seg < 3; seg++) {
            int xe = seg == 0 ? xi0 - 1 : seg == 1 ? xi1 : x1;
            if (seg == 1) {  // the interior: fill only
                int len = xe - x + 1;
                if (len <= 0) continue;
                for (; x <= xe; x++, T += DT) {
                    int ti = T <= 0 ? 0 : (T >> 16) >= GSTEPS - 1 ? GSTEPS - 1 : (int)(T >> 16);
                    uint16_t *px = row + tex_col(x);
                    if (opaque && q->fa256[ti] >= 256) { *px = q->f565[ti]; continue; }
                    const int16_t *fl = q->fl[ti];
                    uint16_t v = *px;
                    int R = (v >> 8) & 0xF8, G = (v >> 3) & 0xFC, B = (v << 3) & 0xF8;
                    if (!opaque) {
                        R += fl[0]; G += fl[1]; B += fl[2];
                        if (R > 255) R = 255;
                        if (G > 255) G = 255;
                        if (B > 255) B = 255;
                    } else {
                        int fa = q->fa256[ti];
                        R += (fl[0] - R) * fa >> 8; G += (fl[1] - G) * fa >> 8; B += (fl[2] - B) * fa >> 8;
                    }
                    *px = (uint16_t)((R >> 3) << 11 | (G >> 2) << 5 | (B >> 3));
                }
                for (int i = 0; i < n; i++) e[i] += q->inx[i] * len;
                continue;
            }
            for (; x <= xe; x++, T += DT) {
                int32_t d = e[0];
                int kk = 0;
                for (int i = 1; i < n; i++)
                    if (e[i] > d) { d = e[i]; kk = i; }
                for (int i = 0; i < n; i++) e[i] += q->inx[i];
                int32_t ad = d < 0 ? -d : d;
                if (d > H5 && (!fringe || ad > HF)) continue;
                int cf = d >= 32768 ? 0 : d <= -32768 ? 256 : (32768 - d) >> 8;
                int32_t sm = H5 - ad;
                int cs = sm <= 0 ? 0 : sm >= 65536 ? sa256 : (sm >> 8) * sa256 >> 8;
                int ti = T <= 0 ? 0 : (T >> 16) >= GSTEPS - 1 ? GSTEPS - 1 : (int)(T >> 16);
                uint16_t *px = row + tex_col(x);
                if (opaque && cf == 256 && cs == 0 && q->fa256[ti] >= 256) { *px = q->f565[ti]; continue; }
                const int16_t *fl = q->fl[ti], *sl = q->sl[ti];
                uint16_t v = *px;
                int R = (v >> 8) & 0xF8, G = (v >> 3) & 0xFC, B = (v << 3) & 0xF8;
                if (!opaque) {
                    R += (fl[0] * cf + sl[0] * cs) >> 8;
                    G += (fl[1] * cf + sl[1] * cs) >> 8;
                    B += (fl[2] * cf + sl[2] * cs) >> 8;
                    if (fringe) {
                        int32_t fm = HF - ad;
                        int fr = (fm <= 0 ? 0 : fm >= 65536 ? 77 : (fm >> 8) * 77 >> 8) - (cs * 77 >> 8);
                        if (fr > 0) {
                            if (q->inx[kk] > 0) { R += 255 * fr >> 8; G += 70 * fr >> 8; B += 190 * fr >> 8; }
                            else { R += 70 * fr >> 8; G += 220 * fr >> 8; B += 255 * fr >> 8; }
                        }
                    }
                    if (R > 255) R = 255;
                    if (G > 255) G = 255;
                    if (B > 255) B = 255;
                } else {
                    int fa = cf * q->fa256[ti] >> 8;
                    R += (fl[0] - R) * fa >> 8; G += (fl[1] - G) * fa >> 8; B += (fl[2] - B) * fa >> 8;
                    R += (sl[0] - R) * cs >> 8; G += (sl[1] - G) * cs >> 8; B += (sl[2] - B) * cs >> 8;
                }
                *px = (uint16_t)((R >> 3) << 11 | (G >> 2) << 5 | (B >> 3));
            }
        }
    }
}

// ---- motion ----
static const float SPIN[4] = {0, 0.12f, 0.35f, 0.9f};

static float ease(float t) { return t < 0.5f ? 2 * t * t : 1 - (-2 * t + 2) * (-2 * t + 2) / 2; }

static float step(float dt)
{
    s_T += dt;
    s_tube += (SPIN[g_app.kl_spin] * (g_app.kl_dir ? -1 : 1) + s_tubeV) * dt;
    s_tubeV *= expf(-1.8f * dt);
    float extra = 0;
    if (s_trans >= 0) {
        s_trans += dt / 1.6f;
        if (s_trans >= 1) {
            s_trans = -1;
            for (int i = 0; i < s_n; i++) s_p[i].from = false;
        } else extra = ease(s_trans) * PI_F;
    }
    float gx = g_app.grav_x / 1000.0f, gy = g_app.grav_y / 1000.0f, gl = sqrtf(gx * gx + gy * gy);
    bool ga = g_app.kl_grav && gl > 0.15f;
    if (ga) {
        float d = atan2f(gy, gx) - s_phi;
        d = atan2f(sinf(d), cosf(d));
        s_phi += d * fminf(1, dt * 3);
    }
    // The pieces settle toward the side the mirrors see (direction phi): the wrist's real gravity when
    // tilted, a gentle virtual one when the watch lies flat. Turning the tube makes them tumble.
    float ang = s_tube + extra, G = ga ? 430 * fminf(1, gl) : 170;
    float gtx = cosf(s_phi - ang) * G, gty = sinf(s_phi - ang) * G, damp = expf(-(ga ? 1.6f : 2.0f) * dt);
    for (int i = 0; i < s_n; i++) {
        piece_t *p = &s_p[i];
        p->vx += gtx * dt; p->vy += gty * dt;
        if (!g_app.kl_min) { p->vx += (rnd() - 0.5f) * 40 * dt; p->vy += (rnd() - 0.5f) * 40 * dt; }
        p->vx *= damp; p->vy *= damp;
        p->x += p->vx * dt; p->y += p->vy * dt;
        p->va += ((p->vx * -p->y + p->vy * p->x) / (RC * p->s)) * dt * 2.5f;
        p->va *= expf(-1.5f * dt);
        p->a += p->va * dt;
    }
    for (int i = 0; i < s_n; i++)  // soft collisions
        for (int j = i + 1; j < s_n; j++) {
            piece_t *a = &s_p[i], *b = &s_p[j];
            float dx = b->x - a->x, dy = b->y - a->y, md = (a->s + b->s) * 0.72f, d2 = dx * dx + dy * dy;
            if (d2 < md * md && d2 > 1e-6f) {
                float d = sqrtf(d2), ov = (md - d) * 0.3f, nx = dx / d, ny = dy / d;
                a->x -= nx * ov; a->y -= ny * ov; b->x += nx * ov; b->y += ny * ov;
                float rv = (b->vx - a->vx) * nx + (b->vy - a->vy) * ny;
                if (rv < 0) {
                    float im = rv * 0.5f;
                    a->vx += nx * im; a->vy += ny * im; b->vx -= nx * im; b->vy -= ny * im;
                }
            }
        }
    for (int i = 0; i < s_n; i++) {  // the chamber's wall
        piece_t *p = &s_p[i];
        float r = sqrtf(p->x * p->x + p->y * p->y), rr = RC - p->s * 0.8f;
        if (r > rr) {
            float nx = p->x / r, ny = p->y / r, vn = p->vx * nx + p->vy * ny;
            p->x = nx * rr; p->y = ny * rr;
            if (vn > 0) { p->vx -= 1.3f * vn * nx; p->vy -= 1.3f * vn * ny; }
            p->vx *= 0.985f; p->vy *= 0.985f;
        }
    }
    return ang;
}

static void touch(float dt)
{
    int dx, dy;
    app_take_drag(&dx, &dy);
    bool t = g_app.touch;
    float fx = g_app.tx * W / 1000.0f - W / 2, fy = g_app.ty * H / 1000.0f - H / 2, a = atan2f(fy, fx);
    int64_t now = esp_timer_get_time() / 1000;
    if (t) {
        if (!s_was) { s_t0 = now; s_moved = 0; s_la = a; }
        else if (fx * fx + fy * fy > 30 * 30) {
            float d = atan2f(sinf(a - s_la), cosf(a - s_la));
            s_tube += d;
            s_moved += fabsf(d);
            s_tubeV = s_tubeV * 0.6f + 0.4f * d / fmaxf(0.008f, dt);
        }
        s_la = a;
    } else if (s_was && s_moved < 0.03f && now - s_t0 < 400) {
        s_tubeV = 0;
        shake(200);
    }
    s_was = t;
}

// ---- the time ----
static void draw_time(uint16_t *fb)
{
    if (g_app.kl_time == 2) return;
    const font_t *f = g_app.kl_time == 0 ? &font_thin_xl : &font_thin_m;
    int sp = g_app.kl_time == 0 ? 4 : 2;
    char buf[8];
    clock_hhmm(buf, true);
    int w = font_width(f, buf, sp), x = (W - w) / 2, y = H / 2 - f->h / 2;
    uint16_t fill = (g_app.kl_art == 0 || g_app.kl_art == 4) ? rgb565(243, 223, 162) : rgb565(255, 255, 255);
    switch (g_app.kl_tstyle) {
    default:
    case 0:  // on a soft black lens
        font_draw(fb, f, x, y, buf, sp, fill, 0, FONT_FILL);
        break;
    case 1:  // plain, with a dark halo
        font_draw(fb, f, x, y, buf, sp, fill, 0, FONT_FILL | FONT_OUTLINE);
        break;
    case 2:  // cut out in black, with a light rim
        font_draw(fb, f, x, y, buf, sp, 0, fill, FONT_FILL | FONT_OUTLINE);
        break;
    }
}

// The mirrors: one lookup per screen pixel. Both cores take blocks of rows from a shared counter until
// the screen is done (the other core starts at once, this one joins when its pieces are drawn).
#define COPY_ROWS 16
static volatile int s_next_row;
static IRAM_ATTR void copy_mirrors(uint16_t *fb, const uint16_t *lut, const uint16_t *tex)
{
    for (;;) {
        int y0 = __atomic_fetch_add(&s_next_row, COPY_ROWS, __ATOMIC_RELAXED);
        if (y0 >= H) return;
        int y1 = y0 + COPY_ROWS > H ? H : y0 + COPY_ROWS, i0 = y0 * W, i1 = y1 * W;
        if (s_nruns >= 0) {
            uint16_t *dst = fb + i0;
            const int tpr6 = (s_tw >> 3) << 6;
            for (int r = s_rowrun[y0], re = s_rowrun[y1]; r < re; r++) {
                const run_t *rn = &s_runs[r];
                int n = rn->n;
                if (n < 0) {
                    memset(dst, 0, -n * 2);
                    dst -= n;
                    continue;
                }
                int32_t u = rn->u, v = rn->v, du = rn->du, dv = rn->dv;
                for (int k = 0; k < n; k++, u += du, v += dv) {
                    int uu = u >> 16, vv = v >> 16;
                    *dst++ = __builtin_bswap16(tex[1 + (vv >> 3) * tpr6 + ((vv & 7) << 3) + ((uu >> 3) << 6) + (uu & 7)]);
                }
            }
            continue;
        }
        for (int i = i0; i < i1; i += 2) {
            fb[i] = __builtin_bswap16(tex[lut[i]]);
            fb[i + 1] = __builtin_bswap16(tex[lut[i + 1]]);
        }
    }
}

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_go, portMAX_DELAY);
        copy_mirrors(s_job_fb, s_lut, s_job_tex);
        xSemaphoreGive(s_done);
    }
}

// ---- face ----
void kaleido_enter(void)
{
    if (!s_lut) s_lut = heap_caps_malloc(W * H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    for (int i = 0; i < 2; i++)
        if (!s_texb[i]) s_texb[i] = heap_caps_calloc(TEX_MAX + 1, sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    s_tex = s_texb[0];
    if (!s_worker && s_texb[1]) {  // the helper on the other core (its stack in PSRAM: it barely uses one)
        s_go = xSemaphoreCreateBinary();
        s_done = xSemaphoreCreateBinary();
        if (s_go && s_done)
            xTaskCreatePinnedToCoreWithCaps(worker, "kaleido", 2048, NULL, 5, &s_worker, 1, MALLOC_CAP_SPIRAM);
    }
    if (!s_ring) s_ring = heap_caps_malloc(RING_MAX * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
    if (!s_runs) s_runs = heap_caps_malloc(RUN_MAX * sizeof(run_t), MALLOC_CAP_SPIRAM);
    if (!s_rowrun) s_rowrun = heap_caps_malloc((H + 1) * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    s_built = -1;
    s_type = -1;  // a fresh set of pieces
    s_n = 0;
    s_trans = -1;
    s_was = false;
    s_phi = g_app.kl_grav ? PI_F / 2 : 0;
    fx_scratch_claim(33);  // the bands are drawn in it
}

void kaleido_render(uint16_t *fb, uint32_t t, uint32_t dt_ms)
{
    (void)t;
    if (!s_lut || !s_texb[0] || !s_texb[1]) {
        memset(fb, 0, W * H * 2);
        return;
    }
    if (KEY() != s_built) {
        build_lut();
        for (int i = 0; i < 2; i++) memset(s_texb[i], 0, (TEX_MAX + 1) * sizeof(uint16_t));
    }
    float dt = dt_ms / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    refresh();
    touch(dt);
    float ang = step(dt);

    // The other core copies last frame's texture through the mirrors while this one draws the next
    const uint16_t *prev = s_texb[s_w ^ 1];
    s_tex = s_texb[s_w];
    s_next_row = 0;
    if (s_worker) {
        s_job_fb = fb;
        s_job_tex = prev;
        xSemaphoreGive(s_go);
    }
    // the pieces, made ready to draw
    int np = 0;
    float R = ang - s_phi, cR = cosf(R), sR = sinf(R);
    float tt = s_trans >= 0 ? ease(fminf(1, s_trans * 1.6f)) : 1;
    int art = g_app.kl_art;
    for (int i = 0; i < s_n; i++) {
        const piece_t *p = &s_p[i];
        bool tr = p->from && s_trans >= 0;
        float size = tr ? p->fs + (p->s - p->fs) * tt : p->s;
        const float *px = p->px, *py = p->py;
        int nv = p->nv;
        if (tr && tt < 0.5f) { px = p->fpx; py = p->fpy; nv = p->fnv; }
        float qx = cR * p->x - sR * p->y, qy = sR * p->x + cR * p->y;
        float cx = (qx - s_X0) * s_kt, cy = (qy - s_Y0) * s_kt, sc = size * s_kt;
        float reach = sc * 1.5f + 3;
        if (cx + reach < 0 || cy + reach < 0 || cx - reach > s_tw || cy - reach > s_th) continue;
        float th = R + p->a, ct = cosf(th), st = sinf(th);
        float vx[MAXV], vy[MAXV];
        for (int k = 0; k < nv; k++) {
            vx[k] = cx + (ct * px[k] - st * py[k]) * sc;
            vy[k] = cy + (st * px[k] + ct * py[k]) * sc;
        }
        paint_t P;
        paint_for(art, p->ci, &P);
        if (tr && tt < 1) {
            paint_t F;
            paint_for(art, p->fci, &F);
            paint_mix(&F, &P, tt);
            P = F;
        }
        if (prepare(&s_prep[np], vx, vy, nv, (ct - st) * 0.70710678f, (st + ct) * 0.70710678f, sc, &P)) np++;
    }
    // ...and drawn band by band in internal RAM (the shared scratch), each band then copied in one go
    uint16_t *band = (uint16_t *)fx_scratch;
    int bh = ((FX_SCRATCH_SIZE / 2) / s_tw) & ~7;
    if (bh < 8) bh = 8;
    for (int y0 = 0; y0 < s_th; y0 += bh) {
        int y1 = y0 + bh > s_th ? s_th : y0 + bh, base = tex_row(y0);
        memset(band, 0, (y1 - y0) * s_tw * sizeof(uint16_t));
        for (int i = 0; i < np; i++) {
            const prep_t *q = &s_prep[i];
            if (q->iy1 < y0 || q->iy0 >= y1) continue;
            raster_rows(q, q->iy0 > y0 ? q->iy0 : y0, q->iy1 < y1 - 1 ? q->iy1 : y1 - 1, band, base);
        }
        memcpy(s_tex + base, band, (y1 - y0) * s_tw * sizeof(uint16_t));
    }

    copy_mirrors(fb, s_lut, prev);  // whatever rows the other core has not taken yet
    if (s_worker) xSemaphoreTake(s_done, portMAX_DELAY);
    s_w ^= 1;
    for (int i = 0; i < s_nring; i++) {  // the lens rim
        uint32_t e = s_ring[i];
        uint16_t *q = fb + (e & 0xFFFFFF), p = __builtin_bswap16(*q);
        int k = e >> 24;
        *q = __builtin_bswap16((uint16_t)(((p >> 11) * k >> 8) << 11 | (((p >> 5) & 63) * k >> 8) << 5 | ((p & 31) * k >> 8)));
    }
    draw_time(fb);
}
