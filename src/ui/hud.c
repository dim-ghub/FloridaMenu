/* Per-frame entry: Scaleform's MovieImpl::Advance, through its vtable slot.
 *
 * The PS5 loader hooked a game callback ("GFx OnAcquire") that is handed the
 * HUD holder each frame. On Xbox we take Scaleform's own per-movie Advance
 * instead: it runs on the thread that advances the movie, where calling into
 * the movie is safe, and needs no game-specific address.
 *
 * The HUD is the movie loaded from the 824949-byte file (PS5: 824569); of its
 * copies, the first one seen (the PS5 rule of at least 10 children can't be
 * read on Xbox yet: the count reads 0).
 */
#include <windows.h>
#include <string.h>
#include "ui/gfx.h"
#include "core/hook.h"
#include "ui/hud.h"
#include "core/log.h"
#include "ui/ui.h"

#define RVA_MOVIEIMPL_VT 0x6636ac0u
#define SLOT_ADVANCE 22
#define RVA_ADVANCE 0x51889f0u
#define HUD_NAME ",824949,"
#define HUD_MIN_CHILDREN 10

typedef float (*advance_fn)(void *movie, float dt, unsigned catch_up, uint8_t capture);
static advance_fn g_advance;
static void *volatile g_hud; /* the movie we drew on */

static const char *movie_name(void *m) {
    uint8_t *d = *(uint8_t **)((uint8_t *)m + 0x48);
    return d ? *(const char **)(d + 0x68) : NULL;
}

static unsigned movie_children(void *m) {
    uint8_t *a = *(uint8_t **)((uint8_t *)m + 0x58);
    if (!a) return 0;
    uint8_t *b = *(uint8_t **)(a + 0xd8);
    if (!b) return 0;
    uint8_t *c = *(uint8_t **)b;
    return c ? *(uint32_t *)(c + 0xe0) : 0;
}

static float advance_hook(void *movie, float dt, unsigned catch_up, uint8_t capture) {
    float r = g_advance(movie, dt, catch_up, capture);
    if (g_hud) {
        if (g_hud == movie) ui_frame(movie);
        return r;
    }
    const char *name = movie_name(movie);
    if (!name || !strstr(name, HUD_NAME)) return r;
    unsigned kids = movie_children(movie);
    static void *seen[8];
    int known = 0;
    for (int i = 0; i < 8; i++) known |= seen[i] == movie;
    if (!known) {
        for (int i = 0; i < 8; i++)
            if (!seen[i]) {
                seen[i] = movie;
                break;
            }
        log_printf("hud: HUD movie %p seen in Advance (thread %lu, %u children)", movie, GetCurrentThreadId(), kids);
    }
    if (kids < HUD_MIN_CHILDREN) return r;
    if (InterlockedCompareExchangePointer((void *volatile *)&g_hud, movie, NULL) == NULL) {
        log_printf("hud: drawing the menu on %p (thread %lu)", movie, GetCurrentThreadId());
        ui_frame(movie);
    }
    return r;
}

int hud_install(uintptr_t base) {
    uintptr_t slot = base + RVA_MOVIEIMPL_VT + SLOT_ADVANCE * 8;
    uintptr_t was = hook_slot(slot, base + RVA_ADVANCE, (uintptr_t)advance_hook);
    if (!was) {
        log_printf("hud: MovieImpl::Advance slot not hooked");
        return -1;
    }
    g_advance = (advance_fn)was;
    log_printf("hud: MovieImpl::Advance hooked (vtable slot %d)", SLOT_ADVANCE);
    return 0;
}
