#pragma once
/* Beacon frame that node-a sends to node-b over ESP-NOW. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GB_MAGIC "GBM1"
#define GB_BEACON_LEN 12

typedef struct {
    uint32_t seq;       /* increments by one per beacon */
    uint32_t uptime_ms; /* node-a uptime when sent */
} gb_beacon_t;

/* Layout: magic (4 bytes), seq (little-endian), uptime_ms (little-endian). */
void gb_beacon_encode(const gb_beacon_t *b, uint8_t out[GB_BEACON_LEN]);

/* False if len < GB_BEACON_LEN or the magic does not match. */
bool gb_beacon_decode(const uint8_t *buf, size_t len, gb_beacon_t *out);
