#pragma once
#include <stdbool.h>
#include <stdint.h>

// Bluetooth transport (docs/PLAN-bluetooth.md, 3.1-3.2): a NimBLE peripheral with the clock service
//   CMD (write)   one text command, same syntax as the web page (control.h)
//   EVT (notify)  JSON messages split in frames: 1 header byte (bit7 last, bit6 first, bits0-5 id)
// plus Device Information with the firmware version (public). Commands and messages need a link
// paired with the 6-digit passkey shown on the screen (LE Secure Connections, bonded). Requests answered here: "get info",
// "get status", "get faces", "sync done", "shot" (screenshot); everything else goes to app_command().
void ble_start(void);
bool ble_connected(void);
// Sends a JSON message to the connected phone; false without a link
bool ble_send_json(const char *json);
// Asks the connected device for the fastest connection interval (firmware transfer, bleota.c)
void ble_fast_link(void);
// Connection interval that follows the screen: slow with it off (battery), quick with it on
void ble_link_pace(bool screen_on);
// Forgets every paired phone (the next connection must pair again with the on-screen code)
void ble_forget_all(void);
// "Reconnect" from the quick settings: advertise at the fast rate for 30 s, so the phone (waiting
// for the watch in the background) finds it within a second or two. false if already connected.
bool ble_advertise_fast(void);
// That fast spell is running
bool ble_calling(void);
// Prints the link's real parameters (console "blediag"): interval, latency, timeout
void ble_diag(void);
// Messages from the phone (commands) and to it since the last call, which starts the count again
void ble_activity(uint32_t *rx, uint32_t *tx);
// Advertised name ("Marea XXXX"); empty until the stack is up
const char *ble_name(void);
