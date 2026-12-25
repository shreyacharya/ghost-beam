#pragma once
/* MAC address text to bytes. */
#include <stdbool.h>
#include <stdint.h>

/* Exactly "aa:bb:cc:dd:ee:ff" (hex in either case). False, with out untouched, for anything else. */
bool gb_parse_mac(const char *s, uint8_t out[6]);
