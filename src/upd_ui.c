// The screens of "Actualizar por WiFi" (upd_ui.h), in the Marea Solsticial style on the night sea. They
// run in the UPDATE boot, where there is no shell: each screen is its own small loop that reads the
// touch, draws when something changed and sends the frame.
#include "upd_ui.h"
#include <stdio.h>
#include <string.h>
#include "apps.h"
#include "bootmode.h"
#include "console.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "input.h"
#include "lcd.h"
#include "net.h"
#include "pmu_axp2101.h"
#include "ui.h"

#define IDLE_MS (2 * 60 * 1000)  // no touch for this long: back to normal use
#define JOIN_MS 45000            // a network that gives no address in this time did not work (a mesh node without DHCP costs 10 s)
#define MIN_BATTERY 30           // % needed to install without the cable

static uint32_t s_idle_from;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

// One turn of a screen's loop: reads the touch and gives up after IDLE_MS without one
static void turn(void)
{
    vTaskDelay(pdMS_TO_TICKS(16));
    uint32_t now = now_ms();
    input_poll(now);
    console_poll();  // "sershot" and "tap x y" work here too (the tests)
    if (now - s_idle_from > IDLE_MS) boot_mode_switch(boot_mode_return());
}

static bool next(ui_event_t *e)
{
    if (!input_next(e)) return false;
    if (e->type == EV_DOWN) s_idle_from = now_ms();
    return true;
}

static void begin(void)
{
    ui_begin(lcd_native_fb());
    ui_background(false);
}

static void end(void) { lcd_flush_native(); }

typedef struct {
    int x, y, w, h;
} box_t;

static bool inside(box_t b, int x, int y) { return x >= b.x - 4 && x < b.x + b.w + 4 && y >= b.y - 4 && y < b.y + b.h + 4; }

// The two buttons at the bottom of a screen (inside the rounded corners)
static const box_t BTN_L = {50, 394, 150, 54}, BTN_R = {210, 394, 150, 54};

static void title(const char *t, uint16_t color)
{
    ui_print_c(&ui_jersey, ui_fit(&ui_jersey, 3, 2, UI_W - 100, t), UI_W / 2, 40, t, color, true);
}

// ---------------------------------------------------------------- questions

int updui_ask(const char *ttl, const char *body, const char *no, const char *yes, int yes_kind, uint32_t timeout_ms)
{
    s_idle_from = now_ms();
    uint32_t t0 = now_ms();
    begin();
    ui_dialog(ttl, body, no, yes, yes_kind);
    end();
    for (;;) {
        turn();
        if (timeout_ms && now_ms() - t0 > timeout_ms) return 0;
        ui_event_t e;
        while (next(&e))
            if (e.type == EV_TAP) {
                int hit = ui_dialog_hit(e.x, e.y, no != NULL);
                if (hit) return hit;
            }
    }
}

bool updui_offer(const char *running, const char *version, size_t size)
{
    s_idle_from = now_ms();
    char body[200], mb[16];
    snprintf(mb, sizeof(mb), "%u%c%u MB", (unsigned)(size / 1048576), g_app.lang ? '.' : ',', (unsigned)(size % 1048576 * 10 / 1048576));
    int shown = -2;  // battery state drawn: -1 fine, else the low percentage
    for (uint32_t last = 0;; turn()) {
        if (now_ms() - last > 1000) {  // the battery, once a second: plugging the cable in unlocks it
            last = now_ms();
            pmu_battery_t b;
            int st = pmu_battery(&b) && b.present && !b.usb && b.percent >= 0 && b.percent < MIN_BATTERY ? b.percent : -1;
            if (st != shown) {
                shown = st;
                if (st < 0)
                    snprintf(body, sizeof(body), TR("%s (%s)\nTienes la %s.\nTarda de 1 a 3 minutos.", "%s (%s)\nYou have %s.\nIt takes 1 to 3 minutes."),
                             version, mb, running);
                else
                    snprintf(body, sizeof(body), TR("%s (%s)\nBatería al %d %%: enchufa el reloj para actualizar.", "%s (%s)\nBattery at %d %%: plug the watch in to update."),
                             version, mb, st);
                begin();
                ui_dialog(TR("Versión nueva", "New version"), body, TR("Ahora no", "Not now"), TR("Actualizar", "Update"),
                          st < 0 ? UI_BTN_MAIN : UI_BTN_SECONDARY);
                end();
            }
        }
        ui_event_t e;
        while (next(&e))
            if (e.type == EV_TAP) {
                int hit = ui_dialog_hit(e.x, e.y, true);
                if (hit == 1) return false;
                if (hit == 2 && shown < 0) return true;
            }
    }
}

// ---------------------------------------------------------------- the keyboard

enum { K_SHIFT = -1, K_BACK = -2, K_MODE = -3, K_ALT = -4 };
typedef struct {
    box_t b;
    int code;  // the character, or K_*
} key_t;

#define KX 20
#define KP 37   // key pitch
#define KW 34
#define KH 50
#define KY0 150
#define KYP 58

// Layers: lower case, upper case, numbers and the first symbols, the other symbols. Between the two
// symbol layers every printable ASCII character is there (Wi-Fi passwords are ASCII).
static const char *const LAYER[4][3] = {
    {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
    {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
    {"1234567890", "-/:;()$&@", ".,?!'\"+"},
    {"[]{}#%^*=_", "\\|~<>`", ".,?!'\"+"},
};

static int layout(int layer, key_t *k)
{
    int n = 0;
    for (int r = 0; r < 3; r++) {
        const char *s = LAYER[layer][r];
        int len = (int)strlen(s), x = r == 2 ? KX + 55 : KX + (10 - len) * KP / 2;
        for (int i = 0; i < len; i++) k[n++] = (key_t){{x + i * KP, KY0 + r * KYP, KW, KH}, s[i]};
    }
    int y2 = KY0 + 2 * KYP, y3 = KY0 + 3 * KYP;
    k[n++] = (key_t){{KX, y2, 52, KH}, layer < 2 ? K_SHIFT : K_ALT};
    k[n++] = (key_t){{KX + 55 + 7 * KP, y2, 390 - (KX + 55 + 7 * KP), KH}, K_BACK};
    k[n++] = (key_t){{KX, y3, 70, KH}, K_MODE};
    k[n++] = (key_t){{KX + 73, y3, 222, KH}, ' '};
    k[n++] = (key_t){{KX + 298, y3, KW, KH}, '.'};
    k[n++] = (key_t){{KX + 298 + KP, y3, KW, KH}, '-'};
    return n;
}

static int key_at(const key_t *k, int n, int x, int y)
{
    for (int i = 0; i < n; i++)  // the gaps between keys count for the nearest one
        if (x >= k[i].b.x - 2 && x < k[i].b.x + k[i].b.w + 2 && y >= k[i].b.y - 4 && y < k[i].b.y + k[i].b.h + 4) return i;
    return -1;
}

// Types into text (up to max-1 bytes). heading: what is asked ("Contraseña de Casa"); error: shown in
// coral instead until the first key; min: the shortest acceptable text (WPA needs 8). true: confirmed.
static bool keyboard(const char *heading, const char *error, char *text, size_t max, int min, const char *ok_label)
{
    int layer = 0, pressed = -1, btn = 0;  // btn: 1 left / 2 right pressed
    bool hide = false, dirty = true;
    const char *err = error;
    uint32_t held_since = 0, last_rep = 0;
    key_t keys[48];
    int n = layout(layer, keys);
    const box_t field = {24, 90, 290, 50}, eye = {322, 90, 64, 50};
    s_idle_from = now_ms();
    for (;; turn()) {
        // Holding ⌫ deletes one character after another
        if (pressed >= 0 && keys[pressed].code == K_BACK && now_ms() - held_since > 500 && now_ms() - last_rep > 90) {
            last_rep = now_ms();
            size_t len = strlen(text);
            if (len) text[len - 1] = 0, dirty = true;
        }
        ui_event_t e;
        while (next(&e)) {
            if (e.type == EV_DOWN) {
                pressed = key_at(keys, n, e.x, e.y);
                btn = inside(BTN_L, e.x, e.y) ? 1 : inside(BTN_R, e.x, e.y) ? 2 : 0;
                held_since = last_rep = now_ms();
                if (pressed >= 0 && keys[pressed].code == K_BACK) {  // at once, the repeat follows
                    size_t len = strlen(text);
                    if (len) text[len - 1] = 0;
                }
                dirty = true;
            } else if (e.type == EV_MOVE && pressed >= 0 && key_at(keys, n, e.x, e.y) != pressed) {
                pressed = -1;  // slid off the key: nothing
                dirty = true;
            } else if (e.type == EV_UP) {
                if (pressed >= 0) {
                    int c = keys[pressed].code;
                    size_t len = strlen(text);
                    if (c == K_SHIFT) layer = layer ? 0 : 1;
                    else if (c == K_ALT) layer = layer == 2 ? 3 : 2;
                    else if (c == K_MODE) layer = layer < 2 ? 2 : 0;
                    else if (c > 0 && len + 1 < max) text[len] = (char)c, text[len + 1] = 0, err = NULL;
                    n = layout(layer, keys);
                } else if (btn == 1 && inside(BTN_L, e.x, e.y)) {
                    return false;
                } else if (btn == 2 && inside(BTN_R, e.x, e.y) && (int)strlen(text) >= min) {
                    return true;
                } else if (inside(eye, e.x, e.y) && inside(eye, e.x0, e.y0)) {
                    hide = !hide;
                }
                pressed = -1;
                btn = 0;
                dirty = true;
            }
        }
        if (!dirty) continue;
        dirty = false;
        begin();
        ui_shade(0, 0, UI_W, UI_H, 1);
        title(err ? err : heading, err ? MS_CORAL : MS_ORO);
        // What is typed: the end of it when it is longer than the field, with a cursor
        ui_panel(field.x, field.y, field.w, field.h, MS_NOCHE, MS_LINEA, 3, false);
        char shown[80];
        size_t len = strlen(text);
        if (hide) {
            size_t k = len < sizeof(shown) - 2 ? len : sizeof(shown) - 2;
            memset(shown, '*', k);
            shown[k] = 0;
        } else {
            strlcpy(shown, text, sizeof(shown));
        }
        strlcat(shown, "_", sizeof(shown));
        const char *from = shown;
        while (*from && ui_print_w(&ui_vt, 2, from) > field.w - 24) from++;
        ui_print(&ui_vt, 2, field.x + 12, field.y + 8, from, MS_CREMA);
        ui_button(eye.x, eye.y, eye.w, eye.h, hide ? TR("ver", "show") : TR("ocultar", "hide"), UI_BTN_SECONDARY, false);
        for (int i = 0; i < n; i++) {
            const key_t *k = &keys[i];
            bool special = k->code < 0, on = i == pressed || (k->code == K_SHIFT && layer == 1);
            ui_rect(k->b.x, k->b.y, k->b.w, k->b.h, on ? MS_ORO : special ? MS_PANEL : MS_PANEL2);
            ui_frame(k->b.x, k->b.y, k->b.w, k->b.h, 2, on ? MS_ORO2 : MS_LINEA);
            char lab[8];
            const char *l = lab;
            switch (k->code) {
            case K_SHIFT: l = layer == 1 ? "abc" : "ABC"; break;  // what it gives (gold while capitals are on)
            case K_ALT: l = layer == 2 ? "#+=" : "123"; break;
            case K_BACK: l = "<-"; break;
            case K_MODE: l = layer < 2 ? "123" : "abc"; break;
            case ' ': l = TR("espacio", "space"); break;
            default: lab[0] = (char)k->code, lab[1] = 0; break;
            }
            const ui_font_t *f = &ui_vt;
            int sc = ui_fit(f, 2, 1, k->b.w - 6, l);
            ui_print_c(f, sc, k->b.x + k->b.w / 2, k->b.y + (k->b.h - ui_line_h(f, sc)) / 2, l, on ? MS_NOCHE : MS_CREMA, false);
        }
        bool can = (int)len >= min;
        ui_button(BTN_L.x, BTN_L.y, BTN_L.w, BTN_L.h, TR("Volver", "Back"), UI_BTN_SECONDARY, btn == 1);
        ui_button(BTN_R.x, BTN_R.y, BTN_R.w, BTN_R.h, ok_label, can ? UI_BTN_MAIN : UI_BTN_SECONDARY, btn == 2 && can);
        end();
    }
}

// ---------------------------------------------------------------- the networks around

#define LIST_Y 96
#define LIST_H 290
#define ROW_H 62
#define MAX_NETS 24

static void signal_bars(int x, int y, int rssi)
{
    int lit = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
    for (int i = 0; i < 4; i++) ui_rect(x + i * 7, y + 18 - (6 + i * 4), 5, 6 + i * 4, i < lit ? MS_CREMA : MS_LINEA);
}

static void padlock(int x, int y)
{
    ui_frame(x + 2, y, 10, 9, 2, MS_GRIS);
    ui_rect(x, y + 7, 14, 11, MS_GRIS);
    ui_rect(x + 6, y + 10, 2, 4, MS_PANEL);
}

// The list; returns the index picked, MAX_NETS for "another network", -1 to give up. note: a line
// over the list (why we are here), in coral.
static int pick_network(wifi_net_t *nets, int *count, const char *note)
{
    ui_scroll_t sc = {0};
    int pressed = -1, btn = 0;
    bool dirty = true;
    s_idle_from = now_ms();
    for (;; turn()) {
        int rows = *count + 1;
        sc.view_h = LIST_H;
        sc.content_h = rows * ROW_H;
        ui_event_t e;
        while (next(&e)) {
            if (ui_scroll_event(&sc, &e)) dirty = true;
            int row = e.y >= LIST_Y && e.y < LIST_Y + LIST_H ? (e.y - LIST_Y + sc.offset) / ROW_H : -1;
            if (row >= rows) row = -1;
            if (e.type == EV_DOWN) {
                pressed = row;
                btn = inside(BTN_L, e.x, e.y) ? 1 : inside(BTN_R, e.x, e.y) ? 2 : 0;
                dirty = true;
            } else if (e.type == EV_MOVE && sc.moved > 12 && pressed >= 0) {
                pressed = -1;
                dirty = true;
            } else if (e.type == EV_UP) {
                int was = pressed, b = btn;
                pressed = -1;
                btn = 0;
                dirty = true;
                if (was >= 0 && was == row && sc.moved <= 12) return was < *count ? was : MAX_NETS;
                if (b == 1 && inside(BTN_L, e.x, e.y)) return -1;
                if (b == 2 && inside(BTN_R, e.x, e.y)) {  // look again
                    begin();
                    title(TR("Buscando redes…", "Looking for networks…"), MS_ORO);
                    end();
                    *count = net_scan(nets, MAX_NETS);
                    sc.offset = 0;
                    note = NULL;
                }
            }
        }
        if (!dirty) continue;
        dirty = false;
        begin();
        for (int i = 0; i < rows; i++) {
            int y = LIST_Y + i * ROW_H - sc.offset;
            if (y + ROW_H < LIST_Y || y > LIST_Y + LIST_H) continue;
            ui_panel(36, y, 338, ROW_H - 10, i == pressed ? MS_PANEL2 : MS_PANEL, MS_LINEA, 3, false);
            char name[48];
            if (i < *count) {
                // Long names drop to the smaller size before being cut
                int fs = ui_fit(&ui_vt, 2, 1, 236, nets[i].ssid);
                ui_ellipsize(&ui_vt, fs, 236, nets[i].ssid, name, sizeof(name));
                ui_print(&ui_vt, fs, 52, y + (fs == 2 ? 8 : 15), name, MS_CREMA);
                if (nets[i].secure) padlock(300, y + 16);
                signal_bars(326, y + 15, nets[i].rssi);
            } else {
                ui_print(&ui_vt, 2, 52, y + 8, TR("Otra red…", "Another network…"), MS_ORO2);
            }
        }
        // The bands above and below the list hide the rows that scroll under them
        ui_background_band(false, 0, LIST_Y - 4);
        ui_background_band(false, LIST_Y + LIST_H + 4, UI_H);
        if (note) {
            title(TR("Elige una red", "Pick a network"), MS_ORO);
            int s = ui_fit(&ui_vt, 1, 1, UI_W - 80, note);
            ui_print_c(&ui_vt, s, UI_W / 2, 74, note, MS_CORAL, false);
        } else {
            title(*count ? TR("Elige una red", "Pick a network") : TR("No encuentro redes", "No networks found"), MS_ORO);
        }
        ui_button(BTN_L.x, BTN_L.y, BTN_L.w, BTN_L.h, TR("Salir", "Exit"), UI_BTN_SECONDARY, btn == 1);
        ui_button(BTN_R.x, BTN_R.y, BTN_R.w, BTN_R.h, TR("Buscar", "Search"), UI_BTN_SECONDARY, btn == 2);
        end();
    }
}

// ---------------------------------------------------------------- joining

typedef enum { J_UP, J_OTHER, J_QUIT, J_BAD_PASS, J_FAILED } join_t;

static join_t joining(const char *ssid, const char *pass)
{
    net_join(ssid, pass);
    uint32_t t0 = now_ms(), drawn = 0;
    int btn = 0;
    s_idle_from = now_ms();
    for (;; turn()) {
        net_state_t st = net_state();
        if (st == NET_UP) return J_UP;
        if (st == NET_BAD_PASS) return J_BAD_PASS;
        if (st == NET_NOT_FOUND || now_ms() - t0 > JOIN_MS) {
            net_leave();
            return J_FAILED;
        }
        ui_event_t e;
        bool redraw = now_ms() - drawn > 300;
        while (next(&e)) {
            if (e.type == EV_DOWN) btn = inside(BTN_L, e.x, e.y) ? 1 : inside(BTN_R, e.x, e.y) ? 2 : 0, redraw = true;
            if (e.type == EV_UP) {
                if (btn == 1 && inside(BTN_L, e.x, e.y)) return net_leave(), J_OTHER;
                if (btn == 2 && inside(BTN_R, e.x, e.y)) return net_leave(), J_QUIT;
                btn = 0;
                redraw = true;
            }
        }
        if (!redraw) continue;
        drawn = now_ms();
        begin();
        ui_veil(90, UI_H, 2);
        title(TR("Conectando", "Connecting"), MS_ORO);
        ui_panel(48, 170, UI_W - 96, 120, MS_PANEL, MS_LINEA, 3, true);
        char name[48];
        ui_ellipsize(&ui_vt, 2, UI_W - 140, ssid, name, sizeof(name));
        ui_print_c(&ui_vt, 2, UI_W / 2, 196, name, MS_CREMA, false);
        int dots = (int)((now_ms() - t0) / 300 % 4);
        for (int i = 0; i < 3; i++) ui_rect(UI_W / 2 - 26 + i * 20, 250, 12, 12, i < dots ? MS_ORO : MS_LINEA);
        ui_button(BTN_L.x, BTN_L.y, BTN_L.w, BTN_L.h, TR("Otra red", "Other"), UI_BTN_SECONDARY, btn == 1);
        ui_button(BTN_R.x, BTN_R.y, BTN_R.w, BTN_R.h, TR("Salir", "Exit"), UI_BTN_SECONDARY, btn == 2);
        end();
    }
}

bool updui_connect(void)
{
    static wifi_net_t nets[MAX_NETS];
    char ssid[33] = "", pass[65] = "", saved_ssid[33] = "", saved_pass[65] = "";
    bool saved = net_saved(saved_ssid, sizeof(saved_ssid), saved_pass, sizeof(saved_pass));
    int count = -1;
    char note[96] = "";
    bool secure = true;
    enum { S_JOIN, S_LIST, S_NAME, S_PASS } step = saved ? S_JOIN : S_LIST;
    const char *pass_err = NULL;
    if (saved) strlcpy(ssid, saved_ssid, sizeof(ssid)), strlcpy(pass, saved_pass, sizeof(pass));
    for (;;) {
        switch (step) {
        case S_JOIN:
            switch (joining(ssid, pass)) {
            case J_UP:
                if (strcmp(ssid, saved_ssid) || strcmp(pass, saved_pass)) net_save(ssid, pass);
                return true;
            case J_QUIT: return false;
            case J_OTHER: note[0] = 0, step = S_LIST; break;
            case J_BAD_PASS:
                pass_err = TR("Contraseña incorrecta", "Wrong password");
                pass[0] = 0;
                step = S_PASS;
                break;
            case J_FAILED:
                snprintf(note, sizeof(note), TR("No se pudo conectar a %s", "Could not join %s"), ssid);
                step = S_LIST;
                break;
            }
            break;
        case S_LIST: {
            if (count < 0) {
                begin();
                title(TR("Buscando redes…", "Looking for networks…"), MS_ORO);
                end();
                count = net_scan(nets, MAX_NETS);
            }
            int i = pick_network(nets, &count, note[0] ? note : NULL);
            note[0] = 0;
            if (i < 0) return false;
            pass[0] = 0;
            pass_err = NULL;
            if (i == MAX_NETS) {
                ssid[0] = 0;
                step = S_NAME;
            } else {
                strlcpy(ssid, nets[i].ssid, sizeof(ssid));
                secure = nets[i].secure;
                // The saved network's password is known already
                if (!secure) step = S_JOIN;
                else if (saved && strcmp(ssid, saved_ssid) == 0) strlcpy(pass, saved_pass, sizeof(pass)), step = S_JOIN;
                else step = S_PASS;
            }
            break;
        }
        case S_NAME:
            secure = false;  // a hidden network may be open: an empty password is allowed then
            step = keyboard(TR("Nombre de la red", "Network name"), NULL, ssid, sizeof(ssid), 1, TR("Seguir", "Next")) ? S_PASS : S_LIST;
            break;
        case S_PASS: {
            char head[64], name[40];
            ui_ellipsize(&ui_jersey, 3, 160, ssid, name, sizeof(name));
            snprintf(head, sizeof(head), TR("Clave de %s", "Password for %s"), name);
            step = keyboard(head, pass_err, pass, sizeof(pass), secure ? 8 : 0, TR("Conectar", "Join")) ? S_JOIN : S_LIST;
            pass_err = NULL;
            break;
        }
        }
    }
}
