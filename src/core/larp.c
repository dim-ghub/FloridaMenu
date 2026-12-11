/* Running under larp (https://git.larpcity.xyz/larpcity/larp), which has no mod API of its own.
 *
 * larp loads every DLL in its mods folder with LoadLibrary before it maps
 * the title, and calls nothing in them. So this file does what VIctory did
 * for us:
 *
 * - Finding the title: the title's path is larp's command line argument
 *   after "run". Its PE header on disk gives the image size and timestamp,
 *   and a scan of the process's memory finds the mapped copy with the same
 *   header. The menu starts (victory_mod_init) a few seconds after that, once
 *   larp has finished mapping and the title is running its boot.
 *
 * - Input: larp reads the keyboard with GetAsyncKeyState and pads with
 *   XInputGetState, both imported by larp.exe. Those two imports are
 *   redirected here. A thread reads the real keys and pads every 4 ms and
 *   runs them through victory_mod_input (input.c) as VIctory did; what larp
 *   then reads is that result: nothing while the menu is open, the menu's
 *   injected presses, the left stick held still for No clip.
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <shellapi.h>
#include "core/larp.h"
#include "core/log.h"
#include "ui/input.h"

/* XInput, declared here so the build needs no xinput import library. */
typedef struct {
    WORD wButtons;
    BYTE bLeftTrigger, bRightTrigger;
    SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} xi_gamepad;
typedef struct {
    DWORD dwPacketNumber;
    xi_gamepad Gamepad;
} xi_state;
typedef DWORD(WINAPI *xi_get_fn)(DWORD, xi_state *);
typedef SHORT(WINAPI *gaks_fn)(int);

/* VIctory's pad, as input.c takes it. */
typedef struct mod_pad {
    uint32_t buttons;
    float left_trigger, right_trigger;
    float left_x, left_y, right_x, right_y;
} mod_pad;

int victory_mod_init(uintptr_t base, size_t size, uint32_t api);
uint32_t victory_mod_input(mod_pad *pads, uint32_t count, uint32_t connected, const uint8_t *keys,
                           uint32_t key_count);

enum { SWALLOW_PADS = 1, SWALLOW_KEYS = 2, SLOTS = 4 };

static volatile LONG g_under_victory;
static volatile LONG g_started;
static uintptr_t g_title_base;
static gaks_fn real_gaks;
static xi_get_fn real_xi;

/* The latest result of victory_mod_input, for the hooks. */
static SRWLOCK g_lock = SRWLOCK_INIT;
static uint32_t g_swallow;
static int g_hold_keys;
static xi_state g_pad_out[SLOTS];
static int g_pad_synth[SLOTS]; /* slot not connected, but a press is injected on it */
static uint8_t g_file_keys[256];   /* held by LEONIDA_KEYS_FILE (headless tests) */

void larp_victory_called(void) { InterlockedExchange(&g_under_victory, 1); }

/* ---- button and stick conversions between XInput and VIctory's pad ---- */

static const struct { WORD xi; uint32_t v; } k_buttons[] = {
    {0x0001, 0x40},   /* up */
    {0x0002, 0x80},   /* down */
    {0x0004, 0x100},  /* left */
    {0x0008, 0x200},  /* right */
    {0x0010, 0x1},    /* start / menu */
    {0x0020, 0x2},    /* back / view */
    {0x0040, 0x1000}, /* L3 */
    {0x0080, 0x2000}, /* R3 */
    {0x0100, 0x400},  /* LB */
    {0x0200, 0x800},  /* RB */
    {0x1000, 0x4},    /* A */
    {0x2000, 0x8},    /* B */
    {0x4000, 0x10},   /* X */
    {0x8000, 0x20},   /* Y */
};

static float stick_in(SHORT s) { return s < 0 ? s / 32768.0f : s / 32767.0f; }
static SHORT stick_out(float f) {
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    return (SHORT)(f < 0 ? f * 32768.0f : f * 32767.0f);
}
static BYTE trigger_out(float f) { return (BYTE)(f <= 0 ? 0 : f >= 1 ? 255 : f * 255.0f + 0.5f); }

static void to_mod(const xi_gamepad *g, mod_pad *p) {
    memset(p, 0, sizeof *p);
    for (size_t i = 0; i < sizeof k_buttons / sizeof *k_buttons; i++)
        if (g->wButtons & k_buttons[i].xi) p->buttons |= k_buttons[i].v;
    p->left_trigger = g->bLeftTrigger / 255.0f;
    p->right_trigger = g->bRightTrigger / 255.0f;
    p->left_x = stick_in(g->sThumbLX), p->left_y = stick_in(g->sThumbLY);
    p->right_x = stick_in(g->sThumbRX), p->right_y = stick_in(g->sThumbRY);
}

static void to_xi(const mod_pad *p, xi_gamepad *g) {
    memset(g, 0, sizeof *g);
    for (size_t i = 0; i < sizeof k_buttons / sizeof *k_buttons; i++)
        if (p->buttons & k_buttons[i].v) g->wButtons |= k_buttons[i].xi;
    g->bLeftTrigger = trigger_out(p->left_trigger);
    g->bRightTrigger = trigger_out(p->right_trigger);
    g->sThumbLX = stick_out(p->left_x), g->sThumbLY = stick_out(p->left_y);
    g->sThumbRX = stick_out(p->right_x), g->sThumbRY = stick_out(p->right_y);
}

/* ---- the hooks larp.exe's imports go to ---- */

/* Keys No clip steers with: they stay with the menu while it holds the player. */
static int move_key(int vk) {
    switch (vk) {
    case 'W': case 'A': case 'S': case 'D': case 'Q': case 'E':
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
        return 1;
    }
    return 0;
}

static SHORT WINAPI hook_gaks(int vk) {
    SHORT r = real_gaks(vk);
    /* Mouse buttons stay (larp reads them for its own capture). */
    if (vk < 0x08) return r;
    AcquireSRWLockShared(&g_lock);
    uint32_t swallow = g_swallow;
    int hold = g_hold_keys;
    ReleaseSRWLockShared(&g_lock);
    if (swallow & SWALLOW_KEYS) return 0;
    if (hold && move_key(vk)) return 0;
    if (vk == VK_F4) return 0; /* the menu's own key */
    if (vk < 256 && g_file_keys[vk]) return (SHORT)0x8000;
    if ((vk == VK_SHIFT && (g_file_keys[VK_LSHIFT] || g_file_keys[VK_RSHIFT])) ||
        (vk == VK_CONTROL && g_file_keys[VK_LCONTROL]) || (vk == VK_MENU && g_file_keys[VK_LMENU]))
        return (SHORT)0x8000;
    return r;
}

static DWORD WINAPI hook_xi(DWORD slot, xi_state *state) {
    DWORD r = real_xi(slot, state);
    if (slot >= SLOTS || !state) return r;
    AcquireSRWLockShared(&g_lock);
    if (r == ERROR_SUCCESS) {
        DWORD packet = state->dwPacketNumber;
        state->Gamepad = g_pad_out[slot].Gamepad;
        state->dwPacketNumber = packet + 1; /* changes every read: the edit may differ */
    } else if (g_pad_synth[slot]) {
        state->Gamepad = g_pad_out[slot].Gamepad;
        state->dwPacketNumber = GetTickCount();
        r = ERROR_SUCCESS;
    }
    ReleaseSRWLockShared(&g_lock);
    return r;
}

/* Points larp.exe's import of `name` from `dll` at `to`; the old target goes to *old. */
static int hook_import(HMODULE module, const char *dll, const char *name, void *to, void **old) {
    uint8_t *b = (uint8_t *)module;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return 0;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((const char *)(b + d->Name), dll) != 0) continue;
        IMAGE_THUNK_DATA64 *names = (IMAGE_THUNK_DATA64 *)(b + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA64 *slots = (IMAGE_THUNK_DATA64 *)(b + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, slots++) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *n = (IMAGE_IMPORT_BY_NAME *)(b + names->u1.AddressOfData);
            if (strcmp((const char *)n->Name, name) != 0) continue;
            DWORD prot;
            if (!VirtualProtect(&slots->u1.Function, 8, PAGE_READWRITE, &prot)) return 0;
            *old = (void *)slots->u1.Function;
            slots->u1.Function = (ULONGLONG)to;
            VirtualProtect(&slots->u1.Function, 8, prot, &prot);
            return 1;
        }
    }
    return 0;
}

/* ---- the input thread: real keys and pads through victory_mod_input ---- */

static int focused(void) {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

/* Headless tests hold keys by naming them in the file LEONIDA_KEYS_FILE
 * names (comma or space separated): Enter Esc Tab Back Space Shift Ctrl Alt
 * Up Down Left Right F1..F12, letters, digits. Held while named. */
static int key_by_name(const char *n) {
    static const struct { const char *name; int vk; } k[] = {
        {"Enter", VK_RETURN}, {"Return", VK_RETURN}, {"Esc", VK_ESCAPE}, {"Escape", VK_ESCAPE},
        {"Tab", VK_TAB}, {"Back", VK_BACK}, {"BackSpace", VK_BACK}, {"Space", VK_SPACE},
        {"Shift", VK_LSHIFT}, {"Ctrl", VK_LCONTROL}, {"Alt", VK_LMENU}, {"Up", VK_UP},
        {"Down", VK_DOWN}, {"Left", VK_LEFT}, {"Right", VK_RIGHT},
    };
    for (size_t i = 0; i < sizeof k / sizeof *k; i++)
        if (!_stricmp(n, k[i].name)) return k[i].vk;
    if ((n[0] == 'F' || n[0] == 'f') && n[1] >= '1' && n[1] <= '9') {
        int f = atoi(n + 1);
        if (f >= 1 && f <= 24) return VK_F1 + f - 1;
    }
    if (n[0] && !n[1]) {
        char c = n[0];
        if (c >= 'a' && c <= 'z') c -= 32;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
    }
    return 0;
}

static char g_keys_path[MAX_PATH];
static int keys_file_mode(void) { return g_keys_path[0] != 0; }

static void read_keys_file(void) {
    static char *path = g_keys_path;
    static int checked;
    static ULONGLONG last;
    if (!checked) {
        checked = 1;
        if (!GetEnvironmentVariableA("LEONIDA_KEYS_FILE", path, MAX_PATH)) path[0] = 0;
    }
    if (!path[0]) return;
    ULONGLONG now = GetTickCount64();
    if (now - last < 20) return;
    last = now;
    uint8_t held[256] = {0};
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        char buf[512];
        DWORD n = 0;
        ReadFile(f, buf, sizeof buf - 1, &n, NULL);
        CloseHandle(f);
        buf[n] = 0;
        char *ctx = NULL;
        for (char *t = strtok_s(buf, ", \t\r\n", &ctx); t; t = strtok_s(NULL, ", \t\r\n", &ctx)) {
            int vk = key_by_name(t);
            if (vk) held[vk] = 1;
        }
    }
    memcpy(g_file_keys, held, sizeof held);
}

static DWORD WINAPI input_thread(void *arg) {
    (void)arg;
    for (;;) {
        uint8_t keys[256];
        uint32_t nkeys = 0;
        read_keys_file();
        int fg = focused();
        for (int vk = 0x08; vk <= 0xFE; vk++) {
            if (vk >= 0x10 && vk <= 0x12) continue; /* left/right forms only, as larp */
            if (g_file_keys[vk] || (fg && real_gaks(vk) < 0)) keys[nkeys++] = (uint8_t)vk;
        }
        mod_pad pads[SLOTS];
        xi_state raw[SLOTS];
        uint32_t connected = 0;
        for (DWORD i = 0; i < SLOTS; i++) {
            memset(&raw[i], 0, sizeof raw[i]);
            if (real_xi(i, &raw[i]) == ERROR_SUCCESS) {
                connected |= 1u << i;
                to_mod(&raw[i].Gamepad, &pads[i]);
            } else {
                memset(&pads[i], 0, sizeof pads[i]);
            }
        }
        /* Test runs (LEONIDA_KEYS_FILE set): slot 0 counts as a connected,
         * idle pad, as VIctory's VICTORY_KEYS pad did, so injected test
         * presses and triggers reach the menu's pad view. */
        uint32_t mod_connected = connected | (keys_file_mode() ? 1u : 0u);
        uint32_t swallow = victory_mod_input(pads, SLOTS, mod_connected, keys, nkeys);
        AcquireSRWLockExclusive(&g_lock);
        g_swallow = swallow;
        /* No clip holds the left stick (input.c zeroes it on the pads) and its keys. */
        g_hold_keys = input_holding_move();
        for (int i = 0; i < SLOTS; i++) {
            mod_pad p = pads[i];
            if (swallow & SWALLOW_PADS) memset(&p, 0, sizeof p);
            to_xi(&p, &g_pad_out[i].Gamepad);
            /* An injected press (menu tests, aimbot fire) on a slot with no pad.
             * Test runs keep slot 0 connected (idle when nothing is pressed):
             * larp asks an empty slot about a pad only once a second, and
             * drops it at the first failed read, so a pad that appears only
             * while a press lasts loses up to a second of it and comes and
             * goes with every press. */
            g_pad_synth[i] = i == 0 && !(connected & 1) &&
                             (keys_file_mode() || (!(swallow & SWALLOW_PADS) &&
                                                   (p.buttons || p.left_trigger > 0 || p.right_trigger > 0)));
        }
        ReleaseSRWLockExclusive(&g_lock);
        Sleep(4);
    }
}

/* ---- finding the title ---- */

/* The title's path: the argument after "run" on larp's command line. */
static int title_path(wchar_t *out, size_t cap) {
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int ok = 0;
    for (int i = 1; argv && i + 1 < argc; i++)
        if (!_wcsicmp(argv[i], L"run")) {
            wcsncpy_s(out, cap, argv[i + 1], _TRUNCATE);
            ok = 1;
            break;
        }
    if (argv) LocalFree(argv);
    return ok;
}

/* Size of image and timestamp from the PE header of the file at `path`. */
static int file_header(const wchar_t *path, uint32_t *size, uint32_t *stamp) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    uint8_t h[4096];
    DWORD n = 0;
    BOOL ok = ReadFile(f, h, sizeof h, &n, NULL);
    CloseHandle(f);
    if (!ok || n < 0x200 || h[0] != 'M' || h[1] != 'Z') return 0;
    uint32_t pe = *(uint32_t *)(h + 0x3c);
    if (pe + sizeof(IMAGE_NT_HEADERS64) > n) return 0;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(h + pe);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    *size = nt->OptionalHeader.SizeOfImage;
    *stamp = nt->FileHeader.TimeDateStamp;
    return 1;
}

/* Newer larp first reads the title into a plain buffer (headers there, code not
 * yet placed) before mapping the real image elsewhere. Only the real one has its
 * first code section committed and executable. */
static int code_mapped(uintptr_t base, const IMAGE_NT_HEADERS64 *nt) {
    const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; s++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE) || !sec->Misc.VirtualSize) continue;
        MEMORY_BASIC_INFORMATION mi;
        if (VirtualQuery((void *)(base + sec->VirtualAddress), &mi, sizeof mi) != sizeof mi) return 0;
        return mi.State == MEM_COMMIT &&
               (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
    }
    return 0;
}

/* The mapped copy of that image: a committed region that starts with its header. */
static uintptr_t find_mapped(uint32_t size, uint32_t stamp) {
    MEMORY_BASIC_INFORMATION mi;
    uintptr_t a = 0x10000;
    uintptr_t self = (uintptr_t)GetModuleHandleW(NULL);
    while (VirtualQuery((void *)a, &mi, sizeof mi) == sizeof mi) {
        uintptr_t start = (uintptr_t)mi.BaseAddress;
        if (mi.State == MEM_COMMIT && start != self && (start & 0xffff) == 0 && mi.RegionSize >= 0x1000 &&
            !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
            const uint8_t *p = (const uint8_t *)start;
            if (p[0] == 'M' && p[1] == 'Z') {
                uint32_t pe = *(const uint32_t *)(p + 0x3c);
                if (pe < 0x800) {
                    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(p + pe);
                    if (nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.TimeDateStamp == stamp &&
                        nt->OptionalHeader.SizeOfImage == size && code_mapped(start, nt))
                        return start;
                }
            }
        }
        uintptr_t next = start + mi.RegionSize;
        if (next <= a) break;
        a = next;
    }
    return 0;
}

/* Under larp, crates/larp-loader/src/tls.rs redirects every `mov r64, gs:[0x58]`
 * in the title's .text to `call thunk; nop4` (where the thunk does
 * `mov r, gs:[0x58]; lea r, [r + index*8]; ret`) and then overwrites the
 * image's `_tls_index` with 0. Reading `_tls_index` directly therefore returns
 * 0 (larp.exe's own Rust TLS slot!) instead of the title's slot.
 * Recover the real slot from a patched TLS-load thunk when `_tls_index == 0`. */
static uint32_t find_redirected_tls_index(uintptr_t base) {
    const uint8_t *b = (const uint8_t *)base;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(b + *(const uint32_t *)(b + 0x3c));
    const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; s++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const uint8_t *code = b + sec->VirtualAddress;
        size_t len = sec->Misc.VirtualSize;
        if (len > 0x40000) len = 0x40000; /* plenty of TLS loads in the first 256 KB */
        for (size_t i = 0; i + 9 <= len; i++) {
            if (code[i] != 0xe8 || code[i + 5] != 0x0f || code[i + 6] != 0x1f || code[i + 7] != 0x40 ||
                code[i + 8] != 0x00)
                continue;
            int32_t rel;
            memcpy(&rel, code + i + 1, 4);
            const uint8_t *t = code + i + 5 + rel;
            /* Thunk: 65 (48|4C) 8B modrm 25 58 00 00 00  (48|4D) 8D modrm [24] disp32 C3 */
            if (t[0] != 0x65 || (t[1] != 0x48 && t[1] != 0x4c) || t[2] != 0x8b || t[4] != 0x25 || t[5] != 0x58 ||
                t[6] != 0 || t[7] != 0 || t[8] != 0)
                continue;
            if ((t[9] != 0x48 && t[9] != 0x4d) || t[10] != 0x8d) continue;
            size_t disp_off = (t[11] & 7) == 4 ? 13 : 12;
            if (t[disp_off + 4] != 0xc3) continue;
            uint32_t disp;
            memcpy(&disp, t + disp_off, 4);
            if (disp && (disp & 7) == 0 && disp < 0x10000) return disp / 8;
        }
    }
    return 0;
}

uint32_t larp_title_tls_index(void) {
    static uint32_t cached = ~0u;
    if (cached != ~0u) return cached;
    if (!g_title_base) return 0;
    const uint8_t *b = (const uint8_t *)g_title_base;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(b + *(const uint32_t *)(b + 0x3c));
    IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
    if (!d.VirtualAddress) return cached = 0;
    const IMAGE_TLS_DIRECTORY64 *tls = (const IMAGE_TLS_DIRECTORY64 *)(b + d.VirtualAddress);
    uint32_t idx = tls->AddressOfIndex ? *(const uint32_t *)tls->AddressOfIndex : 0;
    if (idx == 0 && !g_under_victory) idx = find_redirected_tls_index(g_title_base);
    cached = idx;
    return idx;
}

/* leonida_boot.log beside the DLL: the steps before leonida.log opens. */
static void boot_note(const char *fmt, ...) {
    wchar_t path[MAX_PATH];
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(void *)boot_note, &self);
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    while (n && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    wcscpy_s(path + n, MAX_PATH - n, L"leonida_boot.log");
    HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    char line[600];
    va_list ap;
    va_start(ap, fmt);
    int m = _vsnprintf_s(line, sizeof line - 2, _TRUNCATE, fmt, ap);
    va_end(ap);
    if (m < 0) m = (int)strlen(line);
    line[m++] = '\r';
    line[m++] = '\n';
    DWORD w;
    WriteFile(f, line, m, &w, NULL);
    CloseHandle(f);
}

static DWORD WINAPI boot_thread(void *arg) {
    (void)arg;
    /* VIctory calls victory_mod_init right after loading us: give it a moment. */
    Sleep(500);
    if (g_under_victory) return 0;
    wchar_t path[MAX_PATH];
    uint32_t size = 0, stamp = 0;
    boot_note("---- loaded in pid %lu", GetCurrentProcessId());
    if (!title_path(path, MAX_PATH)) {
        boot_note("no title path on the command line: %ls", GetCommandLineW());
        return 0;
    }
    if (!file_header(path, &size, &stamp)) {
        boot_note("could not read the PE header of %ls", path);
        return 0;
    }
    boot_note("title %ls: size 0x%x stamp 0x%x", path, size, stamp);

    HMODULE larp = GetModuleHandleW(NULL);
    int keys = hook_import(larp, "user32.dll", "GetAsyncKeyState", (void *)hook_gaks, (void **)&real_gaks);
    int pads = hook_import(larp, "xinput1_4.dll", "XInputGetState", (void *)hook_xi, (void **)&real_xi);
    if (!real_gaks) real_gaks = GetAsyncKeyState;
    if (!real_xi) {
        HMODULE x = LoadLibraryW(L"xinput1_4.dll");
        real_xi = x ? (xi_get_fn)GetProcAddress(x, "XInputGetState") : NULL;
    }

    uintptr_t base = 0;
    for (int i = 0; i < 60 * 200 && !base; i++) { /* a minute */
        base = find_mapped(size, stamp);
        if (!base) Sleep(5);
    }
    boot_note("hooks: keys %d pads %d; mapped title at 0x%llx", keys, pads, (unsigned long long)base);
    if (!base) return 0;
    g_title_base = base;
    /* larp relocates, binds and starts the title right after it maps it;
     * the hooks go in once that is done and the title is in its boot. */
    Sleep(3000);
    if (InterlockedExchange(&g_started, 1)) return 0;
    int rc = victory_mod_init(base, size, 1);
    boot_note("victory_mod_init returned %d", rc);
    if (rc != 0) return 0;
    log_printf("larp: title at 0x%llx (0x%x bytes), TLS index %u; input hooks: keys %s, pads %s",
               (unsigned long long)base, size, larp_title_tls_index(), keys ? "on" : "NOT PLACED",
               pads ? "on" : "NOT PLACED");
    if (real_xi) CreateThread(NULL, 0, input_thread, NULL, 0, NULL);
    else log_printf("larp: no XInputGetState: menu input off");
    return 0;
}

void larp_attach(void) {
    HANDLE t = CreateThread(NULL, 0, boot_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
