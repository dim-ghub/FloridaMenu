/* Part of features.c, compiled only through it: saved position, places, Personal vehicles list, Map locations, objective. */
static vec3 saved_pos;
static int has_saved_pos;
static int fow_tile = -1; /* 0..4355 when sweeping fog of war */

static int fill_places(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= PLACE_CATS) return 0;
    const list_cat *c = &place_cats[arg];
    int n = c->count < 400 ? c->count : 400;
    for (int i = 0; i < n; i++) list_labels[i] = places[c->first + i].name;
    *title = c->name;
    *labels = list_labels;
    *base = c->first;
    return n;
}

static int fill_secrets(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= SECRET_CATS) return 0;
    const list_cat *c = &secret_cats[arg];
    int n = c->count < 400 ? c->count : 400;
    for (int i = 0; i < n; i++) list_labels[i] = secrets[c->first + i].name;
    *title = c->name;
    *labels = list_labels;
    *base = c->first;
    return n;
}

static const char *weap_labels[64];

/* ---- Teleport > Personal vehicles 0x10 (`pvl_*`) ----
 * The PS5 lists its own store of personal vehicles (FUN_0013935c: count +8,
 * 0x28-byte records from +0x10: +0 blip index, +4 model hash, +0xc coords,
 * +0x20 entity; names +0x290), refreshed every 16 frames on this page from
 * the game's PV blips (menu_0014bad2.c FUN_0014cc5c). Each row is the
 * vehicle's name (its display name; else the model name without a "b???_"
 * prefix; else "vehicle"), "No personal vehicles" when there are none, and
 * picking one warps you into the car if it still exists, else teleports you
 * 1 m above where it was last seen (menu_00100000.c ~2012). On Xbox the game's
 * PV blip pool fields (+0xc0 / +0xc8) aren't confirmed, so the list is the
 * menu's own "Make personal vehicle" slots (pvs above); the last seen coords
 * are kept by pvl_tick. */
#define PG_PV_LIST 0x10
#define PVL_VAL 0x3b0000
static struct {
    volatile LONG n;
    nat_ref veh[PV_SLOTS];
    vec3 at[PV_SLOTS];
    char name[PV_SLOTS][48];
    const char *rows[PV_SLOTS];
    ULONGLONG next;
} pvl;
static const char *pvl_none[1] = {"No personal vehicles"};

static int fill_pv_list(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    int n = (int)pvl.n;
    if (n <= 0) {
        *labels = pvl_none, *base = -1000000;
        return 1;
    }
    *labels = pvl.rows, *base = PVL_VAL;
    return n;
}

static void pvl_tick(void) {
    ULONGLONG now = GetTickCount64();
    if (now < pvl.next) return;
    pvl.next = now + 500;
    int n = 0, changed = 0;
    for (int i = 0; i < PV_SLOTS; i++) {
        if (!pvs[i].blip || !exists(pvs[i].veh)) continue;
        nat_ref v = pvs[i].veh;
        uint32_t mdl = (uint32_t)nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){v.a, v.b}, 2, NULL);
        const char *nm = "vehicle";
        for (int k = 0; k < VEHICLE_COUNT; k++)
            if ((uint32_t)vehicles[k].model == mdl && vehicles[k].name) {
                nm = vehicles[k].name;
                break;
            }
        if (!same(pvl.veh[n], v) || strcmp(pvl.name[n], nm)) changed = 1;
        pvl.veh[n] = v, pvl.at[n] = coords_of(v);
        _snprintf_s(pvl.name[n], sizeof pvl.name[n], _TRUNCATE, "%s", nm);
        pvl.rows[n] = pvl.name[n];
        n++;
    }
    if (n != (int)pvl.n || changed) {
        InterlockedExchange(&pvl.n, n);
        menu_refill(PG_PV_LIST);
    }
}

static int pvl_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page != PG_PV_LIST || e->value < PVL_VAL || e->value >= PVL_VAL + PV_SLOTS) return 0;
    int i = e->value - PVL_VAL;
    if (i >= (int)pvl.n) return 1;
    nat_ref v = pvl.veh[i];
    if (exists(v) && warp_into_veh(ped, v)) {
        _snprintf_s(note, n, _TRUNCATE, "Into your %s", pvl.name[i]);
    } else {
        vec3 p = pvl.at[i];
        p.z += 1.0f;
        put_at(ped, p);
        _snprintf_s(note, n, _TRUNCATE, "Teleported to your %s", pvl.name[i]);
    }
    return 1;
}
/* ---- end of Personal vehicles 0x10 ---- */

/* 0x45 Map locations (PS5 menu_00100000.c ~12924, rows in menu_0014f476.c
 * ~969): row 0 picks a type, the rest are the 40 nearest blips of that type,
 * nearest first, with their distance; picking one teleports there. The PS5
 * walks the blip pool at 0xeb69488. On Xbox the pool pointer is at image +
 * 0x7bc6828 (read by the blip-handle lookup 0xc1a900 that GET_BLIP_COORDS
 * uses): u64 entries, u32 stride @8, u32 count @0xc; an entry is free when
 * byte +0x14a is set, like the PS5's FUN_0013b83e. Entry +0xd0 is x, y (float),
 * +0x100 the blip's u32 type hash, named through blip_names (data.bin table 5). */
#define PG_MAPLOC 0x45
#define BLIP_POOL_RVA 0x7bc6828
#define MAPLOC_MAX 40
static const char *const maploc_types[] = {"Clubs & bars", "Missions", "Stores", "Activities", "All map icons"};
static const char *const maploc_keys[4][5] = {
    {"strip", "club", "nightclub", "bar"}, {"mission"}, {"store"}, {"activity"}};
static struct {
    int type, count, gen;
    struct { float x, y, z; uint32_t hash; float d; } at[MAPLOC_MAX];
    char labels[2][MAPLOC_MAX][64];
    menu_rowdef rows[MAPLOC_MAX + 1];
    ULONGLONG next;
    int land;           /* ticks left to find the ground after a teleport */
    float lx, ly;
} ml;

/* The game's blip-handle lookup (0xc1a900) without the script-ownership
 * check: slot h >> 8 below the count, the slot's word in the flags array
 * (pool +0x28) carrying the handle's generation (h & 0x7f) in its top byte
 * and every in-use bit of the mask (pool +0x30), and the entry not free
 * (+0x14a clear). */
static int blip_in_pool(uint32_t h) {
    uintptr_t pool = 0;
    struct { uint64_t base; uint32_t stride, count; uint64_t pad[3]; uint64_t flags; uint32_t mask; } hdr; /* flags @0x28, mask @0x30 */
    if (!h || (int32_t)h < 0) return 0;
    if (!mem_read(g_image_base + BLIP_POOL_RVA, &pool, 8) || !mem_read(pool, &hdr, sizeof hdr)) return 0;
    uint32_t i = h >> 8, f = 0;
    uint8_t free_ = 1;
    if (!hdr.base || i >= hdr.count || !mem_read((uintptr_t)hdr.flags + 4u * i, &f, 4)) return 0;
    if ((f >> 24) != (h & 0x7f) || (~f & hdr.mask)) return 0;
    if (!mem_read((uintptr_t)hdr.base + (uintptr_t)hdr.stride * i + 0x14a, &free_, 1)) return 0;
    return !free_;
}

/* Really remove a blip. REMOVE_BLIP (handler 0x44c2080 -> 0x5e53300) takes
 * a pointer to the handle and releases the blip (resource type 0x10) only
 * through the handler of the script running the native; our tick runs in
 * whichever script called the hooked native, so a blip made in another
 * tick (another script) stays and the handle isn't cleared. 0x5e53300's
 * other branch (thread flag +0x39f) calls 0xbd3130(type, handle), which
 * offers the release to every script handler (array 0xaad5ed8, count
 * 0xaad5ee0, vtable +0xa8): that one is called here, under the same lock
 * REMOVE_BLIP takes (0xaad44e0, enter 0x4b40, leave 0x4d9dab0), when the
 * native left the handle set. SET_BLIP_SCALE 0 goes first, as the PS5
 * does, so the icon is off the map even when the pool entry lingers.
 * Returns 1 when the blip is gone from the pool. */
#define BLIP_RELEASE_ALL_RVA 0xbd3130u
#define SCRIPT_LOCK_RVA 0xaad44e0u
#define LOCK_ENTER_RVA 0x4b40u
#define LOCK_LEAVE_RVA 0x4d9dab0u
/* The blip's reference count (byte +0x149 of its pool entry: the script
 * resource's destructor 0x1aaef80 lock-decrements it; the blip manager frees
 * the entry once nothing holds it). -1 if not readable. */
static int blip_refs(uint32_t h) {
    uintptr_t pool = 0;
    struct { uint64_t base; uint32_t stride, count; } hdr;
    uint8_t n = 0;
    if (!h || !mem_read(g_image_base + BLIP_POOL_RVA, &pool, 8) || !mem_read(pool, &hdr, sizeof hdr)) return -1;
    if (!hdr.base || (h >> 8) >= hdr.count || hdr.stride < 0x150) return -1;
    if (!mem_read((uintptr_t)hdr.base + (uintptr_t)hdr.stride * (h >> 8) + 0x149, &n, 1)) return -1;
    return n;
}

/* Release through the script handler that made the blip (map_blips[].owner):
 * its resource lookup 0x548f2d0(handler, 0x10, handle) and its release,
 * vtable +0xa8 (0xbd31e0 -> 0xbd3200: unlink, then the resource's deleting
 * destructor), as REMOVE_BLIP does for the current script. The handler is
 * used only while its vtable still has the script handler's +0x98 / +0xa8
 * (0xd3b950 / 0xbd31e0). Returns 1 if that handler held the blip. */
#define SCRIPT_RES_FIND_RVA 0x548f2d0u
#define SCRIPT_RES_ADD_RVA 0xd3b950u
#define SCRIPT_RES_REL_RVA 0xbd31e0u
static int blip_release_by_owner(uint32_t h, int *found) {
    static int ok = -1;
    uintptr_t owner = 0;
    *found = -1;
    for (int i = 0; i < MAX_MAP_BLIPS && !owner; i++)
        if (map_blips[i].blip && (uint32_t)map_blips[i].blip == h) owner = map_blips[i].owner;
    if (!owner) return 0;
    if (ok < 0) {
        static const uint8_t f[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x71, 0x78};
        static const uint8_t r[] = {0x48, 0x83, 0xec, 0x28, 0xc6, 0x44, 0x24, 0x20, 0x00, 0xe8};
        ok = g_image_base && ptr_ok((void *)(g_image_base + SCRIPT_RES_FIND_RVA)) &&
             !memcmp((void *)(g_image_base + SCRIPT_RES_FIND_RVA), f, sizeof f) &&
             !memcmp((void *)(g_image_base + SCRIPT_RES_REL_RVA), r, sizeof r);
    }
    if (!ok || !ptr_ok((void *)owner)) return 0;
    uintptr_t vt = *(uintptr_t *)owner;
    if (!ptr_ok((void *)vt) || !ptr_ok((void *)(vt + 0xa8)) ||
        *(uintptr_t *)(vt + 0x98) != g_image_base + SCRIPT_RES_ADD_RVA ||
        *(uintptr_t *)(vt + 0xa8) != g_image_base + SCRIPT_RES_REL_RVA)
        return 0;
    void *res = ((void *(*)(uintptr_t, uint16_t, uint32_t))(g_image_base + SCRIPT_RES_FIND_RVA))(owner, 0x10, h);
    *found = res != NULL;
    if (!res) return 0;
    ((uint8_t (*)(uintptr_t, uint16_t, uint32_t, uint32_t, uint8_t))(g_image_base + SCRIPT_RES_REL_RVA))(owner, 0x10, h,
                                                                                                         0, 1);
    return 1;
}

static int blip_release(uint32_t h) {
    static int ok = -1, logged;
    if (!h) return 1;
    int r0 = blip_refs(h), owned = -1;
    uint32_t cell = h;
    { /* as the PS5 (menu_main.c ~2915): SET_BLIP_SCALE 0 first, so it is off the map even while
         the pool entry lingers, then REMOVE_BLIP */
        uint64_t s0[2] = {h, 0};
        float zero = 0.0f;
        memcpy(&s0[1], &zero, 4);
        nat_call(N_SET_BLIP_SCALE, s0, 2, NULL);
    }
    nat_call(N_REMOVE_BLIP, (uint64_t[1]){(uint64_t)(uintptr_t)&cell}, 1, NULL);
    int r1 = blip_refs(h);
    if (!blip_in_pool(h)) return 1;
    if (ok < 0) {
        static const uint8_t a[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x63, 0x05};
        static const uint8_t b[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28};
        static const uint8_t c[] = {0x48, 0x8b, 0x01, 0xff, 0x49, 0x10};
        uint8_t ca[sizeof a], cb[sizeof b], cc[sizeof c];
        ok = g_image_base && mem_read(g_image_base + BLIP_RELEASE_ALL_RVA, ca, sizeof ca) && !memcmp(ca, a, sizeof a) &&
             mem_read(g_image_base + LOCK_ENTER_RVA, cb, sizeof cb) && !memcmp(cb, b, sizeof b) &&
             mem_read(g_image_base + LOCK_LEAVE_RVA, cc, sizeof cc) && !memcmp(cc, c, sizeof c);
        if (!ok) log_printf("features: blip release: game code not as expected, scale 0 only");
    }
    if (ok) {
        typedef void (*lock_fn)(void *);
        typedef void (*rel_fn)(uint16_t, uint32_t);
        void *lock = (void *)(g_image_base + SCRIPT_LOCK_RVA);
        ((lock_fn)(g_image_base + LOCK_ENTER_RVA))(lock);
        blip_release_by_owner(h, &owned);
        if (blip_in_pool(h)) ((rel_fn)(g_image_base + BLIP_RELEASE_ALL_RVA))(0x10, h);
        ((lock_fn)(g_image_base + LOCK_LEAVE_RVA))(lock);
    }
    int gone = !blip_in_pool(h);
    if (logged < 8) {
        logged++;
        log_printf("features: blip release %x: refs %d, after REMOVE_BLIP %d (handle %s), its maker's handler %s, "
                   "refs now %d, %s",
                   h, r0, r1, cell ? "kept" : "cleared", owned < 0 ? "unknown" : owned ? "had it" : "didn't have it",
                   blip_refs(h), gone ? "gone" : "still in the pool");
    }
    return gone; /* not gone: already at scale 0 (above) */
}

static const char *blip_name(uint32_t h) {
    int lo = 0, hi = BLIP_NAME_COUNT - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (blip_names[m].hash == h) return blip_names[m].name[0] ? blip_names[m].name : NULL;
        if (blip_names[m].hash < h) lo = m + 1;
        else hi = m - 1;
    }
    return NULL;
}

/* A key matches a whole '_'-separated word of the name. */
static int blip_has_word(const char *name, const char *key) {
    size_t k = strlen(key);
    for (const char *p = name; *p;) {
        const char *e = strchr(p, '_');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len == k && !memcmp(p, key, k)) return 1;
        if (!e) break;
        p = e + 1;
    }
    return 0;
}

/* "blip_ambient_store_gun_range" -> "Store gun range" (the PS5's prefixes and case). */
static void blip_label(const char *name, char *out, size_t n) {
    static const char *const pre[] = {"blip_", "ambient_", "location_"};
    for (int i = 0; i < 3; i++)
        if (!strncmp(name, pre[i], strlen(pre[i]))) name += strlen(pre[i]);
    size_t i = 0;
    for (; name[i] && i < 40 && i + 1 < n; i++) {
        char ch = name[i];
        out[i] = ch == '_' ? ' ' : (i == 0 && ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
    }
    out[i] = 0;
}

/* Fills ml.at with the nearest blips of ml.type; returns the pool size seen, -1 when unreadable. */
static int maploc_scan(vec3 me) {
    uintptr_t pool = 0;
    struct { uint64_t base; uint32_t stride, count; } hdr;
    if (!mem_read(g_image_base + BLIP_POOL_RVA, &pool, 8) || !mem_read(pool, &hdr, sizeof hdr)) return -1;
    if (!hdr.base || hdr.stride < 0x150 || hdr.stride > 0x1000 || hdr.count > 20000) return -1;
    ml.count = 0;
    uint8_t ent[0x150];
    for (uint32_t i = 0; i < hdr.count; i++) {
        if (!mem_read((uintptr_t)hdr.base + (uintptr_t)hdr.stride * i, ent, sizeof ent)) continue;
        uint32_t h;
        float xyz[3];
        memcpy(&h, ent + 0x100, 4);
        memcpy(xyz, ent + 0xd0, 12);
        if (ent[0x14a] || !h || (xyz[0] == 0 && xyz[1] == 0)) continue;
        float d = (xyz[0] - me.x) * (xyz[0] - me.x) + (xyz[1] - me.y) * (xyz[1] - me.y);
        if (d < 9.0f) continue;
        if (ml.type < 4) {
            const char *nm = blip_name(h);
            int ok = 0;
            for (int k = 0; nm && k < 5 && maploc_keys[ml.type][k]; k++) ok |= blip_has_word(nm, maploc_keys[ml.type][k]);
            if (!ok) continue;
        }
        /* insert, nearest first, keeping MAPLOC_MAX */
        if (ml.count == MAPLOC_MAX && d >= ml.at[MAPLOC_MAX - 1].d) continue;
        int j = ml.count < MAPLOC_MAX ? ml.count++ : MAPLOC_MAX - 1;
        while (j > 0 && ml.at[j - 1].d > d) ml.at[j] = ml.at[j - 1], j--;
        ml.at[j].x = xyz[0], ml.at[j].y = xyz[1], ml.at[j].z = xyz[2], ml.at[j].hash = h, ml.at[j].d = d;
    }
    return (int)hdr.count;
}

/* Remove leftover map icons (PS5 menu_main.c ~4263, request 0xc): every
 * used blip in the pool within 50 m of the player whose +0x88 is 0x3ea0a440
 * and whose handle (+0x140) names its own slot, except the menu's own map
 * blips, goes (blip_release: REMOVE_BLIP, the every-script release, then
 * SET_BLIP_SCALE 0 if it still stays). Returns the count really removed. */
static int blips_sweep(vec3 me, int *seen) {
    uintptr_t pool = 0;
    struct { uint64_t base; uint32_t stride, count; } hdr;
    *seen = 0;
    if (!mem_read(g_image_base + BLIP_POOL_RVA, &pool, 8) || !mem_read(pool, &hdr, sizeof hdr)) return -1;
    if (!hdr.base || hdr.stride < 0x150 || hdr.stride > 0x1000 || hdr.count >= 0x2000) return -1;
    int removed = 0, hidden = 0;
    uint8_t ent[0x150];
    for (uint32_t i = 0; i < hdr.count; i++) {
        if (!mem_read((uintptr_t)hdr.base + (uintptr_t)hdr.stride * i, ent, sizeof ent)) continue;
        uint32_t type, tag, handle;
        float xy[2];
        memcpy(&type, ent + 0x100, 4);
        memcpy(&tag, ent + 0x88, 4);
        memcpy(&handle, ent + 0x140, 4);
        memcpy(xy, ent + 0xd0, 8);
        if (ent[0x14a] || !type) continue;
        float dx = xy[0] - me.x, dy = xy[1] - me.y;
        if (dx * dx + dy * dy > 2500.0f) continue;
        (*seen)++;
        if (tag != 0x3ea0a440u || (handle >> 8) != i) continue;
        int mine = 0;
        for (int j = 0; j < MAX_MAP_BLIPS && !mine; j++) mine = map_blips[j].blip && (uint32_t)map_blips[j].blip == handle;
        if (mine) continue;
        /* REMOVE_BLIP, then the every-script release, then scale 0: see
         * blip_release */
        int gone = blip_release(handle);
        if (removed + hidden < 4)
            log_printf("features: blip sweep: %x %s", handle, gone ? "removed" : "still in the pool, scaled to 0");
        if (gone) removed++;
        else hidden++;
    }
    log_printf("features: blip sweep: %d leftover icons removed, %d only hidden (%d blips within 50 m)", removed, hidden,
               *seen);
    return removed;
}

static void maploc_rows(void) {
    int g = ml.gen ^= 1;
    ml.rows[0] = (menu_rowdef){"Show", ROW_LIST, 1, 0, maploc_types, 0, 4, 1, ml.type};
    for (int i = 0; i < ml.count; i++) {
        char nm[48];
        const char *raw = blip_name(ml.at[i].hash);
        if (raw) blip_label(raw, nm, sizeof nm);
        else strcpy(nm, "...");
        int m = (int)sqrtf(ml.at[i].d);
        if (m < 1000) _snprintf_s(ml.labels[g][i], 64, _TRUNCATE, "%s  %d m", nm, m);
        else _snprintf_s(ml.labels[g][i], 64, _TRUNCATE, "%s  %d.%02d km", nm, m / 1000, m % 1000 / 10);
        ml.rows[i + 1] = (menu_rowdef){ml.labels[g][i], ROW_ACTION, 1};
    }
    int n = ml.count + 1;
    if (!ml.count) ml.rows[n++] = (menu_rowdef){"None on the map", ROW_INFO, 0};
    menu_set_page_rows(PG_MAPLOC, NULL, ml.rows, n);
}

static void maploc_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    if (menu_current_page() == PG_MAPLOC && now >= ml.next) {
        ml.next = now + 1000;
        maploc_scan(coords_of(ped));
        maploc_rows();
    }
    if (ml.land > 0) {
        /* the ground streams in after the teleport: probe until it's there */
        ml.land--;
        float wh[4] = {0}, nrm[4] = {0}, pv[4] = {ml.lx, ml.ly, 1000.0f, 0};
        uint64_t a[4] = {0, 0, (uint64_t)(uintptr_t)wh, (uint64_t)(uintptr_t)nrm};
        memcpy(&a[0], pv, 16);
        if (nat_call(N_GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, a, 4, NULL) & 1) {
            nat_ref ent = my_vehicle(ped);
            put_at(ent.a ? ent : ped, (vec3){ml.lx, ml.ly, wh[0] + 1.0f});
            ml.land = 0;
        }
    }
}

static void maploc_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->row == 0) {
        ml.type = e->value;
        maploc_scan(coords_of(ped));
        maploc_rows();
        return;
    }
    int i = e->row - 1;
    if (i < 0 || i >= ml.count) return;
    nat_ref ent = my_vehicle(ped);
    float z = ml.at[i].z > -100.0f && ml.at[i].z < 2000.0f && ml.at[i].z != 0.0f ? ml.at[i].z + 1.0f : 200.0f;
    put_at(ent.a ? ent : ped, (vec3){ml.at[i].x, ml.at[i].y, z});
    ml.lx = ml.at[i].x, ml.ly = ml.at[i].y, ml.land = 300;
    _snprintf_s(note, n, _TRUNCATE, "Teleported");
}

/* Teleport to objective (PS5 menu_00100000.c ~2060, request 0xc): the
 * first used blip in the pool that is the objective kind (+0x88 is
 * 0x1857a152) or carries the route flag (+0x114 & 8), not the waypoint;
 * then the same landing as Map locations. (The PS5 first tries a blip handle
 * in a game global, not mapped on Xbox; the pool scan is its fallback.) */
static int objective_teleport(nat_ref ped) {
    uintptr_t pool = 0;
    struct { uint64_t base; uint32_t stride, count; } hdr;
    if (!mem_read(g_image_base + BLIP_POOL_RVA, &pool, 8) || !mem_read(pool, &hdr, sizeof hdr)) return -1;
    if (!hdr.base || hdr.stride < 0x150 || hdr.stride > 0x1000 || hdr.count >= 0x2000) return -1;
    vec3 wp = {0};
    int has_wp = (int)(nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1);
    if (has_wp) {
        uint64_t ret[4] = {0};
        nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, ret);
        memcpy(&wp, ret, 12);
    }
    uint8_t ent[0x150];
    for (uint32_t i = 0; i < hdr.count; i++) {
        if (!mem_read((uintptr_t)hdr.base + (uintptr_t)hdr.stride * i, ent, sizeof ent)) continue;
        uint32_t type, tag;
        float xyz[3];
        memcpy(&type, ent + 0x100, 4);
        memcpy(&tag, ent + 0x88, 4);
        memcpy(xyz, ent + 0xd0, 12);
        if (ent[0x14a] || !type || (xyz[0] == 0 && xyz[1] == 0)) continue;
        if (tag != 0x1857a152u && !(ent[0x114] & 8)) continue;
        if (has_wp && fabsf(xyz[0] - wp.x) < 2.0f && fabsf(xyz[1] - wp.y) < 2.0f) continue;
        nat_ref e = my_vehicle(ped);
        float z = xyz[2] > -100.0f && xyz[2] < 2000.0f && xyz[2] != 0.0f ? xyz[2] + 1.0f : 200.0f;
        put_at(e.a ? e : ped, (vec3){xyz[0], xyz[1], z});
        ml.lx = xyz[0], ml.ly = xyz[1], ml.land = 300;
        log_printf("features: objective blip %u (tag %08x flags %02x) at %.0f %.0f", i, tag, ent[0x114], xyz[0], xyz[1]);
        return 1;
    }
    return 0;
}

static uint64_t typed_hex(const char *t);
