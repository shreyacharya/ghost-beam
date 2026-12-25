#include "gb/gb_mac.h"

#include <string.h>

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool gb_parse_mac(const char *s, uint8_t out[6])
{
    if (s == NULL || strlen(s) != 17) return false;
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) {
        const int hi = hexval(s[3 * i]);
        const int lo = hexval(s[3 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        if (i < 5 && s[3 * i + 2] != ':') return false;
        mac[i] = (uint8_t)(hi * 16 + lo);
    }
    memcpy(out, mac, sizeof mac);
    return true;
}
