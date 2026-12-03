#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Wi-Fi, only in the UPDATE boot (update.c): the watch joins a network to fetch an update and that is
// all. In normal use everything comes from the phone over Bluetooth and the radio is never started.

// The saved network ("clock" namespace in NVS). It can be stored in any mode (the phone sends it with
// "wifi\n<ssid>\n<password>") without the radio running.
bool net_saved(char *ssid, size_t ssid_size, char *pass, size_t pass_size);
void net_save(const char *ssid, const char *pass);
// Whether a network is saved; copies its name
bool net_has_sta_config(char *ssid, size_t size);
// Puts the saved network's name in g_app.sta_ssid (for the status)
void net_load_saved_ssid(void);

// Starts the stack and the radio (station only, not joined to anything yet)
void net_init(void);

// Joins a network (forgets any earlier attempt). Mesh networks: a node that never hands out an address
// is left for the strongest other node of the same network.
void net_join(const char *ssid, const char *pass);
typedef enum {
    NET_IDLE,       // not trying
    NET_JOINING,    // looking for it, associating or waiting for an address
    NET_UP,         // joined, with an address (g_app.sta_ip)
    NET_BAD_PASS,   // the network refused the password
    NET_NOT_FOUND,  // no network of that name in range
} net_state_t;
net_state_t net_state(void);
// Stops trying and leaves the network
void net_leave(void);

// The networks around, one entry per name (the strongest node), strongest first, hidden ones left out.
// Blocks for the scan (about 2 s); leaves any network first.
typedef struct {
    char ssid[33];
    int8_t rssi;
    bool secure;  // needs a password
} wifi_net_t;
int net_scan(wifi_net_t *out, int max);
