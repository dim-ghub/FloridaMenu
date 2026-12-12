#pragma once
#include <stddef.h>
#include <stdint.h>

/* Diagnostic Scaleform heap scanner; disabled unless FLORIDA_SCAN=1. */
void scan_start(uintptr_t base, size_t size);
