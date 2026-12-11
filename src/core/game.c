#include "core/game.h"
#include "data/game_addresses.h"
#include "core/log.h"

uintptr_t g_image_base;
size_t g_image_size;

typedef struct {
    uint32_t ps5;
    uint32_t xbox_rva;
    uint8_t is_fn;
    uint8_t warned;
} entry;

#define FN 1
#define DATA 0
#define X(kind, ps5, rva, uses) {ps5, rva, kind, 0},
static entry table[] = {GAME_ADDRESSES(X)};
#undef X
#define COUNT (sizeof table / sizeof table[0])

int game_init(uintptr_t base, size_t size) {
    g_image_base = base;
    g_image_size = size;
    int mapped = 0, fns = 0;
    for (size_t i = 0; i < COUNT; i++) {
        if (table[i].is_fn) fns++;
        if (!table[i].xbox_rva) continue;
        if (table[i].xbox_rva >= size) {
            log_printf("address table: PS5 0x%x -> rva 0x%x is outside the image (0x%zx), ignored",
                       table[i].ps5, table[i].xbox_rva, size);
            table[i].xbox_rva = 0;
            continue;
        }
        mapped++;
    }
    log_printf("address table: %d of %u mapped (%d functions, %u globals)", mapped,
               (unsigned)COUNT, fns, (unsigned)(COUNT - fns));
    return mapped;
}

uintptr_t game_addr(uint32_t ps5) {
    /* The table is sorted by kind, then address: a linear scan is fine for
     * now (184 entries); cache in the caller where it runs every frame. */
    for (size_t i = 0; i < COUNT; i++) {
        if (table[i].ps5 != ps5) continue;
        if (table[i].xbox_rva) return g_image_base + table[i].xbox_rva;
        if (!table[i].warned) {
            table[i].warned = 1;
            log_printf("unmapped game address: PS5 0x%x (%s)", ps5, table[i].is_fn ? "function" : "global");
        }
        return 0;
    }
    log_printf("game address PS5 0x%x is not in the address table (game_addresses.h)", ps5);
    return 0;
}
