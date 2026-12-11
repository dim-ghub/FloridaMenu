/* Menu rows that act on the game (see features.c). */
#pragma once
#include <stdint.h>

/* Verifies the natives and hooks the script thread; rows stay inert on failure. */
void features_install(uintptr_t base);
