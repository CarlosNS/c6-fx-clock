// "Coloso" (full screen, native): a man, seen from behind, looks up at an hourglass so big that it does not
// fit on the screen, half buried in the dunes. One colour of light on true black, all of it grains. The sand
// takes an hour to fall; each minute a surge raises dust that reaches him, and on the hour a huge shadow
// crosses the scene and the glass has been turned over when the light comes back. A finger parts the falling
// sand but never stops it. The colour of the sand is a setting.
//
// The scene is ray traced on the computer (tools/coloso_art.py) and stored as four maps, coloso.z: the
// brightness without and with sand, and the sand levels at which each pixel starts to show it. From them the
// brightness of the still picture (s_light) is made once a minute, a few rows per frame. Copying a whole
// picture takes most of a frame (PSRAM), so each of the two framebuffers remembers what was drawn on it
// (screen_t) and only that, and what changed since, is painted again.
#include <math.h>
#include <string.h>
#include "app.h"
#include "clock.h"
#include "control.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "fx.h"
#include "fx_coloso_art.h"
#include "gfx.h"
#include "lcd.h"
#include "miniz.h"

#define W FW
#define H FH
#define NPX (W * H)
#define SCRATCH_ID 14
#define PI 3.14159265f
#define SLICE 32           // rows of the still picture made per frame
#define TURN 9.0f          // seconds the change of hour takes
#define TURN_AT 4.2f       // when the sand changes: everything is dark
#define DIAG (W + H * 141 / 256 + 1)  // steps of the shadow's diagonal, x + 0.55 y
// Where the digits go
#define DS 3.7f
#define DX 46
#define DY 92
#define DROW 74
#define MX 43
#define MY 89
#define MW 98
#define MH 140
#define NGRAIN 230
#define NMOTE 46
#define NPUFF 260
// A fingertip hides some 90 pixels to each side: the sand opens wider, and from well above it
#define PART_W 96
#define PART_H 150
#define NDOT (NGRAIN * 8 + 86 + NPUFF * 2 + NMOTE)  // the most dots a frame can draw

extern const uint8_t coloso_z_start[] asm("_binary_coloso_z_start");
extern const uint8_t coloso_z_end[] asm("_binary_coloso_z_end");

typedef struct {
    uint8_t noise[64][64];  // blue noise: the threshold that turns brightness into grains
    uint8_t digits[MH][MW]; // the time, opacity 0..16
    uint8_t sweep[DIAG];    // light left along the diagonal while the shadow crosses
    uint8_t row[W];
    float cov[W];           // coverage of the row being filled
} work_t;
_Static_assert(sizeof(work_t) <= FX_SCRATCH_SIZE, "work_t does not fit in fx_scratch");
#define K ((work_t *)fx_scratch)

typedef struct {
    float x, y;
} pt_t;
typedef struct {
    float p, o, q;
} grain_t;

static uint8_t *s_maps;    // PSRAM: empty, sand, first, full (W x H each), then the noise
static uint8_t *s_light;   // PSRAM: brightness of the still picture

// What each framebuffer holds, to paint only what differs
typedef struct {
    const uint16_t *fb;
    uint8_t stale[H];      // rows to paint whole
    uint8_t sweep[DIAG];   // the shadow it was painted with
    bool shaded;           // ...if there was any
    int digits;            // the time it shows
    int x0, y0, x1, y1;    // box around the man
    int n;
    uint32_t dot[NDOT];    // y << 16 | x of the dots
} screen_t;
EXT_RAM_BSS_ATTR static screen_t s_scr[2];
static screen_t *s_cur;    // the one being drawn
static bool s_shade;       // the shadow is crossing: K->sweep is not all 255
static bool s_retime;      // something was painted where the time goes
static uint32_t s_flushes;
EXT_RAM_BSS_ATTR static grain_t s_grain[NGRAIN];
EXT_RAM_BSS_ATTR static pt_t s_mote[NMOTE];
EXT_RAM_BSS_ATTR static uint8_t s_deep[256], s_top[65];  // how sand brightens near its surface; the top of the heap
EXT_RAM_BSS_ATTR static uint16_t s_pal[256], s_tone[256];
static uint16_t s_ink, s_rim;
static int s_col, s_hue;
static int s_min;          // minute of the hour the still picture shows
static int s_row;          // next row to make; H = done
static int s_clock, s_digits;
static float s_t, s_surge, s_turn, s_look, s_next;
static float s_part, s_px, s_py;  // how open the sand is around the finger (0..1), and where

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth(float a, float b, float v)
{
    float t = clampf((v - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}
static float fsin(float a) { return sin_q14[(int)floorf(a * (1024 / (2 * PI))) & 1023] / 16384.0f; }
static float rnd(void) { return (fx_rand() & 0xffff) / 65536.0f; }
static float hsh(int a, int b) { return (fx_hash(a, b) >> 8 & 0xffff) / 65536.0f; }

// ---------- colour ----------
// A hue with the lightness of the golden sand (OKLCH): the scene reads the same in every colour. Less and
// less colourful until the screen can show it.
static void lch(float l, float c, float hue, float out[3])
{
    float a = cosf(hue), b = sinf(hue);
    for (;; c *= .94f) {
        float x = l + (.3963f * a + .2158f * b) * c, y = l - (.1056f * a + .0639f * b) * c, z = l - (.0895f * a + 1.2915f * b) * c;
        x = x * x * x, y = y * y * y, z = z * z * z;
        out[0] = 4.0767f * x - 3.3077f * y + .2310f * z;
        out[1] = -1.2684f * x + 2.6098f * y - .3413f * z;
        out[2] = -.0042f * x - .7034f * y + 1.7076f * z;
        bool in = true;
        for (int i = 0; i < 3; i++) in = in && out[i] > -.002f && out[i] < 1.002f;
        if (in || c < .004f) break;
    }
    for (int i = 0; i < 3; i++) {
        float v = clampf(out[i], 0, 1);
        out[i] = 255 * (v < .0031308f ? 12.92f * v : 1.055f * powf(v, 1 / 2.4f) - .055f);
    }
}

static void build_palette(void)
{
    static const float GOLD[6][3] = {{0, 0, 0}, {70, 34, 8}, {150, 82, 22}, {222, 146, 52}, {250, 200, 112}, {255, 238, 196}};
    static const float LC[5][2] = {{.28f, .10f}, {.50f, .17f}, {.72f, .18f}, {.86f, .12f}, {.95f, .045f}};
    // hue and colourfulness of acol 1..7: moon, cobalt, ice, jade, ruby, pink, violet (0 is gold, 8 the ahue setting)
    static const float SANDS[7][2] = {{250, .28f}, {258, 1}, {210, .8f}, {160, .9f}, {20, 1}, {350, .85f}, {300, 1}};
    float r[6][3];
    s_col = g_app.co_col, s_hue = g_app.co_hue;
    memcpy(r, GOLD, sizeof(r));
    if (s_col) {
        float hue = s_col > 7 ? s_hue : SANDS[s_col - 1][0], k = s_col > 7 ? 1 : SANDS[s_col - 1][1];
        for (int i = 0; i < 5; i++) lch(LC[i][0], LC[i][1] * k, hue * PI / 180, r[i + 1]);
    }
#define MIX(i, f, j) (r[i][j] + (r[(i) + 1][j] - r[i][j]) * (f) + .5f)
    for (int i = 0; i < 256; i++) {
        float f = i / 51.0f;
        int k = f >= 5 ? 4 : (int)f;
        f -= k;
        s_pal[i] = rgb565(MIX(k, f, 0), MIX(k, f, 1), MIX(k, f, 2));
    }
    for (int i = 0; i < 256; i++) s_tone[i] = s_pal[60 + (int)(195 * clampf(i * (.92f / 255), 0, 1))];
    s_ink = rgb565(MIX(4, .35f, 0), MIX(4, .35f, 1), MIX(4, .35f, 2));
    s_rim = rgb565(MIX(4, .1f, 0), MIX(4, .1f, 1), MIX(4, .1f, 2));
#undef MIX
}

// ---------- the still picture ----------
static bool load_maps(void)
{
    if (!s_light) s_light = heap_caps_calloc(1, NPX, MALLOC_CAP_SPIRAM);
    if (s_maps || !s_light) return s_maps && s_light;
    uint8_t *m = heap_caps_malloc(CO_RAW, MALLOC_CAP_SPIRAM);
    tinfl_decompressor *d = heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM);  // 11 KB: too much for the stack
    bool ok = false;
    if (m && d) {
        size_t in = coloso_z_end - coloso_z_start, out = CO_RAW;
        tinfl_init(d);
        ok = tinfl_decompress(d, coloso_z_start, &in, m, m, &out,
                              TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == TINFL_STATUS_DONE && out == CO_RAW;
    }
    heap_caps_free(d);
    if (!ok) {
        heap_caps_free(m);
        return false;
    }
    for (int k = 0; k < 4; k++)  // stored as differences from the pixel above
        for (int i = W; i < NPX; i++) m[k * NPX + i] += m[k * NPX + i - W];
    s_maps = m;
    return true;
}

// Brightness of the pixels x0..x1-1 of row y with the sand of minute s_min, into K->row
static void row_light(int y, int x0, int x1)
{
    const uint8_t *empty = s_maps + y * W, *sand = empty + NPX, *first = sand + NPX, *full = first + NPX;
    const int low = CO_LOW[s_min], up = CO_UP[s_min];
    uint8_t *out = K->row;
    for (int x = x0; x < x1; x++) {
        int f = first[x], g = full[x], v;
        if (f == 255) v = empty[x];
        else if (!g) v = up > f ? sand[x] : empty[x];
        else if (low > g) v = sand[x] + s_deep[low - g];
        else if (low > f) v = s_top[(low - f) * 64 / (g - f)];
        else v = empty[x];
        out[x] = v > 255 ? 255 : v;
    }
}

static inline uint16_t grain(int v, int x, const uint8_t *noise) { return v * 287 >> 8 > noise[x & 63] ? s_tone[v] : 0; }

// Both framebuffers have to be painted whole
static void all_stale(void)
{
    for (int i = 0; i < 2; i++) memset(s_scr[i].stale, 1, H);
}

static void make_rows(int n)
{
    for (; n > 0 && s_row < H; n--, s_row++) {
        uint8_t *l = s_light + s_row * W;
        row_light(s_row, 0, W);
        if (!memcmp(l, K->row, W)) continue;
        memcpy(l, K->row, W);
        s_scr[0].stale[s_row] = s_scr[1].stale[s_row] = 1;
    }
}

// The still picture on pixels x0..x1-1 of row y
static void paint(uint16_t *fb, int y, int x0, int x1)
{
    const uint8_t *l = s_light + y * W, *noise = K->noise[y & 63], *u = K->sweep + (y * 141 >> 8);
    uint16_t *out = fb + y * W;
    if (!s_shade) {
        for (int x = x0; x < x1; x++) out[x] = grain(l[x], x, noise);
        return;
    }
    for (int x = x0; x < x1; x++) out[x] = grain(u[x] == 255 ? l[x] : l[x] * u[x] >> 8, x, noise);
}

// Light left along the diagonal while the shadow of the turning glass crosses (f: seconds since the hour changed)
static void make_sweep(float f)
{
    float a = (f < 4.5f ? f / 3.6f : 1) * 1.25f - .02f, b = (f < 4.5f ? 0 : (f - 5) / 3.6f) * 1.25f - .02f;
    for (int i = 0; i < DIAG; i++) {
        float k = (float)i / DIAG;
        K->sweep[i] = 255 * clampf(1 - smooth(k - .02f, k + .22f, a) + smooth(k - .02f, k + .22f, b), 0, 1);
    }
}

// Brings the framebuffer back to the still picture
static void restore(uint16_t *fb)
{
    screen_t *s = s_cur;
    int from[6], to[6], n = 0;  // stretches of the diagonal where the light is not what this buffer shows
    if (s_shade || s->shaded) {
        for (int i = 0; i < DIAG; i++) {
            if (K->sweep[i] == s->sweep[i]) continue;
            if (n && (i - to[n - 1] < 8 || n == 6)) to[n - 1] = i + 1;
            else from[n] = i, to[n++] = i + 1;
        }
        memcpy(s->sweep, K->sweep, DIAG);
        s->shaded = s_shade;
    }
    s_retime = n > 0;
    for (int y = 0; y < H; y++) {
        if (s->stale[y]) {
            s->stale[y] = 0;
            paint(fb, y, 0, W);
            if (y >= MY && y < MY + MH) s_retime = true;
            continue;
        }
        int off = y * 141 >> 8;
        for (int i = 0; i < n; i++) {
            int x0 = from[i] - off, x1 = to[i] - off;
            paint(fb, y, x0 < 0 ? 0 : x0, x1 > W ? W : x1);
        }
    }
    for (int i = 0; i < s->n; i++) {
        int x = s->dot[i] & 0xffff;
        paint(fb, s->dot[i] >> 16, x, x + 1);
    }
    s->n = 0;
    for (int y = s->y0; y < s->y1; y++) paint(fb, y, s->x0, s->x1);
}

// ---------- the time ----------
static void digit(int d, float ox, float oy)
{
    for (int i = CO_DIG0[d]; i + 1 < CO_DIG0[d + 1]; i++) {
        float ax = ox + CO_DIG[i][0] * (DS / 10), ay = oy + CO_DIG[i][1] * (DS / 10);
        float dx = ox + CO_DIG[i + 1][0] * (DS / 10) - ax, dy = oy + CO_DIG[i + 1][1] * (DS / 10) - ay, l2 = dx * dx + dy * dy;
        if (l2 < 1e-4f) continue;
        int x0 = fminf(ax, ax + dx) - 2, x1 = fmaxf(ax, ax + dx) + 3, y0 = fminf(ay, ay + dy) - 2, y1 = fmaxf(ay, ay + dy) + 3;
        for (int y = y0 < 0 ? 0 : y0; y < y1 && y < MH; y++)
            for (int x = x0 < 0 ? 0 : x0; x < x1 && x < MW; x++) {
                float px = x + .5f - ax, py = y + .5f - ay, t = clampf((px * dx + py * dy) / l2, 0, 1);
                px -= t * dx, py -= t * dy;
                int v = 16 * clampf(2.1f - sqrtf(px * px + py * py), 0, 1) + .5f;
                if (v > K->digits[y][x]) K->digits[y][x] = v;
            }
    }
}

static void draw_time(uint16_t *fb)
{
    int d[4] = {10, 10, 10, 10};
    if (g_now.valid) {
        int h = clock_display_hour();
        d[0] = h / 10, d[1] = h % 10, d[2] = g_now.m / 10, d[3] = g_now.m % 10;
    }
    int key = ((d[0] * 11 + d[1]) * 11 + d[2]) * 11 + d[3];
    if (key != s_digits) {
        s_digits = key;
        memset(K->digits, 0, sizeof(K->digits));
        for (int i = 0; i < 4; i++) digit(d[i], DX - MX + (i & 1) * 14.2f * DS, DY - MY + (i >> 1) * DROW);
    }
    if (s_cur->digits == s_digits && !s_retime) return;  // nothing else is drawn over it
    s_cur->digits = s_digits;
    for (int y = 0; y < MH; y++) {
        uint16_t *out = fb + (y + MY) * W + MX;
        paint(fb, y + MY, MX, MX + MW);
        const uint8_t *m = K->digits[y];
        for (int x = 0; x < MW; x++)
            if (m[x]) out[x] = m[x] >= 16 ? s_ink : gfx_blend(out[x], s_ink, m[x]);
    }
}

// ---------- the man: seen from behind, in metres from his feet ----------
static uint16_t *s_fb;
static float s_mx, s_my;  // where his feet are
static pt_t s_pt[28];
static int s_n;
static pt_t s_b0, s_b1;   // box around all his points

// Not libm's: those are function calls on this chip
static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }

static void put(float x, float y)
{
    if (s_n >= 28) return;
    pt_t p = {s_mx + (x * CO_ROLLC + y * CO_ROLLS) * CO_MANS, s_my + (x * CO_ROLLS - y * CO_ROLLC) * CO_MANS};
    s_b0 = (pt_t){minf(s_b0.x, p.x), minf(s_b0.y, p.y)};
    s_b1 = (pt_t){maxf(s_b1.x, p.x), maxf(s_b1.y, p.y)};
    s_pt[s_n++] = p;
}
static void quad(float ax, float ay, float cx, float cy, float bx, float by)  // from a (already in) to b
{
    for (int i = 1; i <= 4; i++) {
        float t = i / 4.0f, u = 1 - t;
        put(u * u * ax + 2 * u * t * cx + t * t * bx, u * u * ay + 2 * u * t * cy + t * t * by);
    }
}

// Fills the outline in s_pt (even-odd, 4 lines per row, exact ends)
static void fill(uint16_t c, int alpha)
{
    float *cov = K->cov, miny = H, maxy = 0;
    struct {
        float x, y, k, y0, y1;  // k: slope, dx / dy
    } e[28];
    int ne = 0;
    for (int i = 0, j = s_n - 1; i < s_n; j = i++) {
        pt_t a = s_pt[j], b = s_pt[i];
        miny = minf(miny, b.y), maxy = maxf(maxy, b.y);
        if (a.y == b.y) continue;  // a flat edge never crosses a line
        e[ne].x = a.x, e[ne].y = a.y, e[ne].k = (b.x - a.x) / (b.y - a.y);
        e[ne].y0 = minf(a.y, b.y), e[ne].y1 = maxf(a.y, b.y);
        ne++;
    }
    int y1 = maxy + 1;
    for (int y = miny < 0 ? 0 : (int)miny; y < y1 && y < H; y++) {
        int lo = W, hi = -1, na = 0;
        uint8_t on[28];  // the edges this row crosses
        for (int i = 0; i < ne; i++)
            if (e[i].y0 <= y + .875f && e[i].y1 > y + .125f) on[na++] = i;
        for (int s = 0; s < 4; s++) {
            float sy = y + s * .25f + .125f, xs[8];
            int m = 0;
            for (int q = 0; q < na; q++) {
                int i = on[q];
                if (e[i].y0 > sy || e[i].y1 <= sy || m >= 8) continue;
                float x = clampf(e[i].x + (sy - e[i].y) * e[i].k, 0, W - 1);
                int k = m++;
                for (; k > 0 && xs[k - 1] > x; k--) xs[k] = xs[k - 1];
                xs[k] = x;
            }
            for (int i = 0; i + 1 < m; i += 2) {
                int a = xs[i], b = xs[i + 1];
                if (hi < lo) lo = a, hi = a, cov[a] = 0;
                while (lo > a) cov[--lo] = 0;
                while (hi < b) cov[++hi] = 0;
                for (int x = a; x <= b; x++) cov[x] += .25f * (minf(xs[i + 1], x + 1) - maxf(xs[i], x));
            }
        }
        uint16_t *row = s_fb + y * W;
        for (int x = lo; x <= hi; x++) {
            int a = cov[x] * alpha + .5f;
            if (a > 0) row[x] = gfx_blend(row[x], c, a > 16 ? 16 : a);
        }
    }
    s_n = 0;
}

static void figure(float w, float wind, float br, float visor, uint16_t c, int alpha)
{
    static const float LEGS[8][2] = {{-.2f, 0}, {-.05f, 0}, {.01f, .34f}, {.05f, 0}, {.21f, 0}, {.17f, .6f}, {-.17f, .6f}, {-.2f, 0}};
    for (int i = 0; i < 7; i++) put(LEGS[i][0], LEGS[i][1]);
    fill(c, alpha);
    put(-.2f, 1.44f + br);  // the coat, blown away from the glass
    quad(-.2f, 1.44f + br, -.27f, 1.1f, -.24f - w * .5f, .8f);
    quad(-.24f - w * .5f, .8f, -.27f - w, .6f, -.3f - w * 1.3f, .42f + wind * .12f);
    put(.02f - w * .5f, .40f);
    put(.25f - w * .35f, .44f);
    quad(.25f - w * .35f, .44f, .25f, .9f, .24f, 1.1f);
    quad(.24f, 1.1f, .26f, 1.36f, .17f, 1.46f + br);
    quad(.17f, 1.46f + br, 0, 1.55f, -.2f, 1.44f + br);
    fill(c, alpha);
    for (int i = 0; i < 14; i++) {  // the head, tipped back
        float a = i * 2 * PI / 14, x = .115f * fsin(a + PI / 2), y = .14f * fsin(a);
        put(-.02f + x * .939f - y * .343f, 1.61f + br + x * .343f + y * .939f);
    }
    fill(c, alpha);
    // the arm that shades his eyes
    put(.19f, 1.38f);
    put(.19f + .17f * visor, 1.36f - .42f * (1 - visor));
    put(.2f - .1f * visor, .86f + .86f * visor);
    pt_t a[3] = {s_pt[0], s_pt[1], s_pt[2]};
    s_n = 0;
    for (int i = 0; i < 2; i++)
        gfx_aa_capsule(s_fb, a[i].x * 16, a[i].y * 16, a[i + 1].x * 16, a[i + 1].y * 16, .055f * CO_MANS * 16, c, alpha);
}

static void draw_man(float t, float wind, float visor, float light)
{
    float w = .05f * fsin(t * 1.7f) + wind * (.34f + .10f * fsin(t * 9)), br = .008f * fsin(t * 1.5f);
    s_n = 0;
    s_b0 = (pt_t){W, H}, s_b1 = (pt_t){0, 0};
    s_mx = CO_MANX + (.028f * CO_ROLLC + .012f * CO_ROLLS) * CO_MANS;
    s_my = CO_MANY + (.028f * CO_ROLLS - .012f * CO_ROLLC) * CO_MANS;
    figure(w, wind, br, visor, s_rim, 15.2f * light + .5f);  // the light on his edge
    s_mx = CO_MANX, s_my = CO_MANY;
    figure(w, wind, br, visor, 0, 16);
    // (the arm is a line 1.8 pixels to each side of its points, plus the soft edge)
    s_cur->x0 = maxf(s_b0.x - 4, 0), s_cur->y0 = maxf(s_b0.y - 4, 0);
    s_cur->x1 = minf(s_b1.x + 5, W), s_cur->y1 = minf(s_b1.y + 5, H);
}

// ---------- what moves ----------
static inline void dot(float x, float y, float v)
{
    int i = x, j = y;
    if (x < 0 || y < 0 || i >= W || j >= H) return;
    s_fb[j * W + i] = s_pal[(int)(clampf(v, 0, 1) * 255)];
    if (s_cur->n < NDOT) s_cur->dot[s_cur->n++] = j << 16 | i;
    else s_cur->stale[j] = 1;
}
static pt_t axis(float h, float *scale)  // the point h metres up the middle of the glass
{
    float z = 1 / (CO_AX0[2] + CO_AX1[2] * h);
    *scale = 300 * .94f * z;
    return (pt_t){(CO_AX0[0] + CO_AX1[0] * h) * z, (CO_AX0[1] + CO_AX1[1] * h) * z};
}

static void draw_sand(float dt, float burst, float light, bool flow)
{
    if (g_app.touch) s_px = g_app.tx * (W / 1000.0f), s_py = g_app.ty * (H / 1000.0f);
    s_part = clampf(s_part + (g_app.touch ? dt : -dt) * 5, 0, 1);
    const float open = PART_W * smooth(0, 1, s_part), land = CO_LAND[s_min] / 5.0f, top = CO_NECK + 1;
    float sc;
    // The two streams leave from the neck and meet again where they land, however little room there is
    const float y0 = axis(top, &sc).y, y1 = axis(land, &sc).y, room = minf(60, (y1 - y0) * .45f);
    for (int i = 0; flow && i < NGRAIN; i++) {
        grain_t *g = &s_grain[i];
        g->p += dt * (.42f + .1f * g->q);
        if (g->p > 1) g->p -= (int)g->p;
        pt_t q = axis(top - (top - land) * (g->p * g->p * .8f + g->p * .2f), &sc);
        q.x += g->o * (.35f + .5f * g->p) * (1 + 2.2f * burst) * sc;
        float k = (q.y - s_py) / PART_H, off = q.x - s_px;
        float e = open * (1 - k * k) * smooth(0, room, q.y - y0) * smooth(0, room, y1 - q.y);
        // It goes round the finger, by both sides if it is on the thread and by the near one if not: that
        // also keeps the grains off the time
        if (e > 0 && fabsf(off) < e) q.x = s_px + (off + 40 * g->o < 0 ? -1 : 1) * (e + 10 * g->q);
        float v = (.75f + .25f * g->q) * light;
        for (int k = 0, n = 2 + (int)(g->p * 5); k < n; k++) dot(q.x - k * (CO_ROLLS * .9f), q.y + k, v);
        if (burst > .2f) dot(q.x + 1, q.y, v);
    }
    pt_t c = axis(land, &sc);
    for (int i = 0, n = flow ? 26 + (int)(60 * burst) : 0; i < n; i++) {  // where it lands
        float a = rnd() * 2 * PI, r = (.3f + rnd()) * (9 + 22 * burst);
        dot(c.x + fsin(a + PI / 2) * r, c.y - fabsf(fsin(a)) * r * .45f, (.5f + .5f * rnd()) * light);
    }
}

static void draw_dust(float t, float dt, float su, float light)
{
    for (int i = 0; su < 7 && i < NPUFF; i++) {  // after each minute's surge, on its way past him
        float a = hsh(i, 11), b = hsh(i, 12), u = (su - .7f - hsh(i, 13) * 1.3f) / 3.6f;
        if (u < 0 || u > 1) continue;
        float x = 330 - u * (330 + 60 * a) + 30 * fsin(b * 20), v = fsin(u * PI) * (.35f + .5f * a);
        float y = 368 + 58 * b - u * 22 * a + (x - 205) * (CO_ROLLS * .8f);
        if (hsh(i, 14) < v * 1.3f) dot(x, y, v * light), dot(x + 1, y, v * .7f * light);
    }
    for (int i = 0; i < NMOTE; i++) {
        pt_t *m = &s_mote[i];
        float k = .3f + hsh(i, 7), q = hsh(i, 8) * 6;
        m->x -= dt * 4 * k;
        m->y += dt * 3 * fsin(t * .6f + q);
        if (m->x < 0) m->x += W;
        if (m->y < 150) m->y = 150;
        if (m->x < MX + MW + 8 && m->y < MY + MH) continue;  // not over the time
        float v = (.25f + .2f * fsin(t * k * 2 + q)) * expf(-fabsf(m->x - 255) / 120) * light;
        if (v > .12f) dot(m->x, m->y, v);
    }
}

static int minute_now(void) { return g_now.valid ? g_now.m : 30; }

void coloso_enter(void)
{
    s_digits = -1;
    s_clock = -1;
    s_t = 0;
    s_surge = s_turn = s_look = -99;
    s_next = 12;
    s_part = 0;
    if (!load_maps()) return;
    fx_scratch_claim(SCRATCH_ID);
    memcpy(K->noise, s_maps + 4 * NPX, sizeof(K->noise));
    for (int i = 0; i < 256; i++) s_deep[i] = 102 * expf(-i / (4.0f * CO_QL));
    for (int i = 0; i <= 64; i++) s_top[i] = 102 + 153 * expf(-i * (20 / 9.0f / 64));
    for (int i = 0; i < NGRAIN; i++) s_grain[i] = (grain_t){hsh(i, 1), hsh(i, 2) - .5f, hsh(i, 3)};
    for (int i = 0; i < NMOTE; i++) s_mote[i] = (pt_t){hsh(i, 4) * W, 150 + hsh(i, 6) * 330};
    build_palette();
    memset(K->sweep, 255, DIAG);
    s_shade = false;
    all_stale();
    s_min = minute_now();
    s_row = 0;
    make_rows(H);
}

void coloso_render(uint16_t *fb, uint32_t t, uint32_t dt)
{
    (void)t;
    int dx, dy;
    app_take_drag(&dx, &dy);
    if (!s_maps || !s_light) {  // no memory left when the face was shown
        gfx_fill(fb, 0);
        return;
    }
    s_fb = fb;
    uint32_t flushes = lcd_native_flushes();
    if (flushes != s_flushes + 1) all_stale();  // another screen has used the framebuffers since
    s_flushes = flushes;
    if (s_cur) memset(s_cur->stale, 1, fx_covered < H ? fx_covered : H);  // drawn over since, by the main loop
    s_cur = s_scr[0].fb == fb ? &s_scr[0] : s_scr[1].fb == fb ? &s_scr[1] : !s_scr[0].fb ? &s_scr[0] : &s_scr[1];
    if (s_cur->fb != fb) {
        memset(s_cur, 0, sizeof(*s_cur));
        s_cur->fb = fb;
        memset(s_cur->sweep, 255, DIAG);
        memset(s_cur->stale, 1, H);
    }
    float d = (dt > 100 ? 100 : dt) / 750.0f;  // the default speed, 75 %, is the prototype's pace
    s_t += d;

    // The clock moved: a surge every minute, and every hour the glass is turned over
    int now = g_now.valid ? g_now.h * 60 + g_now.m : -1;
    if (now != s_clock) {
        if (s_clock >= 0 && now == (s_clock + 1) % 1440) {
            if (now % 60) s_surge = s_t;
            else s_turn = s_t;
        }
        s_clock = now;
    }
    float f = s_t - s_turn;
    bool turning = f < TURN;
    if (g_app.co_col != s_col || (s_col > 7 && g_app.co_hue != s_hue)) {
        build_palette();
        all_stale();
    }
    if (minute_now() != s_min && !(turning && f < TURN_AT)) {
        s_min = minute_now();
        s_row = 0;
    }
    make_rows(turning && f > 4.8f ? H : SLICE);  // ready before the light comes back

    float light = 1;
    if (turning) {
        make_sweep(f);
        light = clampf(1 - smooth(.2f, .7f, f < 4.5f ? f / 3.6f : 1) + (f < 4.5f ? 0 : smooth(.3f, .8f, (f - 5) / 3.6f)), .16f, 1);
    } else if (s_shade) {
        memset(K->sweep, 255, DIAG);
    }
    s_shade = turning;
    restore(fb);
    float su = s_t - s_surge, burst = su < 5 ? expf(-su * .9f) * smooth(0, .25f, su) : 0;
    draw_sand(d, burst, light, !turning || f < 3.2f || f > 6);
    draw_dust(s_t, d, su, light);
    if (s_t > s_next) {  // now and then he shades his eyes to see further up
        s_look = s_t;
        s_next = s_t + 28 + rnd() * 25;
    }
    float v = s_t - s_look, wind = su < 7 ? smooth(1.2f, 2.2f, su) * (1 - smooth(3.6f, 6.2f, su)) : 0;
    draw_man(s_t, wind, smooth(0, .9f, v) * (1 - smooth(5, 6, v)), light);
    draw_time(fb);
}
