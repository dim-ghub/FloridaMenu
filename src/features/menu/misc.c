/* Part of features.c, compiled only through it: Screen effects, notifications, menu sounds, View & Camera, menu time. */
/* 0x23 Screen effects: the PS5 category (row arg) -> its timecycle modifiers. */
static const char *effect_labels[EFFECT_COUNT];
static int fill_effects(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= EFFECT_CATS) return 0;
    const list_cat *c = &effect_cats[arg];
    for (int i = 0; i < c->count; i++) effect_labels[i] = effects[c->first + i].name;
    *title = c->name;
    *labels = effect_labels;
    *base = c->first;
    return c->count;
}

/* As the PS5 (menu_main.c, DAT_001bad48): the modifier by hash, full strength. */
static void effect_apply(int idx, char *note, size_t n) {
    if (idx < 0 || idx >= EFFECT_COUNT) return;
    nat_call(N_SET_TIMECYCLE_MODIFIER_HASH, (uint64_t[1]){effects[idx].hash}, 1, NULL);
    set_float(N_SET_TIMECYCLE_MODIFIER_STRENGTH, 1.0f);
    _snprintf_s(note, n, _TRUNCATE, "Effect: %s", effects[idx].name);
}

/* ---- Re-examined blocked rows (2026-12-10) ----
 *
 * Notification page 0x15 (PS5 menu_main.c ~1575-1660). The PS5 menu calls
 * the game's UI message functions on the manager at PS5 [0xb3b1b18]. Xbox
 * counterparts, matched by the hashes they write and the message type each
 * posts through image+0x1ca1cd0(mgr, type, msg) (PS5 0x25cc510):
 *   help        PS5 0x5712040(mgr, text)   -> 0x225ca60(mgr, text)  (hash 0xede11bcf)
 *   timed help  its body, seconds given    -> 0x225caa0(mgr, float s, text)
 *   ticker      PS5 0x5712b80(mgr, text)   -> 0x5a79f60(mgr, text)  (hash 0xbc0debb4)
 *   toast       PS5 0x5712bc0, type 0xc    -> 0x225cfc0(mgr, msg)
 *   banner      PS5 0x5711eb0, type 3      -> 0x225c8c0(mgr, msg)
 *   central     PS5 0x5711c60, type 1      -> 0x225c6f0(mgr, msg)
 *   manager [image+0x78aef28], read by the getter 0x1268f0 every game caller
 *   of these uses (e.g. the cheat ticker 0x3011b60).
 *   objective   PS5 0x367a5c0 on [0xc71fce0] -> 0x1504870(mgr, text) on
 *   [image+0x9e24de8] (getter 0x5809fc0): what native 0xBB8C275AF34A2E1E does
 *   after unwrapping its script string; then UILOG_PRINT_CACHED_OBJECTIVE(0).
 *   clear       natives 0xD462AAF772414BFB(4) and 0xD884BE07200F2BE8().
 * Message records: the PS5 offsets + 8 from +0x28 on (the Xbox build doesn't
 * reuse the base's tail padding): +0x34 hash, +0x48 type, +0x4c seconds (the
 * Xbox base init 0x587b240 writes the type there); toast +0x85 = 1 and +0x88 =
 * 0x0fffffff (the toast init 0x587b200 writes both), +0x98 / +0xa8 the two
 * lines (the game's toast caller 0x2957d10 writes them there); banner +0x60
 * text, +0x68 hash; central +0x60 title, +0x68 text. The post copies the
 * record and duplicates its strings, so a zeroed stack record does, as the
 * PS5 menu's. The posts return the message id (0 = refused). */
static const struct {
    uint32_t rva;
    int n;
    uint8_t b[20];
} nt_code[] = {
    {0x1268f0, 8, {0x48, 0x8b, 0x05, 0x31, 0x86, 0x78, 0x07, 0xc3}},
    {0x225ca60, 20, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xcf, 0x48, 0x89, 0xd1, 0x48, 0x89, 0xd6,
                     0xe8, 0x2c, 0xd5, 0x81, 0x03}},
    {0x225caa0, 20, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0xa8, 0x00, 0x00, 0x00, 0xc5, 0xf8, 0x29,
                     0xb4, 0x24, 0x90, 0x00, 0x00}},
    {0x5a79f60, 20, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xcf, 0x48, 0x89, 0xd1, 0x48, 0x89, 0xd6,
                     0xe8, 0x2c, 0x00, 0x00, 0x00}},
    {0x225cfc0, 20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0xb9, 0xc8, 0x00, 0x00, 0x00,
                     0x48, 0x89, 0xd7, 0xe8, 0x59}},
    {0x225c8c0, 20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0xb9, 0x80, 0x00, 0x00, 0x00,
                     0x48, 0x89, 0xd7, 0xe8, 0x59}},
    {0x225c6f0, 20, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0xb9, 0x70, 0x00, 0x00, 0x00,
                     0x48, 0x89, 0xd7, 0xe8, 0x29}},
    {0x5809fc0, 8, {0x48, 0x8b, 0x05, 0x21, 0xae, 0x61, 0x04, 0xc3}},
    {0x1504870, 20, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x44, 0x24, 0x20, 0x48, 0x8d, 0xb9, 0x30,
                     0x01, 0x00, 0x00, 0x48, 0x89}},
};
enum { NT_MGR, NT_HELP, NT_HELP_T, NT_TICK, NT_TOAST, NT_BANNER, NT_CENTRAL, NT_OBJ_MGR, NT_OBJ };
#define NT_MGR_RVA 0x78aef28
#define NT_OBJ_MGR_RVA 0x9e24de8

static int nt_ok(void) {
    static int ok = -1;
    if (ok < 0) {
        ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof nt_code / sizeof nt_code[0]); i++) {
            uint8_t c[20];
            ok = mem_read(g_image_base + nt_code[i].rva, c, (size_t)nt_code[i].n) && !memcmp(c, nt_code[i].b, (size_t)nt_code[i].n);
            if (!ok) log_printf("features: notification code at 0x%x isn't the expected one", nt_code[i].rva);
        }
    }
    return ok;
}

static void *nt_mgr(uint32_t rva) {
    uintptr_t m = 0;
    if (!nt_ok() || !mem_read(g_image_base + rva, &m, 8)) return NULL;
    return (void *)m;
}

static void *nt_fn(int i) { return (void *)(g_image_base + nt_code[i].rva); }

/* Row kind (0 help .. 9 clear, the page's order); returns the posted
 * message id where the game gives one, 1 for the rest, 0 when nothing ran. */
static int nt_show(int kind, const char *text, const char *text2) {
    void *m = nt_mgr(NT_MGR_RVA);
    if (kind == 9) {
        nat_call(N_UI_CLEAR_MESSAGES_OF_TYPE, (uint64_t[1]){4}, 1, NULL);
        nat_call(N_UI_CLEAR_OBJECTIVE, NULL, 0, NULL);
        return nat_ok(N_UI_CLEAR_MESSAGES_OF_TYPE) && nat_ok(N_UI_CLEAR_OBJECTIVE);
    }
    if (kind == 8) {
        void *om = nt_mgr(NT_OBJ_MGR_RVA);
        if (!om) return 0;
        ((void (*)(void *, const char *))nt_fn(NT_OBJ))(om, text);
        nat_call(N_UILOG_PRINT_CACHED_OBJECTIVE, (uint64_t[1]){0}, 1, NULL);
        return 1;
    }
    if (!m) return 0;
    if (kind == 0) return ((void (*)(void *, const char *))nt_fn(NT_HELP))(m, text), 1;
    if (kind == 1) return ((void (*)(void *, float, const char *))nt_fn(NT_HELP_T))(m, 10.0f, text), 1;
    if (kind == 2) return ((void (*)(void *, const char *))nt_fn(NT_TICK))(m, text), 1;
    _Alignas(16) uint8_t rec[0xd0];
    memset(rec, 0, sizeof rec);
    int fn;
    if (kind >= 3 && kind <= 5) { /* toast, skinny, special: PS5 type 0xc, 8 s */
        static const uint32_t hash[3] = {0x33104e7c, 0xfdeccf42, 0x9840eeb7};
        *(uint32_t *)(rec + 0x34) = hash[kind - 3];
        *(uint32_t *)(rec + 0x48) = 0xc;
        *(float *)(rec + 0x4c) = 8.0f;
        rec[0x85] = 1;
        *(uint64_t *)(rec + 0x88) = 0x0fffffff;
        *(const char **)(rec + 0x98) = text;
        *(const char **)(rec + 0xa8) = text2;
        fn = NT_TOAST;
    } else if (kind == 6) { /* banner: type 3, 6 s */
        *(uint32_t *)(rec + 0x48) = 3;
        *(float *)(rec + 0x4c) = 6.0f;
        *(const char **)(rec + 0x60) = text;
        *(uint32_t *)(rec + 0x68) = 0x6ed20db5;
        fn = NT_BANNER;
    } else if (kind == 7) { /* central: type 1, 6 s */
        *(uint32_t *)(rec + 0x48) = 1;
        *(float *)(rec + 0x4c) = 6.0f;
        *(const char **)(rec + 0x60) = text2;
        *(const char **)(rec + 0x68) = text;
        fn = NT_CENTRAL;
    } else {
        return 0;
    }
    return ((int (*)(void *, void *))nt_fn(fn))(m, rec);
}

/* Menu sounds. The PS5 menu queues an index (FUN_001391a1) into its table
 * at 0x1896b0 and plays it with game_2312970(-100.0f, &[0xd12ad40], sound,
 * set 0xc39b8368, 0, 0). Xbox: image+0x1d28d60(&[image+0xab43450], sound,
 * set, u8 0, u8 0, float -100.0f), matched by the game's own callers that
 * play the same sounds on the same object (PS5 0x2f0f8f4 sound 0x70c0eb35
 * set 0xc39b8368 / Xbox 0x1248080, PS5 0x2310722 0x4717a05e / Xbox 0x172f). */
#define SND_PLAY_RVA 0x1d28d60
#define SND_OBJ_RVA 0xab43450
static int snd_play(uint32_t sound) {
    static const uint8_t head[20] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                     0x55, 0x53, 0x48, 0x81, 0xec, 0x48, 0x04, 0x00, 0x00, 0xc5};
    static int ok = -1;
    if (ok < 0) {
        uint8_t c[20];
        ok = g_image_base && mem_read(g_image_base + SND_PLAY_RVA, c, sizeof c) && !memcmp(c, head, sizeof c);
        if (!ok) log_printf("features: the sound function isn't the expected one");
    }
    if (!ok || !sound) return 0;
    typedef void (*play_fn)(void *obj, uint32_t sound, uint32_t set, uint8_t a, uint8_t b, float vol);
    ((play_fn)(g_image_base + SND_PLAY_RVA))((void *)(g_image_base + SND_OBJ_RVA), sound, 0xc39b8368u, 0, 0, -100.0f);
    return 1;
}

static void rx_tick(void) {
    static int last;
    int pick = r.w_clouds >= 0 ? menu_get(PG_WEATHER, r.w_clouds) : 0;
    if (pick || last) clouds_apply(pick); /* every tick while on: the game moves between weathers */
    last = pick;
}

/* Returns 1 when it handled the event. */
static int rx_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    (void)ped;
    if (e->page == PG_PREVIEW && e->row == r.pv_act && r.pv_act >= 0) {
        /* PS5 row kind 0x30000: sound 3 of the table (0x45021b6f) */
        if (!snd_play(0x45021b6fu)) _snprintf_s(note, n, _TRUNCATE, "The game's sound function wasn't found");
        return 1;
    }
    if (e->page == PG_NOTIFY) {
        static const struct {
            const char *a, *b;
        } txt[10] = {
            {"Leonida help text ~BLIP_EMOJI_THUMBS_UP~~n~Press ~INPUT_FRONTEND_ACCEPT~ ~o~orange~s~ ~b~bold~b~", NULL},
            {"Leonida timed help: 10 s ~BLIP_EMOJI_FIRE~", NULL},
            {"Leonida ticker: our own text in the game feed", NULL},
            {"Leonida toast", "Second line ~INPUT_FRONTEND_ACCEPT~ ~BLIP_EMOJI_FIRE~"},
            {"Leonida toast", "Second line ~INPUT_FRONTEND_ACCEPT~ ~BLIP_EMOJI_FIRE~"},
            {"Leonida toast", "Second line ~INPUT_FRONTEND_ACCEPT~ ~BLIP_EMOJI_FIRE~"},
            {"Leonida game update banner", NULL},
            {"Central message with our own text", "LEONIDA"},
            {"Leonida objective: ~o~our own text~s~ at the bottom", NULL},
            {NULL, NULL},
        };
        const int rows[10] = {r.nt_help, r.nt_help10, r.nt_tick, r.nt_toast, r.nt_skinny,
                              r.nt_spec, r.nt_banner, r.nt_central, r.nt_obj, r.nt_clear};
        for (int k = 0; k < 10; k++) {
            if (rows[k] < 0 || e->row != rows[k]) continue;
            int id = nt_show(k, txt[k].a, txt[k].b);
            if (!id) _snprintf_s(note, n, _TRUNCATE, "The game's message functions weren't found");
            log_printf("features: notification %d -> %d", k, id);
            return 1;
        }
    }
    return 0;
}

/* ==== Misc > View & Camera (0x60), Screen Effects (0x61) and the look rows
 * of VI-Patches (0xc0): vx_* (own block; see docs/DEV_NOTES.md "View,
 * screen effects and VI-Patches look rows").
 *
 * On PS5 the Screen Effects / VI-Patches rows are bits in the loader's block
 * (0x9200000840, menu_00100000.c ~12650) and LeonidaLoader_v0.5b's cf_set
 * writes code patches (its CF table, 0x16bff0) into the eboot. The same
 * patches, matched on the Xbox exe (every site's bytes are checked first;
 * "off" puts the original bytes back only if ours are still there):
 *   No vignette   PS5 0xe722b0 / 0xe724ce jne -> jno in the postfx pass
 *                 builder (modifier hashes 0x1791bd90, 0x7ad775a7): Xbox
 *                 0x496ab6 / 0x496b51 jne -> jmp (same hashes next to them).
 *   No dark edges PS5 0x68b746a.. 5 rip loads of the lens params (globals
 *                 0xdb9a06c.. = Xbox 0xab4982c.., same layout) pointed at a
 *                 1.0 vector / zeros: Xbox 0x162fa9a, 0x162faa2 -> 1.0 x4
 *                 (.rdata 0x6159fd0), 0x162fac9, 0x162fadb, 0x162fbb8,
 *                 0x162fbc6 -> zeros (.rdata 0x5f437d0).
 *   No lens flare PS5 0xe727e9 (always run the flare block at strength 1.0)
 *                 + hash 0x4b925e2c -> 0x17e9ad94: Xbox 0x494f2d (vmovss
 *                 xmm6,[1.0]; jmp 0x494fa9) + 0x494fb1.
 *   No Bloom      PS5 0xe727e9 + the apply call at 0xe732bb sent to a cave
 *                 (0x936bf00) that skips the flare modifier and applies
 *                 modifier 0x45a1580f at 1.0: Xbox 0x494f2d + the tail jump
 *                 at 0x494fd7 (to apply 0x52a9890) sent to vx_bloom_apply.
 *                 Lookup 0x494d20(map 0xab468c0, hash) = PS5 map 0xdb97100
 *                 (+0x48 alias pairs / +0x68 count, +0x88 sorted / +0x90).
 *   No motion blur PS5 0x3cec0e8 / 0x3cec232: the tuneable reads 0x7f06a17c /
 *                 0x9a53833d return 0: Xbox calls 0x578689e / 0x57869ae ->
 *                 vxorps xmm0. That reader (0x5786820) runs at load, so the
 *                 two values it stored (Xbox 0x92c7688 / 0x92c768c) are also
 *                 set to 0 while on and put back after.
 *   No depth of field PS5 0x44252bb: the init of the object made at boot
 *                 (Xbox singleton [0x9e24e70], made by 0x5744e70, init
 *                 0x5745070 -> 0x123aeb0) gets mode 0 instead of 2: Xbox
 *                 0x123aeb2. It runs once at boot, so the live mode it
 *                 copies to +0x1b8 (read as "== 2" by 0x1fb3c60) is set too.
 *   Uncensored    PS5 0x887b8a4: the region flags (edi | 0x1000) keep only
 *                 the low byte: Xbox 0x2213036 (same function, 0x2213030,
 *                 same string key 0x46483a37) and its global 0x7453dbc.
 * View & Camera: the PS5 swaps the gameplay director's vtable slot +0x70
 * (FUN_0014bfb0, director [0xb1b8a30]) and scales the frame's FOV (+0x1d0)
 * and moves its position (+0x1b0) along its axes. Xbox: the director is
 * [0x99fece8] (GET_GAMEPLAY_CAM_FOV 0x3cd1ea0 -> 0x3ce2080 reads +0x1d0 off
 * it) but its update slot couldn't be confirmed from the code, so this is a
 * native route: a script camera that follows the gameplay camera every tick
 * with the PS5's FOV and offset math (SET_CAM_COORD / ROT / FOV). */
enum { VX_VIG = 1, VX_DARK = 2, VX_FLARE = 4, VX_BLOOM = 8, VX_BLUR = 16, VX_DOF = 32, VX_UNCENS = 64 };
static const char *const vx_names[7] = {"No vignette", "No dark edges", "No lens flare", "No Bloom", "No motion blur",
                                        "No depth of field", "Uncensored"};
static struct {
    uint32_t rva;
    uint8_t n, need; /* need: VX_* bits that want this site */
    uint8_t orig[18], on[18];
    int8_t state; /* 0 original, 1 written by us, 2 found patched (another tool) */
} vx_site[] = {
    {0x496ab6, 2, VX_VIG, {0x75, 0x27}, {0xeb, 0x27}},
    {0x496b51, 2, VX_VIG, {0x75, 0x43}, {0xeb, 0x43}},
    {0x162fa9a, 8, VX_DARK, {0xc5, 0xf8, 0x28, 0x05, 0x8e, 0x9d, 0x51, 0x09}, {0xc5, 0xf8, 0x28, 0x05, 0x2e, 0xa5, 0xb2, 0x04}},
    {0x162faa2, 8, VX_DARK, {0xc5, 0xf9, 0x14, 0x0d, 0x82, 0x9d, 0x51, 0x09}, {0xc5, 0xf9, 0x14, 0x0d, 0x26, 0xa5, 0xb2, 0x04}},
    {0x162fac9, 8, VX_DARK, {0xc5, 0xfa, 0x10, 0x05, 0x77, 0x9d, 0x51, 0x09}, {0xc5, 0xfa, 0x10, 0x05, 0xff, 0x3c, 0x91, 0x04}},
    {0x162fadb, 9, VX_DARK, {0xc5, 0xf8, 0xc6, 0x05, 0x68, 0x9d, 0x51, 0x09, 0x4c},
     {0xc5, 0xf8, 0xc6, 0x05, 0xec, 0x3c, 0x91, 0x04, 0x4c}},
    {0x162fbb8, 8, VX_DARK, {0xc5, 0xfa, 0x10, 0x05, 0xe0, 0x9c, 0x51, 0x09}, {0xc5, 0xfa, 0x10, 0x05, 0x10, 0x3c, 0x91, 0x04}},
    {0x162fbc6, 9, VX_DARK, {0xc5, 0xf8, 0xc6, 0x05, 0xd5, 0x9c, 0x51, 0x09, 0x4c},
     {0xc5, 0xf8, 0xc6, 0x05, 0x01, 0x3c, 0x91, 0x04, 0x4c}},
    {0x494f2d, 18, VX_FLARE | VX_BLOOM,
     {0xc5, 0xfa, 0x10, 0xb6, 0xf4, 0x01, 0x00, 0x00, 0xc5, 0xf8, 0x57, 0xc0, 0xc5, 0xf8, 0x2e, 0xf0, 0x77, 0x6a},
     {0xc5, 0xfa, 0x10, 0x35, 0x9b, 0x50, 0xcc, 0x05, 0xeb, 0x72, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90}},
    {0x494fb1, 4, VX_FLARE, {0x2c, 0x5e, 0x92, 0x4b}, {0x94, 0xad, 0xe9, 0x17}},
    {0x494fd7, 5, VX_BLOOM, {0xe9, 0xb4, 0x48, 0xe1, 0x04}, {0}}, /* on: jmp to the stub, filled in at run time */
    {0x578689e, 5, VX_BLUR, {0xe8, 0xfd, 0x43, 0x89, 0xff}, {0xc5, 0xf8, 0x57, 0xc0, 0x90}},
    {0x57869ae, 5, VX_BLUR, {0xe8, 0xed, 0x42, 0x89, 0xff}, {0xc5, 0xf8, 0x57, 0xc0, 0x90}},
    {0x123aeb2, 1, VX_DOF, {0x02}, {0x00}},
    {0x2213036, 6, VX_UNCENS, {0x81, 0xc9, 0x00, 0x10, 0x00, 0x00}, {0x0f, 0xb6, 0xc9, 0x80, 0xcd, 0x10}},
};
#define VX_NSITE ((int)(sizeof vx_site / sizeof *vx_site))
#define VX_BLOOM_SITE 10
/* Code the patches lean on, checked once: the flare block's lookup / apply
 * calls and the tail jump's target, the 1.0 / zero constants in .rdata. */
static const struct {
    uint32_t rva;
    uint8_t n, b[12];
} vx_code[] = {
    {0x494fa9, 12, {0x48, 0x8d, 0x0d, 0x10, 0x19, 0x6b, 0x0a, 0xba, 0x2c, 0x5e, 0x92, 0x4b}}, /* lea rcx,[map]; mov edx,flare */
    {0x494fb5, 5, {0xe8, 0x66, 0xfd, 0xff, 0xff}},                                           /* call 0x494d20 */
    {0x494d20, 12, {0x56, 0x85, 0xd2, 0x0f, 0x84, 0x81, 0x00, 0x00, 0x00, 0x48, 0x63, 0x41}},  /* lookup */
    {0x52a9890, 12, {0x56, 0x57, 0x48, 0x83, 0xec, 0x38, 0xc5, 0xf8, 0x29, 0x74, 0x24, 0x20}}, /* apply */
    {0x6159fd0, 12, {0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x80, 0x3f}},
    {0x5f437d0, 12, {0}},
    {0x5745083, 5, {0xe8, 0x28, 0x5e, 0xaf, 0xfb}}, /* DOF init -> 0x123aeb0 */
    {0x1fb3ca3, 12, {0x8b, 0x88, 0xb8, 0x01, 0x00, 0x00, 0x83, 0xf9, 0x02, 0x0f, 0x85, 0xce}},
    {0x221303c, 6, {0x89, 0x0d, 0x7a, 0x0d, 0x24, 0x05}}, /* mov [0x7453dbc], ecx */
    {0x57868b0, 8, {0xc5, 0xfa, 0x11, 0x05, 0xd0, 0x0d, 0xb4, 0x03}}, /* -> 0x92c7688 */
    {0x57869bc, 8, {0xc5, 0xfa, 0x11, 0x05, 0xc8, 0x0c, 0xb4, 0x03}}, /* -> 0x92c768c */
};
#define VX_MAP 0xab468c0u
#define VX_LOOKUP 0x494d20u
#define VX_APPLY 0x52a9890u
#define VX_DOF_OBJ 0x9e24e70u
#define VX_REGION 0x7453dbcu
#define VX_BLUR_A 0x92c7688u
#define VX_BLUR_B 0x92c768cu
static struct {
    int ok;      /* -1 unchecked, 0 code differs, 1 fine */
    unsigned on; /* VX_* the rows ask for */
    int row61[7], rowc0[7];
    uint8_t *stub;
    float blur[2];
    int blur_saved;
    uintptr_t dof_obj;
    uint32_t dof_mode, region;
    int dof_saved, region_saved;
} vx = {-1};

typedef void *(*vx_lookup_fn)(void *map, uint32_t hash);
typedef void (*vx_apply_fn)(void *mod, float strength, int idx);

/* PS5 cave 0x936bf00: the flare block's apply, minus the flare itself (the
 * patched block runs it at 1.0 every frame), plus modifier 0x45a1580f at 1.0. */
static void vx_bloom_apply(void *mod, float strength, int idx) {
    vx_lookup_fn lookup = (vx_lookup_fn)(g_image_base + VX_LOOKUP);
    vx_apply_fn apply = (vx_apply_fn)(g_image_base + VX_APPLY);
    if (mod && vx_site[9].state) apply(mod, strength, idx); /* hash is 0x17e9ad94 (No lens flare) */
    void *b = lookup((void *)(g_image_base + VX_MAP), 0x45a1580fu);
    if (b) apply(b, 1.0f, -1);
}

static int vx_code_ok(void) {
    if (vx.ok >= 0) return vx.ok;
    vx.ok = g_image_base != 0;
    for (int i = 0; vx.ok && i < (int)(sizeof vx_code / sizeof *vx_code); i++) {
        uint8_t b[12];
        vx.ok = mem_read(g_image_base + vx_code[i].rva, b, vx_code[i].n) && !memcmp(b, vx_code[i].b, vx_code[i].n);
        if (!vx.ok) log_printf("features: vx: code at 0x%x doesn't match: screen effect rows off", vx_code[i].rva);
    }
    if (vx.ok) {
        /* a jmp [rip] to vx_bloom_apply within rel32 of the tail jump */
        uintptr_t at = g_image_base + vx_site[VX_BLOOM_SITE].rva;
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        uintptr_t g = si.dwAllocationGranularity;
        for (uintptr_t d = g; !vx.stub && d < 0x7ff00000; d += g) {
            uintptr_t t[2] = {(at & ~(g - 1)) - d, (at & ~(g - 1)) + d};
            for (int k = 0; k < 2 && !vx.stub; k++)
                vx.stub = VirtualAlloc((void *)t[k], 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        }
        if (vx.stub) {
            uintptr_t to = (uintptr_t)vx_bloom_apply;
            vx.stub[0] = 0xff, vx.stub[1] = 0x25, vx.stub[2] = vx.stub[3] = vx.stub[4] = vx.stub[5] = 0;
            memcpy(vx.stub + 6, &to, 8);
            int32_t rel = (int32_t)((intptr_t)vx.stub - (intptr_t)(at + 5));
            vx_site[VX_BLOOM_SITE].on[0] = 0xe9;
            memcpy(vx_site[VX_BLOOM_SITE].on + 1, &rel, 4);
        } else {
            log_printf("features: vx: no memory near 0x%x for the bloom stub", vx_site[VX_BLOOM_SITE].rva);
        }
    }
    log_printf("features: vx: screen effect code %s", vx.ok ? "as expected" : "differs");
    return vx.ok;
}

/* Puts each site the way the rows want it. Returns the VX_* bits that
 * couldn't be applied (their sites hold other bytes). */
static unsigned vx_apply(unsigned want) {
    unsigned bad = 0;
    if (!vx_code_ok()) return want;
    if (!vx.stub) bad |= want & VX_BLOOM, want &= ~VX_BLOOM;
    /* first check every site a wanted feature needs */
    for (int i = 0; i < VX_NSITE; i++) {
        if (!(vx_site[i].need & want) || vx_site[i].state) continue;
        uint8_t b[18];
        uintptr_t at = g_image_base + vx_site[i].rva;
        if (!mem_read(at, b, vx_site[i].n)) bad |= vx_site[i].need & want;
        else if (!memcmp(b, vx_site[i].on, vx_site[i].n)) vx_site[i].state = 2;
        else if (memcmp(b, vx_site[i].orig, vx_site[i].n)) {
            log_printf("features: vx: other bytes at 0x%x, not touched", vx_site[i].rva);
            bad |= vx_site[i].need & want;
        }
    }
    want &= ~bad;
    for (int i = 0; i < VX_NSITE; i++) {
        uintptr_t at = g_image_base + vx_site[i].rva;
        int need = (vx_site[i].need & want) != 0;
        if (need && !vx_site[i].state) {
            if (!patch_bytes(at, vx_site[i].on, vx_site[i].n)) vx_site[i].state = 1;
            log_printf("features: vx: 0x%x %s", vx_site[i].rva, vx_site[i].state ? "written" : "write FAILED");
        } else if (!need && vx_site[i].state) {
            uint8_t b[18];
            if (vx_site[i].state == 1 && mem_read(at, b, vx_site[i].n) && !memcmp(b, vx_site[i].on, vx_site[i].n))
                patch_bytes(at, vx_site[i].orig, vx_site[i].n);
            log_printf("features: vx: 0x%x %s", vx_site[i].rva, vx_site[i].state == 1 ? "put back" : "left (another tool)");
            vx_site[i].state = 0;
        }
    }
    return bad;
}

/* The values the load-time code already set, kept in step with the patches. */
static void vx_live(unsigned want) {
    uintptr_t a = g_image_base + VX_BLUR_A, b = g_image_base + VX_BLUR_B;
    if ((want & VX_BLUR) && !vx.blur_saved && mem_read(a, &vx.blur[0], 4) && mem_read(b, &vx.blur[1], 4)) {
        vx.blur_saved = 1;
        *(volatile float *)a = 0.0f, *(volatile float *)b = 0.0f;
        log_printf("features: vx: motion blur %.3f %.3f -> 0", vx.blur[0], vx.blur[1]);
    } else if (!(want & VX_BLUR) && vx.blur_saved) {
        vx.blur_saved = 0;
        if (*(volatile float *)a == 0.0f) *(volatile float *)a = vx.blur[0];
        if (*(volatile float *)b == 0.0f) *(volatile float *)b = vx.blur[1];
    }
    uintptr_t obj = (uintptr_t)wd_p(g_image_base + VX_DOF_OBJ);
    if ((want & VX_DOF) && !vx.dof_saved && obj && mem_read(obj + 0x1b8, &vx.dof_mode, 4)) {
        vx.dof_saved = 1, vx.dof_obj = obj;
        *(volatile uint32_t *)(obj + 0x1b8) = 0;
        log_printf("features: vx: depth of field object %llx mode %u -> 0", (unsigned long long)obj, vx.dof_mode);
    } else if (!(want & VX_DOF) && vx.dof_saved) {
        vx.dof_saved = 0;
        if (obj == vx.dof_obj && wd_u32(obj + 0x1b8) == 0) *(volatile uint32_t *)(obj + 0x1b8) = vx.dof_mode;
    }
    uintptr_t g = g_image_base + VX_REGION;
    if ((want & VX_UNCENS) && !vx.region_saved && mem_read(g, &vx.region, 4)) {
        vx.region_saved = 1;
        *(volatile uint32_t *)g = (vx.region & 0xff) | 0x1000;
        log_printf("features: vx: region flags 0x%x -> 0x%x", vx.region, (vx.region & 0xff) | 0x1000);
    } else if (!(want & VX_UNCENS) && vx.region_saved) {
        vx.region_saved = 0;
        if (wd_u32(g) == ((vx.region & 0xff) | 0x1000)) *(volatile uint32_t *)g = vx.region;
    }
}

/* View & Camera (native route, see above). PS5 FUN_0014bfb0: FOV scaled by
 * N / 50 (5..130); Driving camera targets from table 0x191774 eased in by
 * 0.1 a frame: position += s3 * right - s0 * forward, z += s1, FOV *= s2 + 1. */
static const float vc_preset[5][3] = {{0, 0, 0}, {-1.0f, -0.2f, 1.0f}, {2.5f, 0.6f, 1.0f}, {5.0f, 1.2f, 1.0f}, {0.8f, -0.45f, 1.2f}};
static struct {
    int cam;
    float s[4];
} vc;

static void vc_stop(const char *why) {
    if (!vc.cam) return;
    nat_call(N_RENDER_SCRIPT_CAMS, (uint64_t[6]){0, 0, 0, 1, 0, 0}, 6, NULL);
    nat_call(N_SET_CAM_ACTIVE, (uint64_t[2]){(uint64_t)vc.cam, 0}, 2, NULL);
    nat_call(N_DESTROY_CAM, (uint64_t[2]){(uint64_t)vc.cam, 1}, 2, NULL);
    vc.cam = 0;
    log_printf("features: fov off (%s)", why);
}

static void vc_tick(nat_ref ped) {
    if (r.vw_fov < 0 || r.vw_dcam < 0) return;
    int fov_n = menu_get(PG_VIEW, r.vw_fov), dc = menu_get(PG_VIEW, r.vw_dcam);
    int in_veh = my_vehicle(ped).a != 0;
    float t[4] = {0, 0, 0, 0};
    if (dc >= 1 && dc <= 4 && in_veh) t[0] = vc_preset[dc][0], t[1] = vc_preset[dc][1], t[2] = vc_preset[dc][2] - 1.0f;
    int want = (fov_n != 50 || dc != 0) && !fc.on;
    if (!want) {
        vc_stop("rows back to game");
        memset(vc.s, 0, sizeof vc.s);
        return;
    }
    if (vc.cam && !(nat_call(N_DOES_CAM_EXIST, (uint64_t[1]){(uint64_t)vc.cam}, 1, NULL) & 1)) {
        vc.cam = 0; /* the game dropped it (cutscene, death) */
        log_printf("features: fov: camera gone");
    }
    if (!vc.cam && !(nat_call(N_IS_GAMEPLAY_CAM_RENDERING, NULL, 0, NULL) & 1)) return; /* another camera has the view */
    if (vc.cam && !(nat_call(N_IS_CAM_RENDERING, (uint64_t[1]){(uint64_t)vc.cam}, 1, NULL) & 1)) {
        vc_stop("another camera took over");
        return;
    }
    for (int i = 0; i < 4; i++) vc.s[i] += (t[i] - vc.s[i]) * 0.1f;
    uint64_t ret[4] = {0};
    nat_call(N_GET_GAMEPLAY_CAM_COORD, NULL, 0, ret);
    vec3 p;
    memcpy(&p, ret, 12);
    vec3 rot = gameplay_cam_rot();
    uint64_t fr = nat_call(N_GET_GAMEPLAY_CAM_FOV, NULL, 0, NULL);
    float fov;
    memcpy(&fov, &fr, 4);
    if (!(fov > 1.0f && fov < 170.0f)) fov = 50.0f;
    if (fov_n != 50) {
        fov = fov * (float)fov_n * 0.02f;
        if (fov > 130.0f) fov = 130.0f;
        if (fov < 5.0f) fov = 5.0f;
    }
    fov *= vc.s[2] + 1.0f;
    float pitch = rot.x, yaw = rot.z;
    vec3 fw = {-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)}, rt = {cosf(yaw), sinf(yaw), 0.0f};
    p.x += vc.s[3] * rt.x - vc.s[0] * fw.x;
    p.y += vc.s[3] * rt.y - vc.s[0] * fw.y;
    p.z += vc.s[3] * rt.z - vc.s[0] * fw.z + vc.s[1];
    if (!vc.cam) {
        uint64_t a[8] = {joaat("DEFAULT_SCRIPTED_CAMERA")};
        cam_vec_cells(&a[1], p);
        cam_vec_cells(&a[3], rot);
        memcpy(&a[5], &fov, 4);
        a[6] = 0, a[7] = 2;
        vc.cam = (int)nat_call(N_CREATE_CAMERA_WITH_PARAMS, a, 8, NULL);
        if (!vc.cam || vc.cam == -1) {
            vc.cam = 0;
            return;
        }
        nat_call(N_SET_CAM_ACTIVE, (uint64_t[2]){(uint64_t)vc.cam, 1}, 2, NULL);
        nat_call(N_RENDER_SCRIPT_CAMS, (uint64_t[6]){1, 0, 0, 1, 0, 0}, 6, NULL);
        log_printf("features: fov on: cam %d, FOV row %d, driving camera %d, fov %.1f", vc.cam, fov_n, dc, fov);
        return;
    }
    uint64_t a[4] = {(uint64_t)vc.cam};
    cam_vec_cells(&a[1], p);
    a[3] = 0;
    nat_call(N_SET_CAM_COORD, a, 4, NULL);
    uint64_t b[5] = {(uint64_t)vc.cam};
    cam_vec_cells(&b[1], rot);
    b[3] = 2, b[4] = 0;
    nat_call(N_SET_CAM_ROT, b, 5, NULL);
    uint64_t c[2] = {(uint64_t)vc.cam};
    memcpy(&c[1], &fov, 4);
    nat_call(N_SET_CAM_FOV, c, 2, NULL);
}

static void vx_find_rows(void) {
    static const char *const l61[7] = {"No vignette", "No dark edges", "No lens flare", NULL, NULL, "No depth of field", NULL};
    static const char *const lc0[7] = {"No Vignette", "No Dark Edges", "No lens flare", "No Bloom", "No Motion Blur",
                                       "No depth of field", "Uncensored"};
    for (int i = 0; i < 7; i++) {
        vx.row61[i] = l61[i] ? find(PG_SCREENFX, l61[i]) : -1;
        vx.rowc0[i] = find(PG_VIPATCH, lc0[i]);
    }
    r.vw_fov = find(PG_VIEW, "FOV (50 = game)");
    r.vw_rfov = find(PG_VIEW, "Reset FOV");
    r.vw_dcam = find(PG_VIEW, "Driving camera");
    /* PS5 DAT_001d9b5c starts at 50 (the game's FOV); the page data says 0, which
     * read as "changed" and put the FOV camera on at boot with FOV 5. */
    if (r.vw_fov >= 0) menu_set_default(PG_VIEW, r.vw_fov, 50);
}

/* A row of these pages changed: returns 1 if it was one of ours. */
static int vx_event(const menu_event *e, char *note, size_t n) {
    if (e->page == PG_VIEW && e->row == r.vw_rfov && r.vw_rfov >= 0) {
        menu_set(PG_VIEW, r.vw_fov, 50); /* PS5 DAT_001d9b5c: FOV back to 50 */
        strcpy(note, "FOV back to the game's");
        return 1;
    }
    if (e->page == PG_VIEW && (e->row == r.vw_fov || e->row == r.vw_dcam)) return 1; /* vc_tick */
    int k = -1;
    for (int i = 0; i < 7 && k < 0; i++)
        if ((e->page == PG_SCREENFX && e->row == vx.row61[i] && e->row >= 0) || (e->page == PG_VIPATCH && e->row == vx.rowc0[i] && e->row >= 0)) k = i;
    if (k < 0) return 0;
    /* both pages write the same PS5 variable: keep the twin row in step */
    if (vx.row61[k] >= 0) menu_set(PG_SCREENFX, vx.row61[k], e->value != 0);
    if (vx.rowc0[k] >= 0) menu_set(PG_VIPATCH, vx.rowc0[k], e->value != 0);
    unsigned bit = 1u << k, want = e->value ? vx.on | bit : vx.on & ~bit;
    unsigned bad = vx_apply(want);
    if (bad & bit) {
        if (vx.row61[k] >= 0) menu_set(PG_SCREENFX, vx.row61[k], 0);
        if (vx.rowc0[k] >= 0) menu_set(PG_VIPATCH, vx.rowc0[k], 0);
        _snprintf_s(note, n, _TRUNCATE, "%s: game code differs, not applied", vx_names[k]);
    } else {
        _snprintf_s(note, n, _TRUNCATE, "%s %s", vx_names[k], e->value ? "on" : "off");
    }
    vx.on = want & ~bad;
    vx_live(vx.on);
    return 1;
}
/* ==== end of vx_* block ==== */

/* Misc > "Time while menu is open": Slow motion runs the game at 25% while
 * the menu is open (PS5 menu_main.c ~5179: slow-motion step 3 while the
 * menu is up and not typing; re-applied every 30 frames). Closing it puts
 * back the Movement > Slow motion setting. */
static int menutime_active; /* slow motion held for the open menu (self-test reads it) */
static void menutime_tick(unsigned ticks) {
    int active = menutime_active;
    int want = menu_get(PG_MISC, r.ms_menutime) == 1 && menu_is_open() && !menu_typing();
    if (want && (!active || ticks % 30 == 0)) set_float(N_SET_TIME_SCALE, slowmo_scales[3]);
    else if (!want && active) {
        int s = menu_get(PG_MOVE, r.slowmo);
        if (!s) s = menu_get(PG_FUN, r.fn_slowmo);
        set_float(N_SET_TIME_SCALE, slowmo_scales[s >= 0 && s < 4 ? s : 0]);
    }
    menutime_active = want;
}
