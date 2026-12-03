// touch.h for the FT3168 on the Waveshare ESP32-S3-Touch-AMOLED-2.06 (I2C 0x38, FT5x06 register set).
// Polled from the main loop: one 5-byte read per frame. board_init() has already taken it out of reset.
// Now and then it does not acknowledge a read (it drops into a low-power scan mode when idle); a failed
// read keeps the last state, so a swipe is not cut in two, and failures are reported once a minute.
#include "touch.h"
#include <stdio.h>
#include <stdint.h>
#include "board.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "i2c_bus.h"

#define TP_ADDR 0x38
#define REG_STATUS 0x02    // number of touch points (low nibble), then point 1: XH, XL, YH, YL
#define REG_CHIP_ID 0xA3
#define REG_FW_VER 0xA6
#define REG_POWER 0xA5     // power mode: 0x03 hibernate (only a reset wakes it)

static const char *TAG = "touch";
static bool s_ok;
static bool s_down;
static int s_x, s_y, s_fails;
static int64_t s_fails_since;
static bool s_hib;
static int64_t s_ready_us;  // after a wake-up reset: the controller is still booting until then

void touch_sleep(bool sleep)
{
    if (!s_ok || sleep == s_hib) return;
    if (sleep) {
        if (i2c_reg_write(TP_ADDR, REG_POWER, 0x03)) {
            s_hib = true;
            s_down = false;
        }
        return;
    }
    gpio_set_level(BOARD_TOUCH_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(BOARD_TOUCH_RST, 1);
    s_hib = false;
    s_ready_us = esp_timer_get_time() + 300000;
}

bool touch_init(void)
{
    uint8_t id = 0, fw = 0;
    s_ok = i2c_reg_read(TP_ADDR, REG_CHIP_ID, &id, 1);
    if (!s_ok) {
        ESP_LOGW(TAG, "FT3168 not answering");
        return false;
    }
    i2c_reg_read(TP_ADDR, REG_FW_VER, &fw, 1);
    ESP_LOGI(TAG, "FT3168 ready (chip id 0x%02X, firmware 0x%02X)", id, fw);
    return true;
}

void touch_diag(void)
{
    uint8_t id = 0;
    bool ans = i2c_reg_read(TP_ADDR, REG_CHIP_ID, &id, 1);
    printf("touchdiag hibernating=%d answers=%d id=0x%02X\n", s_hib, ans, id);
}

bool touch_read(int *x, int *y)
{
    uint8_t r[5];
    if (!s_ok) return false;
    if (s_hib || esp_timer_get_time() < s_ready_us) {  // asleep, or still booting after the reset
        *x = s_x;
        *y = s_y;
        return false;
    }
    if (!i2c_reg_read(TP_ADDR, REG_STATUS, r, sizeof(r))) {
        int64_t now = esp_timer_get_time();
        if (!s_fails++) s_fails_since = now;
        if (now - s_fails_since > 60000000) {
            ESP_LOGW(TAG, "%d failed reads in the last minute", s_fails);
            s_fails = 0;
        }
        *x = s_x;
        *y = s_y;
        return s_down;  // keep the last state
    }
    int points = r[0] & 0x0F;
    int px = ((r[1] & 0x0F) << 8) | r[2], py = ((r[3] & 0x0F) << 8) | r[4];
    s_down = points >= 1 && points <= 5 && px < BOARD_PANEL_W && py < BOARD_PANEL_H;
    if (s_down) {
        s_x = px;
        s_y = py;
    }
    *x = s_x;
    *y = s_y;
    return s_down;
}
