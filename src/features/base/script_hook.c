typedef void (TITLE_ABI *handler_fn)(void *ctx);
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
    PV_TRY {
        note_thread();
        static int dog;
        if (!dog++) CloseHandle(CreateThread(NULL, 0, watchdog_thread, NULL, 0, NULL));
        g_tick_since = GetTickCount64();
        tick();
        g_tick_since = 0;
    } PV_EXCEPT(tick_filter(GetExceptionInformation())) {
        g_tick_since = 0;
        /* During self-test, skip up to 5 crashing tests instead of aborting the suite. */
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
    } PV_END
}

/* Debug override via florida_mode.txt: nohook, idle, ped, or full (default). */
enum { MODE_NOHOOK, MODE_IDLE, MODE_PED, MODE_FULL };
static int mode = MODE_FULL;

static int read_mode(void) {
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sflorida_mode.txt", log_dir());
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

/* Current script thread (TLS +0x1478) and its id ([thread+8]+0x348), or 0. */
static uint32_t script_thread_id(uintptr_t *thread_out) {
    if (thread_out) *thread_out = 0;
    uintptr_t block = plat_title_tls_block(), thr = 0, ctx = 0;
    uint32_t id = 0;
    if (!block) return 0;
    if (!mem_read(block + 0x1478, &thr, 8)) return 0;
    if (thread_out) *thread_out = thr;
    if (thr < 0x10000 || thr > 0x00007fffffffffffULL) return 0;
    if (!mem_read(thr + 8, &ctx, 8)) return 0;
    if (ctx < 0x10000 || ctx > 0x00007fffffffffffULL) return 0;
    if (!mem_read(ctx + 0x348, &id, 4)) return 0;
    return id;
}

static void note_thread(void) {
    static uint32_t seen[32];
    static int n;
    uintptr_t thr;
    uint32_t id = script_thread_id(&thr);
    for (int i = 0; i < n; i++)
        if (seen[i] == id) return;
    if (n >= 32) return;
    seen[n++] = id;
    log_printf("features: tick in script thread %p id %u (#%d seen)", (void *)thr, id, n);
}

/* One script tick: from the PLAYER_PED_ID hook (larp, VIctory) or PengVIn's tick callback. */
void features_frame(void) {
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
        safe_preview(); /* runs once per frame flip */
        InterlockedExchange(&busy, 0);
    }
}

static TITLE_ABI void script_hook(void *ctx) {
    features_frame();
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
#ifdef FLORIDA_PENGVIN
    /* PengVIn calls features_frame from its tick on the script thread: no hook needed. */
    (void)script_hook;
    find_rows();
    pv_register_install();
    log_printf("features: ticking from the PengVIn host");
    return;
#endif
    static const uint8_t head[14] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xce};
    void *tramp = hook_code(nat_handler(N_PLAYER_PED_ID), head, sizeof head, (const void *)script_hook);
    if (!tramp) {
        log_printf("features: PLAYER_PED_ID not hooked; rows stay off");
        return;
    }
    ppid_orig = (handler_fn)tramp;
    nat_set_handler(N_PLAYER_PED_ID, (uintptr_t)tramp); /* our own calls skip the hook */
    find_rows();
    pv_register_install();
    log_printf("features: script hook on PLAYER_PED_ID");
}
