#pragma once
#include <stdint.h>

/* Verifies natives and hooks the script thread; rows stay inert on failure. */
void features_install(uintptr_t base);
