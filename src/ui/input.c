/* Pad and keyboard input, through VIctory's victory_mod_input export.
 *
 * VIctory calls it on its input thread about every 8 ms with the host pads
 * and the keys held down, before the game sees them. Presses turn into menu
 * keys (menu.c); while the menu is open the game gets neutral pads and no
 * keys, and it keeps getting none until everything is let go after closing,
 * so the button that closed the menu doesn't reach the game.
 *
 * Open / close: RB + D-pad right on a pad, or F4.
 * In the menu: D-pad or arrows / numpad 8 2 4 6 move, A / Enter / numpad 5
 * selects, B / Backspace / Escape / numpad 0 goes back.
 *
 * Testing: a file leonida_keys.txt next to the DLL is read and deleted; each
 * word in it (toggle up down left right select back) is one menu key. That
 * drives the menu without sending keystrokes to the desktop. Words
 * "pad:a pad:b pad:x pad:y pad:menu pad:view pad:up pad:down pad:left
 * pad:right" press that button for the game itself (on pad slot 0, 150 ms
 * each with 350 ms between), and "wait" leaves a 1 s gap: this gets the game
 * past its title screens without anyone at the pad.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ui/input.h"
#include "core/log.h"
#include "ui/menu.h"

typedef struct mod_pad {
    uint32_t buttons;
    float left_trigger, right_trigger;
    float left_x, left_y, right_x, right_y;
} mod_pad;

enum {
    PAD_A = 0x4,
    PAD_B = 0x8,
    PAD_UP = 0x40,
    PAD_DOWN = 0x80,
    PAD_LEFT = 0x100,
    PAD_RIGHT = 0x200,
    PAD_RB = 0x800,
    SWALLOW_PADS = 1,
    SWALLOW_KEYS = 2,
};

/* Logical buttons, from pads and keys together. */
enum {
    B_UP = 1,
    B_DOWN = 2,
    B_LEFT = 4,
    B_RIGHT = 8,
    B_SELECT = 0x10,
    B_BACK = 0x20,
    B_COMBO = 0x40, /* the open buttons held (RB + right unless Settings changed them) */
    B_F4 = 0x80,
};

/* Settings > "Open menu: left / right button" (PS5 0x34 rows 12 / 13, lists
 * 0x160c10 / 0x160be0): the pad bits both held open and close the menu.
 * The triggers count as pressed past half way (bits of their own). */
enum { PAD_LT_BIT = 0x40000000, PAD_RT_BIT = 0x80000000u };
static volatile LONG open_combo = 0x800 | 0x200; /* RB + D-pad right */
void input_set_open_buttons(int left, int right) {
    static const uint32_t l[7] = {0x200, 0x100, 0x40, 0x80, 0x400, PAD_LT_BIT, 0x1000}; /* Right Left Up Down LB LT L3 */
    static const uint32_t r[5] = {0x2000, 0x800, PAD_RT_BIT, 0x10, 0x20};                /* R3 RB RT X Y */
    uint32_t c = (left >= 0 && left < 7 ? l[left] : l[0]) | (right >= 0 && right < 5 ? r[right] : r[1]);
    InterlockedExchange(&open_combo, (LONG)c);
}
uint32_t input_open_buttons(void) { return (uint32_t)open_combo; }

#define REPEAT_DELAY 350
#define REPEAT_EVERY 90

static uint32_t from_keys(const uint8_t *keys, uint32_t n) {
    uint32_t b = 0;
    for (uint32_t i = 0; i < n; i++) {
        switch (keys[i]) {
        case VK_UP:
        case VK_NUMPAD8:
            b |= B_UP;
            break;
        case VK_DOWN:
        case VK_NUMPAD2:
            b |= B_DOWN;
            break;
        case VK_LEFT:
        case VK_NUMPAD4:
            b |= B_LEFT;
            break;
        case VK_RIGHT:
        case VK_NUMPAD6:
            b |= B_RIGHT;
            break;
        case VK_RETURN:
        case VK_NUMPAD5:
            b |= B_SELECT;
            break;
        case VK_BACK:
        case VK_ESCAPE:
        case VK_NUMPAD0:
            b |= B_BACK;
            break;
        case VK_F4:
            b |= B_F4;
            break;
        }
    }
    return b;
}

/* A key as typed text (menu_text_input), 0 for none. */
static int vk_char(int vk, int shift) {
    if (vk >= 'A' && vk <= 'Z') return shift ? vk : vk + 32;
    if (vk >= '0' && vk <= '9') return vk;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return '0' + vk - VK_NUMPAD0;
    switch (vk) {
    case VK_SPACE: return ' ';
    case VK_OEM_MINUS: return shift ? '_' : '-';
    case VK_SUBTRACT: return '-';
    case VK_OEM_PERIOD: case VK_DECIMAL: return '.';
    case VK_OEM_2: case VK_DIVIDE: return '/';
    case VK_OEM_5: return '\\';
    case VK_BACK: return '\b';
    case VK_RETURN: return '\r';
    case VK_ESCAPE: return 27;
    }
    return 0;
}

static uint32_t from_pad(uint32_t p) {
    uint32_t b = 0;
    if (p & PAD_UP) b |= B_UP;
    if (p & PAD_DOWN) b |= B_DOWN;
    if (p & PAD_LEFT) b |= B_LEFT;
    if (p & PAD_RIGHT) b |= B_RIGHT;
    if (p & PAD_A) b |= B_SELECT;
    if (p & PAD_B) b |= B_BACK;
    uint32_t c = (uint32_t)open_combo;
    if ((p & c) == c) b |= B_COMBO;
    return b;
}

/* Game presses from the test file: buttons to hold and when. */
#define PAD_QUEUE 64
static struct {
    uint32_t buttons; /* 0: a pause */
    ULONGLONG ms;
} pad_queue[PAD_QUEUE];
static int pad_head, pad_count;
static ULONGLONG pad_until;
static uint32_t pad_now;

static void queue_pad(uint32_t buttons, ULONGLONG ms) {
    if (pad_count < PAD_QUEUE) {
        pad_queue[(pad_head + pad_count) % PAD_QUEUE].buttons = buttons;
        pad_queue[(pad_head + pad_count) % PAD_QUEUE].ms = ms;
        pad_count++;
    }
}

static uint32_t injected_pad(void) {
    ULONGLONG t = GetTickCount64();
    if (t < pad_until) return pad_now;
    if (!pad_count) return pad_now = 0;
    pad_now = pad_queue[pad_head].buttons;
    pad_until = t + pad_queue[pad_head].ms;
    pad_head = (pad_head + 1) % PAD_QUEUE;
    pad_count--;
    return pad_now;
}

static void test_keys(void) {
    static ULONGLONG next;
    ULONGLONG t = GetTickCount64();
    if (t < next) return;
    next = t + 250;
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_keys.txt", log_dir());
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    char buf[1024];
    DWORD n = 0;
    ReadFile(f, buf, sizeof buf - 1, &n, NULL);
    CloseHandle(f);
    DeleteFileW(path);
    buf[n] = 0;
    static const struct { const char *word; enum menu_key key; } words[] = {
        {"toggle", KEY_TOGGLE}, {"up", KEY_UP},         {"down", KEY_DOWN}, {"left", KEY_LEFT},
        {"right", KEY_RIGHT},   {"select", KEY_SELECT}, {"back", KEY_BACK},
    };
    static const struct { const char *word; uint32_t bit; } pad_words[] = {
        {"pad:menu", 0x1}, {"pad:view", 0x2}, {"pad:a", PAD_A}, {"pad:b", PAD_B}, {"pad:x", 0x10}, {"pad:y", 0x20},
        {"pad:up", PAD_UP}, {"pad:down", PAD_DOWN}, {"pad:left", PAD_LEFT}, {"pad:right", PAD_RIGHT},
    };
    char copy[1024];
    strcpy_s(copy, sizeof copy, buf);
    char *ctx = NULL;
    for (char *w = strtok_s(copy, " \t\r\n", &ctx); w; w = strtok_s(NULL, " \t\r\n", &ctx)) {
        for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
            if (!strcmp(w, words[i].word)) menu_key(words[i].key);
        for (size_t i = 0; i < sizeof pad_words / sizeof pad_words[0]; i++)
            if (!strcmp(w, pad_words[i].word)) {
                queue_pad(pad_words[i].bit, 150);
                queue_pad(0, 350);
            }
        if (!strcmp(w, "wait")) queue_pad(0, 1000);
        if (!strncmp(w, "type:", 5)) /* '+' stands for a space */
            for (const char *c = w + 5; *c; c++) menu_text_input(*c == '+' ? ' ' : *c);
        if (!strcmp(w, "enter")) menu_text_input('\r');
    }
    log_printf("input: test keys \"%s\" done", buf);
}

static SRWLOCK pad_lock = SRWLOCK_INIT;
static game_pad pad_seen;
static volatile LONG hold_move;
static game_pad test_pad;
static ULONGLONG test_pad_until;

void input_game_pad(game_pad *out) {
    AcquireSRWLockShared(&pad_lock);
    *out = pad_seen;
    ReleaseSRWLockShared(&pad_lock);
}

void input_hold_move(int on) { InterlockedExchange(&hold_move, on); }
int input_holding_move(void) { return hold_move != 0; }

static volatile LONG press_buttons;
static volatile LONG64 press_until;

void input_press_game(uint32_t buttons, int ms) {
    InterlockedExchange(&press_buttons, (LONG)buttons);
    InterlockedExchange64(&press_until, (LONG64)(GetTickCount64() + (ULONGLONG)ms));
}

static volatile LONG64 rt_until, lt_until;
static volatile LONG hotkeys_pressed;

uint32_t input_take_hotkeys(void) { return (uint32_t)InterlockedExchange(&hotkeys_pressed, 0); }

void input_press_triggers(int lt_ms, int rt_ms) {
    ULONGLONG t = GetTickCount64();
    /* a negative time leaves that trigger as it is */
    if (lt_ms >= 0) InterlockedExchange64(&lt_until, lt_ms > 0 ? (LONG64)(t + (ULONGLONG)lt_ms) : 0);
    if (rt_ms >= 0) InterlockedExchange64(&rt_until, rt_ms > 0 ? (LONG64)(t + (ULONGLONG)rt_ms) : 0);
}

void input_test_pad(float lx, float ly, uint32_t buttons, int ms) {
    AcquireSRWLockExclusive(&pad_lock);
    test_pad.lx = lx, test_pad.ly = ly, test_pad.buttons = buttons;
    test_pad_until = GetTickCount64() + (ULONGLONG)ms;
    ReleaseSRWLockExclusive(&pad_lock);
}

/* The keyboard as a pad: WASD moves, Q / E down / up (LB / RB), Shift fast (L3). */
static void keys_as_pad(const uint8_t *keys, uint32_t n, game_pad *g) {
    for (uint32_t i = 0; i < n; i++) switch (keys[i]) {
        case 'W': g->ly = 1; break;
        case 'S': g->ly = -1; break;
        case 'A': g->lx = -1; break;
        case 'D': g->lx = 1; break;
        case 'Q': g->buttons |= GP_LB; break;
        case 'E': g->buttons |= GP_RB; break;
        case 0xA0: case 0xA1: case 0x10: g->buttons |= GP_L3; break;
        }
}

__declspec(dllexport) uint32_t victory_mod_input(mod_pad *pads, uint32_t count, uint32_t connected,
                                                 const uint8_t *keys, uint32_t key_count) {
    static uint32_t held;
    static ULONGLONG repeat_at;
    static int draining; /* closed, waiting for everything to be let go */
    static int said;

    if (!said) {
        said = 1;
        log_printf("input: filter called (%u pad slots, connected 0x%x)", count, connected);
        char e1[128] = "", e2[128] = "";
        GetEnvironmentVariableA("VICTORY_KEYS", e1, sizeof e1);
        GetEnvironmentVariableA("VICTORY_KEYS_FILE", e2, sizeof e2);
        log_printf("input: env VICTORY_KEYS=\"%s\" VICTORY_KEYS_FILE=\"%s\"", e1, e2);
    }
    {
        /* What reaches us, whenever it changes: pads connected, slot 0's
         * buttons, the first key held. */
        static uint32_t last_c = ~0u, last_b = ~0u, last_k = ~0u;
        uint32_t b0 = (connected & 1) ? pads[0].buttons : 0, k0 = key_count ? keys[0] | key_count << 8 : 0;
        if (connected != last_c || b0 != last_b || k0 != last_k) {
            last_c = connected, last_b = b0, last_k = k0;
            log_printf("input: connected 0x%x pad0 0x%x keys %u (first 0x%02x)", connected, b0, key_count,
                       key_count ? keys[0] : 0);
        }
    }
    test_keys();
    uint32_t now = from_keys(keys, key_count);
    uint32_t raw_pads = 0;
    for (uint32_t i = 0; i < count; i++)
        if (connected >> i & 1) {
            now |= from_pad(pads[i].buttons | (pads[i].left_trigger > 0.5f ? PAD_LT_BIT : 0) |
                            (pads[i].right_trigger > 0.5f ? PAD_RT_BIT : 0));
            raw_pads |= pads[i].buttons;
        }
    uint32_t pressed = now & ~held;
    ULONGLONG t = GetTickCount64();
    int was_open = menu_is_open();
    int typing = menu_typing();
    {
        /* Text entry: each newly pressed key as a character. */
        static uint8_t prev[256];
        uint8_t cur[256] = {0};
        for (uint32_t i = 0; i < key_count; i++) cur[keys[i]] = 1;
        if (typing) {
            int shift = cur[VK_LSHIFT] || cur[VK_RSHIFT];
            for (int vk = 0; vk < 256; vk++)
                if (cur[vk] && !prev[vk]) {
                    int c = vk_char(vk, shift);
                    if (c) menu_text_input(c);
                }
        }
        memcpy(prev, cur, sizeof prev);
    }

    if (pressed & (B_COMBO | B_F4)) {
        menu_key(KEY_TOGGLE);
    } else if (was_open && !typing) {
        if (pressed & B_SELECT) menu_key(KEY_SELECT);
        if (pressed & B_BACK) menu_key(KEY_BACK);
        uint32_t dirs = now & (B_UP | B_DOWN | B_LEFT | B_RIGHT);
        uint32_t fire = pressed & dirs;
        if (fire) {
            repeat_at = t + REPEAT_DELAY;
        } else if (dirs && t >= repeat_at) {
            fire = dirs;
            repeat_at = t + REPEAT_EVERY;
        }
        if (fire & B_UP) menu_key(KEY_UP);
        if (fire & B_DOWN) menu_key(KEY_DOWN);
        if (fire & B_LEFT) menu_key(KEY_LEFT);
        if (fire & B_RIGHT) menu_key(KEY_RIGHT);
    }
    held = now;

    uint32_t inject = injected_pad();
    if ((LONG64)GetTickCount64() < press_until) inject |= (uint32_t)press_buttons;
    if (inject && count) pads[0].buttons |= inject;
    if (count && (LONG64)GetTickCount64() < lt_until) pads[0].left_trigger = 1.0f;
    if (count && (LONG64)GetTickCount64() < rt_until) pads[0].right_trigger = 1.0f;
    {
        /* Hotkeys (as the PS5): with the menu closed and R3 (right stick
         * click) held, a newly pressed D-pad / X / Y / B / A / LB / RB is
         * queued by its index in the Hotkeys page's option list. */
        static const uint32_t hk_bits[10] = {PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, 0x10, 0x20, PAD_B, PAD_A, 0x400, PAD_RB};
        static uint32_t hk_prev;
        uint32_t b = count && (connected & 1) ? pads[0].buttons : 0;
        if (!was_open && !menu_is_open() && (b & 0x2000))
            for (int i = 0; i < 10; i++)
                if ((b & hk_bits[i]) && !(hk_prev & hk_bits[i])) InterlockedOr(&hotkeys_pressed, 1 << i);
        hk_prev = b;
    }

    int open = menu_is_open();
    {
        game_pad g = {0};
        for (uint32_t i = 0; i < count; i++)
            if (connected >> i & 1) {
                g.lx = pads[i].left_x, g.ly = pads[i].left_y, g.rx = pads[i].right_x, g.ry = pads[i].right_y;
                g.buttons = pads[i].buttons;
                g.lt = pads[i].left_trigger, g.rt = pads[i].right_trigger;
                break;
            }
        if (!open) keys_as_pad(keys, key_count, &g);
        /* VIctory hands mods only real controllers; with mouse and keyboard
         * aiming (right button) and firing (left button) reach the title as a
         * separate pad, so read the buttons here, while the game has focus. */
        if (!open) {
            HWND fg = GetForegroundWindow();
            DWORD pid = 0;
            if (fg) GetWindowThreadProcessId(fg, &pid);
            if (pid == GetCurrentProcessId()) {
                if ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) && g.lt < 1.0f) g.lt = 1.0f;
                if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) && g.rt < 1.0f) g.rt = 1.0f;
            }
        }
        AcquireSRWLockExclusive(&pad_lock);
        if (GetTickCount64() < test_pad_until) g = test_pad;
        pad_seen = open ? (game_pad){0} : g;
        ReleaseSRWLockExclusive(&pad_lock);
        if (hold_move && !open)
            for (uint32_t i = 0; i < count; i++) {
                pads[i].left_x = pads[i].left_y = 0;
                pads[i].buttons &= ~(uint32_t)(GP_LB | GP_RB | GP_L3);
            }
    }
    if (open || was_open) draining = 1;
    if (draining && !open && !now && !raw_pads && !key_count) draining = 0;
    return (open || draining) ? SWALLOW_PADS | SWALLOW_KEYS : 0;
}
