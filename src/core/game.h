/* The game's code and data in the Xbox image, by their PS5 address.
 *
 * The menu was written against PS5 eboot.bin 01.002.001. Each address it
 * used is in game_addresses.h with the matching Xbox offset once found.
 * Code ported from the decompile keeps the PS5 address as the name:
 *
 *     typedef void (*fn_214f9b0)(void *movie, const char *name);   // GFx addChild
 *     GAME_CALL(fn_214f9b0, 0x214f9b0)(movie, "x");
 *
 * Calls go through typed pointers, so the compiler applies the Windows x64
 * convention the Xbox build uses.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

/* Called once with the mapped image. Returns how many addresses are mapped. */
int game_init(uintptr_t base, size_t size);

/* Address in this process of what was at `ps5` in the PS5 build, or 0 when
 * it hasn't been found in the Xbox exe yet (logged once per address). */
uintptr_t game_addr(uint32_t ps5);

/* The image as mapped by VIctory. */
extern uintptr_t g_image_base;
extern size_t g_image_size;

#define GAME_CALL(type, ps5) ((type)game_addr(ps5))
#define GAME_VAR(type, ps5) ((type *)game_addr(ps5))
