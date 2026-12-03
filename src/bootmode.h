#pragma once

// Boot modes. The normal one runs Bluetooth only (no Wi-Fi since 2026-12); the special boots are UPDATE
// and USB. BLE and WIFI are kept as names because older apps and stored NVS values use them: both mean
// "normal".
typedef enum {
    BOOT_BLE,     // normal
    BOOT_WIFI,    // normal (same as BLE)
    BOOT_UPDATE,  // one-shot: Wi-Fi client (the only Wi-Fi left), fetch and apply an update, then back
    BOOT_USB,     // one-shot: the microSD card as a USB drive (usbdisk.c) until BOOT
} boot_mode_t;

#define BOOT_DEFAULT BOOT_BLE

// Reads the mode stored in NVS. When it is UPDATE or USB, the stored mode is reset to the return mode
// *before* anything else runs, so a crash during the update can never trap the clock in it.
boot_mode_t boot_mode_init(void);
boot_mode_t boot_mode(void);
const char *boot_mode_name(boot_mode_t m);
boot_mode_t boot_mode_from_name(const char *name);  // -1 if unknown
// Mode the clock goes back to after an UPDATE or USB boot
boot_mode_t boot_mode_return(void);
// Stores the mode and restarts (does not return). Entering UPDATE or USB remembers the current mode.
void boot_mode_switch(boot_mode_t m);
