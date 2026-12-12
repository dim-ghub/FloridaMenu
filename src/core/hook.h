#pragma once
#include <stdint.h>
#include <stddef.h>

/* Detours `at` -> `to` if `at` matches `expect` (len >= 14, PIC only); returns trampoline or NULL. */
void *hook_code(uintptr_t at, const uint8_t *expect, size_t len, const void *to);

/* Atomically swaps pointer at `slot` from `expect` to `to`; returns old value or 0. */
uintptr_t hook_slot(uintptr_t slot, uintptr_t expect, uintptr_t to);

/* Rewrites `call rel32` at `site` to call `to` via a near stub; returns original target or 0. */
uintptr_t hook_call(uintptr_t site, const void *to);

int patch_bytes(uintptr_t at, const void *bytes, size_t len);
