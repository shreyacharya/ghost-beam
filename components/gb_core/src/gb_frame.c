#include "gb/gb_frame.h"

#include <string.h>

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void gb_beacon_encode(const gb_beacon_t *b, uint8_t out[GB_BEACON_LEN])
{
    memcpy(out, GB_MAGIC, 4);
    put_le32(out + 4, b->seq);
    put_le32(out + 8, b->uptime_ms);
}

bool gb_beacon_decode(const uint8_t *buf, size_t len, gb_beacon_t *out)
{
    if (len < GB_BEACON_LEN || memcmp(buf, GB_MAGIC, 4) != 0) {
        return false;
    }
    out->seq = get_le32(buf + 4);
    out->uptime_ms = get_le32(buf + 8);
    return true;
}
