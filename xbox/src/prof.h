#pragma once
#include <stdint.h>
#include <stddef.h>
/* Starts the sampling profiler watcher (see prof.c). */
void prof_start(uintptr_t image, size_t size);
