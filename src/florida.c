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

#ifndef FLORIDA_VERSION
#define FLORIDA_VERSION "dev"
#endif
#define VICTORY_MOD_API 1

static HMODULE g_self;

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = dll;
        DisableThreadLibraryCalls(dll);
        /* Under larp nothing calls victory_mod_init; larp.c finds the title and calls it. */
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

static void install_hooks(uintptr_t base) {
    gfx_init(base);
    hud_install(base);
    features_install(base);
}

__declspec(dllexport) int victory_mod_init(uintptr_t base, size_t size, uint32_t api) {
    static volatile LONG once;
    if (InterlockedExchange(&once, 1)) return 0;
    larp_victory_called();
    open_log_next_to_dll();
    log_printf("Florida %s: image 0x%llx, 0x%zx bytes, VIctory mod api %u", FLORIDA_VERSION,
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
