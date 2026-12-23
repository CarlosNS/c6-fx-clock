#include "console.h"
#include "crash.h"
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "app.h"
#include "board.h"
#include "batlog.h"
#include "esp_heap_caps.h"
#include "ble.h"
#include "pmu_axp2101.h"
#include "intro.h"
#include "lcd.h"
#include "driver/gpio.h"
#include "i2c_bus.h"
#include "voice.h"
#include "steps.h"
#include "touch.h"
#include "input.h"
#include "app_plug.h"
#include "alarm.h"
#include "control.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

static const char *TAG = "console";
static char s_line[160];
static size_t s_len;

void console_start(void)
{
    int fd = fileno(stdin);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}

// "battest": currents from the battery voltage. The AXP2101 converts it by itself once a second, so
// a reading taken 1.3 s or more after a change shows the current after it, and one taken while the
// chip sleeps shows the sleeping current (the chip only wakes for the reading).
//   "battest cal" (on USB): 12 x (charger off, charger on at 50 mA): the resistance
//   "battest" (on USB, then unplug): the charger stops, and then
//     phase 0: readings before unplugging (the battery resting) and after (chip held awake): the
//              step is the awake current
//     phase 1: 12 x (5 s held awake, 5 s light sleep)
//     phase 2: 12 x (light sleep as is, light sleep with a change) for each change named after
//              "battest" (up to two): "pins" pulls the free pins, "mic" powers the ES7210's analog
//              part and microphone amplifiers down, "spk" the ES8311's references, "imu" stops the
//              accelerometer, "sd" holds the microSD's lines (command and data up, clock down), and
//              "pan" turns ALDO2 (the panel's power enable) off
//   "battest show": phase, part, cycle, mV of every reading. The resistance from "cal" turns the
//   steps into currents; CLAUDE.md has the method and what it measured
#define BT_MAX 320
typedef struct {
    uint8_t ph, sub, cyc, pad;
    int16_t mv;
} bt_rec_t;
static bt_rec_t *s_bt;
static int s_bt_n = -1;

// Pins that float in light sleep (CONFIG_PM_SLP_DISABLE_GPIO) and go into chips: the panel's QSPI
// (CS pulled up, the rest down), the microSD clock, the I2S lines to the codecs
static const int8_t BT_PD[] = {11, 4, 5, 6, 7, 2, 16, 41, 45, 40, 42};
static void bt_pins(bool pulled)
{
    gpio_sleep_set_pull_mode(12, pulled ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
    for (size_t i = 0; i < sizeof(BT_PD); i++)
        gpio_sleep_set_pull_mode(BT_PD[i], pulled ? GPIO_PULLDOWN_ONLY : GPIO_FLOATING);
}

static char s_bt_act[2][6];
static int s_bt_nact;
static volatile bool s_bt_busy;

static void bt_act(const char *a, bool on)
{
    if (strcmp(a, "pins") == 0) bt_pins(on);
    else if (strcmp(a, "sd") == 0) {  // the microSD's command and data lines held up, its clock down
        gpio_sleep_set_pull_mode(BOARD_SD_CMD, on ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
        gpio_sleep_set_pull_mode(BOARD_SD_D0, on ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
        gpio_sleep_set_pull_mode(BOARD_SD_CLK, on ? GPIO_PULLDOWN_ONLY : GPIO_FLOATING);
    }
    else if (strcmp(a, "imu") == 0) i2c_reg_write(0x6B, 0x08, on ? 0x00 : 0x01);
    else if (strcmp(a, "pan") == 0) {  // ALDO2: the panel's power enable
        int v = pmu_reg(0x90);
        if (v >= 0) pmu_reg_write(0x90, on ? v & ~0x02 : v | 0x02);
    }
    else if (strcmp(a, "spk") == 0) i2c_reg_write(0x18, 0x0D, on ? 0xFC : 0xFA);
    else if (strcmp(a, "mic") == 0) {
        for (int r = 0x47; r <= 0x4A; r++) i2c_reg_write(0x40, r, on ? 0xFF : 0x00);
        i2c_reg_write(0x40, 0x40, on ? 0xC0 : 0x80);
    }
}

static void bt_add(int ph, int sub, int cyc)
{
    int v = pmu_vbat_raw();
    if (v > 0 && s_bt_n < BT_MAX) s_bt[s_bt_n++] = (bt_rec_t){(uint8_t)ph, (uint8_t)sub, (uint8_t)cyc, 0, (int16_t)v};
}

// One part of a cycle: change made at t0, then readings at 1.3, 2.3, 3.3 and 4.3 s
static void bt_part(int ph, int sub, int cyc)
{
    TickType_t t = xTaskGetTickCount();
    vTaskDelayUntil(&t, pdMS_TO_TICKS(1300));
    for (int i = 0; i < 4; i++) {
        bt_add(ph, sub, cyc);
        if (i < 3) vTaskDelayUntil(&t, pdMS_TO_TICKS(1000));
    }
    vTaskDelayUntil(&t, pdMS_TO_TICKS(200));
}

static void bt_print(void)
{
    if (!s_bt || s_bt_n < 0) {
        printf("battest: no result\n");
        return;
    }
    printf("battest n=%d acts=%s,%s\n", s_bt_n, s_bt_nact > 0 ? s_bt_act[0] : "", s_bt_nact > 1 ? s_bt_act[1] : "");
    for (int i = 0; i < s_bt_n; i++) printf("bt %d %d %d %d\n", s_bt[i].ph, s_bt[i].sub, s_bt[i].cyc, s_bt[i].mv);
    printf("battest end\n");
}

static void bt_task(void *arg)
{
    bool cal = (intptr_t)arg;
    int r18 = pmu_reg(0x18), r62 = pmu_reg(0x62);
    if (!s_bt) s_bt = heap_caps_calloc(BT_MAX, sizeof(bt_rec_t), MALLOC_CAP_SPIRAM);
    esp_pm_lock_handle_t lock = NULL;
    if (!s_bt || r18 < 0 || r62 < 0 || esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "battest", &lock) != ESP_OK) {
        printf("battest: cannot start\n");
        s_bt_busy = false;
        vTaskDelete(NULL);
    }
    s_bt_n = 0;
    pmu_battery_t b = {0};
    if (cal) {
        pmu_reg_write(0x62, 2);  // 50 mA
        for (int c = 0; c < 12; c++)
            for (int sub = 0; sub < 2; sub++) {
                pmu_reg_write(0x18, sub ? r18 | 0x02 : r18 & ~0x02);
                bt_part(9, sub, c);
            }
        pmu_reg_write(0x62, r62);
    } else {
        pmu_reg_write(0x18, r18 & ~0x02);  // charger stopped: the battery rests
        g_app.wake_until = (uint32_t)(esp_timer_get_time() / 1000);  // screen off
        printf("battest: charger stopped; unplug the cable\n");
        // Phase 0: a reading a second; the cable is looked at every 100 ms
        bt_rec_t ring[12];
        int k = 0;
        TickType_t t = xTaskGetTickCount();
        for (int i = 0;; i++) {
            if ((pmu_reg(0x00) >> 5 & 1) == 0) break;
            if (i % 10 == 0) {
                int v = pmu_vbat_raw();
                ring[k++ % 12] = (bt_rec_t){0, 0, 0, 0, (int16_t)v};
            }
            vTaskDelayUntil(&t, pdMS_TO_TICKS(100));
        }
        esp_pm_lock_acquire(lock);
        for (int i = (k > 12 ? k - 12 : 0); i < k; i++) s_bt[s_bt_n++] = ring[i % 12];
        t = xTaskGetTickCount();
        vTaskDelayUntil(&t, pdMS_TO_TICKS(1300));
        for (int i = 0; i < 15; i++) {
            bt_add(0, 1, i);
            vTaskDelayUntil(&t, pdMS_TO_TICKS(1000));
        }
        // Phase 1: awake / asleep (the main loop allows light sleep once it has seen the cable go)
        for (int c = 0; c < 6; c++)
            for (int sub = 0; sub < 2; sub++) {
                if (sub) esp_pm_lock_release(lock);
                else if (c) esp_pm_lock_acquire(lock);
                bt_part(1, sub, c);
            }
        // Phase 2 (and 3): as is / with the change, asleep
        for (int a = 0; a < s_bt_nact; a++) {
            for (int c = 0; c < 12; c++)
                for (int sub = 0; sub < 2; sub++) {
                    bt_act(s_bt_act[a], sub);
                    bt_part(2 + a, sub, c);
                }
            bt_act(s_bt_act[a], false);
        }
        // Back on the cable: the charger again
        while (pmu_battery(&b) && !b.usb) vTaskDelay(pdMS_TO_TICKS(500));
    }
    // Charger on whatever it was at the start: a run cut short by a reset leaves it off, and the
    // next one would read that and put it back (pmu_charger_init() also fixes it at boot)
    pmu_reg_write(0x18, r18 | 0x02);
    esp_pm_lock_delete(lock);
    s_bt_busy = false;
    if (pmu_battery(&b) && b.usb) bt_print();
    vTaskDelete(NULL);
}

static void run_line(char *line)
{
    // The "wifi" command takes the network on separate lines; on the console it is typed as
    // "wifi <ssid> <password>" (so no spaces in the network name)
    if (strncmp(line, "wifi ", 5) == 0) {
        char *pass = strchr(line + 5, ' ');
        if (pass) {
            *pass = '\n';
            line[4] = '\n';
        }
    }
    ESP_LOGI(TAG, "> %s", strncmp(line, "wifi\n", 5) == 0 ? "wifi ***" : line);
    if (strcmp(line, "status") == 0) {  // for the tests: the state as JSON, whatever link is in use
        char *buf = malloc(1536);
        if (buf) {
            app_status_json(buf, 1536);
            printf("status %s\n", buf);
            free(buf);
        }
        return;
    }
    // Power measurements: which locks keep the chip awake and how long it spent in each mode
    if (strcmp(line, "pm") == 0) {
        esp_pm_dump_locks(stdout);
        return;
    }
    if (strcmp(line, "blediag") == 0) {  // the Bluetooth link's real interval
        ble_diag();
        return;
    }
    if (strcmp(line, "touchdiag") == 0) {  // is the touch controller asleep (hibernating) or answering?
        touch_diag();
        return;
    }
    if (strcmp(line, "pmudiag") == 0) {  // the charger's settings
        pmu_diag();
        return;
    }
    if (strcmp(line, "awakediag") == 0) {  // why the screen is (or is not) awake
        extern void main_diag(void);
        main_diag();
        return;
    }
    if (strcmp(line, "battest show") == 0) {
        bt_print();
        return;
    }
    if (strncmp(line, "battest", 7) == 0 && (line[7] == 0 || line[7] == ' ') && !s_bt_busy) {
        bool cal = strcmp(line, "battest cal") == 0;
        s_bt_nact = cal ? 0 : sscanf(line, "battest %5s %5s", s_bt_act[0], s_bt_act[1]);
        if (s_bt_nact < 0) s_bt_nact = 0;
        s_bt_busy = true;
        if (xTaskCreatePinnedToCoreWithCaps(bt_task, "battest", 4096, (void *)(intptr_t)cal, 3, NULL, 0,
                                            MALLOC_CAP_SPIRAM) != pdPASS)
            s_bt_busy = false;
        return;
    }
    if (strcmp(line, "adcrate") == 0) {  // how often the AXP2101 updates its battery voltage reading
        int last = -1, changes = 0, n = 0;
        int64_t t0 = esp_timer_get_time(), first = 0, lastc = 0;
        while (esp_timer_get_time() - t0 < 2000000) {
            int v = pmu_vbat_raw();
            if (v <= 0) continue;
            n++;
            if (last >= 0 && v != last) {
                if (!changes) first = esp_timer_get_time();
                lastc = esp_timer_get_time();
                changes++;
            }
            last = v;
        }
        printf("adcrate reads=%d changes=%d mean_us=%lld\n", n, changes,
               changes > 1 ? (long long)((lastc - first) / (changes - 1)) : -1LL);
        return;
    }
    unsigned pr, pv, pa;
    if (sscanf(line, "i2cr %x %x %x", &pa, &pr, &pv) == 3) {  // read pv registers of the chip at pa from pr
        printf("i2cr %02X:", pa);
        for (unsigned i = 0; i < pv && i < 64; i++) {
            uint8_t v = 0;
            bool ok = i2c_reg_read((uint8_t)pa, (uint8_t)(pr + i), &v, 1);
            printf(ok ? " %02X=%02X" : " %02X=--", pr + i, v);
        }
        printf("\n");
        return;
    }
    if (sscanf(line, "pmureg %x %x", &pr, &pv) == 2) {  // write an AXP2101 register (measurements only)
        printf("pmureg %02X <- %02X %s\n", pr, pv, pmu_reg_write((int)pr, (int)pv) ? "ok" : "failed");
        return;
    }
    if (sscanf(line, "pmureg %x", &pr) == 1) {
        printf("pmureg %02X = %02X\n", pr, pmu_reg((int)pr));
        return;
    }
    if (strcmp(line, "batlog") == 0) {  // the battery log (batlog.c) without Wi-Fi
        size_t cap = 192 * 32 + 128 * 40 + 128;
        char *buf = heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);  // internal RAM is the scarce one
        if (!buf) return;
        batlog_csv(buf, cap);
        printf("%s\nbatlog end\n", buf);
        free(buf);
        return;
    }
    if (strncmp(line, "introshot ", 10) == 0) {  // one frame of the animation, held 3 s for /screenshot (the watchdog bites at 8)
        g_app.freeze_req = true;
        for (int i = 0; i < 100 && !g_app.frozen; i++) vTaskDelay(pdMS_TO_TICKS(5));
        intro_frame((uint32_t)atoi(line + 10));
        printf("introshot: drawn\n");
        vTaskDelay(pdMS_TO_TICKS(3000));
        g_app.freeze_req = false;
        return;
    }
    int tx, ty;
    if (sscanf(line, "tap %d %d", &tx, &ty) == 2) {  // a finger's tap, for the tests (input_tap)
        input_tap(tx, ty);
        return;
    }
    if (strcmp(line, "sershot") == 0) {  // screenshot over the console (no Wi-Fi, no Bluetooth): "sershot W H" then hex rows, RGB565 panel order
        int w, h;
        g_app.freeze_req = true;
        for (int i = 0; i < 100 && !g_app.frozen; i++) vTaskDelay(pdMS_TO_TICKS(5));
        const uint16_t *fb = lcd_last_frame(&w, &h);
        uint16_t *copy = fb ? heap_caps_malloc(w * h * 2, MALLOC_CAP_SPIRAM) : NULL;
        if (copy) memcpy(copy, fb, w * h * 2);
        g_app.freeze_req = false;
        if (!copy) return;
        printf("sershot %d %d\n", w, h);
        char *row = heap_caps_malloc(w * 4 + 2, MALLOC_CAP_SPIRAM);  // (internal RAM is the scarce one)
        for (int y = 0; row && y < h; y++) {
            for (int x = 0; x < w; x++) sprintf(row + x * 4, "%04x", copy[y * w + x]);
            printf("%s\n", row);
        }
        printf("sershot end\n");
        free(row);
        free(copy);
        return;
    }
    if (strcmp(line, "alarms") == 0) {  // the alarms as JSON, like "get alarms" over Bluetooth (tools/web_previews.py)
        char *buf = heap_caps_malloc(1100, MALLOC_CAP_SPIRAM);
        if (!buf) return;
        alarms_json(buf, 1100);
        printf("alarms %s\n", buf);
        free(buf);
        return;
    }
    if (strcmp(line, "intro") == 0) {  // see the power-on animation without cutting the power
        intro_request();
        esp_restart();
    }
    if (strcmp(line, "why") == 0) {  // why the watch last restarted (esp_reset_reason)
        static const char *const R[] = {"unknown", "power-on", "external", "software", "panic", "int-wdt", "task-wdt",
                                        "wdt", "deep-sleep", "brownout", "sdio", "usb", "jtag", "efuse", "pwr-glitch", "cpu-lockup"};
        int r = esp_reset_reason();
        printf("why: %s (%d)\n", r >= 0 && r < (int)(sizeof(R) / sizeof(R[0])) ? R[r] : "?", r);
        static char buf[300];
        crash_describe(buf, sizeof(buf));
        printf("%s\n", buf);  // the last crash (crash.c): its addresses go through addr2line with that build's ELF
        return;
    }
    if (strcmp(line, "crashtest") == 0) {  // crash on purpose, to check what crash.c keeps
        volatile int *p = NULL;
        *p = 1;
    }
    if (strcmp(line, "stacks") == 0) {  // how close each task came to the end of its stack
        crash_stacks();
        return;
    }
    if (strncmp(line, "voicetest ", 10) == 0) {  // as if BOOT were held this many ms (voice commands)
        voice_begin();
        vTaskDelay(pdMS_TO_TICKS(atoi(line + 10)));
        voice_end();
        return;
    }
    if (strncmp(line, "stepsset ", 9) == 0) {
        steps_debug_set(atoi(line + 9));
        return;
    }
    if (strcmp(line, "grav") == 0) {  // where gravity pulls along the screen (Lluvia), mg
        printf("grav: x %d y %d\n", g_app.grav_x, g_app.grav_y);
        return;
    }
    if (strncmp(line, "sdcat ", 6) == 0) {  // print a file of the microSD (calibration logs)
        if (!sd_print_file(line + 6)) printf("sdcat: cannot read %s\n", line + 6);
        printf("\nsdcat end\n");
        return;
    }
    if (strncmp(line, "metalbare ", 10) == 0) {  // Trueno y peluches without texts or time
        extern bool g_metal_bare;
        g_metal_bare = atoi(line + 10);
        return;
    }
    if (strcmp(line, "plugtest") == 0) {  // the USB cable notice, without unplugging
        plug_notice();
        return;
    }
    if (strncmp(line, "plugtest ", 9) == 0) {  // ...as if on a charger (1 charging, 2 full) or a computer (3 charging, 4 full)
        plug_test(atoi(line + 9));
        return;
    }
    if (strcmp(line, "mictest") == 0) {  // microphone levels for 3 s
        voice_mictest();
        return;
    }
    if (strcmp(line, "sdinfo") == 0) {
        void sd_info(void);
        sd_info();
        return;
    }
    if (strcmp(line, "byetest") == 0) {  // the PWR power-off scene, without powering off
        pwr_off_test();
        return;
    }
    if (strcmp(line, "batoff test") == 0) {  // the empty-battery screen, without powering off
        power_off_now(false);
        return;
    }
    app_command(line);
}

void console_poll(void)
{
    char buf[64];
    int n;
    while ((n = read(fileno(stdin), buf, sizeof(buf))) > 0) {
        for (int i = 0; i < n; i++) {
            char ch = buf[i];
            if (ch == '\r') continue;
            if (ch != '\n') {
                if (s_len < sizeof(s_line) - 1) s_line[s_len++] = ch;
                continue;
            }
            s_line[s_len] = 0;
            s_len = 0;
            if (s_line[0]) run_line(s_line);
        }
    }
}
