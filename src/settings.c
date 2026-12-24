#include "settings.h"
#include "board.h"
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "esp_log.h"
#include "fx.h"
#include "nvs.h"

static const char *TAG = "settings";

typedef struct {
    const char *key;  // NVS key (<= 15 chars), command name and JSON field
    volatile int *val;
    int min, max;
    bool persist;
    void (*changed)(void);  // optional side effect after a change
} setting_t;

static void on_fx(void) { g_app.auto_cycle = 0; }  // choosing a face stops the auto rotation
static void on_wake(void) { app_wake(); }          // show the new timeout straight away
// Animation speed per face: "spd" sets the face on screen, and showing a face brings its own back
// (settings_face_speed). Stored as one NVS blob; a watch without it starts every face at "spd".
static uint16_t s_fx_speed[FX_COUNT];
static void on_spd(void) { s_fx_speed[g_app.fx] = (uint16_t)g_app.speed; }

void settings_face_speed(int fx)
{
    if (fx >= 0 && fx < FX_COUNT && s_fx_speed[fx]) g_app.speed = s_fx_speed[fx];
}

static const setting_t SETTINGS[] = {
    {"fx", &g_app.fx, 0, FX_COUNT - 1, true, on_fx},
    {"auto", &g_app.auto_cycle, 0, 1, true, NULL},
    {"fxoff", &g_app.fx_off, 0, 0x7FFFFFFF, true, NULL},  // faces left out of the auto rotation (bitmask)
    {"fxoff2", &g_app.fx_off2, 0, 0x7FFFFFFF, true, NULL},  // the same for faces 31..61
    {"spd", &g_app.speed, 10, 300, true, on_spd},  // the face on screen (each face keeps its own)
    {"bri", &g_app.brightness, 5, 100, true, NULL},
    {"h24", &g_app.h24, 0, 1, true, NULL},
    {"secs", &g_app.show_secs, 0, 1, true, NULL},
    {"non", &g_app.night_on, 0, 1, true, NULL},
    {"nst", &g_app.night_start, 0, 23, true, NULL},
    {"nen", &g_app.night_end, 0, 23, true, NULL},
    {"nbr", &g_app.night_bri, 1, 100, true, NULL},
    {"aon", &g_app.always_on, 0, 1, true, NULL},
    {"wks", &g_app.wake_secs, 3, 600, true, on_wake},
    {"chue", &g_app.classic_hue, 0, 359, true, NULL},
    {"ohue", &g_app.onix_hue, 0, 359, true, NULL},
    {"dcol", &g_app.dune_col, 0, 5, true, NULL},    // "Dunas" face (fx_dunes.c)
    {"dani", &g_app.dune_anim, 0, 2, true, NULL},
    {"dbri", &g_app.dune_bri, 30, 100, true, NULL},
    {"ddot", &g_app.dune_dots, 0, 2, true, NULL},
    {"dtim", &g_app.dune_time, 0, 2, true, NULL},
    {"lfor", &g_app.lz_form, 0, 3, true, NULL},     // "Mariposa" face (fx_lorenz.c)
    {"lcol", &g_app.lz_col, 0, 4, true, NULL},
    {"ltim", &g_app.lz_time, 0, 2, true, NULL},
    {"lest", &g_app.lz_trail, 6, 40, true, NULL},
    {"lbri", &g_app.lz_bri, 30, 100, true, NULL},
    {"cest", &g_app.cr_style, 0, 2, true, NULL},    // "Corriente" face (fx_flow.c)
    {"ccol", &g_app.cr_col, 0, 4, true, NULL},
    {"ctim", &g_app.cr_time, 0, 2, true, NULL},
    {"cnum", &g_app.cr_num, 4, 30, true, NULL},
    {"ctur", &g_app.cr_turb, 5, 25, true, NULL},
    {"cbri", &g_app.cr_bri, 30, 100, true, NULL},
    {"gcol", &g_app.bal_col, 0, 3, true, NULL},     // "Globos" face (fx_balloons.c)
    {"gcan", &g_app.bal_num, 3, 25, true, NULL},
    {"gcie", &g_app.bal_sky, 0, 1, true, NULL},
    {"gson", &g_app.bal_sound, 0, 1, true, NULL},
    {"kart", &g_app.kl_art, 0, 4, true, NULL},      // "Caleidoscopio" face (fx_kaleido.c)
    {"khue", &g_app.kl_hue, 0, 359, true, NULL},
    {"ktub", &g_app.kl_tube, 2, 3, true, NULL},
    {"ksec", &g_app.kl_sect, 3, 12, true, NULL},
    {"kref", &g_app.kl_refl, 0, 1, true, NULL},
    {"kvis", &g_app.kl_view, 0, 1, true, NULL},
    {"kpie", &g_app.kl_piece, 0, 4, true, NULL},
    {"kcan", &g_app.kl_num, 0, 2, true, NULL},
    {"kgir", &g_app.kl_spin, 0, 3, true, NULL},
    {"ksen", &g_app.kl_dir, 0, 1, true, NULL},
    {"kgra", &g_app.kl_grav, 0, 1, true, NULL},
    {"kmin", &g_app.kl_min, 0, 1, true, NULL},
    {"khor", &g_app.kl_time, 0, 2, true, NULL},
    {"kest", &g_app.kl_tstyle, 0, 2, true, NULL},
    {"acol", &g_app.co_col, 0, 8, true, NULL},      // "Coloso" face (fx_coloso.c): colour of the sand
    {"ahue", &g_app.co_hue, 0, 359, true, NULL},
    {"raise", &g_app.raise_wake, 0, 1, true, NULL},  // raise the wrist to turn the screen on
    {"tap", &g_app.tap_wake, 0, 2, true, NULL},      // touch the dark screen: 0 nothing, 1 one tap, 2 double tap
    {"voice", &g_app.voice, 0, 1, true, NULL},
    {"setup", &g_app.setup, 0, 1, true, NULL},    // first-run guide seen (app_setup.c)
    {"tips", &g_app.tips, 0, 99, true, NULL},     // edge hints shown so far (they stop at 8)
    {"cust", &g_app.cust, 0, 9999, true, NULL},     // the custom face shown by "Mis esferas"      // voice commands through the phone (hold BOOT)
    {"lang", &g_app.lang, 0, 1, true, NULL},          // 0 Spanish, 1 English
    {"dnd", &g_app.dnd, 0, 1, true, NULL},            // do not disturb
    {"vol", &g_app.volume, 0, 100, true, NULL},       // speaker volume
    {"goal", &g_app.step_goal, 1000, 50000, true, NULL},  // daily steps goal
    {"steps", &g_app.steps_on, 0, 1, true, NULL},         // count steps (off: the accelerometer rests)
    {"ovl", &g_app.overlay, 0, 1, false, NULL},  // debug only
};
#define NSET (sizeof(SETTINGS) / sizeof(SETTINGS[0]))

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The factory values: whatever g_app holds before the saved settings are read (main.c's initializer)
static int s_default[NSET];

void settings_load(void)
{
    for (size_t i = 0; i < NSET; i++) s_default[i] = *SETTINGS[i].val;
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READONLY, &h) != ESP_OK) return;  // a new watch: the guide comes up
    bool any = false, setup = false;
    for (size_t i = 0; i < NSET; i++) {
        int32_t v;
        if (SETTINGS[i].persist && nvs_get_i32(h, SETTINGS[i].key, &v) == ESP_OK) {
            *SETTINGS[i].val = clampi(v, SETTINGS[i].min, SETTINGS[i].max);
            any = true;
            if (!strcmp(SETTINGS[i].key, "setup")) setup = true;
        }
    }
    // A watch already in use (settings saved by a version without the guide) does not get it
    if (any && !setup) g_app.setup = 1;
    size_t n = sizeof(s_fx_speed);
    if (nvs_get_blob(h, "fxspd", s_fx_speed, &n) != ESP_OK) n = 0;
    nvs_close(h);
    for (int i = n / sizeof(s_fx_speed[0]); i < FX_COUNT; i++) s_fx_speed[i] = (uint16_t)g_app.speed;  // new faces too
    for (int i = 0; i < FX_COUNT; i++) s_fx_speed[i] = (uint16_t)clampi(s_fx_speed[i], 10, 300);
    settings_face_speed(g_app.fx);
}

void settings_save(void)
{
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READWRITE, &h) != ESP_OK) return;
    for (size_t i = 0; i < NSET; i++)
        if (SETTINGS[i].persist) nvs_set_i32(h, SETTINGS[i].key, *SETTINGS[i].val);
    nvs_set_blob(h, "fxspd", s_fx_speed, sizeof(s_fx_speed));
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Saved");
}

void settings_reset(void)
{
    // Every saved setting back to its factory value but the language and the first-run guide (seen
    // already: it is in Settings → System); the faces' own speeds go too
    for (size_t i = 0; i < NSET; i++)
        if (SETTINGS[i].persist && strcmp(SETTINGS[i].key, "lang") != 0 && strcmp(SETTINGS[i].key, "setup") != 0)
            settings_set(SETTINGS[i].key, s_default[i]);
    memset(s_fx_speed, 0, sizeof(s_fx_speed));
    settings_save();
    g_app.dirty = false;
    ESP_LOGI(TAG, "Settings reset");
}

bool settings_set(const char *key, int value)
{
    for (size_t i = 0; i < NSET; i++) {
        const setting_t *s = &SETTINGS[i];
        if (strcmp(key, s->key) != 0) continue;
        *s->val = clampi(value, s->min, s->max);
        if (s->changed) s->changed();
        if (s->persist) g_app.dirty = true;
        return true;
    }
    return false;
}

size_t settings_json(char *buf, size_t size, size_t len)
{
    for (size_t i = 0; i < NSET && len < size; i++) {
        int n = snprintf(buf + len, size - len, "%s\"%s\":%d", len && buf[len - 1] != '{' ? "," : "", SETTINGS[i].key,
                         *SETTINGS[i].val);
        if (n > 0) len += n;
    }
    return len < size ? len : size - 1;
}
