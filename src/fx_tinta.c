// "Gato de tinta" (full screen, wide canvas): a pure black cat drawn in ink on flat yellow. It looks
// around, blinks, and every so often gets up to something: knocks the last digit of the time off, follows
// a fly until it lands on its nose, hunts a red dot, hides below the floor or sticks its tongue out. From
// 21:00 to 07:00 it sleeps, drawn only with lines on true black (unlit AMOLED pixels).
// Everything is flat fills and strokes, antialiased here one row at a time and written once per row.
// Shapes are given in panel pixels (410 x 502) and scaled by 2/3 when drawn.
#include <math.h>
#include <string.h>
#include "app.h"
#include "control.h"
#include "fx.h"
#include "gfx.h"

#define W WW
#define H WH
#define K (2.0f / 3.0f)
#define FLOOR 428
#define CX 205
#define PI 3.14159265f
#define NIGHT_FROM 21
#define NIGHT_TO 7
#define SCRATCH_ID 34
#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    float x, y;
} pt_t;

static uint16_t C_YEL, C_SMEAR, C_INK, C_CREAM, C_PINK, C_DPINK, C_RED, C_LRED, C_LINE, C_DIM, C_DIGIT;

// ---------- the brush ----------
#define MAXP 100
#define TX 54  // where the digits are kept: canvas pixels
#define TY 36
#define TW 166
#define TH 58
// Work buffers, in the scratch memory the faces share (internal RAM is scarce)
typedef struct {
    pt_t p[MAXP];      // the outline being drawn, in canvas pixels
    float cov[W + 2];  // coverage (0..1) of the row being drawn
    struct {
        float ax, ay, dx, dy, il, y0, y1;  // il: 1 / length
        float s, e;        // slope (dx / dy); half the width of a row's stretch, < 0 if nearly flat
    } seg[MAXP];
    struct {
        int i, x0, x1;
    } on[MAXP];        // segments that touch the current row
    uint8_t time[TH][TW];  // the digits, kept (opacity 0..16) until the hand or the minute changes
} brush_t;
_Static_assert(sizeof(brush_t) <= FX_SCRATCH_SIZE, "brush_t does not fit in fx_scratch");
#define B ((brush_t *)fx_scratch)

static uint16_t *s_fb;
static bool s_to_time;     // draw into B->time instead of the screen
static int s_n;            // points in B->p
static int s_boil;         // which of the 3 slightly different hands draws this frame
static float s_ox, s_oy;   // where the shapes go, panel pixels
static int s_cx0, s_cy0, s_cx1 = W, s_cy1 = H;  // clip, canvas pixels

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
// Not libm's: those are function calls on this chip
static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }
static inline float floor_f(float v)
{
    int i = (int)v;
    return i > v ? i - 1 : i;
}
static inline float ceil_f(float v)
{
    int i = (int)v;
    return i < v ? i + 1 : i;
}
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float smooth(float a, float b, float v)
{
    float t = clampf((v - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}
static float fsin(float a) { return sin_q14[(int)floor_f(a * (1024 / (2 * PI))) & 1023] / 16384.0f; }
static float fcos(float a) { return fsin(a + PI / 2); }
static float rnd01(void) { return (fx_rand() & 0xffff) / 65536.0f; }
// Hand jitter: the same for a given stroke point until the hand changes
static float jit(int id, float k) { return ((int)((fx_hash(id, s_boil + 1) >> 8) & 1023) - 512) / 512.0f * k; }

static void clip_set(float x0, float y0, float x1, float y1)
{
    s_cx0 = clampf(x0 * K + .5f, 0, W);
    s_cy0 = clampf(y0 * K + .5f, 0, H);
    s_cx1 = clampf(x1 * K + .5f, 0, W);
    s_cy1 = clampf(y1 * K + .5f, 0, H);
}
static void clip_off(void)
{
    s_cx0 = s_cy0 = 0;
    s_cx1 = W;
    s_cy1 = H;
}

static void put(float x, float y)
{
    if (s_n < MAXP) B->p[s_n++] = (pt_t){x * K, y * K};
}
static void quad(pt_t a, pt_t c, pt_t b)  // a is already in the outline
{
    float d = fabsf(a.x - 2 * c.x + b.x) + fabsf(a.y - 2 * c.y + b.y);
    int n = d < 1.5f ? 1 : d < 6 ? 2 : d < 18 ? 3 : 5;
    for (int i = 1; i <= n; i++) {
        float t = (float)i / n, u = 1 - t;
        put(u * u * a.x + 2 * u * t * c.x + t * t * b.x, u * u * a.y + 2 * u * t * c.y + t * t * b.y);
    }
}
static pt_t mid(pt_t a, pt_t b) { return (pt_t){(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// A smooth curve guided by p (shape coordinates), shaken by up to k pixels
static void curve(const pt_t *p, int n, bool closed, int id, float k)
{
    pt_t q[20];
    if (n < 2) return;
    if (n > 20) n = 20;
    for (int i = 0; i < n; i++) q[i] = (pt_t){p[i].x + jit(id + i, k) + s_ox, p[i].y + jit(id + i + 50, k) + s_oy};
    s_n = 0;
    if (closed) {
        pt_t a = mid(q[n - 1], q[0]);
        put(a.x, a.y);
        for (int i = 0; i < n; i++) {
            pt_t b = mid(q[i], q[(i + 1) % n]);
            quad(a, q[i], b);
            a = b;
        }
        return;
    }
    put(q[0].x, q[0].y);
    if (n == 2) put(q[1].x, q[1].y);
    pt_t a = q[0];
    for (int i = 1; i < n - 1; i++) {
        pt_t b = i == n - 2 ? q[n - 1] : mid(q[i], q[i + 1]);
        quad(a, q[i], b);
        a = b;
    }
}

// The row of coverage onto the screen
static void row_out(int y, int x0, int x1, uint16_t c)
{
    uint16_t *row = s_fb + y * W;
    const float *cov = B->cov;
    if (s_to_time) {
        if (y < TY || y >= TY + TH) return;
        for (int x = maxf(x0, TX); x <= x1 && x < TX + TW; x++) {
            int a = (int)(cov[x] * 16 + .5f);
            if (a > B->time[y - TY][x - TX]) B->time[y - TY][x - TX] = a;
        }
        return;
    }
    for (int x = x0; x <= x1; x++) {
        int a = (int)(cov[x] * 16 + .5f);
        if (a <= 0) continue;
        row[x] = a >= 16 ? c : gfx_blend(row[x], c, a);
    }
}

// n pixels of one colour, two at a time: the screen is in PSRAM, where every write counts
typedef uint32_t __attribute__((may_alias)) px2_t;
static void flat(uint16_t *d, int n, uint16_t c)
{
    if (n > 0 && ((uintptr_t)d & 2)) *d++ = c, n--;
    px2_t *q = (px2_t *)d, cc = c | (uint32_t)c << 16;
    for (int i = n >> 1; i > 0; i--) *q++ = cc;
    if (n > 0 && (n & 1)) *(uint16_t *)q = c;
}

// Fills the outline (even-odd): 4 lines per row, exact coverage at the ends of each span
static void fill(uint16_t c)
{
    const pt_t *p = B->p;
    float *cov = B->cov, miny = 1e9f, maxy = -1e9f;
    int ne = 0;
    for (int i = 0, j = s_n - 1; i < s_n; j = i++) {
        miny = minf(miny, p[i].y);
        maxy = maxf(maxy, p[i].y);
        if (p[i].y == p[j].y) continue;  // a flat edge never crosses a line
        B->seg[ne].ax = p[j].x, B->seg[ne].ay = p[j].y;
        B->seg[ne].s = (p[i].x - p[j].x) / (p[i].y - p[j].y);
        B->seg[ne].y0 = minf(p[i].y, p[j].y), B->seg[ne].y1 = maxf(p[i].y, p[j].y);
        ne++;
    }
    int y0 = (int)clampf(floor_f(miny), s_cy0, H), y1 = (int)clampf(ceil_f(maxy), 0, s_cy1);
    for (int y = y0; y < y1; y++) {
        int na = 0;  // the edges this row crosses: only a few of them
        for (int i = 0; i < ne; i++)
            if (B->seg[i].y0 <= y + .875f && B->seg[i].y1 > y + .125f) B->on[na++].i = i;
        int lo = W, hi = -1, cnt[4];
        float in0 = -1e9f, in1 = 1e9f, xs[4][12];  // in0..in1: where all four lines are inside
        bool simple = true;
        for (int s = 0; s < 4; s++) {
            float sy = y + s * .25f + .125f;
            int m = 0;
            for (int k = 0; k < na; k++) {
                int i = B->on[k].i;
                if (B->seg[i].y0 > sy || B->seg[i].y1 <= sy) continue;
                if (m < 12) xs[s][m++] = B->seg[i].ax + (sy - B->seg[i].ay) * B->seg[i].s;
            }
            for (int i = 1; i < m; i++)
                for (int j = i; j > 0 && xs[s][j] < xs[s][j - 1]; j--) {
                    float t = xs[s][j];
                    xs[s][j] = xs[s][j - 1];
                    xs[s][j - 1] = t;
                }
            cnt[s] = m & ~1;
            if (cnt[s] != 2) {
                simple = false;
            } else {
                in0 = maxf(in0, xs[s][0]);
                in1 = minf(in1, xs[s][1]);
            }
            if (cnt[s]) {
                int a = (int)floor_f(xs[s][0]), b = (int)floor_f(xs[s][cnt[s] - 1]);
                if (a < lo) lo = a;
                if (b > hi) hi = b;
            }
        }
        if (lo < s_cx0) lo = s_cx0;
        if (hi > s_cx1 - 1) hi = s_cx1 - 1;
        if (lo > hi) continue;
        // The solid middle of a single span is written straight
        int f0 = hi + 1, f1 = hi;
        if (simple && in1 - in0 > 4) {
            int a = (int)ceil_f(in0), b = (int)floor_f(in1) - 1;
            if (a < lo) a = lo;
            if (b > hi) b = hi;
            if (b >= a) f0 = a, f1 = b;
        }
        memset(cov + lo, 0, (hi - lo + 1) * sizeof(float));
        for (int s = 0; s < 4; s++)
            for (int i = 0; i < cnt[s]; i += 2) {
                float a = maxf(xs[s][i], lo), b = minf(xs[s][i + 1], hi + 1);
                for (int x = (int)a; x <= hi && x < b; x++) {
                    if (x == f0) {
                        x = f1;  // the loop goes on after the solid part
                        continue;
                    }
                    cov[x] += .25f * (minf(b, x + 1) - maxf(a, x));
                }
            }
        uint16_t *row = s_fb + y * W;
        row_out(y, lo, f0 - 1, c);
        flat(row + f0, f1 - f0 + 1, c);
        row_out(y, f1 + 1, hi, c);
    }
}

// Draws the outline as a line with round ends and joints, w panel pixels wide. The coverage of a row is
// the best of all its segments, so the joints don't show.
static void stroke(float w, uint16_t c)
{
    float r = w * K / 2, ro = r + .5f, thin = r < .5f ? r * 2 : 1, *cov = B->cov;
    float ro2 = ro * ro, ri2 = r > .5f ? (r - .5f) * (r - .5f) : -1;
    int m = 0;
    float miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i + 1 < s_n; i++) {
        pt_t a = B->p[i], b = B->p[i + 1];
        float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy);
        if (l < .05f) continue;
        B->seg[m].ax = a.x, B->seg[m].ay = a.y;
        B->seg[m].dx = dx, B->seg[m].dy = dy, B->seg[m].il = 1 / l;
        B->seg[m].y0 = minf(a.y, b.y) - ro, B->seg[m].y1 = maxf(a.y, b.y) + ro;
        B->seg[m].s = 0, B->seg[m].e = -1;
        if (fabsf(dy) > .5f) {
            float s = dx / dy;
            B->seg[m].s = s;
            B->seg[m].e = ro * l / fabsf(dy) + ro * fabsf(s);
        }
        miny = minf(miny, B->seg[m].y0);
        maxy = maxf(maxy, B->seg[m].y1);
        m++;
    }
    if (!m) return;
    int y0 = (int)clampf(floor_f(miny), s_cy0, H), y1 = (int)clampf(ceil_f(maxy), 0, s_cy1);
    for (int y = y0; y < y1; y++) {
        float py = y + .5f;
        int lo = W, hi = -1, k = 0;
        for (int i = 0; i < m; i++) {
            if (py < B->seg[i].y0 || py > B->seg[i].y1) continue;
            float ax = B->seg[i].ax, dx = B->seg[i].dx, e = B->seg[i].e;
            // The stretch of this row the segment can reach
            float xa = minf(ax, ax + dx) - ro, xb = maxf(ax, ax + dx) + ro;
            if (e >= 0) {
                float xc = ax + (py - B->seg[i].ay) * B->seg[i].s;
                xa = maxf(xa, xc - e);
                xb = minf(xb, xc + e);
            }
            int x0 = (int)maxf(floor_f(xa), s_cx0), x1 = (int)minf(floor_f(xb), s_cx1 - 1);
            if (x0 > x1) continue;
            B->on[k].i = i, B->on[k].x0 = x0, B->on[k].x1 = x1;
            k++;
            if (x0 < lo) lo = x0;
            if (x1 > hi) hi = x1;
        }
        if (lo > hi) continue;
        memset(cov + lo, 0, (hi - lo + 1) * sizeof(float));
        for (int j = 0; j < k; j++) {
            int i = B->on[j].i, x1 = B->on[j].x1;
            float ax = B->seg[i].ax, dx = B->seg[i].dx, dy = B->seg[i].dy, il = B->seg[i].il;
            float qy = py - B->seg[i].ay, ux = dx * il, uy = dy * il, len = ux * dx + uy * dy;
            // al: how far along the segment; cr: signed distance to its line. Both grow by a constant per
            // pixel, so the body needs only additions; the round ends take a square root at the rim alone
            int x = B->on[j].x0;
            float qx = x + .5f - ax, al = qx * ux + qy * uy, cr = qx * uy - qy * ux;
            for (; x <= x1; x++, qx += 1, al += ux, cr += uy) {
                float d;
                if (cov[x] >= 1) continue;  // thick lines: the segment before already covers it
                if (al > 0 && al < len) {
                    d = cr < 0 ? -cr : cr;
                    if (d >= ro) continue;
                } else {
                    float ex = al >= len ? qx - dx : qx, ey = al >= len ? qy - dy : qy, d2 = ex * ex + ey * ey;
                    if (d2 >= ro2) continue;
                    if (d2 <= ri2) {
                        cov[x] = 1;
                        continue;
                    }
                    d = sqrtf(d2);
                }
                float v = (ro - d > 1 ? 1 : ro - d) * thin;
                if (v > cov[x]) cov[x] = v;
            }
        }
        row_out(y, lo, hi, c);
    }
}

static void ink(const pt_t *p, int n, float w, uint16_t c, int id, float k)
{
    curve(p, n, false, id, k);
    stroke(w, c);
}
static void blob(const pt_t *p, int n, uint16_t c, int id, float k)
{
    curve(p, n, true, id, k);
    fill(c);
}
#define INK(w, c, id, k, ...) do { const pt_t p_[] = {__VA_ARGS__}; ink(p_, N(p_), w, c, id, k); } while (0)

static void disc(float x, float y, float rx, float ry, uint16_t c)
{
    s_n = 0;
    for (int i = 0; i < 20; i++) put(x + s_ox + fcos(i * PI / 10) * rx, y + s_oy + fsin(i * PI / 10) * ry);
    fill(c);
}

// ---------- hand-lettered digits, 44 x 72, as strokes (n = 0 ends the glyph) ----------
typedef struct {
    int8_t n, p[13][2];
} dstroke_t;
static const dstroke_t DIGIT[11][4] = {
    {{9, {{24, 2}, {4, 4}, {2, 38}, {6, 70}, {24, 71}, {42, 66}, {43, 34}, {38, 3}, {21, 3}}}},
    {{3, {{8, 18}, {16, 12}, {25, 1}}}, {3, {{25, 1}, {24, 36}, {25, 71}}}},
    {{6, {{4, 18}, {8, 0}, {38, -2}, {42, 22}, {30, 40}, {4, 70}}}, {3, {{4, 70}, {24, 69}, {43, 70}}}},
    {{5, {{5, 8}, {20, -2}, {42, 4}, {40, 28}, {18, 34}}}, {5, {{18, 34}, {46, 34}, {46, 66}, {22, 76}, {3, 62}}}},
    {{3, {{29, 2}, {16, 26}, {3, 49}}}, {3, {{3, 49}, {24, 48}, {44, 48}}}, {3, {{32, 28}, {32, 50}, {31, 72}}}},
    {{3, {{39, 2}, {24, 2}, {10, 3}}}, {3, {{10, 3}, {8, 16}, {7, 31}}}, {6, {{7, 31}, {30, 22}, {46, 36}, {44, 64}, {20, 76}, {3, 63}}}},
    {{9, {{34, 1}, {12, 16}, {2, 42}, {6, 72}, {34, 74}, {46, 54}, {34, 34}, {12, 36}, {4, 50}}}},
    {{3, {{3, 3}, {24, 2}, {43, 3}}}, {3, {{43, 3}, {28, 34}, {17, 71}}}},
    {{13, {{24, 34}, {4, 28}, {6, 2}, {24, 1}, {42, 2}, {42, 28}, {24, 34}, {2, 42}, {2, 70}, {24, 72}, {46, 70}, {45, 42}, {22, 33}}}},
    {{9, {{41, 20}, {34, 36}, {8, 38}, {1, 14}, {16, -1}, {40, 2}, {42, 22}, {38, 50}, {26, 71}}}},
    {{3, {{8, 37}, {22, 35}, {36, 37}}}},  // no time yet
};
static const int16_t DX[4] = {88, 142, 222, 276};
#define DY 62

static void digit(int d, float x, float y, float rot, uint16_t c, int id)
{
    float cs = fcos(rot), sn = fsin(rot);
    s_ox = s_oy = 0;
    for (int i = 0; i < 4 && DIGIT[d][i].n; i++) {
        pt_t p[13];
        int n = DIGIT[d][i].n;
        for (int j = 0; j < n; j++) {
            float u = DIGIT[d][i].p[j][0] - 22, v = DIGIT[d][i].p[j][1] - 36;
            p[j] = (pt_t){x + 22 + u * cs - v * sn, y + 36 + u * sn + v * cs};
        }
        ink(p, n, 10, c, id + i * 20, .9f);
    }
}

// ---------- the cat: one blob, bent by a handful of numbers ----------
enum { SQ, LEAN, LX, LY, PUP, LID, SMILE, EARL, EARR, TONGUE, HX, HY, HAIR, ARM, AX, AY, CROSS, SINK, NPOSE };
static const float REST[NPOSE] = {[SQ] = 1, [PUP] = 10};
// How fast each one eases towards what the act asks for (0: at once)
static const float EASE[NPOSE] = {[SQ] = 11, [LEAN] = 11, [LX] = 14, [LY] = 14, [PUP] = 11, [LID] = 11, [SMILE] = 0,
                                  [EARL] = 11, [EARR] = 11, [TONGUE] = 11, [HX] = 16, [HY] = 26, [HAIR] = 16, [ARM] = 7,
                                  [AX] = 16, [AY] = 14, [CROSS] = 9, [SINK] = 9};
static float P[NPOSE];
static float s_wx;

static pt_t bend(float x, float y)
{
    float v = clampf(-y / 215, 0, 1.3f);
    return (pt_t){x * s_wx + P[LEAN] * v * v, y * P[SQ]};
}
static void bend_all(const pt_t *p, int n, pt_t *o)
{
    for (int i = 0; i < n; i++) o[i] = bend(p[i].x, p[i].y);
}
#define BINK(w, c, id, k, ...) do { const pt_t b_[] = {__VA_ARGS__}; pt_t o_[N(b_)]; bend_all(b_, N(b_), o_); ink(o_, N(b_), w, c, id, k); } while (0)
#define BBLOB(c, id, k, ...) do { const pt_t b_[] = {__VA_ARGS__}; pt_t o_[N(b_)]; bend_all(b_, N(b_), o_); blob(o_, N(b_), c, id, k); } while (0)

static void cat(float t, float tail, float lid)
{
    s_wx = 1 / sqrtf(P[SQ]);
    bool sunk = P[SINK] > 1;
    if (sunk) clip_set(0, 0, 411, FLOOR + 2);
    s_ox = CX + P[HX];
    s_oy = FLOOR + P[HY] + P[SINK];
    // Tail with a hook, on the left
    float s = fsin(t * 1.7f) * tail, s2 = fsin(t * 1.7f - 1) * tail;
    const pt_t T[] = {{-52, -12}, {-96, -6}, {-116 + s * .4f, -40}, {-108 + s, -82}, {-128 + s + s2, -104}, {-146 + s + s2 * 1.5f, -90}};
    ink(T, 6, 21, C_INK, 700, .6f);
    INK(1.4f, C_YEL, 720, .6f, {T[2].x + 5, T[2].y + 2}, {T[3].x + 5, T[3].y + 2}, {T[4].x + 5, T[4].y + 2});
    // Ears: the right one has a folded tip
    float e1 = P[EARL] * 13, e2 = P[EARR] * 13;
    BBLOB(C_INK, 20, .8f, {-66, -176}, {-68 - e1, -214 + e1 * .6f}, {-60 - e1, -248 + e1}, {-50 - e1 * .6f, -246 + e1}, {-34, -214}, {-20, -196});
    BBLOB(C_INK, 40, .8f, {66, -172}, {70 + e2, -208 + e2 * .6f}, {74 + e2, -236 + e2}, {56 + e2, -240 + e2}, {36, -212}, {18, -196});
    BINK(9, C_INK, 60, .6f, {70 + e2, -232 + e2}, {84 + e2, -226 + e2}, {82 + e2, -212 + e2});
    BBLOB(C_INK, 80, 1, {0, -212}, {-46, -212}, {-76, -196}, {-80, -160}, {-68, -128}, {-60, -100}, {-74, -52}, {-84, -14}, {-62, 2},
          {0, 1}, {62, 2}, {86, -14}, {78, -54}, {60, -100}, {66, -128}, {78, -160}, {74, -196}, {44, -213});
    // Loose second contour, and the dry-brush gap just inside the first
    BINK(1.7f, C_INK, 120, 1.4f, {-83, -172}, {-79, -146}, {-67, -118}, {-66, -96}, {-79, -50});
    BINK(1.7f, C_INK, 140, 1.4f, {82, -178}, {79, -146}, {67, -112}, {68, -90}, {84, -44});
    BINK(1.3f, C_YEL, 160, .8f, {-68, -88}, {-76, -52}, {-78, -24});
    BINK(1.3f, C_YEL, 170, .8f, {65, -92}, {75, -50}, {78, -26});
    BINK(1.2f, C_YEL, 180, .8f, {-28, -204}, {0, -207}, {26, -205});
    // Hair: three on the crown; it all stands up when startled
    for (int i = 0; i < 3; i++) BINK(2.2f, C_INK, 190 + i * 7, 1, {-8 + i * 8, -208}, {-10 + i * 10, -222 - i % 2 * 5});
    if (P[HAIR] > .1f)
        for (int i = 0; i < 9; i++)
            for (int m = -1; m <= 1; m += 2) {
                float y = -20 - i * 20, x = i < 4 ? 80 : 72;
                BINK(3, C_INK, 220 + i * 9 + m, 1.5f, {m * (x - 8), y}, {m * (x + 15 * P[HAIR]), y - 9});
            }
    for (int m = -1; m <= 1; m += 2) {
        // Legs and toes
        BINK(1.8f, C_CREAM, 300 + m, .8f, {m * 26, -44}, {m * 31, -24}, {m * 31, -7});
        BINK(1.8f, C_CREAM, 310 + m, .8f, {m * 9, -44}, {m * 10, -24}, {m * 10, -7});
        INK(1.8f, C_CREAM, 320 + m * 9, .6f, {m * 52, -3}, {m * 46, -13}, {m * 32, -12});
        for (int i = 0; i < 3; i++)  // whiskers
            BINK(2.2f, C_INK, 340 + i * 9 + m * 30, 1.1f, {m * 76, -158 + i * 9}, {m * 96, -165 + i * 13}, {m * (116 - i * 4), -172 + i * 20});
    }
    // Eyes, deliberately not the same size
    for (int m = -1; m <= 1; m += 2) {
        pt_t e = bend(m * 34, -168);
        float x = e.x, y = e.y, r = m < 0 ? 27 : 24;
        if (P[SMILE] > .5f) {
            INK(4.5f, C_CREAM, 400 + m * 20, .6f, {x - r + 4, y + 7}, {x - r * .4f, y - 13}, {x + r * .4f, y - 13}, {x + r - 4, y + 7});
            continue;
        }
        if (lid > .92f) {
            INK(3.4f, C_CREAM, 440 + m * 20, .6f, {x - r + 4, y - 2}, {x, y + 7}, {x + r - 4, y - 2});
            continue;
        }
        // The eyelid is a straight cut from above
        float top = lid > .02f ? s_oy + y - r + lid * r * 2 : 0;
        clip_set(0, top, 411, sunk ? FLOOR + 2 : 504);
        pt_t c[9];
        for (int i = 0; i < 9; i++) c[i] = (pt_t){x + fcos(i * .698f) * r * 1.06f, y + fsin(i * .698f) * r * 1.06f};
        blob(c, 9, C_CREAM, 420 + m * 20, .7f);
        float pr = minf(P[PUP] * (m < 0 ? 1 : .92f), r - 5), d = r - pr - 3;
        float px = x + mixf(P[LX], -m, P[CROSS]) * d, py = y + mixf(P[LY], .55f, P[CROSS]) * d;
        disc(px, py, pr, pr, C_INK);
        disc(px - pr * .35f, py - pr * .35f, maxf(1.5f, pr * .2f), maxf(1.5f, pr * .2f), C_CREAM);
        if (sunk) clip_set(0, 0, 411, FLOOR + 2);
        else clip_off();
    }
    // Nose, mouth, one little fang, tongue
    pt_t n = bend(0, -148);
    const pt_t nose[] = {{n.x - 7, n.y - 3}, {n.x, n.y - 5}, {n.x + 7, n.y - 3}, {n.x, n.y + 6}};
    blob(nose, 4, C_PINK, 460, .4f);
    INK(1.8f, C_CREAM, 470, .5f, {n.x - 13, n.y + 9}, {n.x - 6, n.y + 15}, {n.x, n.y + 7}, {n.x + 6, n.y + 15}, {n.x + 13, n.y + 9});
    if (P[TONGUE] > .05f) {
        const pt_t g[] = {{n.x - 7, n.y + 12}, {n.x - 8, n.y + 12 + 17 * P[TONGUE]}, {n.x + 7, n.y + 12 + 18 * P[TONGUE]}, {n.x + 7, n.y + 12}};
        blob(g, 4, C_PINK, 480, .5f);
        INK(1.2f, C_DPINK, 485, .3f, {n.x, n.y + 13}, {n.x, n.y + 13 + 9 * P[TONGUE]});
    } else {
        s_n = 0;
        put(s_ox + n.x + 6, s_oy + n.y + 13);
        put(s_ox + n.x + 12, s_oy + n.y + 11);
        put(s_ox + n.x + 9.5f, s_oy + n.y + 19);
        fill(C_CREAM);
    }
    // The noodle arm, as long as the joke needs
    if (P[ARM] > .02f) {
        float a = P[ARM];
        pt_t h = bend(46, -92);
        float ex = mixf(h.x + 20, P[AX] - s_ox, a), ey = mixf(h.y + 44, P[AY] - s_oy, a);
        const pt_t L[] = {h, {mixf(h.x, ex, .35f) + 34 * a, mixf(h.y, ey, .25f) + 10}, {mixf(h.x, ex, .8f) + 26 * a, mixf(h.y, ey, .62f)}, {ex, ey}};
        ink(L, 4, 22, C_INK, 500, .6f);
        INK(21, C_INK, 510, .5f, {ex - 6, ey - 4}, {ex + 5, ey - 5});
        INK(1.4f, C_YEL, 520, .6f, {L[0].x - 6, L[0].y}, {L[1].x - 6, L[1].y}, {L[2].x - 6, L[2].y});
        INK(1.6f, C_CREAM, 530, .3f, {ex - 5, ey - 15}, {ex - 5, ey - 8});
        INK(1.6f, C_CREAM, 540, .3f, {ex + 2, ey - 15}, {ex + 2, ey - 8});
    }
    clip_off();
}

// ---------- asleep: a black screen where only the lines light up ----------
static float s_bx, s_by;  // breathing
static void breathe(const pt_t *p, int n, pt_t *o)
{
    for (int i = 0; i < n; i++) o[i] = (pt_t){p[i].x * s_bx, p[i].y * s_by};
}
#define ZINK(w, c, id, k, ...) do { const pt_t b_[] = {__VA_ARGS__}; pt_t o_[N(b_)]; breathe(b_, N(b_), o_); ink(o_, N(b_), w, c, id, k); } while (0)
// A shape with its inside blacked out, so what is behind doesn't show through
#define ZSHAPE(id, closed, ...) do { const pt_t b_[] = {__VA_ARGS__}; pt_t o_[N(b_)]; breathe(b_, N(b_), o_); \
        curve(o_, N(b_), closed, id, .9f); fill(C_INK); stroke(3, C_LINE); } while (0)

static void asleep(float t, float peek)
{
    float b = fsin(t * 1.25f);
    s_bx = 1 + b * .006f;
    s_by = 1 + b * .03f;
    s_ox = CX;
    s_oy = FLOOR - 20;
    ZSHAPE(600, true, {110, -6}, {122, -50}, {86, -96}, {20, -108}, {-44, -92}, {-80, -50}, {-70, 0}, {20, 2});
    for (int i = 0; i < 3; i++) ZINK(1.7f, C_LINE, 610 + i * 5, .8f, {52 + i * 17, -84 + i * 10}, {58 + i * 17, -76 + i * 10}, {60 + i * 16, -66 + i * 10});
    ZSHAPE(620, false, {-112, -52}, {-122, -88}, {-114, -98}, {-92, -80}, {-84, -70});
    ZSHAPE(630, false, {-50, -76}, {-34, -100}, {-24, -98}, {-22, -70}, {-26, -56});
    ZSHAPE(640, true, {-70, -80}, {-112, -72}, {-128, -38}, {-112, -4}, {-70, 2}, {-28, -4}, {-14, -38}, {-28, -72});
    for (int m = -1; m <= 1; m += 2) {
        float x = (-70 + m * 25) * s_bx, y = -40 * s_by;
        if (m > 0 && peek > .15f) {  // one eye open, checking who it was
            disc(x, y, 15, 14 * peek, C_CREAM);
            disc(x + 4, y + 1, 6, minf(6, 12 * peek), C_INK);
        } else {
            INK(3.2f, C_CREAM, 660 + m * 9, .6f, {x - 13, y - 2}, {x, y + 9}, {x + 13, y - 2});
        }
    }
    ZINK(3.5f, C_PINK, 670, .3f, {-75, -24}, {-70, -21}, {-65, -24});
    ZINK(1.7f, C_LINE, 680, .5f, {-80, -14}, {-75, -10}, {-70, -17}, {-65, -10}, {-60, -14});
    for (int m = -1; m <= 1; m += 2)
        for (int i = 0; i < 2; i++) ZINK(1.6f, C_LINE, 685 + m * 5 + i, .8f, {-70 + m * 50, -24 + i * 10}, {-70 + m * 76, -28 + i * 16});
    ZINK(25, C_LINE, 690, .5f, {108, -18}, {90, 4}, {30, 6}, {-24, 2}, {-44, -8});
    ZINK(19, C_INK, 690, .5f, {108, -18}, {90, 4}, {30, 6}, {-24, 2}, {-44, -8});
    INK(2, C_DIM, 695, 1.5f, {-128, 8}, {-40, 11}, {60, 8}, {130, 10});
    for (int i = 0; i < 3; i++) {
        float a = t * .28f + i / 3.0f;
        a -= floor_f(a);
        if (a < .06f || a > .94f) continue;
        float x = -20 + a * 62 + fsin(a * 7 + i) * 7, y = -104 - a * 96, z = 7 + a * 11;
        INK(2.6f, C_LINE, 710 + i * 9, .5f, {x, y}, {x + z, y});
        INK(2.6f, C_LINE, 712 + i * 9, .5f, {x + z, y}, {x, y + z});
        INK(2.6f, C_LINE, 714 + i * 9, .5f, {x, y + z}, {x + z, y + z});
    }
}

// ---------- what it gets up to ----------
// An act only says where the pose should go (q); P eases towards it, so any act can start at any moment
enum { ACT_NONE = -1, ACT_FLY, ACT_DIGIT, ACT_LASER, ACT_PEEK, ACT_BLEP, NACT };
static const float ACT_LEN[NACT] = {9, 7.6f, 8, 7, 4.5f};
static int s_act, s_last_act, s_last_min;
static float s_time, s_act_t, s_next, s_blink, s_look_t, s_lookx, s_looky, s_pet, s_poke, s_pokex, s_pokey, s_peek;
static bool s_night;
static struct {
    bool on, back;
    float x, y, vx, vy, r, vr;
} s_fall;  // the knocked-off digit
static struct {
    bool on, sit;
    float x, y;
} s_fly, s_dot;
static bool s_touch_was, s_moved;
static float s_touch_t;
static int s_time_key;  // what B->time holds, -1 = nothing

static void look_at(float *q, float x, float y)
{
    float dx = x - CX - P[HX], dy = y - (FLOOR - 168), m = maxf(90, sqrtf(dx * dx + dy * dy));
    q[LX] = dx / m;
    q[LY] = dy / m;
}

static void act_start(int a)
{
    s_act = s_last_act = a;
    s_act_t = s_time;
    s_fly.on = s_dot.on = s_fall.on = false;
}

static void act_run(float u, float *q)
{
    switch (s_act) {
    case ACT_FLY: {  // curious: until it lands on the nose, and then cross-eyed
        float x, y, nx = CX, ny = FLOOR - 154;
        if (u < 5) {
            float k = smooth(4.1f, 5, u);
            x = mixf(CX + fsin(u * 1.9f) * 130 + fsin(u * 9) * 8, nx, k);
            y = mixf(205 + fcos(u * 2.7f) * 42 + fcos(u * 11) * 7, ny, k);
        } else if (u < 7.4f) {
            x = nx, y = ny;
        } else {
            x = CX + (u - 7.4f) * 230, y = ny - (u - 7.4f) * 170;
        }
        s_fly.on = true, s_fly.x = x, s_fly.y = y, s_fly.sit = u > 5 && u < 7.4f;
        look_at(q, x, y);
        q[PUP] = 13;
        q[LEAN] = q[LX] * 13;
        q[EARL] = q[EARR] = -.25f;
        if (u > 4.8f && u < 7.4f) q[CROSS] = 1, q[PUP] = 9, q[LEAN] = 0;
        if (u > 7.3f && u < 7.9f) q[HAIR] = 1, q[SQ] = 1.1f;
        break;
    }
    case ACT_DIGIT: {  // naughty: off goes the last digit of the time
        float hx = DX[3] + 22, hy = DY + 66;
        if (u < 1) {
            look_at(q, hx, hy);
            q[LID] = .32f;
        } else if (u < 3.1f) {
            q[LX] = .1f, q[LY] = .05f, q[LID] = .3f, q[LEAN] = 9, q[SQ] = 1.06f;
            q[ARM] = 1;
            q[AX] = hx + 22 + (u > 1.7f && u < 2.6f ? fsin((u - 1.6f) * 9) * 5 : 0) - (u > 2.7f ? 18 : 0);
            q[AY] = hy + 16;
            if (u > 2.7f && !s_fall.on) {
                memset(&s_fall, 0, sizeof s_fall);
                s_fall.on = true, s_fall.x = DX[3], s_fall.y = DY, s_fall.vx = 26, s_fall.vy = -60, s_fall.vr = 2.2f;
            }
        } else if (u < 4.6f) {
            look_at(q, s_fall.x + 22, s_fall.y + 36);
            q[PUP] = 12, q[LEAN] = 9;
        } else if (u < 6.6f) {
            q[PUP] = 15, q[EARL] = q[EARR] = .5f;  // who, me?
        } else {
            q[SMILE] = u < 7.2f;
        }
        if (u > 6.8f) s_fall.back = true;
        break;
    }
    case ACT_LASER: {  // playful: it stalks a red dot, jumps on it, and it ends up on its belly
        float x, y;
        if (u < 3.2f) x = CX + fsin(u * 2.4f) * 140, y = FLOOR + 22 + fsin(u * 5) * 8;
        else if (u < 4.6f) x = CX + 84, y = FLOOR + 18;
        else if (u < 6.6f) x = CX + P[HX] + fsin(u * 3) * 26, y = FLOOR - 78 + fcos(u * 4) * 18;
        else x = CX + 300 * (u - 6.6f), y = FLOOR - 90 - 90 * (u - 6.6f);
        s_dot.on = true, s_dot.x = x, s_dot.y = y;
        look_at(q, x, y);
        q[PUP] = 18;
        if (u > 2.6f && u < 4.2f) q[SQ] = .74f, q[HX] = fsin(u * 24) * 5, q[EARL] = q[EARR] = .6f;
        if (u > 4.2f && u < 4.9f) q[HY] = -62 * fsin((u - 4.2f) / .7f * PI), q[HX] = 46, q[SQ] = 1.16f;
        else if (u >= 4.9f && u < 6.8f) q[HX] = 46;
        if (u > 4.9f && u < 6.6f) q[LY] = .9f, q[PUP] = 15;
        break;
    }
    case ACT_PEEK:  // it hides below the floor and looks both ways before popping up
        q[SINK] = u < 1.8f ? 270 * smooth(0, .9f, u) : u < 5 ? 140 : 0;
        q[PUP] = 16;
        if (u > 1.8f && u < 5) {
            q[LX] = u < 3 ? -.95f : u < 4.1f ? .95f : 0;
            q[LY] = 0;
            q[EARL] = u < 3 ? .7f : 0;
            q[EARR] = u > 3 ? .7f : 0;
        }
        if (u > 5 && u < 5.5f) q[SQ] = 1.2f, q[HY] = -26;
        q[SMILE] = u > 5.7f && u < 6.6f;
        break;
    case ACT_BLEP:
        q[TONGUE] = u < 3.9f, q[LEAN] = -16, q[LX] = .3f, q[LY] = -.25f;
        q[LID] = u > 1.4f && u < 3.6f ? .3f : .05f;
        q[EARR] = .8f;
        break;
    }
}

// A tap on the cat pets it; anywhere else, it looks there; asleep, it opens one eye
static void touch_poll(float t)
{
    int dx, dy;
    app_take_drag(&dx, &dy);
    bool touch = g_app.touch;
    float x = g_app.tx * .410f, y = g_app.ty * .502f;
    if (touch) {
        if (!s_touch_was) s_touch_t = t, s_moved = false;
        if (dx || dy) s_moved = true;
    } else if (s_touch_was && !s_moved && t - s_touch_t < .6f) {
        if (s_night) s_peek = t;
        else if (fabsf(x - CX - P[HX]) < 90 && y > 190 && y < 440) s_pet = t;
        else s_poke = t, s_pokex = x, s_pokey = y;
    }
    s_touch_was = touch;
}

static void draw_time(float t, uint16_t c)
{
    int d[4] = {10, 10, 10, 10};
    if (g_now.valid) {
        int h = clock_display_hour();
        d[0] = h / 10, d[1] = h % 10, d[2] = g_now.m / 10, d[3] = g_now.m % 10;
    }
    bool loose = s_act == ACT_DIGIT && t - s_act_t > 1.8f;
    int key = ((d[0] * 11 + d[1]) * 11 + d[2]) * 11 + d[3];
    key = key * 12 + s_boil * 4 + loose * 2 + s_fall.on;
    if (key != s_time_key) {
        s_time_key = key;
        memset(B->time, 0, sizeof B->time);
        s_to_time = true;
        for (int i = 0; i < (s_fall.on ? 3 : 4); i++) digit(d[i], DX[i] + (i == 3 && loose ? jit(5, 1.5f) : 0), DY, 0, c, 1000 + i * 100);
        s_to_time = false;
    }
    for (int y = 0; y < TH; y++) {
        uint16_t *row = s_fb + (y + TY) * W + TX;
        const uint8_t *m = B->time[y];
        for (int x = 0; x < TW; x++)
            if (m[x]) row[x] = m[x] >= 16 ? c : gfx_blend(row[x], c, m[x]);
    }
    s_ox = s_oy = 0;
    disc(204, DY + 24, 5.5f, 5.5f, c);
    disc(204, DY + 50, 5.5f, 5.5f, c);
    if (s_fall.on) digit(d[3], s_fall.x, s_fall.y, s_fall.r, c, 1300);
}

static void fall_step(float dt)
{
    float e = 1 - expf(-dt * 9), gy = FLOOR - 62;
    if (s_fall.back) {
        s_fall.x = mixf(s_fall.x, DX[3], e);
        s_fall.y = mixf(s_fall.y, DY, e);
        s_fall.r *= 1 - e;
        if (fabsf(s_fall.y - DY) < 1.5f) s_fall.on = false;
        return;
    }
    s_fall.vy += 900 * dt;
    s_fall.x += s_fall.vx * dt;
    s_fall.y += s_fall.vy * dt;
    s_fall.r += s_fall.vr * dt;
    if (s_fall.y > gy) {
        s_fall.y = gy;
        s_fall.vy *= -.42f, s_fall.vx *= .5f, s_fall.vr *= .3f;
        if (fabsf(s_fall.vy) < 40) s_fall.vy = s_fall.vr = s_fall.vx = 0, s_fall.r = mixf(s_fall.r, PI / 2, e);
    }
}

static void wake_up(void)  // back to the resting pose, nothing going on
{
    memcpy(P, REST, sizeof P);
    s_act = ACT_NONE;
    s_fall.on = s_fly.on = s_dot.on = false;
    s_next = s_time + 5;
}

void tinta_enter(void)
{
    C_YEL = rgb565(227, 160, 47), C_SMEAR = rgb565(212, 128, 43), C_INK = 0, C_CREAM = rgb565(244, 235, 196);
    C_PINK = rgb565(232, 128, 138), C_DPINK = rgb565(168, 72, 88), C_RED = rgb565(255, 42, 30), C_LRED = rgb565(255, 176, 160);
    C_LINE = rgb565(217, 165, 68), C_DIM = rgb565(122, 90, 34), C_DIGIT = rgb565(185, 138, 53);
    fx_scratch_claim(SCRATCH_ID);
    s_time = 0;
    wake_up();
    s_last_act = ACT_NONE;
    s_last_min = -1;
    s_blink = 2;
    s_look_t = s_lookx = s_looky = 0;
    s_pet = s_poke = -99;
    s_peek = -20;
    s_touch_was = false;
    s_time_key = -1;  // another face may have used the scratch
}

void tinta_render(uint16_t *fb, uint32_t t_ms, uint32_t dt_ms)
{
    (void)t_ms;
    float dt = minf(dt_ms / 1000.0f, .1f), t = s_time += dt;  // from 0 on each visit: stays precise
    s_fb = fb;
    s_boil = (int)(t * 6) % 3;
    clip_off();
    bool night = g_now.valid && (g_now.h >= NIGHT_FROM || g_now.h < NIGHT_TO);
    if (night != s_night) {
        s_night = night;
        wake_up();
    }
    touch_poll(t);
    if (night) {
        memset(fb, 0, W * H * 2);
        if (t - s_peek > 60) s_peek = t;  // now and then, on its own
        float u = t - s_peek;
        draw_time(t, C_DIGIT);
        asleep(t, u < 3.5f ? sqrtf(maxf(0, fsin(u / 3.5f * PI))) : 0);
        return;
    }

    // Every five minutes, it is the cat who changes the digit
    if (g_now.valid) {
        if (s_last_min >= 0 && g_now.m != s_last_min && s_act == ACT_NONE && g_now.m % 5 == 0) act_start(ACT_DIGIT);
        s_last_min = g_now.m;
    }
    float q[NPOSE];
    memcpy(q, REST, sizeof q);
    if (t > s_look_t) {
        s_look_t = t + 1.2f + rnd01() * 3;
        bool front = rnd01() < .4f;
        s_lookx = front ? 0 : rnd01() * 1.7f - .85f;
        s_looky = front ? 0 : rnd01() * 1.1f - .6f;
    }
    q[LX] = s_lookx, q[LY] = s_looky;
    q[SQ] = 1 + fsin(t * 2.1f) * .008f;
    q[EARL] = fsin(t * .9f) > .985f ? .9f : 0;
    q[EARR] = fsin(t * .7f + 2) > .985f ? .9f : 0;
    if (s_act == ACT_NONE && t > s_next) {
        int a = fx_rand() % NACT;
        if (a == s_last_act) a = (a + 1) % NACT;
        if (a == ACT_DIGIT && !g_now.valid) a = ACT_FLY;
        act_start(a);
    }
    if (s_act != ACT_NONE) {
        float u = t - s_act_t;
        act_run(u, q);
        if (u > ACT_LEN[s_act]) {
            s_act = ACT_NONE;
            s_fly.on = s_dot.on = false;
            s_next = t + 25 + rnd01() * 30;
        }
    }
    float pt = t - s_pet;
    bool petted = s_act == ACT_NONE && pt < 2.6f;
    if (petted) {
        q[SMILE] = 1, q[LEAN] = fsin(pt * 5) * 9, q[SQ] = .96f, q[EARL] = q[EARR] = .4f;
    } else if (s_act == ACT_NONE && t - s_poke < 2.2f) {
        look_at(q, s_pokex, s_pokey);
        q[PUP] = 14, q[LEAN] = q[LX] * 10;
    }
    if (q[ARM] == 0) {  // the arm goes back the way it came, and starts from the shoulder
        if (P[ARM] < .05f) P[AX] = CX + 90, P[AY] = FLOOR - 60;
        q[AX] = P[AX], q[AY] = P[AY];
    }
    for (int i = 0; i < NPOSE; i++) P[i] = EASE[i] > 0 ? mixf(P[i], q[i], 1 - expf(-dt * EASE[i])) : q[i];
    if (t > s_blink + .16f) s_blink = t + 1.8f + rnd01() * 4;
    float lid = t > s_blink && P[CROSS] < .3f ? 1 : P[LID];

    // Ground: a flat smear, loose scribbles, and a line that grows with the seconds
    flat(fb, W * H, C_YEL);
    s_ox = s_oy = 0;
    const pt_t smear[] = {{92, FLOOR + 2}, {150, FLOOR - 9}, {270, FLOOR - 7}, {326, FLOOR + 6}, {300, FLOOR + 19}, {190, FLOOR + 24}, {112, FLOOR + 17}};
    blob(smear, 7, C_SMEAR, 900, 1);
    cat(t, s_act != ACT_NONE ? 17 : 9, lid);
    s_ox = s_oy = 0;
    INK(2.4f, C_INK, 910, 1.4f, {100, FLOOR + 3}, {180, FLOOR + 1}, {250, FLOOR + 4}, {322, FLOOR + 1});
    INK(1.8f, C_INK, 920, 1.6f, {132, FLOOR + 9}, {210, FLOOR + 7}, {290, FLOOR + 10});
    if (g_app.show_secs && g_now.valid && g_now.minute_ms > 1000) {
        pt_t x[8];
        for (int i = 0; i < 8; i++) x[i] = (pt_t){105 + g_now.minute_ms * (200 / 60000.0f) * i / 7, FLOOR + 34 + fsin(i * 2.1f) * 1.5f};
        ink(x, 8, 4, C_INK, 930, .8f);
    }
    if (s_fall.on) fall_step(dt);
    draw_time(t, C_INK);

    s_ox = s_oy = 0;
    if (s_fly.on) {
        float x = s_fly.x, y = s_fly.y, w = s_fly.sit ? .35f : fabsf(fsin(t * 50));
        if (s_fly.sit) disc(x, y, 5.6f, 5.6f, C_CREAM);
        for (int m = -1; m <= 1; m += 2)
            INK(1.8f, s_fly.sit ? C_CREAM : C_INK, 950 + m * 9, .5f, {x, y - 2}, {x + m * 8, y - 6 - w * 6}, {x + m * 10, y - 1 - w * 4});
        disc(x, y, 4.6f, 4.6f, C_INK);
    }
    if (s_dot.on) {
        disc(s_dot.x, s_dot.y, 7, 7, C_RED);
        disc(s_dot.x - 1, s_dot.y - 1, 3, 3, C_LRED);
    }
    if (petted)
        for (int i = 0; i < 3; i++) {
            float a = pt * .7f + i * .33f;
            a -= floor_f(a);
            if (pt * .7f <= i * .33f || a > .9f) continue;
            float x = CX + 92 + i * 13, y = 250 - a * 50, z = 6;
            for (int m = -1; m <= 1; m += 2)
                INK(3, C_INK, 970 + i * 9 + m, .4f, {x, y + z}, {x + m * z * 1.3f, y}, {x + m * z * .6f, y - z * .8f}, {x, y});
        }
}
