#include "weather.h"
#include "esp_attr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "weather";
volatile weather_t g_wx;
weather_loc_t g_wx_loc = {"Sevilla", 37.3886f, -5.9823f};

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

void weather_init(void)
{
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READONLY, &h) == ESP_OK) {
        size_t n = sizeof(g_wx_loc);
        weather_loc_t loc;
        if (nvs_get_blob(h, "wloc", &loc, &n) == ESP_OK && n == sizeof(loc)) {
            loc.name[sizeof(loc.name) - 1] = 0;
            g_wx_loc = loc;
        }
        nvs_close(h);
    }
    ESP_LOGI(TAG, "Location %s", g_wx_loc.name);
}

void weather_set_location(float lat, float lon, const char *name)
{
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return;
    weather_loc_t loc = {.lat = lat, .lon = lon};
    strlcpy(loc.name, name, sizeof(loc.name));
    for (char *c = loc.name; *c; c++)  // goes into JSON and the ASCII screen font
        if (*c == '"' || *c == '\\' || (unsigned char)*c < 32 || (unsigned char)*c > 126) *c = ' ';
    g_wx_loc = loc;
    g_wx.valid = false;
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_blob(h, "wloc", &loc, sizeof(loc));
        nvs_commit(h);
        nvs_close(h);
    }
}

void weather_set_from_web(int temp10, int code, int hum, int wind, int hi10, int lo10, bool is_day)
{
    // Fetched from Open-Meteo by the phone (or the page) and pushed with "wx": the watch has no internet
    g_wx.temp10 = temp10;
    g_wx.code = code;
    g_wx.hum = hum;
    g_wx.wind = wind;
    g_wx.hi10 = hi10;
    g_wx.lo10 = lo10;
    g_wx.is_day = is_day;
    g_wx.from_web = true;
    g_wx.stamp = now_ms();
    g_wx.valid = true;
}

int weather_age_s(void)
{
    return g_wx.valid ? (int)((now_ms() - g_wx.stamp) / 1000) : -1;
}

const char *weather_desc(int c)
{
    if (c == 0) return "Despejado";
    if (c <= 2) return "Poco nuboso";
    if (c == 3) return "Nublado";
    if (c == 45 || c == 48) return "Niebla";
    if (c >= 51 && c <= 57) return "Llovizna";
    if (c >= 61 && c <= 67) return "Lluvia";
    if (c >= 71 && c <= 77) return "Nieve";
    if (c >= 80 && c <= 82) return "Chubascos";
    if (c == 85 || c == 86) return "Nevadas";
    if (c >= 95) return "Tormenta";
    return "--";
}
