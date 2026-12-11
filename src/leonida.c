/* Leonida menu for the Xbox build of GTA VI under VIctory.
 *
 * VIctory loads this DLL (VICTORY_MODS) after mapping the title and before
 * any of it runs, and calls victory_mod_init with the image. larp loads it
 * from its mods folder and calls nothing: larp.c then finds the title and
 * calls victory_mod_init itself. Hooks go in
 * here; the menu itself runs later, from the game's own threads through the
 * hooks below.
 */
#include <windows.h>
#include <stdint.h>
#include "core/game.h"
#include "core/hook.h"
#include "core/log.h"
#include "debug/scan.h"
#include "ui/gfx.h"
#include "ui/hud.h"
#include "debug/prof.h"
#include "features/features.h"
#include "core/larp.h"

#define LEONIDA_VERSION "v0.5b-xbox-dev"
#define VICTORY_MOD_API 1

static HMODULE g_self;

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = dll;
        DisableThreadLibraryCalls(dll);
        /* Under larp nothing calls victory_mod_init: larp.c finds the title. */
        larp_attach();
    }
    return TRUE;
}

static void open_log_next_to_dll(void) {
    wchar_t dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_self, dir, MAX_PATH);
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    dir[n] = 0;
    log_open(dir);
}

/* The hooks the original PS5 menu installs, each skipped until its Xbox address is known. */
static void install_hooks(uintptr_t base) {
    /* Drawing: Scaleform MovieImpl::Advance (PS5 used GFx OnAcquire, slot 0xa6caff0). */
    gfx_init(base);
    hud_install(base);
    /* Pad input:     PS5 slot 0xa7ea780.                    */
    /* Script hook: PLAYER_PED_ID handler (PS5 used a call site in 0x707c1fb). */
    features_install(base);
}

__declspec(dllexport) int victory_mod_init(uintptr_t base, size_t size, uint32_t api) {
    static volatile LONG once;
    if (InterlockedExchange(&once, 1)) return 0;
    larp_victory_called();
    open_log_next_to_dll();
    log_printf("Leonida %s: image 0x%llx, 0x%zx bytes, VIctory mod api %u", LEONIDA_VERSION,
               (unsigned long long)base, size, api);
    if (api != VICTORY_MOD_API) {
        log_printf("unsupported mod api %u (want %u): not starting", api, VICTORY_MOD_API);
        return -1;
    }
    game_init(base, size);
    install_hooks(base);
    scan_start(base, size);
    prof_start(base, size);
    return 0;
}
