/* Hooks into the game's code and data, done from inside the process
 * (the PS5 loader did the same through ps5debug from outside). */
#pragma once
#include <stdint.h>
#include <stddef.h>

/* Puts a jump to `to` at `at`, after checking the first `len` bytes there
 * are `expect` (len >= 14, position-independent instructions only). Returns
 * a trampoline that runs those bytes and goes on in the game's function,
 * or NULL (nothing changed) when the code differs. */
void *hook_code(uintptr_t at, const uint8_t *expect, size_t len, const void *to);

/* Swaps a function pointer in the game's data (a vtable or callback slot),
 * if it still holds `expect`. Returns the old value, or 0 (nothing changed). */
uintptr_t hook_slot(uintptr_t slot, uintptr_t expect, uintptr_t to);

/* Rewrites the `call rel32` at `site` to call `to` (via a near jump stub).
 * Returns the original target, or 0 when `site` is not an E8 call. This is
 * the PS5 loader's "script hook". */
uintptr_t hook_call(uintptr_t site, const void *to);

/* Writes bytes into the game's code, keeping page protection. */
int patch_bytes(uintptr_t at, const void *bytes, size_t len);
