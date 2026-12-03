// The face picker's thumbnails (src/thumbs/), packed into web.pack by tools/web_pack.py and embedded in
// the firmware (web_assets.c).
#pragma once
#include <stddef.h>
#include <stdint.h>

// Finds a file in the pack by name ("thumb/fx3.jpg", len bytes); NULL if it is not there
const uint8_t *web_asset_find(const char *name, size_t len, size_t *size);
