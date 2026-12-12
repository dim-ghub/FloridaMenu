/* Maps PS5 eboot addresses (game_addresses.h) to runtime Xbox addresses. */
#pragma once
#include <stdint.h>
#include <stddef.h>

/* Returns the number of mapped addresses. */
int game_init(uintptr_t base, size_t size);

/* Returns the Xbox address for `ps5`, or 0 if unmapped (logged once). */
uintptr_t game_addr(uint32_t ps5);

extern uintptr_t g_image_base;
extern size_t g_image_size;

#define GAME_CALL(type, ps5) ((type)game_addr(ps5))
#define GAME_VAR(type, ps5) ((type *)game_addr(ps5))
