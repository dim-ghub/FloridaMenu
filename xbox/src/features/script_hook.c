/* Part of features.c, compiled only through it: the script hook, safe_tick, features_install. */
/* --- the hook ------------------------------------------------------------- */

typedef void (*handler_fn)(void *ctx);
static handler_fn ppid_orig;
static volatile LONG busy;
static ULONGLONG last;
static int broken;

static int tick_filter(EXCEPTION_POINTERS *e) {
    uintptr_t at = (uintptr_t)e->ExceptionRecord->ExceptionAddress;
    HMODULE self = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)tick_filter, &self);
    log_printf("features: exception 0x%08lx at %p (game rva %llx, dll rva %llx), reading %llx", e->ExceptionRecord->ExceptionCode,
               (void *)at, (unsigned long long)(at - g_image_base), (unsigned long long)(at - (uintptr_t)self),
               (unsigned long long)(e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0));
    return EXCEPTION_EXECUTE_HANDLER;
}

static void note_thread(void);

static void safe_tick(void) {
    __try {
        note_thread();
        static int dog;
        if (!dog++) CloseHandle(CreateThread(NULL, 0, watchdog_thread, NULL, 0, NULL));
        g_tick_since = GetTickCount64();
        tick();
        g_tick_since = 0;
    } __except (tick_filter(GetExceptionInformation())) {
        g_tick_since = 0;
        /* during a self-test run: fail that test and go on with the next
         * (up to 5 times), so one crash doesn't hide every later result */
        static int test_exceptions;
        if (st.at < st.count && test_exceptions++ < 5) {
            log_printf("selftest: %s FAIL exception in the script tick at step %d", test_names[st.queue[st.at]], st.step);
            st.failed++;
            st.at++;
            st.step = 0;
            st.wake = GetTickCount64() + 1000;
            return;
        }
        broken = 1;
        log_printf("features: exception in the script tick; rows switched off (test %s step %d)",
                   st.count && st.at <= st.count ? test_names[st.queue[st.at < st.count ? st.at : st.count - 1]] : "-", st.step);
    }
}

/* For crash hunting, leonida_mode.txt next to the DLL picks how much runs:
 * "nohook" (no script hook), "idle" (hook that only passes the call on),
 * "ped" (tick that only asks for the player's ped), anything else or no
 * file: everything. */
enum { MODE_NOHOOK, MODE_IDLE, MODE_PED, MODE_FULL };
static int mode = MODE_FULL;

static int read_mode(void) {
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_mode.txt", log_dir());
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return MODE_FULL;
    char b[32] = {0};
    DWORD n = 0;
    ReadFile(f, b, sizeof b - 1, &n, NULL);
    CloseHandle(f);
    if (!strncmp(b, "nohook", 6)) return MODE_NOHOOK;
    if (!strncmp(b, "idle", 4)) return MODE_IDLE;
    if (!strncmp(b, "ped", 3)) return MODE_PED;
    return MODE_FULL;
}

/* The script thread the game is running (its TLS block, +0x1478, as the
 * game's async natives read it at 0x192cfcb) and that thread's id
 * ([thread+8]+0x348); 0 when none. */
static uint32_t script_thread_id(uintptr_t *thread_out) {
    /* (slot 0 under VIctory; larp gives the title its own TLS index) */
    uintptr_t *tls = (uintptr_t *)__readgsqword(0x58);
    uint32_t slot = larp_title_tls_index();
    uintptr_t block = tls ? tls[slot] : 0;
    uintptr_t thr = block ? *(uintptr_t *)(block + 0x1478) : 0;
    if (thread_out) *thread_out = thr;
    if (thr < 0x10000 || thr > 0x00007fffffffffffULL) return 0;
    uintptr_t ctx = *(uintptr_t *)(thr + 8);
    if (ctx < 0x10000 || ctx > 0x00007fffffffffffULL) return 0;
    return *(uint32_t *)(ctx + 0x348);
}

static void note_thread(void) {
    static uint32_t seen[32];
    static int n;
    uintptr_t thr;
    uint32_t id = script_thread_id(&thr);
    for (int i = 0; i < n; i++)
        if (seen[i] == id) return;
    if (n < 32) seen[n++] = id;
    log_printf("features: tick in script thread %p id %u (#%d seen)", (void *)thr, id, n);
}

static void script_hook(void *ctx) {
    if (mode == MODE_PED && InterlockedCompareExchange(&busy, 1, 0) == 0) {
        ULONGLONG now = GetTickCount64();
        if (now - last >= 15) {
            last = now;
            nat_ref p = nat_player_ped();
            if (p.a && ticks++ == 0) log_printf("features: first tick (ped mode)");
        }
        InterlockedExchange(&busy, 0);
    } else if (mode == MODE_FULL && !broken && InterlockedCompareExchange(&busy, 1, 0) == 0) {
        ULONGLONG now = GetTickCount64();
        if (now - last >= 15) {
            last = now;
            safe_tick();
        }
        safe_preview(); /* once a frame: the side panel picture */
        InterlockedExchange(&busy, 0);
    }
    ppid_orig(ctx);
}

void features_install(uintptr_t base) {
    game_base = base;
    if (nat_init(base) < N_COUNT) log_printf("features: rows whose natives didn't check out do nothing");
    if (!nat_ok(N_PLAYER_PED_ID)) {
        log_printf("features: PLAYER_PED_ID didn't check out; rows stay off");
        return;
    }
    mode = read_mode();
    static const char *const names[] = {"nohook", "idle", "ped", "full"};
    log_printf("features: mode %s", names[mode]);
    if (mode == MODE_NOHOOK) return;
    static const uint8_t head[14] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xce};
    void *tramp = hook_code(nat_handler(N_PLAYER_PED_ID), head, sizeof head, (const void *)script_hook);
    if (!tramp) {
        log_printf("features: PLAYER_PED_ID not hooked; rows stay off");
        return;
    }
    ppid_orig = (handler_fn)tramp;
    nat_set_handler(N_PLAYER_PED_ID, (uintptr_t)tramp); /* our own calls skip the hook */
    find_rows();
    log_printf("features: script hook on PLAYER_PED_ID");
}
