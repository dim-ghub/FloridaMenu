#pragma once
#include <stddef.h>
#include <stdint.h>

/* Starts the diagnostic memory scan thread (see scan.c). Off unless LEONIDA_SCAN=1. */
void scan_start(uintptr_t base, size_t size);
