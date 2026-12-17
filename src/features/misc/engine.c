/* Game functions ported from chiev-vi (Lechefdev/chiev-vi, GPL-3.0): src/games/gta6/gta6_profile.cpp (scenes::,
 * after Z-ROX plus5), vi_menyoo.h (after Menyoo DX12 3.1.0, MIT) and vi_wallet.h (after Kerosene 0.10.1, MIT).
 * Xbox 1.0.2.1 (ts 1794606036) only. Every part checks the first bytes of each game function it calls at start-up and
 * stays off when one differs; every call into the game runs under SEH and a fault turns that part off for the
 * session. The rows built on these are in chiev.c. Nothing here is tested in game yet. */

enum {
    EG_SCENES = 1 << 0,
    EG_MISSION = 1 << 1,
    EG_CLOCK = 1 << 2,
    EG_LOD = 1 << 3,
    EG_OUTFIT = 1 << 4,
    EG_ITEMS = 1 << 5,
    EG_ENGINE = 1 << 6,
    EG_WATER = 1 << 7,
    EG_WAYPOINT = 1 << 8,
    EG_STATS = 1 << 9,
    EG_TIME = 1 << 10,
    EG_SCALE = 1 << 11,
    EG_WALLET = 1 << 12,
    EG_BODY = 1 << 13,
};

typedef struct {
    uint32_t outfit, key, flags;
} eg_outfit_handle;
typedef struct {
    const uint32_t *list;
    uint32_t count, pad;
} eg_cat_list;
typedef struct {
    uint32_t base, perm, prefix;
} eg_stat_id;

static struct {
    int can;     /* EG_* parts whose code checked out */
    int faulted; /* EG_* parts turned off after a caught fault */
    void *(TITLE_ABI *resolve)(const uint64_t *ref);
    /* scenes */
    uintptr_t sc_manager, sc_lock, sc_opening;
    void (TITLE_ABI *sc_enter)(uintptr_t *guard, uintptr_t lock);
    void (TITLE_ABI *sc_leave)(uintptr_t lock);
    uint8_t (TITLE_ABI *sc_can_skip)(const uint32_t *ref);
    void (TITLE_ABI *sc_skip)(const uint32_t *ref);
    /* mission */
    uint8_t (TITLE_ABI *dispatch)(uintptr_t mgr, uint32_t channel, const void *payload);
    void (TITLE_ABI *clock)(uint32_t ms);
    void (TITLE_ABI *lod)(float scale);
    /* outfits, MetaPed items */
    uintptr_t (TITLE_ABI *metaped_data)(uint32_t entity_id);
    void (TITLE_ABI *outfit_lookup)(eg_outfit_handle *out, uint32_t model_id, uint32_t outfit);
    void (TITLE_ABI *outfit_random)(eg_outfit_handle *out, uint32_t model_id, const void *none);
    void (TITLE_ABI *outfit_apply)(uint32_t *token, uintptr_t ped, uint8_t mode, const eg_outfit_handle *h, uint8_t detail,
                         const void *zero32);
    void (TITLE_ABI *set_expr)(uintptr_t ped, uint64_t key, float value);
    void (TITLE_ABI *apply_exprs)(uintptr_t ped);
    uint8_t (TITLE_ABI *metaped_type)(uint64_t model_hash);
    uint8_t (TITLE_ABI *is_base_body)(uint32_t category);
    void (TITLE_ABI *remove_cats)(uintptr_t ped, const eg_cat_list *cats, uint8_t *removed, uint8_t reason);
    uint8_t (TITLE_ABI *protag_male)(uintptr_t ped);
    uint8_t (TITLE_ABI *protag_female)(uintptr_t ped);
    uintptr_t (TITLE_ABI *lookup_item)(uint8_t type, uint32_t item);
    uint8_t (TITLE_ABI *validate_var)(uint8_t type, uint32_t item, uint32_t variation);
    void (TITLE_ABI *build_handle)(uint8_t *handle12, uint32_t item, uint8_t type, uint32_t variation);
    uint8_t (TITLE_ABI *is_loaded)(const uint8_t *handle12);
    void (TITLE_ABI *request)(uint8_t *out32, const uint8_t *handle12, uint8_t flags, const void *z16, const void *z32a,
                    const void *z32b);
    uint8_t (TITLE_ABI *apply_item)(uintptr_t ped, const uint8_t *handle12, uint8_t replace, const void *none, const void *z32a,
                          const void *z32b);
    uint8_t requested[12];
    uint32_t request_polls;
    /* vehicle engine component */
    uintptr_t (TITLE_ABI *engine_comp)(uint32_t entity_id);
    void (TITLE_ABI *light_mult)(uintptr_t comp, float value);
    void (TITLE_ABI *gravity)(uintptr_t comp, float value);
    uintptr_t gravity_scale;
    /* waypoint, stats */
    void (TITLE_ABI *set_waypoint)(const float *p1, const float *p2, float radius, uint32_t use_p2, uint32_t flags, uint32_t src);
    uint8_t (TITLE_ABI *stat_valid)(const eg_stat_id *id);
    int32_t (TITLE_ABI *stat_get)(const eg_stat_id *id);
    uint8_t (TITLE_ABI *stat_set)(const eg_stat_id *id, int32_t value, uint64_t flag);
} eg;

#define EG_DEFAULT_VARIATION 0x44e21c90u
#define EG_TYPE_PED 3
#define EG_TYPE_VEHICLE 2

static int eg_plausible(uintptr_t p) {
    return p >= 0x10000 && p < 0x7fffffff0000ull && (p & 7) == 0;
}
static int eg_match(uint32_t rva, const uint8_t *b, size_t n) {
    if (!g_image_base || (size_t)rva + n > g_image_size) return 0;
    PV_TRY {
        return memcmp((const void *)(g_image_base + rva), b, n) == 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* rip-relative operand at site+at (disp32 at site+at+disp_off, instruction ends at site+at+len). */
static uintptr_t eg_rip(uint32_t site, int disp_off, int len) {
    int32_t d;
    memcpy(&d, (const void *)(g_image_base + site + disp_off), 4);
    uintptr_t g = g_image_base + site + len + (intptr_t)d;
    return g > g_image_base && g < g_image_base + g_image_size ? g : 0;
}
static int eg_on(int part) {
    return (eg.can & part) && !(eg.faulted & part);
}
static void eg_fault(int part, const char *what) {
    eg.faulted |= part;
    log_printf("engine: %s faulted in the game's code (caught): off for this session", what);
}
static int eg_rd64(uintptr_t at, uint64_t *out) {
    PV_TRY {
        *out = *(const volatile uint64_t *)at;
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}

/* The game object behind a script reference when its type byte (+0x30) is `type`, else 0. */
static uintptr_t eg_object(nat_ref r, uint8_t type, uint32_t *entity_id) {
    if (!eg.resolve || !r.a) return 0;
    uint64_t ref[2] = {r.a, r.b};
    PV_TRY {
        uintptr_t e = (uintptr_t)eg.resolve(ref);
        if (!eg_plausible(e) || *(const uint8_t *)(e + 0x30) != type) return 0;
        if (entity_id) *entity_id = *(const uint32_t *)(e + 0x9c);
        return e;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}

/* ------------------------------------------------------------------ cutscenes (Z-ROX via chiev-vi scenes::) */
#define EG_MAX_SCENES 64
typedef struct {
    uint32_t id, state;
    uint8_t def_flags, flags;
} eg_scene;

static int eg_walk_scenes(uintptr_t mgr, eg_scene *out) {
    PV_TRY {
        uint32_t groups = *(const uint32_t *)(mgr + 0x08);
        uintptr_t base = *(const uintptr_t *)(mgr + 0x10);
        if (!eg_plausible(base) || groups > 64) return 0;
        int n = 0;
        for (uint32_t gi = 0; gi < groups; gi++) {
            uintptr_t grp = base + 272u * gi;
            for (uintptr_t j = 0; j < 16 && n < EG_MAX_SCENES; j++) {
                if (*(const uint8_t *)(grp + j) >= 0x80) continue;
                uintptr_t e = grp + 16 + 16 * j;
                uintptr_t scene = *(const uintptr_t *)(e + 8);
                if (!eg_plausible(scene)) continue;
                uintptr_t def = *(const uintptr_t *)(scene + 0x08);
                out[n].id = *(const uint32_t *)e;
                out[n].state = *(const uint32_t *)(scene + 0x43c);
                out[n].flags = *(const uint8_t *)(scene + 0x496);
                out[n].def_flags = eg_plausible(def) ? *(const uint8_t *)(def + 0x158) : 0;
                n++;
            }
        }
        return n;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* The scene map, read under the manager's reader lock (always left again); -1 unreadable. */
static int eg_read_scenes(eg_scene *out) {
    if (!eg_on(EG_SCENES)) return -1;
    uint64_t mgr = 0;
    if (!eg_rd64(eg.sc_manager, &mgr)) return -1;
    if (!eg_plausible(mgr)) return 0;
    uintptr_t guard = 0;
    PV_TRY {
        eg.sc_enter(&guard, eg.sc_lock);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_SCENES, "the scene lock");
        return -1;
    } PV_END
    int n = eg_walk_scenes(mgr, out);
    PV_TRY {
        eg.sc_leave(eg.sc_lock);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_SCENES, "the scene unlock");
    } PV_END
    return n;
}
static int eg_is_cutscene(const eg_scene *s) {
    return (s->def_flags & (0x40 | 4)) && s->state >= 6 && s->state <= 8;
}
static int eg_cutscenes_playing(void) {
    eg_scene s[EG_MAX_SCENES];
    int n = eg_read_scenes(s), k = 0;
    if (n < 0) return -1;
    for (int i = 0; i < n; i++) k += eg_is_cutscene(&s[i]);
    return k;
}
/* Skips every cutscene the game lets the player skip now, the way holding the skip button does. */
static int eg_skip_cutscenes(void) {
    eg_scene s[EG_MAX_SCENES];
    int n = eg_read_scenes(s), k = 0;
    for (int i = 0; i < n; i++) {
        if (!eg_is_cutscene(&s[i]) || (s[i].flags & 0x40)) continue;
        const uint32_t ref[4] = {0, 0, s[i].id, 0};
        PV_TRY {
            if (eg.sc_can_skip(ref)) eg.sc_skip(ref), k++;
        } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
            eg_fault(EG_SCENES, "cutscene skip");
            break;
        } PV_END
    }
    if (k) log_printf("engine: skipped %d cutscene(s)", k);
    return k;
}
/* The game's skip-to-opening switch (its -skipToIIS argument): while 1 the opening plays at 100x. set < 0 reads. */
static int eg_opening(int set) {
    if (!eg_on(EG_SCENES)) return -1;
    PV_TRY {
        volatile uint8_t *b = (volatile uint8_t *)eg.sc_opening;
        if (set >= 0) *b = set ? 1 : 0;
        return *b ? 1 : 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    } PV_END
}

/* ------------------------------------------------------------------ mission controls, clock, draw distance */
/* 0 skip stage, 1 restart stage, 2 restart mission, 3 quit mission: 1 queued, 0 refused, < 0 not available. */
static int eg_mission(int action) {
    static const uint32_t items[4] = {0xb0d1f534u, 0x1ba4ef77u, 0x686063b4u, 0xc9738cd6u};
    if (!eg_on(EG_MISSION) || action < 0 || action > 3) return -1;
    uint64_t mgr = 0;
    if (!eg_rd64(g_image_base + 0x074fc240u, &mgr) || !eg_plausible(mgr)) return -2;
    __declspec(align(16)) uint32_t payload[6] = {0xb841988cu, 0, items[action], 0, 0, 0};
    int r;
    PV_TRY {
        r = eg.dispatch(mgr, 0x01c46ad2u, payload) ? 1 : 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_MISSION, "mission control");
        return -5;
    } PV_END
    log_printf("engine: mission control %d -> %d", action, r);
    return r;
}
/* Real milliseconds per game minute: sets it when ms > 0; returns the value now (< 0 not available). */
static int64_t eg_clock(uint32_t ms) {
    if (!eg_on(EG_CLOCK)) return -1;
    volatile uint32_t *g = (volatile uint32_t *)(g_image_base + 0x07f028e4u);
    PV_TRY {
        if (ms && ms <= 3600000u) eg.clock(ms);
        return *g;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_CLOCK, "day cycle speed");
        return -5;
    } PV_END
}
/* Draw distance for this frame only (0.1 .. 3). */
static int eg_lod(float scale) {
    if (!eg_on(EG_LOD) || !(scale == scale)) return -1;
    scale = scale < 0.1f ? 0.1f : scale > 3.0f ? 3.0f : scale;
    PV_TRY {
        eg.lod(scale);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_LOD, "draw distance");
        return -5;
    } PV_END
}
/* Game speed above 1: the time scales combine with a maximum while this is set. */
static int eg_time_max(int on) {
    if (!eg_on(EG_TIME)) return -1;
    PV_TRY {
        *(volatile uint32_t *)(g_image_base + 0x0ab778b0u) = on ? 1u : 0u;
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_TIME, "game speed mode");
        return -4;
    } PV_END
}

/* ------------------------------------------------------------------ waypoint, stats */
static int eg_waypoint(float x, float y, float z) {
    if (!eg_on(EG_WAYPOINT) || fabsf(x) > 60000.0f || fabsf(y) > 60000.0f) return -1;
    __declspec(align(16)) const float p1[4] = {x, y, z, 0.0f};
    __declspec(align(16)) const float p2[4] = {0};
    PV_TRY {
        eg.set_waypoint(p1, p2, 60.0f, 0, 1, 2);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_WAYPOINT, "set waypoint");
        return -5;
    } PV_END
}
static int eg_stats_ready(void) {
    uint64_t iface = 0;
    return eg_rd64(g_image_base + 0x0a922f98u, &iface) && eg_plausible(iface);
}
/* The stat's value, or INT64_MIN when it can't be read. */
static int64_t eg_stat_get(uint32_t base, uint32_t perm, uint32_t prefix) {
    if (!eg_on(EG_STATS) || !eg_stats_ready()) return INT64_MIN;
    const eg_stat_id id = {base, perm, prefix};
    PV_TRY {
        if (!eg.stat_valid(&id)) return INT64_MIN;
        return eg.stat_get(&id);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_STATS, "stat read");
        return INT64_MIN;
    } PV_END
}
/* 1 written, 0 not a valid stat, -2 the game doesn't take stat writes now, else < 0. Changes the save. */
static int eg_stat_set(uint32_t base, uint32_t perm, uint32_t prefix, int32_t value) {
    if (!eg_on(EG_STATS)) return -1;
    if (!eg_stats_ready()) return -2;
    const eg_stat_id id = {base, perm, prefix};
    PV_TRY {
        if (!*(const volatile uint8_t *)(g_image_base + 0x085687c0u)) return -2;
        if (!eg.stat_valid(&id)) return 0;
        eg.stat_set(&id, value, 1);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_STATS, "stat write");
        return -5;
    } PV_END
    log_printf("engine: stat %08x/%08x/%08x set to %d", base, perm, prefix, value);
    return 1;
}

/* ------------------------------------------------------------------ vehicle engine component */
/* what 1 lights multiplier (0.5..10), 2 gravity (0..35 m/s2), 3 gravity back to the world's. */
static int eg_engine_set(nat_ref v, int what, float value) {
    if (!eg_on(EG_ENGINE) || what < 1 || what > 3) return -1;
    if (what == 3 && !eg.gravity_scale) return -1;
    uint32_t id = 0;
    if (!eg_object(v, EG_TYPE_VEHICLE, &id)) return -2;
    PV_TRY {
        uintptr_t comp = eg.engine_comp(id);
        if (!eg_plausible(comp)) return -2;
        if (what == 1) {
            eg.light_mult(comp, value < 0.5f ? 0.5f : value > 10.0f ? 10.0f : value);
        } else if (what == 3) {
            float s = *(const volatile float *)eg.gravity_scale;
            if (!(s >= 0.0f && s <= 10.0f)) s = 1.0f;
            eg.gravity(comp, s * 9.8f);
        } else {
            eg.gravity(comp, value < 0.0f ? 0.0f : value > 35.0f ? 35.0f : value);
        }
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_ENGINE, "vehicle engine component");
        return -5;
    } PV_END
}

/* ------------------------------------------------------------------ sea level */
#define EG_WATER_QUADS 0x1c40
#define EG_WATER_CELLS (60 * 68)
static struct {
    uintptr_t quads;
    uint32_t count;
    float quad_z[EG_WATER_QUADS];
    float cell_z[EG_WATER_CELLS][2];
    int kept;
} eg_water_kept;
/* Raises every water quad and grid cell by offset (-50..120 m) from the heights kept the first time; 0 puts them back. */
static int eg_water(float offset) {
    if (!eg_on(EG_WATER) || !(offset >= -50.0f && offset <= 120.0f)) return -1;
    uint64_t wm = 0;
    if (!eg_rd64(g_image_base + 0x092db3b0u, &wm) || !eg_plausible(wm)) return -2;
    PV_TRY {
        if (!*(const volatile uint8_t *)(wm + 0x130)) return -2;
        uintptr_t quads = *(const uintptr_t *)wm;
        uint32_t count = *(const uint16_t *)(wm + 0x08);
        if (!eg_plausible(quads & ~(uintptr_t)7) || !count || count > EG_WATER_QUADS) return -2;
        uint8_t *cells = (uint8_t *)(wm + 0x138);
        if (!eg_water_kept.kept || eg_water_kept.quads != quads || eg_water_kept.count != count) {
            if (offset == 0.0f) return 1;
            for (uint32_t i = 0; i < count; i++) eg_water_kept.quad_z[i] = *(const float *)(quads + i * 0x2c + 0x18);
            for (uint32_t c = 0; c < EG_WATER_CELLS; c++) {
                eg_water_kept.cell_z[c][0] = *(const float *)(cells + c * 12);
                eg_water_kept.cell_z[c][1] = *(const float *)(cells + c * 12 + 4);
            }
            eg_water_kept.quads = quads, eg_water_kept.count = count, eg_water_kept.kept = 1;
        }
        for (uint32_t i = 0; i < count; i++) {
            float z = eg_water_kept.quad_z[i];
            if (z == z) *(float *)(quads + i * 0x2c + 0x18) = z + offset;
        }
        for (uint32_t c = 0; c < EG_WATER_CELLS; c++) {
            if (*(const int16_t *)(cells + c * 12 + 8) <= 0) continue;
            *(float *)(cells + c * 12) = eg_water_kept.cell_z[c][0] + offset;
            *(float *)(cells + c * 12 + 4) = eg_water_kept.cell_z[c][1] + offset;
        }
        *(volatile uint8_t *)(wm + 0xc150) = 0; /* the game uploads the quads again */
        if (offset == 0.0f) eg_water_kept.kept = 0;
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_WATER, "sea level");
        return -4;
    } PV_END
}

/* ------------------------------------------------------------------ entity scale */
typedef struct {
    __declspec(align(16)) float right[4];
    float forward[4], up[4];
    uint32_t pos[4];
} eg_mat34;
/* Visual only (collision isn't scaled) and the game puts the matrix back: call it every frame. 0.35 .. 3. */
static int eg_scale(nat_ref ped, float scale) {
    if (!eg_on(EG_SCALE)) return -1;
    scale = scale < 0.35f ? 0.35f : scale > 3.0f ? 3.0f : scale;
    uintptr_t e = eg_object(ped, EG_TYPE_PED, NULL);
    if (!e) return -2;
    PV_TRY {
        uintptr_t vt = *(const uintptr_t *)e, fn = vt ? *(const uintptr_t *)(vt + 0x170) : 0;
        if (vt <= g_image_base || vt >= g_image_base + g_image_size || fn <= g_image_base ||
            fn >= g_image_base + g_image_size)
            return -4;
        __declspec(align(16)) eg_mat34 m;
        const float *rows = (const float *)(e + 0x40);
        float *out[3] = {m.right, m.forward, m.up};
        for (int r = 0; r < 3; r++) {
            float x = rows[r * 4], y = rows[r * 4 + 1], z = rows[r * 4 + 2];
            float len = sqrtf(x * x + y * y + z * z);
            if (!(len >= 0.05f && len <= 10.0f)) return -4;
            out[r][0] = x / len * scale, out[r][1] = y / len * scale, out[r][2] = z / len * scale;
            out[r][3] = rows[r * 4 + 3];
        }
        memcpy(m.pos, (const void *)(e + 0x70), sizeof m.pos);
        ((void (TITLE_ABI *)(uintptr_t, const eg_mat34 *, uint8_t, uint8_t, uint8_t))fn)(e, &m, 1, 1, 1);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_SCALE, "entity scale");
        return -5;
    } PV_END
}

/* ------------------------------------------------------------------ outfits and MetaPed items */
/* The ped behind a reference when it has MetaPed data (animals don't), with its model id and entity id. */
static uintptr_t eg_metaped_ped(nat_ref r, uint32_t *model_id, uint32_t *entity_id) {
    uintptr_t ped = eg_object(r, EG_TYPE_PED, NULL);
    if (!ped || !eg.metaped_data) return 0;
    PV_TRY {
        uintptr_t mi = *(const uintptr_t *)(ped + 0x20);
        if (!eg_plausible(mi)) return 0;
        *model_id = *(const uint32_t *)(mi + 0x5c);
        *entity_id = *(const uint32_t *)(ped + 0x9c);
        return eg_plausible(eg.metaped_data(*entity_id)) ? ped : 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* outfit 0: a random one for the ped's model. 1 applied, 0 not one of this model's outfits, < 0 not available. */
static int eg_outfit(nat_ref r, uint32_t outfit, int player) {
    if (!eg_on(EG_OUTFIT)) return -1;
    uint32_t model_id = 0, entity_id = 0;
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    if (!ped) return -2;
    eg_outfit_handle h = {0};
    PV_TRY {
        if (outfit) eg.outfit_lookup(&h, model_id, outfit);
        else eg.outfit_random(&h, model_id, NULL);
        if (!h.outfit) return 0;
        if (player) h.flags = (h.flags & ~0xff0000u) | 0x0f0000u;
        __declspec(align(16)) uint32_t token[4] = {0};
        __declspec(align(32)) const uint8_t zero[32] = {0};
        eg.outfit_apply(token, ped, 2, &h, player ? 2 : 0, zero);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_OUTFIT, "outfit");
        return -5;
    } PV_END
    log_printf("engine: outfit %08x for model %u -> handle %08x %08x %08x", outfit, model_id, h.outfit, h.key, h.flags);
    return 1;
}
typedef struct {
    uint8_t type; /* MetaPed type: 1 female, 0 male */
    int female, protag;
} eg_ped_kind;
static int eg_kind(uintptr_t ped, eg_ped_kind *k) {
    PV_TRY {
        uintptr_t mi = *(const uintptr_t *)(ped + 0x20);
        if (!eg_plausible(mi)) return 0;
        uint64_t hash = *(const uint64_t *)(mi + 0x60);
        int male = eg.protag_male(ped) != 0, female = eg.protag_female(ped) != 0;
        k->type = eg.metaped_type(hash);
        k->protag = male || female || hash == 0x6b13b6b43f959856ull || hash == 0xfbf1dae41545b75dull;
        k->female = female || (!male && k->type == 1);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* Fits one item: 1 fitted, 2 still streaming (asked for it: call again on a later tick), 0 not this ped's, < 0 not
 * available. stack 1 wears it over what is worn. */
static int eg_item(nat_ref r, uint32_t item, uint32_t variation, int player, int stack) {
    if (!eg_on(EG_ITEMS) || !item) return -1;
    uint32_t model_id = 0, entity_id = 0;
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    if (!ped) return -2;
    eg_ped_kind k;
    if (!eg_kind(ped, &k)) return -4;
    uint8_t handle[12] = {0};
    PV_TRY {
        if (!eg_plausible(eg.lookup_item(k.type, item))) return 0;
        uint32_t var = variation;
        if (var && !eg.validate_var(k.type, item, var)) {
            if (var != EG_DEFAULT_VARIATION && eg.validate_var(k.type, item, EG_DEFAULT_VARIATION)) var = EG_DEFAULT_VARIATION;
            else if (eg.validate_var(k.type, item, 0)) var = 0;
            else return 0;
        }
        eg.build_handle(handle, item, k.type, var);
        uint32_t first;
        memcpy(&first, handle, 4);
        if (!first) return 0;
        if (player) handle[0x0a] = 0x0f;
        __declspec(align(32)) const uint8_t zero32[32] = {0};
        if (!eg.is_loaded(handle)) {
            /* Asked once, then polled; asked again every 16 polls in case the game dropped the request. */
            if (memcmp(eg.requested, handle, 12) || ++eg.request_polls >= 16) {
                __declspec(align(32)) uint8_t out[32] = {0};
                __declspec(align(16)) const uint8_t zero16[16] = {0};
                eg.request(out, handle, 0x1d, zero16, zero32, zero32);
                memcpy(eg.requested, handle, 12);
                eg.request_polls = 0;
            }
            return 2;
        }
        memset(eg.requested, 0, sizeof eg.requested);
        eg.request_polls = 0;
        uint8_t replace = stack ? 1 : ((handle[8] & 0xf) == 1 ? 2 : 1);
        int ok = eg.apply_item(ped, handle, replace, NULL, zero32, zero32) ? 1 : 0;
        log_printf("engine: MetaPed item %08x on model %u -> %d", item, model_id, ok);
        return ok;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_ITEMS, "MetaPed item");
        return -5;
    } PV_END
}
/* Removes these MetaPed categories in one call (reason 1 tattoos and bags, 0x1d clothes). */
static int eg_remove_categories(nat_ref r, const uint32_t *cats, int n, int reason) {
    if (!eg_on(EG_ITEMS) || n <= 0) return -1;
    uint32_t model_id = 0, entity_id = 0;
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    if (!ped) return -2;
    const eg_cat_list list = {cats, (uint32_t)n, 0};
    PV_TRY {
        eg.remove_cats(ped, &list, NULL, (uint8_t)reason);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_ITEMS, "remove categories");
        return -5;
    } PV_END
}
/* Removes every worn clothing category (all but base body); returns how many. */
static int eg_strip(nat_ref r) {
    if (!eg_on(EG_ITEMS)) return -1;
    uint32_t model_id = 0, entity_id = 0, cats[64];
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    if (!ped) return -2;
    int n = 0;
    PV_TRY {
        uintptr_t data = eg.metaped_data(entity_id);
        if (!eg_plausible(data)) return -4;
        uint32_t count = *(const uint32_t *)(data + 0x160);
        if (count > 256) count = 256;
        for (uint32_t i = 0; i < count; i++) {
            uintptr_t chunk = *(const uintptr_t *)(data + 0x168 + (i / 3) * 8);
            if (!eg_plausible(chunk)) continue;
            uintptr_t asset = *(const uintptr_t *)(chunk + (i % 3) * 0x28);
            if (!eg_plausible(asset)) continue;
            uint32_t cat = *(const uint32_t *)(asset + 0x54);
            if (!cat || eg.is_base_body(cat)) continue;
            int seen = 0;
            for (int k = 0; k < n && !seen; k++) seen = cats[k] == cat;
            if (!seen && n < 64) cats[n++] = cat;
        }
        if (n) {
            const eg_cat_list list = {cats, (uint32_t)n, 0};
            eg.remove_cats(ped, &list, NULL, 0x1d);
        }
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_ITEMS, "undress");
        return -5;
    } PV_END
    log_printf("engine: undress: %d categories removed (model %u)", n, model_id);
    return n;
}
/* The bare body item to fit after undressing: part 0 upper, 1 lower, 2 chest detail (0 none). */
static uint32_t eg_base_body_item(nat_ref r, int part) {
    static const uint32_t upper_protag[2] = {0xb9bab173u, 0x6675a3a8u}, upper_root[2] = {0x2dfad671u, 0xfa713808u};
    static const uint32_t lower_protag[2] = {0x25789079u, 0x07d27af3u}, lower_bare[2] = {0x6d069bf3u, 0xdc180dceu};
    static const uint32_t lower_root[2] = {0xe13a2b84u, 0xd53a1198u};
    if (!eg_on(EG_ITEMS)) return 0;
    uint32_t model_id = 0, entity_id = 0;
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    eg_ped_kind k;
    if (!ped || !eg_kind(ped, &k)) return 0;
    int g = k.female ? 1 : 0;
    uint32_t c[3] = {0};
    if (part == 0) {
        c[0] = k.protag ? upper_protag[g] : upper_root[g];
        c[1] = k.protag ? upper_root[g] : 0;
    } else if (part == 1) {
        c[0] = k.protag ? lower_protag[g] : lower_root[g];
        c[1] = lower_bare[g];
        c[2] = k.protag ? lower_root[g] : 0;
    } else if (k.female) {
        c[0] = k.protag ? 0xc4a50ff5u : 0x0156dbabu;
        c[1] = k.protag ? 0x0156dbabu : 0;
    }
    for (int i = 0; i < 3; i++) {
        if (!c[i]) continue;
        PV_TRY {
            if (eg_plausible(eg.lookup_item(k.type, c[i]))) return c[i];
        } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
            return 0;
        } PV_END
    }
    return 0;
}
/* Body shape: one MetaPed expression. mode 0 writes, 1 writes, rebinds and writes again, 2 only rebinds (model's back). */
static int eg_body(nat_ref r, uint32_t expression, float value, int mode) {
    if (!eg_on(EG_BODY) || !(value >= -3.0f && value <= 5.0f)) return -1;
    uint32_t model_id = 0, entity_id = 0;
    uintptr_t ped = eg_metaped_ped(r, &model_id, &entity_id);
    if (!ped) return -2;
    uint64_t key = (0x833288fbull << 32) | expression;
    PV_TRY {
        if (mode != 2) eg.set_expr(ped, key, value);
        if (mode != 0) eg.apply_exprs(ped);
        if (mode == 1) eg.set_expr(ped, key, value);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_BODY, "body shape");
        return -5;
    } PV_END
}

/* ------------------------------------------------------------------ money: stash and balances (Kerosene wallet) */
#define EG_CASH_RVA 0x00b7c9e0u
#define EG_BANK_RVA 0x00b7c910u
#define EG_STASH_RVA 0x00b7c990u
#define EG_TOTAL_RVA 0x00b7ca30u
typedef struct {
    void *payload[10];
    void *invoke, *copy, *destroy;
} eg_callback;
typedef struct {
    uint64_t (TITLE_ABI *lookup)(uint64_t items, uint16_t count, uint32_t type, uint32_t variant);
    uint32_t count;
    uint64_t items[8];
} eg_scan;

static int eg_balance_raw(uint32_t rva, int64_t *out) {
    PV_TRY {
        *out = ((int64_t (TITLE_ABI *)(void))(g_image_base + rva))();
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* 0 cash, 1 bank, 2 stash, 3 total; INT64_MIN when not available. */
static int64_t eg_balance(int which) {
    static const uint32_t rvas[4] = {EG_CASH_RVA, EG_BANK_RVA, EG_STASH_RVA, EG_TOTAL_RVA};
    int64_t v = 0;
    if (!eg_on(EG_WALLET) || which < 0 || which > 3) return INT64_MIN;
    if (!eg_balance_raw(rvas[which], &v)) {
        eg_fault(EG_WALLET, "balance getter");
        return INT64_MIN;
    }
    return v;
}
static TITLE_ABI uint32_t __fastcall eg_collect(void *payload, uint64_t element, uint32_t variant) {
    eg_scan *scan = *(eg_scan **)payload;
    uint64_t list = *(const uint64_t *)(element + 0x08);
    uint16_t count = *(const uint16_t *)(element + 0x10);
    uint64_t item = scan->lookup(list, count, 0x7c407083u, variant);
    if (item && scan->count < 8) scan->items[scan->count++] = item;
    return 1;
}
/* Makes the stash exactly v (1 .. 999,999,999): first stack changed by the difference, the others lowered (each keeps
 * at least 1) when the amount is below them. 0 ok, else a reason code (logged). */
static int eg_stash_set(int64_t v) {
    if (!eg_on(EG_WALLET)) return 1;
    if (v < 1) v = 1;
    if (v > 999999999) v = 999999999;
    eg_scan scan;
    memset(&scan, 0, sizeof scan);
    scan.lookup = (uint64_t (TITLE_ABI *)(uint64_t, uint16_t, uint32_t, uint32_t))(g_image_base + 0x02eb6ca0u);
    int walked;
    PV_TRY {
        uint64_t info = *(const uint64_t *)(g_image_base + 0x0ab56e38u);
        uint32_t handle = info ? *(const uint32_t *)(info + 0x9c) : 0;
        uint64_t ped = handle ? ((uint64_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x050ab0d0u))(handle) : 0;
        if (!ped) return 2;
        uint32_t id = *(const uint32_t *)(ped + 0x0c);
        uint64_t storage = *(const uint64_t *)(ped + 0x10);
        if (!((uint32_t (TITLE_ABI *)(uint32_t, uint64_t))(g_image_base + 0x00129270u))(id, storage)) return 3;
        void *def = ((void *(TITLE_ABI *)(uint32_t))(g_image_base + 0x03338d40u))(0xa1768710u);
        if (!def) return 3;
        __declspec(align(16)) eg_callback cb;
        memset(&cb, 0, sizeof cb);
        cb.payload[0] = &scan;
        cb.invoke = (void *)eg_collect;
        cb.copy = (void *)(g_image_base + 0x008d04c0u);
        cb.destroy = (void *)(g_image_base + 0x00004380u);
        ((void (TITLE_ABI *)(uint64_t, void *, void *))(g_image_base + 0x02eb7360u))(ped, def, &cb);
        walked = 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        walked = 7;
    } PV_END
    if (walked == 7) {
        eg_fault(EG_WALLET, "stash walk");
        return 7;
    }
    if (!scan.count) return 4;
    int64_t q[8] = {0}, nq[8], sum = 0;
    PV_TRY {
        for (uint32_t k = 0; k < scan.count; k++) {
            uint64_t def = *(const uint64_t *)(scan.items[k] + 0x38);
            if (!def || *(const uint32_t *)(def + 0x08) != 0x7c407083u) return 5;
            q[k] = *(const int64_t *)(scan.items[k] + 0x18);
            if (q[k] < 0 || q[k] > 1000000000000ll) return 5;
            sum += q[k];
        }
        for (uint32_t k = 0; k < scan.count; k++) nq[k] = q[k];
        int64_t delta = v - sum;
        if (delta >= 0) {
            nq[0] = q[0] + delta;
        } else {
            int64_t cut = -delta;
            for (int k = (int)scan.count - 1; k >= 0 && cut > 0; k--) {
                int64_t take = nq[k] - 1 < cut ? nq[k] - 1 : cut;
                if (take > 0) nq[k] -= take, cut -= take;
            }
            if (cut > 0) return 5;
        }
        for (uint32_t k = 0; k < scan.count; k++)
            if (nq[k] != q[k]) *(volatile int64_t *)(scan.items[k] + 0x18) = nq[k];
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_fault(EG_WALLET, "stash write");
        return 7;
    } PV_END
    log_printf("engine: stash set %lld (%u stacks, was %lld)", (long long)v, scan.count, (long long)sum);
    return 0;
}

/* ------------------------------------------------------------------ install */
static void eg_install(void) {
    memset(&eg, 0, sizeof eg);
    if (!g_image_base || g_image_size < 0x0b000000u) {
        log_printf("engine: no game image; all engine functions off");
        return;
    }
#define EG_SIG(rva, ...)                                                                                               \
    (eg_match((rva), (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})))
    /* entity_resolve (chiev-vi target kEntityResolve, wildcards after byte 19) */
    if (EG_SIG(0x004372d0u, 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x38, 0x48, 0x83,
               0x39, 0x00, 0x0f, 0x84))
        eg.resolve = (void *(TITLE_ABI *)(const uint64_t *))(g_image_base + 0x004372d0u);

    /* cutscenes: all 8 sites, and both opening reads must name the same byte */
    if (EG_SIG(0x03156012u, 0x48, 0x8b, 0x0d, 0xaf, 0x6a, 0x89, 0x07) &&
        EG_SIG(0x03156001u, 0x48, 0x8d, 0x15, 0x10, 0xd0, 0xea, 0x04) &&
        EG_SIG(0x00347fd0u, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30,
               0x48, 0x89, 0x11, 0x48, 0x89, 0xd7, 0x48, 0x89, 0xce) &&
        EG_SIG(0x002c59f0u, 0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x79,
               0x18, 0x65, 0x48, 0x8b, 0x04, 0x25, 0x58, 0x00, 0x00) &&
        EG_SIG(0x03160340u, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83, 0x79, 0x08, 0x00, 0x74, 0x5e, 0x8b, 0x51,
               0x08, 0x48, 0x8d, 0x74, 0x24, 0x28, 0x41, 0xb0, 0x01) &&
        EG_SIG(0x031602a0u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x83, 0x79, 0x08, 0x00, 0x0f, 0x84, 0x86, 0x00, 0x00,
               0x00, 0x8b, 0x51, 0x08, 0x48, 0x8d, 0x74, 0x24, 0x20) &&
        EG_SIG(0x02348f72u, 0x80, 0x3d, 0xbf, 0x32, 0x1b, 0x05, 0x01, 0x75, 0x16, 0xf6, 0x46, 0x7c, 0x01, 0x74, 0x10) &&
        EG_SIG(0x02348fd2u, 0x80, 0x3d, 0x5f, 0x32, 0x1b, 0x05, 0x01, 0x75, 0x16, 0xf6, 0x46, 0x7c, 0x01, 0x74, 0x10)) {
        eg.sc_manager = eg_rip(0x03156012u, 3, 7);
        eg.sc_lock = eg_rip(0x03156001u, 3, 7);
        eg.sc_opening = eg_rip(0x02348f72u, 2, 7);
        if (eg.sc_manager && eg.sc_lock && eg.sc_opening && eg.sc_opening == eg_rip(0x02348fd2u, 2, 7)) {
            eg.sc_enter = (void (TITLE_ABI *)(uintptr_t *, uintptr_t))(g_image_base + 0x00347fd0u);
            eg.sc_leave = (void (TITLE_ABI *)(uintptr_t))(g_image_base + 0x002c59f0u);
            eg.sc_can_skip = (uint8_t (TITLE_ABI *)(const uint32_t *))(g_image_base + 0x03160340u);
            eg.sc_skip = (void (TITLE_ABI *)(const uint32_t *))(g_image_base + 0x031602a0u);
            eg.can |= EG_SCENES;
        }
    }
    if (EG_SIG(0x01b96760u, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xec,
               0x78, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x29, 0x84, 0x24)) {
        eg.dispatch = (uint8_t (TITLE_ABI *)(uintptr_t, uint32_t, const void *))(g_image_base + 0x01b96760u);
        eg.can |= EG_MISSION;
    }
    if (EG_SIG(0x030138d0u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x85, 0xc9, 0x74, 0x26, 0x89, 0xce, 0x39, 0x0d, 0x03, 0xf0,
               0xee, 0x04, 0x74, 0x1c, 0x8d, 0x04, 0x36, 0x39, 0x05, 0x04, 0xf0, 0xee, 0x04, 0x76, 0x0b)) {
        eg.clock = (void (TITLE_ABI *)(uint32_t))(g_image_base + 0x030138d0u);
        eg.can |= EG_CLOCK;
    }
    if (EG_SIG(0x03e57bb0u, 0xc5, 0xfa, 0x11, 0x05, 0x4c, 0x66, 0x30, 0x06, 0x80, 0x0d, 0x79, 0x66, 0x30, 0x06, 0x02,
               0xc3)) {
        eg.lod = (void (TITLE_ABI *)(float))(g_image_base + 0x03e57bb0u);
        eg.can |= EG_LOD;
    }
    if (EG_SIG(0x03e957cau, 0x83, 0x3d, 0xdf, 0x20, 0xce, 0x06, 0x00)) eg.can |= EG_TIME;
    if (eg.resolve) eg.can |= EG_SCALE;
    int metaped = eg.resolve && EG_SIG(0x00fe83b0u, 0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00, 0x06,
                                       0x00, 0x75, 0x34, 0x81, 0xe1, 0xff, 0xff, 0x01, 0x00, 0x0f, 0xaf, 0x0d, 0x01);
    if (metaped) eg.metaped_data = (uintptr_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x00fe83b0u);
    if (metaped &&
        EG_SIG(0x0075e940u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0xb8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xff,
               0x44, 0x89, 0x01, 0x48, 0x89, 0xce, 0x48, 0x89, 0x41) &&
        EG_SIG(0x0075f0e0u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xce, 0x89, 0xd1, 0x4c, 0x89, 0xc7, 0xe8,
               0xdd, 0x38, 0x73, 0x04, 0x48, 0x85, 0xc0, 0x74, 0x24) &&
        EG_SIG(0x02797ae0u, 0x56, 0x57, 0x48, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00, 0x4d, 0x89, 0xca, 0x45, 0x89, 0xc3,
               0x4c, 0x8b, 0x8c, 0x24, 0xd8, 0x00, 0x00, 0x00, 0x44)) {
        eg.outfit_lookup = (void (TITLE_ABI *)(eg_outfit_handle *, uint32_t, uint32_t))(g_image_base + 0x0075e940u);
        eg.outfit_random = (void (TITLE_ABI *)(eg_outfit_handle *, uint32_t, const void *))(g_image_base + 0x0075f0e0u);
        eg.outfit_apply = (void (TITLE_ABI *)(uint32_t *, uintptr_t, uint8_t, const eg_outfit_handle *, uint8_t,
                                    const void *))(g_image_base + 0x02797ae0u);
        eg.can |= EG_OUTFIT;
    }
    if (metaped &&
        EG_SIG(0x027ab8d0u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x38, 0xc5, 0xf8, 0x29, 0x74, 0x24, 0x20, 0x48, 0x85, 0xc9,
               0x74, 0x35, 0x48, 0x89, 0xcf, 0x8b, 0x89, 0x9c, 0x00) &&
        EG_SIG(0x027ab9e0u, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xec,
               0xa8, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc9, 0x0f, 0x84)) {
        eg.set_expr = (void (TITLE_ABI *)(uintptr_t, uint64_t, float))(g_image_base + 0x027ab8d0u);
        eg.apply_exprs = (void (TITLE_ABI *)(uintptr_t))(g_image_base + 0x027ab9e0u);
        eg.can |= EG_BODY;
    }
    if (metaped &&
        EG_SIG(0x02799490u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x31, 0xd2, 0x45, 0x31, 0xc0, 0x31, 0xf6, 0xe8, 0x6f, 0x63,
               0x92, 0xfd, 0x48, 0x85, 0xc0) &&
        EG_SIG(0x011d6060u, 0x56, 0x0f, 0xb7, 0x15, 0x98, 0x07, 0x98, 0x09, 0x48, 0x85, 0xd2, 0x74, 0x4f, 0x4c, 0x8b,
               0x05, 0x84, 0x07, 0x98, 0x09) &&
        EG_SIG(0x027ab720u, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x30, 0x48, 0x85, 0xc9, 0x74, 0x48,
               0x83, 0x7a, 0x08, 0x00, 0x48) &&
        EG_SIG(0x04b31a90u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x85, 0xc9, 0x74, 0x43, 0x48, 0x89, 0xce, 0x8b, 0x89,
               0x9c, 0x00, 0x00, 0x00, 0xe8) &&
        EG_SIG(0x04b31af0u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x85, 0xc9, 0x74, 0x43, 0x48, 0x89, 0xce, 0x8b, 0x89,
               0x9c, 0x00, 0x00, 0x00, 0xe8) &&
        EG_SIG(0x00065fb0u, 0x0f, 0xb6, 0xc1, 0x48, 0x8d, 0x0c, 0x40, 0xc1, 0xe1, 0x04, 0x48, 0x03, 0x0d, 0xff, 0x06,
               0xaf) &&
        EG_SIG(0x03e47940u, 0x56, 0x53, 0x48, 0x83, 0xec, 0x28, 0x44, 0x89, 0xc6, 0x89, 0xcb, 0xe8, 0x60, 0xe6, 0x21,
               0xfc, 0x48, 0x85, 0xc0, 0x74) &&
        EG_SIG(0x01a67930u, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x44, 0x89, 0xc0, 0x44, 0x89, 0xc5, 0x89,
               0x11, 0x44, 0x89, 0x49, 0x04) &&
        EG_SIG(0x019e4dd0u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xce, 0x48, 0x8d, 0x7c, 0x24, 0x20, 0x48,
               0x89, 0xf9, 0x48, 0x89, 0xf2) &&
        EG_SIG(0x007a0e80u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x78, 0x4c, 0x89, 0xc8, 0x4c, 0x8b, 0x8c, 0x24, 0xb8, 0x00,
               0x00, 0x00, 0x48, 0x89, 0xcf) &&
        EG_SIG(0x019e4e60u, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8b, 0xb4, 0x24, 0xd8,
               0x00, 0x00, 0x00, 0x48, 0x8b)) {
        eg.metaped_type = (uint8_t (TITLE_ABI *)(uint64_t))(g_image_base + 0x02799490u);
        eg.is_base_body = (uint8_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x011d6060u);
        eg.remove_cats = (void (TITLE_ABI *)(uintptr_t, const eg_cat_list *, uint8_t *, uint8_t))(g_image_base + 0x027ab720u);
        eg.protag_male = (uint8_t (TITLE_ABI *)(uintptr_t))(g_image_base + 0x04b31a90u);
        eg.protag_female = (uint8_t (TITLE_ABI *)(uintptr_t))(g_image_base + 0x04b31af0u);
        eg.lookup_item = (uintptr_t (TITLE_ABI *)(uint8_t, uint32_t))(g_image_base + 0x00065fb0u);
        eg.validate_var = (uint8_t (TITLE_ABI *)(uint8_t, uint32_t, uint32_t))(g_image_base + 0x03e47940u);
        eg.build_handle = (void (TITLE_ABI *)(uint8_t *, uint32_t, uint8_t, uint32_t))(g_image_base + 0x01a67930u);
        eg.is_loaded = (uint8_t (TITLE_ABI *)(const uint8_t *))(g_image_base + 0x019e4dd0u);
        eg.request = (void (TITLE_ABI *)(uint8_t *, const uint8_t *, uint8_t, const void *, const void *,
                               const void *))(g_image_base + 0x007a0e80u);
        eg.apply_item = (uint8_t (TITLE_ABI *)(uintptr_t, const uint8_t *, uint8_t, const void *, const void *,
                                     const void *))(g_image_base + 0x019e4e60u);
        eg.can |= EG_ITEMS;
    }
    if (EG_SIG(0x012d0610u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0x48, 0x8b, 0x0d, 0x79, 0x29, 0x65, 0x09,
               0x48, 0x8b, 0x01, 0xff, 0x50) &&
        EG_SIG(0x0332f990u, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xcb, 0x48, 0x8b, 0x0d, 0xf7, 0x35,
               0x5f, 0x07, 0x4c, 0x89, 0xc6) &&
        EG_SIG(0x00ca3610u, 0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0x48, 0x8b, 0x0d, 0x79, 0xf9, 0xc7, 0x09,
               0x48, 0x8b, 0x01, 0xff, 0x50) &&
        EG_SIG(0x04edd480u, 0x8a, 0x05, 0x3a, 0xb3, 0x68, 0x03, 0xc3)) {
        eg.stat_valid = (uint8_t (TITLE_ABI *)(const eg_stat_id *))(g_image_base + 0x012d0610u);
        eg.stat_get = (int32_t (TITLE_ABI *)(const eg_stat_id *))(g_image_base + 0x00ca3610u);
        eg.stat_set = (uint8_t (TITLE_ABI *)(const eg_stat_id *, int32_t, uint64_t))(g_image_base + 0x0332f990u);
        eg.can |= EG_STATS;
    }
    if (EG_SIG(0x02761060u, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x50, 0xc5, 0xf8, 0x29, 0x74, 0x24,
               0x40, 0x8b, 0xac, 0x24, 0xa8)) {
        eg.set_waypoint = (void (TITLE_ABI *)(const float *, const float *, float, uint32_t, uint32_t, uint32_t))(g_image_base +
                                                                                                        0x02761060u);
        eg.can |= EG_WAYPOINT;
    }
    if (EG_SIG(0x04e600e6u, 0x48, 0x8b, 0x05, 0xc3, 0xb2, 0x47, 0x04, 0x48, 0x8d, 0x0c, 0x49, 0x4c, 0x0f, 0xbf, 0xac,
               0x88, 0x40, 0x01, 0x00, 0x00) &&
        EG_SIG(0x04e6016cu, 0x48, 0x6b, 0xc8, 0x2c, 0x48, 0x01, 0xf1))
        eg.can |= EG_WATER;
    if (eg.resolve &&
        EG_SIG(0x04db7a10u, 0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00, 0x04, 0x00, 0x75, 0x33, 0x81,
               0xe1, 0xff, 0xff, 0x01, 0x00) &&
        EG_SIG(0x03d52950u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x38, 0xc5, 0xf8, 0x29, 0x74, 0x24, 0x20, 0x48, 0x8b, 0x79,
               0x08, 0x48, 0x89, 0xce, 0xc5) &&
        EG_SIG(0x011d9480u, 0x56, 0x57, 0x48, 0x83, 0xec, 0x48, 0xc5, 0xf8, 0x29, 0x7c, 0x24, 0x30, 0xc5, 0xf8, 0x29,
               0x74, 0x24, 0x20, 0x48, 0x8b)) {
        eg.engine_comp = (uintptr_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x04db7a10u);
        eg.light_mult = (void (TITLE_ABI *)(uintptr_t, float))(g_image_base + 0x03d52950u);
        eg.gravity = (void (TITLE_ABI *)(uintptr_t, float))(g_image_base + 0x011d9480u);
        if (EG_SIG(0x03cfe940u, 0x48, 0x8b, 0x41, 0x08, 0x48, 0x83, 0xe0, 0xf0, 0x0f, 0xb6, 0x80, 0xfa, 0x00, 0x00, 0x00,
                   0xa8, 0xfd, 0x75, 0x15) &&
            EG_SIG(0x03cfe953u, 0xc5, 0xfa, 0x10, 0x05, 0x35, 0x27, 0xf3, 0x02, 0xc5, 0xfa, 0x59, 0x0d, 0x0d, 0xed, 0x45,
                   0x02))
            eg.gravity_scale = g_image_base + 0x06c31090u;
        eg.can |= EG_ENGINE;
    }
    /* Kerosene wallet: this build's exact image size and the first 12 bytes of every function used */
    if (g_image_size == 0x0b06d000u &&
        EG_SIG(0x00b7ca60u, 0x48, 0x83, 0xec, 0x48, 0x48, 0x8d, 0x44, 0x24, 0x40, 0x4c, 0x8d, 0x5c) &&
        EG_SIG(EG_BANK_RVA, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x05, 0x1d, 0xa5, 0xfd, 0x09, 0x48) &&
        EG_SIG(EG_STASH_RVA, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x05, 0x9d, 0xa4, 0xfd, 0x09, 0x48) &&
        EG_SIG(EG_CASH_RVA, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x05, 0x4d, 0xa4, 0xfd, 0x09, 0x48) &&
        EG_SIG(EG_TOTAL_RVA, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x05, 0xfd, 0xa3, 0xfd, 0x09, 0x48) &&
        EG_SIG(0x00129270u, 0x48, 0x89, 0xd0, 0x48, 0x85, 0xd2, 0x74, 0x0a, 0x89, 0xca, 0x48, 0x89) &&
        EG_SIG(0x03338d40u, 0x56, 0x48, 0x8b, 0x05, 0x58, 0xe8, 0x87, 0x07, 0x48, 0x85, 0xc0, 0x74) &&
        EG_SIG(0x02eb7360u, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0xf8, 0x00, 0x00, 0x00) &&
        EG_SIG(0x02eb6ca0u, 0x56, 0x57, 0x66, 0x85, 0xd2, 0x74, 0x6d, 0x0f, 0xb7, 0xd2, 0xc1, 0xe2) &&
        EG_SIG(0x008d04c0u, 0x48, 0x85, 0xc9, 0x74, 0x08, 0xc5, 0xf8, 0x10, 0x02, 0xc5, 0xf8, 0x11) &&
        EG_SIG(0x00004380u, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc) &&
        EG_SIG(0x050ab0d0u, 0x48, 0x83, 0xec, 0x28, 0xe8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0))
        eg.can |= EG_WALLET;
#undef EG_SIG
    log_printf("engine: resolve %s; parts on %#x (scenes 1, mission 2, clock 4, lod 8, outfit 10, items 20, engine 40, "
               "water 80, waypoint 100, stats 200, time 400, scale 800, wallet 1000, body 2000)",
               eg.resolve ? "on" : "off", eg.can);
}

/* ------------------------------------------------------------------ vehicle variation (tyre smoke) */
static uintptr_t (TITLE_ABI *eg_variation_comp)(uint32_t entity_id);
static void (TITLE_ABI *eg_apply_variation)(uintptr_t comp, uint8_t full);
static uintptr_t (TITLE_ABI *eg_extras_comp)(uint32_t entity_id);
/* 1 the extras / tyre smoke natives can be used on it (they write into its extras component unchecked), 0 not. */
static int eg_vehicle_has_extras(nat_ref v) {
    uint32_t id = 0;
    uintptr_t e = eg_object(v, EG_TYPE_VEHICLE, &id);
    if (!e || !eg_extras_comp) return 0;
    PV_TRY {
        if (*(const uint8_t *)(e + 0xfa) > 6) return 0; /* road vehicles only */
        return eg_plausible(eg_extras_comp(id)) ? 1 : 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
/* Applies the vehicle's variation after a toggle mod or extras change; 0 when it has none to apply. */
static int eg_vehicle_apply_variation(nat_ref v) {
    uint32_t id = 0;
    if (!eg_apply_variation || !eg_object(v, EG_TYPE_VEHICLE, &id)) return -1;
    PV_TRY {
        uintptr_t var = eg_variation_comp(id);
        if (!eg_plausible(var) || !eg_plausible(*(const uintptr_t *)(var + 0x700))) return 0; /* Menyoo: crashed on boats */
        eg_apply_variation(var, 1);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_apply_variation = NULL;
        log_printf("engine: vehicle variation faulted (caught): off for this session");
        return -5;
    } PV_END
}

/* ------------------------------------------------------------------ wallet limit (Z-ROX replace_item_limit) */
static uintptr_t (TITLE_ABI *eg_item_def_find)(uintptr_t registry, uint32_t hash);
/* 1 lifts the $20,000 limit for cash on hand to $99,999,999, 0 puts it back, -1 reads. Item definition data, not
 * the save: lasts until the game restarts. Returns 1 lifted, 0 the game's limit, < 0 not found. */
static int eg_wallet_limit(int set) {
    if (!eg_item_def_find) return -1;
    PV_TRY {
        uintptr_t registry = *(const uintptr_t *)(g_image_base + 0x0abb75a0u);
        uintptr_t rec = registry ? eg_item_def_find(registry, 0x7c407083u) : 0;
        if (!rec) return -1;
        uintptr_t list = *(const uintptr_t *)(rec + 0x40);
        uint16_t n = *(const uint16_t *)(rec + 0x48);
        if (!eg_plausible(list) || n > 1024) return -1;
        int lifted = 0, normal = 0;
        for (uint16_t i = 0; i < n; i++) {
            int64_t *lim = (int64_t *)(list + (uintptr_t)i * 0x10);
            if (set == 1 && *lim == 20000) *lim = 99999999;
            else if (set == 0 && *lim == 99999999) *lim = 20000;
            lifted |= *lim == 99999999;
            normal |= *lim == 20000;
        }
        return lifted ? 1 : normal ? 0 : -1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        eg_item_def_find = NULL;
        log_printf("engine: wallet limit faulted (caught): off for this session");
        return -5;
    } PV_END
}

/* ------------------------------------------------------------------ jam everyone else's guns */
/* KillianG gta6-mod-sdk ammo hooks (MIT) via chiev-vi vi_combat_hooks.h: the weapon clip and total setters are
 * detoured; a write that would leave rounds in a gun somebody else holds (its ammo store names a holder that isn't
 * the player) writes 0 instead. The hooks go in the first time it is switched on and only pass calls through while
 * it is off. They run on the game's update thread: no logging, no allocation, everything under SEH. */
typedef uintptr_t (TITLE_ABI *eg_setter_fn)(uintptr_t weapon, int32_t value, int32_t record);
static eg_setter_fn eg_clip_orig, eg_total_orig;
static volatile LONG eg_jam_on;
static volatile uintptr_t eg_jam_info, eg_jam_ped;
static uintptr_t eg_player_global, eg_ammo_vtable;
static int eg_jam_state; /* 0 not tried, 1 hooked, -1 couldn't */

static int32_t eg_ammo_write(uintptr_t weapon, int32_t value) {
    if (!eg_jam_on || !weapon || value <= 0) return value;
    PV_TRY {
        uintptr_t info = *(const volatile uintptr_t *)eg_player_global;
        uintptr_t a = eg_jam_info, ped = eg_jam_ped, b = eg_jam_info;
        if (!info || a != info || b != info || !ped) return value; /* until the player's ped object is known */
        uintptr_t store = *(const uintptr_t *)(weapon + 0x348);
        if (!store || *(const uintptr_t *)store != eg_ammo_vtable) return value;
        uintptr_t holder = *(const uintptr_t *)(store - 8);
        if (!holder || holder == ped || holder == info) return value;
        return 0;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return value;
    } PV_END
}
static TITLE_ABI uintptr_t eg_clip_hook(uintptr_t weapon, int32_t value, int32_t record) {
    return eg_clip_orig(weapon, eg_ammo_write(weapon, value), record);
}
static TITLE_ABI uintptr_t eg_total_hook(uintptr_t weapon, int32_t value, int32_t record) {
    return eg_total_orig(weapon, eg_ammo_write(weapon, value), record);
}
/* Reads the player's ped object again (call every frame while on); the info is cleared first when it changes. */
static void eg_jam_refresh(void) {
    uintptr_t info = 0, ped = 0;
    PV_TRY {
        info = *(const volatile uintptr_t *)eg_player_global;
        uint32_t h = info ? *(const uint32_t *)(info + 0x9c) : 0;
        if (h) ped = ((uintptr_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x050ab0d0u))(h);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        info = ped = 0;
    } PV_END
    if (eg_jam_info != info) eg_jam_ped = 0, eg_jam_info = info;
    eg_jam_ped = ped;
}
/* 1 done, 0 the hooks couldn't go in. */
static int eg_jam(int on) {
    if (on && !eg_jam_state) {
        static const uint8_t clip[40] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0xf6, 0x81,
                                         0xcb, 0x11, 0x00, 0x00, 0x02, 0x0f, 0x84, 0xa5, 0x00, 0x00, 0x00, 0x0f, 0xb7, 0x81,
                                         0x30, 0x03, 0x00, 0x00, 0x44, 0x8b, 0x89, 0x38, 0x03, 0x00, 0x00, 0x44};
        static const uint8_t total[40] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x78, 0xc5, 0xf8,
                                          0x29, 0x7c, 0x24, 0x60, 0xc5, 0xf8, 0x29, 0x74, 0x24, 0x50, 0xb8, 0xff, 0x7f, 0x00,
                                          0x00, 0x81, 0xfa, 0xff, 0x7f, 0x00, 0x00, 0x48, 0x89, 0xce, 0xbf, 0xff};
        static const uint8_t from_handle[27] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x09,
                                                0x48, 0x8b, 0x40, 0x18, 0x48, 0x83, 0xc4, 0x28, 0xc3, 0x31, 0xc0, 0xeb, 0xf7};
        static const uint8_t find_player[12] = {0x84, 0xc9, 0x75, 0x08, 0x48, 0x8b, 0x05, 0xfd, 0x6a, 0x6a, 0x0a, 0xc3};
        eg_jam_state = -1;
        if (eg_match(0x00dfa360u, clip, sizeof clip) && eg_match(0x00dfb290u, total, sizeof total) &&
            eg_match(0x050ab0d0u, from_handle, sizeof from_handle) && eg_match(0x004b0330u, find_player, sizeof find_player)) {
            eg_player_global = eg_rip(0x004b0330u + 4, 3, 7);
            eg_ammo_vtable = g_image_base + 0x06396db0u;
            if (eg_player_global) {
                /* prologues copied to the trampolines: 19 and 18 bytes, both end on an instruction boundary */
                eg_clip_orig = (eg_setter_fn)hook_code(g_image_base + 0x00dfa360u, clip, 19, (const void *)eg_clip_hook);
                eg_total_orig = eg_clip_orig ? (eg_setter_fn)hook_code(g_image_base + 0x00dfb290u, total, 18,
                                                                       (const void *)eg_total_hook)
                                             : NULL;
                if (eg_clip_orig && eg_total_orig) eg_jam_state = 1;
            }
        }
        log_printf("engine: jam other guns hooks %s", eg_jam_state == 1 ? "in" : "not installed (bytes differ)");
    }
    if (on && eg_jam_state != 1) return 0;
    if (on) eg_jam_refresh();
    InterlockedExchange(&eg_jam_on, on ? 1 : 0);
    return 1;
}

static void eg_install_more(void) {
    static const uint8_t var_comp[20] = {0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00,
                                         0x04, 0x00, 0x75, 0x3a, 0x81, 0xe1, 0xff, 0xff, 0x01, 0x00};
    static const uint8_t apply_var[20] = {0x56, 0x53, 0x48, 0x83, 0xec, 0x28, 0x89, 0xd3, 0x48, 0x89,
                                          0xce, 0xe8, 0x10, 0x11, 0x14, 0xff, 0x84, 0xdb, 0x74, 0x13};
    static const uint8_t extras_wrap[15] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0xf7, 0x05, 0x66, 0x03, 0x48, 0x05, 0xf8, 0x05, 0x00, 0x00};
    static const uint8_t extras_comp[20] = {0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00,
                                            0x04, 0x00, 0x75, 0x3a, 0x81, 0xe1, 0xff, 0xff, 0x01, 0x00};
    static const uint8_t extras_slot[15] = {0x83, 0xc1, 0x0d, 0x0f, 0xb7, 0x04, 0x48, 0x48, 0x3d, 0xff, 0xff, 0x00, 0x00, 0x74, 0x17};
    static const uint8_t def_find[16] = {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x89, 0xd6, 0x48, 0x89, 0xcf, 0xe8, 0x80, 0xfb, 0xe1, 0xff};
    static const uint8_t registry_read[7] = {0x48, 0x8b, 0x05, 0xc0, 0xd6, 0x87, 0x07};
    static const uint8_t limit_read[24] = {0x0f, 0xb7, 0x48, 0x48, 0x48, 0x85, 0xc9, 0x74, 0x23, 0x48, 0x8b, 0x40,
                                           0x40, 0x31, 0xff, 0x8b, 0x50, 0x08, 0x81, 0xfa, 0x4a, 0xd4, 0xe2, 0xd7};
    if (eg.resolve && eg_match(0x04e24670u, var_comp, sizeof var_comp) && eg_match(0x0114d590u, apply_var, sizeof apply_var)) {
        eg_variation_comp = (uintptr_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x04e24670u);
        eg_apply_variation = (void (TITLE_ABI *)(uintptr_t, uint8_t))(g_image_base + 0x0114d590u);
        if (eg_match(0x01755d40u, extras_wrap, sizeof extras_wrap) && eg_match(0x04db6340u, extras_comp, sizeof extras_comp) &&
            eg_match(0x04db6362u, extras_slot, sizeof extras_slot))
            eg_extras_comp = (uintptr_t (TITLE_ABI *)(uint32_t))(g_image_base + 0x04db6340u);
    }
    if (eg_match(0x00b1ed80u, def_find, sizeof def_find) && eg_match(0x03339ed9u, registry_read, sizeof registry_read) &&
        eg_rip(0x03339ed9u, 3, 7) == g_image_base + 0x0abb75a0u && eg_match(0x02eb6c56u, limit_read, sizeof limit_read))
        eg_item_def_find = (uintptr_t (TITLE_ABI *)(uintptr_t, uint32_t))(g_image_base + 0x00b1ed80u);
    log_printf("engine: variation %s, extras check %s, wallet limit %s", eg_apply_variation ? "on" : "off",
               eg_extras_comp ? "on" : "off", eg_item_def_find ? "on" : "off");
}
