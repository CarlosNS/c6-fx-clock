#pragma once
#include <stddef.h>
#include <stdint.h>

// Transport-independent control layer. The web page (WebSocket) and, later, a Bluetooth link
// both just pass text commands in and read the status JSON back.
//
// Commands (one per message):
//   <setting> <int>          any key from settings.c, e.g. "bri 80", "fx 3", "chue 200", "fxoff 5" (faces 0 and 2 skipped by the auto rotation; "fxoff2" for faces 31..61)
//   night <on> <from> <to> <bri>
//   time <epoch_s> <ms>      set the clock from the phone
//   loc <lat> <lon> <name>   weather location
//   wx <t10> <code> <hum> <wind> <hi10> <lo10> <is_day>   weather pushed by the phone
//   wifi\n<ssid>\n<password> save the network the watch updates through
//   drag <x> <y> <dx> <dy> / up                          touch pad
//   dbgtime <h> <m>          preview another time of day (-1 = real time)
//   mode ble|wifi|update     reboot into that mode (bootmode.h)
//   unpair                   forget every paired phone
//   update here [<manifest>] "Actualizar por WiFi": reboot into UPDATE mode, which asks before installing
void app_command(const char *cmd);

// Full status as a JSON object; returns its length
size_t app_status_json(char *buf, size_t size);

// Face catalogue as JSON, {"groups":[...],"faces":[{label,o,g,hint,desc,opts}...]} (index =
// face id; retired faces come with "x":1 and group -1), handed to `emit` in pieces so callers can stream it (HTTP) or collect it (Bluetooth)
void app_faces_json(void (*emit)(const char *piece, void *ctx), void *ctx);

// A finger on the face: position 0..999 over the face, movement in canvas pixels. Fed by the "drag"
// command (the pad in the apps) and by the touch screen.
void app_drag(int x, int y, int dx, int dy);
void app_drag_end(void);
// A tap at (x, y): the finger stays down a few frames so the face sees it (app_drag_tick lifts it)
void app_drag_tap(int x, int y);
void app_drag_tick(uint32_t now);
// Returns and clears the drag delta accumulated since the last call
void app_take_drag(int *dx, int *dy);

// Copies s into out as the body of a JSON string (quotes and backslashes escaped, control chars dropped)
void json_escape(char *out, size_t size, const char *s);
