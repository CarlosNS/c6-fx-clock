// Wi-Fi for the UPDATE boot only (net.h): a station that joins one network, lists the networks around
// and keeps the saved one in NVS. No access point, no power saving, no reconnecting in the background:
// the boot lasts a few minutes and then the radio is gone with it.
#include "net.h"
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "net";

// ---------------------------------------------------------------- the saved network

bool net_saved(char *ssid, size_t ssid_size, char *pass, size_t pass_size)
{
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READONLY, &h) != ESP_OK) return false;
    size_t a = ssid_size, b = pass_size;
    bool ok = nvs_get_str(h, "sta_ssid", ssid, &a) == ESP_OK && nvs_get_str(h, "sta_pass", pass, &b) == ESP_OK && ssid[0];
    nvs_close(h);
    return ok;
}

void net_save(const char *ssid, const char *pass)
{
    nvs_handle_t h;
    if (nvs_open("clock", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_str(h, "sta_ssid", ssid);
    nvs_set_str(h, "sta_pass", pass);
    nvs_commit(h);
    nvs_close(h);
    strlcpy(g_app.sta_ssid, ssid, sizeof(g_app.sta_ssid));
    ESP_LOGI(TAG, "Network %s saved", ssid);
}

bool net_has_sta_config(char *ssid, size_t size)
{
    char pass[65];
    return net_saved(ssid, size, pass, sizeof(pass));
}

void net_load_saved_ssid(void)
{
    if (!net_has_sta_config(g_app.sta_ssid, sizeof(g_app.sta_ssid))) g_app.sta_ssid[0] = 0;
}

// ---------------------------------------------------------------- joining

static esp_netif_t *s_netif;
static volatile net_state_t s_state = NET_IDLE;
static volatile int s_bad_pass, s_not_found;  // refusals in a row, by kind
static char s_ssid[33];

// Mesh networks: a node can associate and never hand out an address. The watchdog notes that node and
// the next attempt goes to the strongest other node of the same network.
#define DHCP_TIMEOUT_US (10 * 1000000LL)  // an address normally comes in 1-4 s
static volatile int64_t s_assoc_since;  // 0 = not associated, or already has an address
static uint8_t s_bad_bssid[6];
static volatile bool s_avoid;
static esp_timer_handle_t s_wd;

// Joins s_ssid: any node, or after the watchdog, the strongest node that is not the one without DHCP
// (a scan for the network first; scan_done() picks the node)
static void join_again(void)
{
    if (s_avoid) {
        wifi_scan_config_t cfg = {.ssid = (uint8_t *)s_ssid, .scan_type = WIFI_SCAN_TYPE_ACTIVE};
        if (esp_wifi_scan_start(&cfg, false) == ESP_OK) return;
        s_avoid = false;
    }
    wifi_config_t sta;
    esp_wifi_get_config(WIFI_IF_STA, &sta);
    sta.sta.bssid_set = false;
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    esp_wifi_connect();
}

static void scan_done(void)
{
    if (!s_avoid) return;  // net_scan() reads its own results
    s_avoid = false;
    static wifi_ap_record_t recs[20];
    uint16_t n = 20;
    if (esp_wifi_scan_get_ap_records(&n, recs) != ESP_OK) n = 0;
    const wifi_ap_record_t *best = NULL;
    for (int i = 0; i < n; i++)
        if (memcmp(recs[i].bssid, s_bad_bssid, 6) != 0 && (!best || recs[i].rssi > best->rssi)) best = &recs[i];
    wifi_config_t sta;
    esp_wifi_get_config(WIFI_IF_STA, &sta);
    sta.sta.bssid_set = best != NULL;
    if (best) {
        ESP_LOGI(TAG, "Trying another node: " MACSTR " (%d dBm)", MAC2STR(best->bssid), best->rssi);
        memcpy(sta.sta.bssid, best->bssid, 6);
    }
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    if (s_state == NET_JOINING) esp_wifi_connect();
}

static void dhcp_watchdog(void *arg)
{
    int64_t since = s_assoc_since;
    if (!since || esp_timer_get_time() - since < DHCP_TIMEOUT_US) return;
    ESP_LOGW(TAG, "No address from the router after 10 s, trying another node");
    s_assoc_since = 0;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) memcpy(s_bad_bssid, ap.bssid, 6);
    s_avoid = true;
    esp_wifi_disconnect();  // the disconnect event joins again
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        scan_done();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        s_assoc_since = esp_timer_get_time();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        s_assoc_since = 0;
        g_app.sta_ip[0] = 0;
        if (s_state != NET_JOINING && s_state != NET_UP) return;  // left on purpose
        switch (d->reason) {
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_802_1X_AUTH_FAILED:
            s_bad_pass++;
            break;
        case WIFI_REASON_NO_AP_FOUND:
        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
            s_not_found++;
            break;
        default:
            break;
        }
        ESP_LOGI(TAG, "Disconnected (reason %d)", d->reason);
        // Two refusals of the password, or three searches without the network, are an answer
        if (s_bad_pass >= 2) s_state = NET_BAD_PASS;
        else if (s_not_found >= 3) s_state = NET_NOT_FOUND;
        else s_state = NET_JOINING, join_again();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        // Public DNS: some routers refuse DNS queries from their own clients
        esp_netif_dns_info_t dns = {.ip = {.type = ESP_IPADDR_TYPE_V4, .u_addr.ip4.addr = ESP_IP4TOADDR(1, 1, 1, 1)}};
        esp_netif_set_dns_info(s_netif, ESP_NETIF_DNS_MAIN, &dns);
        dns.ip.u_addr.ip4.addr = ESP_IP4TOADDR(8, 8, 8, 8);
        esp_netif_set_dns_info(s_netif, ESP_NETIF_DNS_BACKUP, &dns);
        s_assoc_since = 0;
        snprintf(g_app.sta_ip, sizeof(g_app.sta_ip), IPSTR, IP2STR(&e->ip_info.ip));
        s_state = NET_UP;
        ESP_LOGI(TAG, "Joined %s, address %s", s_ssid, g_app.sta_ip);
    }
}

void net_init(void)
{
    if (s_netif) return;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif = esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);  // the network is kept by net_save(), not by the driver
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);  // a few minutes on the charger or nearly: speed matters more
    const esp_timer_create_args_t wd = {.callback = dhcp_watchdog, .name = "dhcp_wd"};
    if (esp_timer_create(&wd, &s_wd) == ESP_OK) esp_timer_start_periodic(s_wd, 5 * 1000000);
}

void net_join(const char *ssid, const char *pass)
{
    net_leave();
    strlcpy(s_ssid, ssid, sizeof(s_ssid));
    strlcpy(g_app.sta_ssid, ssid, sizeof(g_app.sta_ssid));
    wifi_config_t sta = {0};
    strlcpy((char *)sta.sta.ssid, ssid, sizeof(sta.sta.ssid));
    strlcpy((char *)sta.sta.password, pass, sizeof(sta.sta.password));
    sta.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;   // mesh networks: the strongest node, not the first found
    sta.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    sta.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WEP : WIFI_AUTH_OPEN;
    sta.sta.pmf_cfg.capable = true;                // WPA3 networks too
    sta.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    s_bad_pass = s_not_found = 0;
    s_avoid = false;
    s_state = NET_JOINING;
    ESP_LOGI(TAG, "Joining %s", ssid);
    esp_wifi_connect();
}

net_state_t net_state(void) { return s_state; }

void net_leave(void)
{
    s_state = NET_IDLE;
    s_avoid = false;
    s_assoc_since = 0;
    g_app.sta_ip[0] = 0;
    if (s_netif) esp_wifi_disconnect();
}

// ---------------------------------------------------------------- the networks around

int net_scan(wifi_net_t *out, int max)
{
    if (!s_netif) return 0;
    net_leave();
    vTaskDelay(pdMS_TO_TICKS(100));  // let the disconnect finish: a scan cannot start while joining
    static wifi_ap_record_t recs[40];
    uint16_t n = 40;
    wifi_scan_config_t cfg = {.scan_type = WIFI_SCAN_TYPE_ACTIVE, .scan_time.active = {.min = 60, .max = 120}};
    if (esp_wifi_scan_start(&cfg, true) != ESP_OK || esp_wifi_scan_get_ap_records(&n, recs) != ESP_OK) return 0;
    int k = 0;
    for (int i = 0; i < n; i++) {  // the records come strongest first
        const char *name = (const char *)recs[i].ssid;
        if (!name[0]) continue;
        bool seen = false;
        for (int j = 0; j < k && !seen; j++) seen = strcmp(out[j].ssid, name) == 0;
        if (seen || k >= max) continue;
        strlcpy(out[k].ssid, name, sizeof(out[k].ssid));
        out[k].rssi = recs[i].rssi;
        out[k].secure = recs[i].authmode != WIFI_AUTH_OPEN && recs[i].authmode != WIFI_AUTH_OWE;
        k++;
    }
    ESP_LOGI(TAG, "Scan: %d networks (%u records)", k, n);
    return k;
}
