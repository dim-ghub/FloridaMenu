/* Florida as a native PengVIn mod (ABI v1): the entry point, the tick, and input.
 *
 * The entry runs on PengVIn's loader thread before the title boots, so it only keeps the host
 * table, opens the log and arms the fault guard. Everything that reads or hooks the running
 * title (what victory_mod_init does under larp) waits for the first tick, which PengVIn calls
 * on the title's script thread. Input: the host's pad and key state go through the same
 * victory_mod_input filter larp's hooks used. */
#include <windows.h>
#include <stdlib.h>
#include "platform/pengvin/pengvin.h"
#include "core/game.h"
#include "core/log.h"
#include "features/features.h"
#include "ui/gfx.h"
#include "ui/hud.h"

#ifndef FLORIDA_VERSION
#define FLORIDA_VERSION "dev"
#endif
/* The only title build Florida's addresses are for: 1.0.2.1. */
#define TITLE_TIMESTAMP 1794606036u

/* data/anims.bin, built in (the Windows DLL carries it as a resource). */
__asm__(".section .rodata\n"
        ".balign 16\n"
        ".globl florida_anims_bin\n"
        ".hidden florida_anims_bin\n"
        "florida_anims_bin:\n"
        ".incbin \"" FLORIDA_SRC_DIR "/data/anims.bin\"\n"
        ".globl florida_anims_bin_end\n"
        ".hidden florida_anims_bin_end\n"
        "florida_anims_bin_end:\n"
        ".previous\n");

const pengvin_host_api_t *g_pv;
static char data_dir[1024];
static wchar_t data_dir_w[1024];
const char *pv_data_dir(void) { return data_dir; }
const wchar_t *pv_data_dir_w(void) { return data_dir_w; }

uintptr_t plat_title_tls_block(void) { return g_pv ? g_pv->memory.title_tls_block() : 0; }

uint32_t victory_mod_input(void *pads, uint32_t count, uint32_t connected, const uint8_t *keys, uint32_t key_count);
enum { SWALLOW_PADS = 1, SWALLOW_KEYS = 2 };

static volatile LONG swallow;
static volatile LONG64 pad_seen_ms;
static int started, failed;

static void host_log(pengvin_log_level_t level, const char *text) {
    pengvin_utf8_t m = {(const uint8_t *)text, strlen(text)};
    g_pv->log(g_pv->ctx, level, m);
}

/* Keys held now, as larp handed them over: no mouse buttons. */
static uint32_t held_keys(uint8_t *keys) {
    uint32_t n = 0;
    for (int vk = 7; vk < 255; vk++)
        if (g_pv->input.is_key_down((uint8_t)vk)) keys[n++] = (uint8_t)vk;
    return n;
}

static uint32_t run_input(pengvin_pad_t *pad, int connected) {
    uint8_t keys[256];
    uint32_t n = held_keys(keys);
    uint32_t r = victory_mod_input(pad, pad ? 1 : 0, connected ? 1 : 0, keys, n);
    InterlockedExchange(&swallow, (LONG)r);
    return r;
}

static uint32_t on_gamepad(uintptr_t user, uint32_t slot, bool connected, pengvin_pad_t *pad) {
    (void)user;
    if (!started || slot != 0 || !pad) return 0;
    InterlockedExchange64(&pad_seen_ms, (LONG64)GetTickCount64());
    return run_input(pad, connected) & SWALLOW_PADS ? UINT32_MAX : 0;
}

static bool on_key(uintptr_t user, uint8_t vk, bool down, uint16_t repeats, uint8_t modifiers) {
    (void)user, (void)vk, (void)down, (void)repeats, (void)modifiers;
    return started && (swallow & SWALLOW_KEYS) != 0;
}

static void start(void) {
    uintptr_t base = g_pv->title_base;
    size_t size = g_pv->title_image_size;
    log_printf("Florida %s (PengVIn mod): image 0x%llx, 0x%zx bytes", FLORIDA_VERSION, (unsigned long long)base, size);
    game_init(base, size);
    gfx_init(base);
    hud_install(base);
    features_install(base);
    started = 1;
}

static void on_tick(uintptr_t user, uint32_t frame, double dt, bool player_ready) {
    (void)user, (void)frame, (void)dt;
    if (failed) return;
    if (!started) {
        if (!player_ready) return;
        start();
    }
    /* No pad reports in (no controller): keys still drive the menu. */
    if ((LONG64)GetTickCount64() - pad_seen_ms > 100) run_input(NULL, 0);
    if (swallow) g_pv->input.block_title(g_pv->input.ctx, PENGVIN_BLOCK_KEYBOARD | PENGVIN_BLOCK_ALL_PAD);
    features_frame();
}

static void on_shutdown(uintptr_t user) {
    (void)user;
    log_printf("shutdown");
}

__attribute__((visibility("default"))) bool pengvin_mod_entry(const pengvin_host_api_t *host,
                                                            pengvin_mod_callbacks_t *callbacks) {
    if (!host || host->abi_version != PENGVIN_MOD_ABI_VERSION || host->size < sizeof(pengvin_host_api_t)) return false;
    g_pv = host;
    size_t n = host->data_dir.len < sizeof data_dir - 2 ? host->data_dir.len : sizeof data_dir - 2;
    memcpy(data_dir, host->data_dir.data, n);
    if (n && data_dir[n - 1] != '/') data_dir[n++] = '/';
    data_dir[n] = 0;
    MultiByteToWideChar(CP_UTF8, 0, data_dir, -1, data_dir_w, 1024);
    log_open(data_dir_w);
    if (host->title_timestamp != TITLE_TIMESTAMP) {
        log_printf("title build stamp %u is not 1.0.2.1 (%u): not starting", host->title_timestamp, TITLE_TIMESTAMP);
        host_log(PENGVIN_LOG_ERROR, "Florida needs the 1.0.2.1 title build");
        return false;
    }
    pv_guard_install(host->title_base, host->title_image_size);
    callbacks->user = 0;
    callbacks->tick = on_tick;
    callbacks->on_key = on_key;
    callbacks->on_gamepad = on_gamepad;
    callbacks->shutdown = on_shutdown;
    log_printf("Florida %s loaded by PengVIn; starting on the first tick with the player ready", FLORIDA_VERSION);
    host_log(PENGVIN_LOG_INFO, "Florida loaded");
    return true;
}
