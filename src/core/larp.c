/* Mod bootstrap and input hooking under larp (which lacks VIctory's mod API). */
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

/* Guarded by g_lock. */
static SRWLOCK g_lock = SRWLOCK_INIT;
static uint32_t g_swallow;
static int g_hold_keys;
static xi_state g_pad_out[SLOTS];
static int g_pad_synth[SLOTS]; /* synthetic pad active on disconnected slot */
static uint8_t g_file_keys[256];   /* held by FLORIDA_KEYS_FILE (headless tests) */

void larp_victory_called(void) {
    if (!g_started) InterlockedExchange(&g_under_victory, 1);
}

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

/* Movement keys swallowed while no-clip holds the player. */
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
        state->dwPacketNumber = packet + 1; /* bump packet number so edits are seen */
    } else if (g_pad_synth[slot]) {
        state->Gamepad = g_pad_out[slot].Gamepad;
        state->dwPacketNumber = GetTickCount();
        r = ERROR_SUCCESS;
    }
    ReleaseSRWLockShared(&g_lock);
    return r;
}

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

static int focused(void) {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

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
        if (!GetEnvironmentVariableA("FLORIDA_KEYS_FILE", path, MAX_PATH)) path[0] = 0;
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
        /* Treat slot 0 as connected in headless tests so injected pad input works. */
        uint32_t mod_connected = connected | (keys_file_mode() ? 1u : 0u);
        uint32_t swallow = victory_mod_input(pads, SLOTS, mod_connected, keys, nkeys);
        AcquireSRWLockExclusive(&g_lock);
        g_swallow = swallow;
        g_hold_keys = input_holding_move();
        for (int i = 0; i < SLOTS; i++) {
            mod_pad p = pads[i];
            if (swallow & SWALLOW_PADS) memset(&p, 0, sizeof p);
            to_xi(&p, &g_pad_out[i].Gamepad);
            /* Keep slot 0 synthetic in tests: larp polls empty slots only once/sec and drops on failure. */
            g_pad_synth[i] = i == 0 && !(connected & 1) &&
                             (keys_file_mode() || (!(swallow & SWALLOW_PADS) &&
                                                   (p.buttons || p.left_trigger > 0 || p.right_trigger > 0)));
        }
        ReleaseSRWLockExclusive(&g_lock);
        Sleep(4);
    }
}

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

/* Distinguishes the mapped image from larp's initial raw-file read buffer. */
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

/* larp zeroes _tls_index and patches `mov r64, gs:[0x58]` to `call thunk; nop4`
 * (`mov r, gs:[0x58]; lea r, [r + idx*8]; ret`); recover idx from the thunk. */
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
            uint8_t tk[18];
            SIZE_T got = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), code + i + 5 + rel, tk, sizeof tk, &got) || got < 15) continue;
            /* Thunk: 65 (48|4C) 8B modrm 25 58 00 00 00  (48|4D) 8D modrm [24] disp8/32 C3 */
            if (tk[0] != 0x65 || (tk[1] != 0x48 && tk[1] != 0x4c) || tk[2] != 0x8b || tk[4] != 0x25 || tk[5] != 0x58 ||
                tk[6] != 0 || tk[7] != 0 || tk[8] != 0)
                continue;
            if ((tk[9] != 0x48 && tk[9] != 0x4d) || tk[10] != 0x8d) continue;
            uint8_t mod = tk[11] >> 6;
            size_t disp_off = (tk[11] & 7) == 4 ? 13 : 12;
            uint32_t disp = 0;
            if (mod == 1 && got > disp_off + 1 && tk[disp_off + 1] == 0xc3) {
                disp = tk[disp_off];
            } else if (mod == 2 && got > disp_off + 4 && tk[disp_off + 4] == 0xc3) {
                memcpy(&disp, tk + disp_off, 4);
            } else {
                continue;
            }
            if (disp && (disp & 7) == 0 && disp < 0x10000) return disp / 8;
        }
    }
    return 0;
}

uint32_t larp_title_tls_index(void) {
    static int resolved;
    static uint32_t cached;
    if (resolved) return cached;
    if (!g_title_base) return 0;
    const uint8_t *b = (const uint8_t *)g_title_base;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(b + *(const uint32_t *)(b + 0x3c));
    IMAGE_DATA_DIRECTORY d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
    uint32_t idx = 0;
    if (d.VirtualAddress) {
        const IMAGE_TLS_DIRECTORY64 *tls = (const IMAGE_TLS_DIRECTORY64 *)(b + d.VirtualAddress);
        if (tls->AddressOfIndex) idx = *(const uint32_t *)tls->AddressOfIndex;
        if (idx == 0 && !g_under_victory) idx = find_redirected_tls_index(g_title_base);
    }
    /* Under larp slot 0 belongs to larp.exe, not the title. */
    cached = (idx == 0 && !g_under_victory) ? ~0u : idx;
    resolved = 1;
    return cached;
}

uintptr_t plat_title_tls_block(void) {
    uint32_t slot = larp_title_tls_index();
    uintptr_t tls = (uintptr_t)__readgsqword(0x58), block = 0;
    if (!tls || slot == ~0u) return 0;
    if (!ReadProcessMemory(GetCurrentProcess(), (const void *)(tls + (uintptr_t)slot * 8), &block, 8, NULL)) return 0;
    return block;
}

static void boot_note(const char *fmt, ...) {
    wchar_t path[MAX_PATH];
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(void *)boot_note, &self);
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    while (n && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    wcscpy_s(path + n, MAX_PATH - n, L"florida_boot.log");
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
    /* Give VIctory time to call victory_mod_init first. */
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
    /* Wait for larp to finish relocating and binding the title before hooking. */
    Sleep(3000);
    if (InterlockedExchange(&g_started, 1)) return 0;
    int rc = victory_mod_init(base, size, 1);
    boot_note("victory_mod_init returned %d", rc);
    if (rc != 0) return 0;
    uint32_t tls_idx = larp_title_tls_index();
    log_printf("larp: title at 0x%llx (0x%x bytes), TLS index %d; input hooks: keys %s, pads %s",
               (unsigned long long)base, size, tls_idx == ~0u ? -1 : (int)tls_idx, keys ? "on" : "NOT PLACED",
               pads ? "on" : "NOT PLACED");
    if (real_xi) CreateThread(NULL, 0, input_thread, NULL, 0, NULL);
    else log_printf("larp: no XInputGetState: menu input off");
    return 0;
}

void larp_attach(void) {
    HANDLE t = CreateThread(NULL, 0, boot_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
