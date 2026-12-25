#pragma once
/* Settings kept across resets (NVS namespace "ghostbeam"). Call after NVS is initialised. */
#include <stdbool.h>

void gb_store_init(void);
bool gb_store_armed(void);
void gb_store_set_armed(bool v);
