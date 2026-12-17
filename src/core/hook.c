#include <windows.h>
#include <string.h>
#include "core/hook.h"
#include "core/log.h"
#ifdef FLORIDA_PENGVIN
/* PengVIn owns the title's code pages: patches, detours and stubs go through the host. */
#include "platform/pengvin/pengvin.h"

static void abs_jump(uint8_t *p, uintptr_t to) { /* jmp [rip+0]; dq to */
    p[0] = 0xff; p[1] = 0x25; p[2] = p[3] = p[4] = p[5] = 0;
    memcpy(p + 6, &to, 8);
}

int patch_bytes(uintptr_t at, const void *bytes, size_t len) {
    return g_pv->memory_ext.patch_live(g_pv->memory_ext.ctx, at, NULL, bytes, len) ? 0 : -1;
}

void *hook_code(uintptr_t at, const uint8_t *expect, size_t len, const void *to) {
    if (len < 14 || memcmp((void *)at, expect, len) != 0) {
        log_printf("hook_code 0x%llx: code differs, not hooked", (unsigned long long)at);
        return NULL;
    }
    uintptr_t tramp = 0;
    if (!g_pv->hooks.install_detour(g_pv->hooks.ctx, at, expect, len, (uintptr_t)to, &tramp) || !tramp) {
        log_printf("hook_code 0x%llx: the host refused the detour", (unsigned long long)at);
        return NULL;
    }
    return (void *)tramp;
}

uintptr_t hook_slot(uintptr_t slot, uintptr_t expect, uintptr_t to) {
    uintptr_t was = *(uintptr_t *)slot;
    if (was != expect) {
        log_printf("hook_slot 0x%llx holds 0x%llx, expected 0x%llx: not hooked (another mod?)",
                   (unsigned long long)slot, (unsigned long long)was, (unsigned long long)expect);
        return 0;
    }
    if (g_pv->memory_ext.patch_live(g_pv->memory_ext.ctx, slot, (const uint8_t *)&expect, (const uint8_t *)&to, 8))
        return expect;
    /* A slot in writable data: an atomic swap, as on Windows. */
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery((void *)slot, &mi, sizeof mi) && mi.State == MEM_COMMIT &&
        (mi.Protect == PAGE_READWRITE || mi.Protect == PAGE_EXECUTE_READWRITE) &&
        __atomic_compare_exchange_n((uintptr_t *)slot, &expect, to, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
        return expect;
    log_printf("hook_slot 0x%llx: could not write the slot", (unsigned long long)slot);
    return 0;
}

uintptr_t hook_call(uintptr_t site, const void *to) {
    uint8_t *s = (uint8_t *)site;
    if (s[0] != 0xe8) {
        log_printf("hook_call 0x%llx: not a call rel32 (%02x), not hooked", (unsigned long long)site, s[0]);
        return 0;
    }
    int32_t rel;
    memcpy(&rel, s + 1, 4);
    uintptr_t target = site + 5 + rel;
    uint8_t jump[14];
    abs_jump(jump, (uintptr_t)to);
    uintptr_t stub = g_pv->hooks.alloc_near_stub(jump, sizeof jump);
    intptr_t d = (intptr_t)stub - (intptr_t)(site + 5);
    if (!stub || d != (int32_t)d) return 0;
    uint8_t call[5] = {0xe8};
    int32_t nrel = (int32_t)d;
    memcpy(call + 1, &nrel, 4);
    if (!g_pv->memory_ext.patch_live(g_pv->memory_ext.ctx, site, s, call, 5)) return 0;
    return target;
}
#else

static void abs_jump(uint8_t *p, uintptr_t to) { /* jmp [rip+0]; dq to */
    p[0] = 0xff; p[1] = 0x25; p[2] = p[3] = p[4] = p[5] = 0;
    memcpy(p + 6, &to, 8);
}

int patch_bytes(uintptr_t at, const void *bytes, size_t len) {
    DWORD old;
    if (!VirtualProtect((void *)at, len, PAGE_EXECUTE_READWRITE, &old)) return -1;
    memcpy((void *)at, bytes, len);
    VirtualProtect((void *)at, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)at, len);
    return 0;
}

/* Executable memory within +-2 GiB of `at`, for rel32 stubs. */
static uint8_t *alloc_near(uintptr_t at, size_t len) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t g = si.dwAllocationGranularity;
    for (uintptr_t d = g; d < 0x7ff00000; d += g) {
        uintptr_t tries[2] = {(at & ~(g - 1)) - d, (at & ~(g - 1)) + d};
        for (int i = 0; i < 2; i++) {
            void *p = VirtualAlloc((void *)tries[i], len, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (p) return p;
        }
    }
    return NULL;
}

void *hook_code(uintptr_t at, const uint8_t *expect, size_t len, const void *to) {
    if (len < 14 || memcmp((void *)at, expect, len) != 0) {
        log_printf("hook_code 0x%llx: code differs, not hooked", (unsigned long long)at);
        return NULL;
    }
    uint8_t *tramp = VirtualAlloc(NULL, len + 14, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return NULL;
    memcpy(tramp, expect, len);
    abs_jump(tramp + len, at + len);
    uint8_t patch[64];
    memset(patch, 0x90, len);
    abs_jump(patch, (uintptr_t)to);
    if (patch_bytes(at, patch, len)) return NULL;
    return tramp;
}

uintptr_t hook_slot(uintptr_t slot, uintptr_t expect, uintptr_t to) {
    uintptr_t *p = (uintptr_t *)slot;
    if (*p != expect) {
        log_printf("hook_slot 0x%llx holds 0x%llx, expected 0x%llx: not hooked (another mod?)",
                   (unsigned long long)slot, (unsigned long long)*p, (unsigned long long)expect);
        return 0;
    }
    DWORD old;
    if (!VirtualProtect(p, 8, PAGE_READWRITE, &old)) return 0;
    uintptr_t was = (uintptr_t)InterlockedCompareExchangePointer((void **)p, (void *)to, (void *)expect);
    VirtualProtect(p, 8, old, &old);
    return was == expect ? was : 0;
}

uintptr_t hook_call(uintptr_t site, const void *to) {
    uint8_t *s = (uint8_t *)site;
    if (s[0] != 0xe8) {
        log_printf("hook_call 0x%llx: not a call rel32 (%02x), not hooked", (unsigned long long)site, s[0]);
        return 0;
    }
    int32_t rel;
    memcpy(&rel, s + 1, 4);
    uintptr_t target = site + 5 + rel;
    uint8_t *stub = alloc_near(site, 16);
    if (!stub) return 0;
    abs_jump(stub, (uintptr_t)to);
    uint8_t call[5] = {0xe8};
    int32_t nrel = (int32_t)((intptr_t)stub - (intptr_t)(site + 5));
    memcpy(call + 1, &nrel, 4);
    if (patch_bytes(site, call, 5)) return 0;
    return target;
}
#endif
