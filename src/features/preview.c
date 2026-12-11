/* Part of features.c, compiled only through it: side panel pictures. */
/* Side panel pictures (PS5 FUN_0014c3a0 / FUN_0014c44a, tables in
 * preview_data.h): a row's event value -> the picture's texture id, 0 none.
 * Vehicles by model hash; weapons by the record's +8 hash (FUN_0014c44a
 * reads 0x188a88 + 28 * i, spawn_data.h `alt`). Also the side panel's check
 * (menu_set_preview_check): the PS5 shows the panel only for items with a
 * picture (FUN_00158106). */
static uint64_t vehicle_picture(int v) {
    if (v < 0 || v >= VEHICLE_COUNT) return 0;
    for (int i = 0; i < VEHICLE_IMAGES; i++)
        if (vehicle_images[i].model == vehicles[v].model) return vehicle_images[i].image;
    return 0;
}

static const weapon_image *weapon_picture(int v) {
    v = hidden_weapon(v);
    if (v < 0 || v >= WEAPON_COUNT || !weapons[v].alt) return NULL;
    for (int i = 0; i < WEAPON_IMAGES; i++)
        if (weapon_images[i].hash == weapons[v].alt) return &weapon_images[i];
    return NULL;
}

static int vehicle_has_picture(int v) { return vehicle_picture(v) != 0; }
static int weapon_has_picture(int v) { return weapon_picture(v) != NULL; }

/* --- side panel pictures ---------------------------------------------------
 * v0.5 draws the highlighted vehicle's / weapon's picture into the side
 * panel's middle box (menu_main.c ~13340-13460 load, menu_00100000.c
 * ~14391-14470 draw). Its pictures are textures of the game's runtime texture
 * registry (100 slots, keyed by a 64-bit id; lock [image+0x9e24918], map
 * [image+0x9e24908 / 0x9e24910]), matched on Xbox by code (docs/DEV_NOTES.md
 * "Side panel pictures"):
 *   PS5 game_2ccf2f0(id) -> slot or -1     Xbox 0x44f3010 (lookup only)
 *   PS5 game_71712a0(&array) -> slot or -1  Xbox 0x44f9770 (registers the ids
 *       of a script array: count +8, stride +0x10, ids from +0x28)
 *   PS5 game_4536b60(slot)                  Xbox 0x44fa790 (drops one ref)
 *   native 0xCBEFB608075B7A5B(id) -> loaded, 0x8D4DB9B0A2CE7065 draws it.
 * As the PS5, a 4-entry cache holds the pictures of rows cursor, +1 and -1:
 * one new entry a frame (refused ids aren't asked again), entries the cursor
 * left are released 5 frames after last shown, and while the new picture
 * loads the one shown in the last 3 frames stays up.
 * The draw is a per-frame 2D draw-list entry: preview_frame runs on every
 * script hook call and works once per frame, when the game flips its 2D draw
 * buffer index ([image+0xa210d10], 1 - index at 0x511ad0). */
#define RT_LOOKUP_RVA 0x44f3010
#define RT_REGISTER_RVA 0x44f9770
#define RT_RELEASE_RVA 0x44fa790
#define DRAW_BUFFER_RVA 0xa210d10
static const struct {
    uint32_t rva;
    uint8_t n, b[16];
} rt_code[] = {
    {RT_LOOKUP_RVA, 16, {0x56, 0x57, 0x48, 0x83, 0xec, 0x48, 0x48, 0x89, 0xce, 0x48, 0x89, 0x4c, 0x24, 0x28, 0x48, 0x8d}},
    {RT_REGISTER_RVA, 16, {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x78}},
    {RT_RELEASE_RVA, 16, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x68}},
    /* the draw's buffer pick: movsxd rax, [rip -> 0xa210d10] in 0x3c34710 */
    {0x3c34764, 7, {0x48, 0x63, 0x05, 0xa5, 0xc5, 0x5d, 0x06}},
};
typedef int (*rt_lookup_fn)(uint64_t id);
typedef int (*rt_register_fn)(const void *array);
typedef void (*rt_release_fn)(int slot);

static struct {
    int state; /* 0 unchecked, 1 ok, -1 off */
    int buf, started, logs;
    unsigned frame;
    uint64_t refused, shown;
    struct {
        uint64_t id;
        int slot;
        unsigned time; /* frame last shown, 0 never */
        uint8_t ours, loaded;
    } c[4];
} pv;

static void pv_log(const char *fmt, ...) {
    if (pv.logs >= 40) return;
    if (++pv.logs == 40) log_printf("preview: (no more picture log lines)");
    char b[200];
    va_list a;
    va_start(a, fmt);
    _vsnprintf_s(b, sizeof b, _TRUNCATE, fmt, a);
    va_end(a);
    log_printf("preview: %s", b);
}

/* FUN_0014c3a0: the picture of the row `d` rows from the cursor. */
static uint64_t row_picture(int page, int value, const weapon_image **w) {
    if (w) *w = NULL;
    if (page == PG_SPAWN_LIST) return vehicle_picture(value);
    if (page == PG_GIVE_LIST) {
        const weapon_image *wi = weapon_picture(value);
        if (w) *w = wi;
        return wi ? wi->image : 0;
    }
    return 0;
}

static void preview_frame(void) {
    if (pv.state < 0) return;
    if (!pv.state) {
        int ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof rt_code / sizeof *rt_code); i++) {
            uint8_t b[16];
            ok = mem_read(g_image_base + rt_code[i].rva, b, rt_code[i].n) && !memcmp(b, rt_code[i].b, rt_code[i].n);
            if (!ok) log_printf("preview: code at 0x%x doesn't match this build; side panel pictures off", rt_code[i].rva);
        }
        if (ok && (!nat_ok(N_TEXTURE_IS_LOADED) || !nat_ok(N_DRAW_TEXTURE))) {
            log_printf("preview: picture natives didn't check out; side panel pictures off");
            ok = 0;
        }
        pv.state = ok ? 1 : -1;
        if (!ok) return;
        log_printf("preview: side panel pictures on (registry 0x%x / 0x%x / 0x%x, draw buffer 0x%x)", RT_LOOKUP_RVA,
                   RT_REGISTER_RVA, RT_RELEASE_RVA, DRAW_BUFFER_RVA);
    }
    int buf = *(volatile int *)(g_image_base + DRAW_BUFFER_RVA);
    if (pv.started && buf == pv.buf) return; /* this frame is done */
    if (pv.started && pv.frame < 4) pv_log("draw buffer %d -> %d (frame %u)", pv.buf, buf, pv.frame);
    pv.buf = buf;
    pv.started = 1;
    unsigned now = ++pv.frame;

    /* the pictures of rows cursor, +1, -1 (PS5 local_f80 order) */
    uint64_t want[3] = {0, 0, 0};
    const weapon_image *cur_w = NULL;
    int page = -1, vals[3];
    if (menu_preview_rows(&page, vals)) {
        want[0] = vals[1] >= 0 ? row_picture(page, vals[1], &cur_w) : 0;
        want[1] = vals[2] >= 0 ? row_picture(page, vals[2], NULL) : 0;
        want[2] = vals[0] >= 0 ? row_picture(page, vals[0], NULL) : 0;
    }

    int free_i = -1, cur_i = -1, recent = -1;
    for (int i = 0; i < 4; i++) {
        uint64_t id = pv.c[i].id;
        int wanted = id && (id == want[0] || id == want[1] || id == want[2]);
        if (!id) {
            free_i = i;
            continue;
        }
        if (!wanted && now - pv.c[i].time > 4) {
            if (pv.c[i].ours) ((rt_release_fn)(g_image_base + RT_RELEASE_RVA))(pv.c[i].slot);
            pv_log("released %016llx (slot %d, %s)", (unsigned long long)id, pv.c[i].slot, pv.c[i].ours ? "ours" : "game's");
            pv.c[i].id = 0;
            free_i = i;
            continue;
        }
        if (!pv.c[i].loaded) {
            uint64_t cell = id;
            pv.c[i].loaded = (uint8_t)(nat_call(N_TEXTURE_IS_LOADED, &cell, 1, NULL) & 1);
            if (pv.c[i].loaded) pv_log("%016llx loaded (slot %d)", (unsigned long long)id, pv.c[i].slot);
        }
        if (id == want[0]) cur_i = i;
        if (now - pv.c[i].time < 3 && (recent < 0 || pv.c[recent].time < pv.c[i].time)) recent = i;
    }
    if (free_i >= 0) {
        uint64_t id = 0;
        for (int k = 0; k < 3 && !id; k++) {
            uint64_t cand = want[k];
            int skip = !cand || cand == pv.refused;
            for (int i = 0; i < 4; i++) skip |= pv.c[i].id == cand;
            if (!skip) id = cand;
        }
        if (id) {
            int ours = 0, slot = ((rt_lookup_fn)(g_image_base + RT_LOOKUP_RVA))(id);
            if (slot == -1) {
                /* a script array of one id, as the PS5 builds it: +8 count 1,
                 * +0x10 stride 8, the id at +0x28 */
                uint64_t arr[6] = {0, 1, 8, 0, 0, id};
                slot = ((rt_register_fn)(g_image_base + RT_REGISTER_RVA))(arr);
                ours = slot != -1;
            }
            if (slot == -1) {
                pv.refused = id;
                pv_log("%016llx refused by the texture registry", (unsigned long long)id);
            } else {
                pv.c[free_i].id = id;
                pv.c[free_i].slot = slot;
                pv.c[free_i].time = 0;
                pv.c[free_i].ours = (uint8_t)ours;
                pv.c[free_i].loaded = 0;
                pv_log("%016llx in slot %d (%s)", (unsigned long long)id, slot, ours ? "registered" : "game's");
            }
        }
    }
    int show = cur_i >= 0 && pv.c[cur_i].loaded ? cur_i : want[0] && recent >= 0 && pv.c[recent].loaded ? recent : -1;
    pv.shown = show >= 0 ? pv.c[show].id : 0;
    if (show >= 0) pv.c[show].time = now;

    /* menu_00100000.c ~14400: centre and size of the middle box, over the
     * 3840 x 2160 HUD stage; square weapon pictures half as wide */
    double bx, by, bw, bh;
    if (!pv.shown || !ui_preview_box(&bx, &by, &bw, &bh)) return;
    int square = page == PG_GIVE_LIST && cur_w && cur_w->square && cur_w->image == pv.shown;
    float f[4] = {(float)((bx + bw * 0.5) / 3840.0), (float)((by + bh * 0.5) / 2160.0),
                  (float)((square ? bh : bw) / 3840.0), (float)(bh / 2160.0)};
    uint64_t cell[15] = {pv.shown, pv.shown, 0, 0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0};
    for (int k = 0; k < 4; k++) memcpy(&cell[2 + k], &f[k], 4);
    const float one = 1.0f;
    memcpy(&cell[13], &one, 4);
    memcpy(&cell[14], &one, 4);
    nat_call(N_DRAW_TEXTURE, cell, 15, NULL);
    static uint64_t drawn;
    if (drawn != pv.shown) {
        drawn = pv.shown;
        pv_log("drawing %016llx at %.3f,%.3f size %.3f x %.3f", (unsigned long long)pv.shown, f[0], f[1], f[2], f[3]);
    }
}

static int tick_filter(EXCEPTION_POINTERS *e);

static void safe_preview(void) {
    __try {
        preview_frame();
    } __except (tick_filter(GetExceptionInformation())) {
        pv.state = -1;
        log_printf("preview: exception; side panel pictures off");
    }
}
