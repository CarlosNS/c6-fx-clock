// The face picker's thumbnails (src/thumbs/), packed into web.pack by tools/web_pack.py and embedded in
// the firmware (web_assets.h).
#include "web_assets.h"
#include <string.h>

// web.pack: "MPK1", u32 count, {u8 name length, name, u32 offset, u32 size}..., data
extern const uint8_t web_pack_start[] asm("_binary_web_pack_start");
extern const uint8_t web_pack_end[] asm("_binary_web_pack_end");

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

const uint8_t *web_asset_find(const char *name, size_t len, size_t *size)
{
    const uint8_t *p = web_pack_start, *end = web_pack_end;
    if (end - p < 8 || memcmp(p, "MPK1", 4)) return NULL;
    uint32_t count = rd32(p + 4);
    p += 8;
    for (uint32_t i = 0; i < count && p < end; i++) {
        size_t n = *p++;
        if (p + n + 8 > end) return NULL;
        uint32_t off = rd32(p + n), sz = rd32(p + n + 4);
        if (n == len && !memcmp(p, name, n) && off + sz <= (size_t)(end - web_pack_start)) {
            *size = sz;
            return web_pack_start + off;
        }
        p += n + 8;
    }
    return NULL;
}
