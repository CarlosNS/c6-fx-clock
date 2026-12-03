#pragma once
#include <stdbool.h>
#include <stddef.h>

// Updates over the internet (docs/PLAN-bluetooth.md, 3.4). The phone (or the web page) sends
// "update apply <manifest url>": the URL is stored and the clock reboots into UPDATE mode, which
// joins the stored Wi-Fi, reads the manifest, downloads the image into the other OTA slot checking
// project, size and SHA-256, stores the outcome and reboots into the mode it came from.
//
// Manifest: {..., "boards":{"s3amoled":{"version":"3.0.0","url":"https://.../marea-ota.bin","size":N,"sha256":"<hex>"}}}
// Only https:// is accepted, except http:// to a private LAN address (the PC test server).

// The manifest the phone app reads too (tools/release.py publishes it)
#define UPDATE_MANIFEST_URL "https://carlosns.github.io/c6-fx-clock/manifest.json"

// "Actualizar por WiFi" in the watch's settings: reboots into UPDATE mode, which asks for a network if
// needed (upd_ui.c), says whether there is a new version and installs it only if the person agrees.
// url: another manifest (the tests' server on the PC), NULL for the published one. Does not return.
void update_request_here(const char *url);
// Compares two versions ("3.0.0-beta.15"): <0 if a is older, 0 the same, >0 newer
int update_version_cmp(const char *a, const char *b);
// Validates and stores the manifest URL; false (and *msg, Spanish) if it is not acceptable.
bool update_request(const char *url, const char **msg);
// UPDATE boot mode. Never returns.
void update_run(void);
// Other modes, at boot: an update cut short by a reset is recorded as "interrupted".
void update_boot_check(void);
// The last attempt as JSON: {"state":"updated","at":3,"from":"2.0.0","to":"2.1.0"}. "at" grows
// with every attempt, so the app can tell a new result from an old one. state is one of none,
// running, interrupted, updated, up_to_date, no_wifi, no_internet, bad_manifest, bad_image, timeout.
size_t update_result_json(char *buf, size_t size);
// Stores an outcome (also for the Bluetooth update, bleota.c); new_attempt bumps "at"
void update_record(const char *state, const char *from, const char *to, bool new_attempt);
