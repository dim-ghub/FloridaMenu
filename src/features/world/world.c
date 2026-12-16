static void explode_at(nat_ref owner, vec3 p) {
    float v[4] = {p.x, p.y, p.z, 0}, dmg = 1.0f, shake = 0.2f;
    uint64_t a[9] = {owner.a, owner.b, 0, 0, 0, 0, 1, 0, 0};
    memcpy(&a[2], v, 16);
    memcpy(&a[5], &dmg, 4);
    memcpy(&a[8], &shake, 4);
    nat_call(N_ADD_OWNED_EXPLOSION, a, 9, NULL);
}

static void ignite_entity(nat_ref e) {
    float intensity = 1.0f;
    uint64_t a[5] = {e.a, e.b, 0, 0, 0};
    memcpy(&a[2], &intensity, 4);
    nat_call(N_START_ENTITY_FIRE, a, 5, NULL);
}

static void clear_area_now(nat_ref ped, float rad) {
    vec3 me = coords_of(ped);
    float v[4] = {me.x, me.y, me.z, 0};
    uint64_t a[4] = {0, 0, 0, 0x0b5c0583u};
    memcpy(&a[0], v, 16);
    memcpy(&a[2], &rad, 4);
    nat_call(N_CLEAR_AREA, a, 4, NULL);
}

/* got[3]: {vehicles, peds, animals} deleted. */
static int exists(nat_ref e);
static int same(nat_ref x, nat_ref y);
static int is_human(nat_ref p) { return (int)(nat_call(N_IS_PED_HUMAN, (uint64_t[2]){p.a, p.b}, 2, NULL) & 1); }
static void delete_ped(nat_ref p);
static nat_ref clr_seen[256];
static int clr_nseen; /* already-deleted refs (deletion takes a frame) */
static void clear_types(nat_ref ped, float rad, int veh, int peds, int animals, int got[3]) {
    nat_ref list[64], mine = my_vehicle(ped);
    vec3 me = coords_of(ped);
    got[0] = got[1] = got[2] = 0;
    /* nearby() is capped, so repeat while deletions succeed */
    for (int pass = 0; pass < 2; pass++) {
        if ((pass == 1 && !veh) || (pass == 0 && !peds && !animals)) continue;
        for (int round = 0; round < 8; round++) {
            int hit = 0, n = nearby(ped, pass, list, 64);
            for (int i = 0; i < n; i++) {
                if ((list[i].a == ped.a && list[i].b == ped.b) || (list[i].a == mine.a && list[i].b == mine.b)) continue;
                vec3 p = coords_of(list[i]);
                if ((p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y) + (p.z - me.z) * (p.z - me.z) > rad * rad)
                    continue;
                int k = pass ? 0 : is_human(list[i]) ? 1 : 2;
                if ((k == 1 && !peds) || (k == 2 && !animals)) continue;
                if (!exists(list[i])) continue;
                int seen = 0;
                for (int q = 0; q < clr_nseen && !seen; q++) seen = same(clr_seen[q], list[i]);
                delete_ped(list[i]);
                if (seen) continue;
                if (clr_nseen < 256) clr_seen[clr_nseen++] = list[i];
                got[k]++, hit++;
            }
            if (!hit) break;
        }
    }
}

/* Entity pool: entry +0x20 arch (+0x5c model idx -> +0x60 hash), +0x30 type (2 veh/3 ped/4 obj), +0x38 phys, +0x70 pos + 32*s16(+0x7c), +0x9c id. */
/* Slot in use when (~flags[i] & mask) == 0. ep_ref mode 0 looks up handle; mode 2 creates one. */
#define EP_POOL_RVA 0xabbe2e8u
#define EP_TOREF_RVA 0x2a6520u
#define EP_COMP66_RVA 0x50bb780u
#define EP_COMP14C_RVA 0x4dd11b0u
#define EP_MODELINFO_RVA 0x4e929d0u
static int mem_read(uintptr_t at, void *out, size_t n);
static int ep_ok = -1;
static int ep_check(void) {
    static const struct {
        uint32_t rva;
        uint8_t n, b[40];
    } code[] = {
        {0x43694c, 28, {0x48, 0x8b, 0x05, 0x95, 0x79, 0x78, 0x0a, 0x89, 0xcb, 0x81, 0xe3, 0xff, 0xff, 0x01,
                        0x00, 0x48, 0x8b, 0x50, 0x28, 0x8b, 0x14, 0x9a, 0xc4, 0x62, 0x68, 0xf2, 0x40, 0x30}},
        {0x436986, 12, {0x4c, 0x8b, 0x30, 0x4d, 0x85, 0xf6, 0x74, 0xdc, 0x0f, 0xaf, 0x58, 0x08}},
        {0x16cbec1, 12, {0x48, 0x89, 0x06, 0x89, 0x5e, 0x08, 0x89, 0x7e, 0x0c, 0x48, 0xc7, 0x46}},
        {0x16cbef0, 11, {0x48, 0x89, 0x46, 0x28, 0xc7, 0x46, 0x30, 0xff, 0xff, 0x01, 0x00}},
        {0x3501d6, 5, {0xc5, 0xf8, 0x28, 0x40, 0x70}},
        {0x350215, 4, {0x80, 0x79, 0x30, 0x03}},
        {0x4dc3790, 16, {0xc5, 0xf9, 0x6f, 0x01, 0xc5, 0xf9, 0x69, 0xc8, 0xc5, 0xf1, 0x72, 0xe1, 0x10, 0xc5, 0xf8, 0x5b}},
        {0x6159c90, 16, {0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        {0x4f6cf, 6, {0x8b, 0x88, 0x9c, 0x00, 0x00, 0x00}},
        {0xc51659, 26, {0x48, 0x8b, 0x40, 0x20, 0x48, 0x85, 0xc0, 0x74, 0x16, 0x8b, 0x48, 0x5c, 0xe8,
                        0x66, 0x13, 0x24, 0x04, 0x48, 0x85, 0xc0, 0x74, 0x09, 0x48, 0x8b, 0x40, 0x60}},
        {0x4e929d0, 24, {0x81, 0xe1, 0xff, 0xff, 0x3f, 0x00, 0x81, 0xf9, 0xff, 0xff, 0x3f, 0x00,
                         0x74, 0x3b, 0x48, 0x8b, 0x05, 0xdb, 0x32, 0x84, 0x02, 0x89, 0xca, 0x41}},
        {0x2a6520, 32, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x38, 0xc5, 0xf8, 0x57, 0xc0, 0x48, 0x89, 0xd6,
                        0x48, 0x89, 0xcf, 0xc5, 0xf8, 0x29, 0x44, 0x24, 0x20, 0x41, 0x83, 0xf8, 0x02, 0x74, 0x20, 0x41}},
        {0x50bb780, 40, {0xb8, 0x11, 0x05, 0x00, 0x00, 0x48, 0x8d, 0x15, 0x24, 0x3c, 0xb0, 0x05, 0xc4, 0xe2,
                         0x78, 0xf7, 0xc1, 0x4c, 0x69, 0xc0, 0x38, 0x02, 0x00, 0x00, 0x41, 0x8b, 0x44, 0x10,
                         0x14, 0x85, 0xc0, 0x74, 0x41, 0x4c, 0x01, 0xc2, 0x44, 0x0f, 0xb6, 0x42}},
        {0x4de6250, 40, {0xb8, 0x11, 0x05, 0x00, 0x00, 0x48, 0x8d, 0x15, 0x54, 0x91, 0xdd, 0x05, 0xc4, 0xe2,
                         0x78, 0xf7, 0xc1, 0x4c, 0x69, 0xc0, 0x38, 0x02, 0x00, 0x00, 0x41, 0x8b, 0x44, 0x10,
                         0x14, 0x85, 0xc0, 0x74, 0x44, 0x4c, 0x01, 0xc2, 0x80, 0x3d, 0x55, 0x46}},
        {0x4dd11b0, 21, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x97, 0x50, 0x01, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x0f,
                         0x80, 0xb8, 0x4c, 0x01, 0x00, 0x00, 0x00}},
    };
    if (ep_ok < 0) {
        ep_ok = g_image_base != 0;
        for (int i = 0; ep_ok && i < (int)(sizeof code / sizeof code[0]); i++) {
            uint8_t c[40];
            ep_ok = mem_read(g_image_base + code[i].rva, c, code[i].n) && !memcmp(c, code[i].b, code[i].n);
            if (!ep_ok) log_printf("features: entity pool: code at +0x%x doesn't match; Objects / Object model hashes off",
                                   code[i].rva);
        }
    }
    return ep_ok;
}

typedef struct {
    uintptr_t base;
    uint32_t stride, count;
    uint8_t pad[0x18];
    uintptr_t flags;
    uint32_t mask;
} ep_hdr;

static int ep_header(ep_hdr *h) {
    uintptr_t pool = 0;
    if (!ep_check() || !mem_read(g_image_base + EP_POOL_RVA, &pool, 8) || !pool || !mem_read(pool, h, sizeof *h))
        return 0;
    return h->base && h->flags && h->stride >= 0xa0 && h->count && h->count <= 0x20000 && h->mask;
}

typedef struct {
    uintptr_t at;
    uint32_t id;
    vec3 p;
} ep_ent;

static int ep_slot(const ep_hdr *h, uint32_t i, uint32_t flag, int type, ep_ent *e) {
    uint8_t b[0xa0];
    if (~flag & h->mask) return 0;
    e->at = h->base + (uintptr_t)h->stride * i;
    if (!mem_read(e->at, b, sizeof b) || b[0x30] != type) return 0;
    float f[3];
    int16_t s[2];
    memcpy(f, b + 0x70, 12);
    memcpy(s, b + 0x7c, 4);
    memcpy(&e->id, b + 0x9c, 4);
    e->p = (vec3){f[0] + 32.0f * s[0], f[1] + 32.0f * s[1], f[2]};
    return 1;
}

static int ep_clearable(const ep_ent *e) {
    typedef uintptr_t (*comp_fn)(uint32_t);
    typedef uint8_t (*flag_fn)(uint32_t);
    uint64_t phys = 0;
    if (!mem_read(e->at + 0x38, &phys, 8) || !phys) return 0;
    if (!((comp_fn)(g_image_base + EP_COMP66_RVA))(e->id)) return 0;
    return !(((flag_fn)(g_image_base + EP_COMP14C_RVA))(e->id) & 1);
}

static uint64_t ep_model(const ep_ent *e) {
    typedef uintptr_t (*mi_fn)(uint32_t);
    uintptr_t arch = 0, mi;
    uint32_t idx = 0;
    uint64_t hash = 0;
    if (!mem_read(e->at + 0x20, &arch, 8) || !arch || !mem_read(arch + 0x5c, &idx, 4)) return 0;
    mi = ((mi_fn)(g_image_base + EP_MODELINFO_RVA))(idx);
    if (!mi || !mem_read(mi + 0x60, &hash, 8)) return 0;
    return hash;
}

static nat_ref ep_ref(const ep_ent *e) {
    typedef void (*ref_fn)(uintptr_t, nat_ref *, int);
    nat_ref r0 = {0, 0};
    ((ref_fn)(g_image_base + EP_TOREF_RVA))(e->at, &r0, 0);
    if (!r0.a && !r0.b) ((ref_fn)(g_image_base + EP_TOREF_RVA))(e->at, &r0, 2);
    return r0;
}

/* Cap at 6/tick to avoid saturating script handles. */
static uint32_t ep_cursor;
static int ep_clear_objects(vec3 me, float rad) {
    ep_hdr h;
    uint32_t fl[256];
    int got = 0;
    if (!ep_header(&h)) return 0;
    uint32_t n = h.count, done = 0;
    while (done < n && got < 6) {
        uint32_t i0 = ep_cursor % n, k = n - i0 < 256 ? n - i0 : 256;
        if (!mem_read(h.flags + 4u * i0, fl, 4u * k)) break;
        uint32_t j = 0;
        for (; j < k && got < 6; j++) {
            ep_ent e;
            if (!ep_slot(&h, i0 + j, fl[j], 4, &e)) continue;
            float dx = e.p.x - me.x, dy = e.p.y - me.y, dz = e.p.z - me.z, d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > rad * rad || d2 < 1.0f || !ep_clearable(&e)) continue;
            nat_ref o = ep_ref(&e);
            if (!o.a && !o.b) continue;
            nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){o.a, o.b, 1, 1}, 4, NULL);
            nat_call(N_DELETE_OBJECT, (uint64_t[1]){(uint64_t)(uintptr_t)&o}, 1, NULL);
            got++;
        }
        ep_cursor = i0 + j;
        done += j;
    }
    return got;
}

static int ep_count_clearable(vec3 me, float rad) {
    ep_hdr h;
    uint32_t fl[256];
    int c = 0;
    if (!ep_header(&h)) return -1;
    for (uint32_t i0 = 0; i0 < h.count; i0 += 256) {
        uint32_t k = h.count - i0 < 256 ? h.count - i0 : 256;
        if (!mem_read(h.flags + 4u * i0, fl, 4u * k)) return -1;
        for (uint32_t j = 0; j < k; j++) {
            ep_ent e;
            if (!ep_slot(&h, i0 + j, fl[j], 4, &e)) continue;
            float dx = e.p.x - me.x, dy = e.p.y - me.y, dz = e.p.z - me.z, d2 = dx * dx + dy * dy + dz * dz;
            if (d2 <= rad * rad && d2 >= 1.0f && ep_clearable(&e)) c++;
        }
    }
    return c;
}

/* Scan 1/4 of the object pool per tick and swap every 4 ticks so labels don't blink. */
static struct {
    ep_ent cand[16], shown[16];
    float d2[16];
    int ncand, nshown;
    uint32_t at;
    unsigned step;
} epx;

static int ep_esp_objects(vec3 me, float max_d, vec3 *pos, uint64_t *hash, int max) {
    ep_hdr h;
    uint32_t fl[256];
    if (!ep_header(&h)) return 0;
    uint32_t n = h.count, quarter = (n >> 2) + 1;
    for (uint32_t done = 0; done < quarter;) {
        uint32_t i0 = epx.at % n, k = n - i0 < 256 ? n - i0 : 256;
        if (k > quarter - done) k = quarter - done;
        if (!mem_read(h.flags + 4u * i0, fl, 4u * k)) break;
        for (uint32_t j = 0; j < k; j++) {
            ep_ent e;
            if (!ep_slot(&h, i0 + j, fl[j], 4, &e)) continue;
            float dx = e.p.x - me.x, dy = e.p.y - me.y, dz = e.p.z - me.z, d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > max_d * max_d || (epx.ncand == 16 && d2 >= epx.d2[15])) continue;
            int q = epx.ncand < 16 ? epx.ncand++ : 15;
            while (q > 0 && epx.d2[q - 1] > d2) epx.cand[q] = epx.cand[q - 1], epx.d2[q] = epx.d2[q - 1], q--;
            epx.cand[q] = e, epx.d2[q] = d2;
        }
        epx.at = i0 + k;
        done += k;
    }
    if (++epx.step % 4 == 0) {
        memcpy(epx.shown, epx.cand, sizeof epx.cand);
        epx.nshown = epx.ncand;
        epx.ncand = 0;
    }
    int m = 0;
    for (int i = 0; i < epx.nshown && m < max; i++) {
        ep_ent e;
        uint8_t t = 0;
        uint32_t id = 0;
        if (!mem_read(epx.shown[i].at + 0x30, &t, 1) || t != 4 || !mem_read(epx.shown[i].at + 0x9c, &id, 4) ||
            id != epx.shown[i].id)
            continue;
        uint8_t b[0x10];
        float f[3];
        int16_t s[2];
        e = epx.shown[i];
        if (!mem_read(e.at + 0x70, b, 0x10)) continue;
        memcpy(f, b, 12);
        memcpy(s, b + 0xc, 4);
        pos[m] = (vec3){f[0] + 32.0f * s[0], f[1] + 32.0f * s[1], f[2]};
        hash[m++] = ep_model(&e);
    }
    return m;
}

/* Spread clear across multiple frames as nearby() refreshes past its cap. */
static struct { int left, tv, tp, ta, to, got[3], gobj; float rad; } clr;
static void clear_tick(nat_ref ped) {
    if (clr.left <= 0) return;
    clr.left--;
    int got[3];
    clear_types(ped, clr.rad, clr.tv, clr.tp, clr.ta, got);
    for (int k = 0; k < 3; k++) clr.got[k] += got[k];
    if (clr.to) clr.gobj += ep_clear_objects(coords_of(ped), clr.rad);
    if (!clr.left) log_printf("features: clear area done: %d vehicles, %d peds, %d animals, %d objects", clr.got[0], clr.got[1], clr.got[2], clr.gobj);
}

/* Reveal full pause map fog (map hash 0x36548962 in 1.0.2.1; 25m step over full extent, ~4ms/frame budget). */
#define FOW_MAP_HASH 0x36548962u
#define FOW_X0 (-10500.0f)
#define FOW_Y0 (-8700.0f)
#define FOW_STEP 25.0f
#define FOW_NX 573
#define FOW_NY 733
#define FOW_TOTAL (FOW_NX * FOW_NY)

static void fow_tick(void) {
    if (fow_tile < 0) return;
    ULONGLONG start = GetTickCount64();
    int sent = 0;
    while (fow_tile < FOW_TOTAL) {
        int gx = fow_tile % FOW_NX, gy = fow_tile / FOW_NX;
        float v[4] = {FOW_X0 + (float)gx * FOW_STEP, FOW_Y0 + (float)gy * FOW_STEP, 0.0f, 0.0f};
        uint64_t a[3] = {0, 0, FOW_MAP_HASH};
        memcpy(&a[0], v, 16);
        nat_call(N_SET_MINIMAP_FOW_REVEAL_COORDINATE, a, 3, NULL);
        fow_tile++;
        if ((++sent & 63) == 0 && GetTickCount64() - start >= 4) break;
    }
    if (fow_tile >= FOW_TOTAL) {
        if (nat_ok(N_SET_MINIMAP_FOW_SHOULD_UPDATE))
            nat_call(N_SET_MINIMAP_FOW_SHOULD_UPDATE, (uint64_t[2]){1, FOW_MAP_HASH}, 2, NULL);
        fow_tile = -1;
        menu_note("Map fog revealed: open the pause map");
    }
}

static int nearby_action(nat_ref ped, int row, float radius) {
    nat_ref list[64];
    vec3 me = coords_of(ped);
    nat_ref mine = my_vehicle(ped);
    int is_veh = (row == r.nb_explode_vehs || row == r.nb_launch_vehs || row == r.nb_kill_eng ||
                  row == r.nb_burst_tyres || row == r.nb_alarms);
    int n = nearby(ped, is_veh, list, 64);
    int hit = 0;
    float r2 = radius * radius;
    for (int i = 0; i < n; i++) {
        nat_ref e = list[i];
        if ((e.a == ped.a && e.b == ped.b) || (e.a == mine.a && e.b == mine.b)) continue;
        vec3 p = coords_of(e);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        if (dx * dx + dy * dy + dz * dz > r2) continue;
        uint64_t qa[2] = {e.a, e.b};
        if (!is_veh && (nat_call(N_IS_PED_A_PLAYER, qa, 2, NULL) & 0xff)) continue;
        hit++;
        if (row == r.nb_kill_peds) set_health(e, 0);
        else if (row == r.nb_explode_peds) explode_at(ped, p);
        else if (row == r.nb_sky_peds) {
            vec3 up = {0, 0, 35.0f};
            push_away(e, me, 25.0f, 0);
            set_velocity(e, up);
        } else if (row == r.nb_knock_peds) {
            push_away(e, me, 8.0f, 0);
        } else if (row == r.nb_fire_peds) {
            ignite_entity(e);
        } else if (row == r.nb_explode_vehs) {
            explode(e);
        } else if (row == r.nb_launch_vehs) {
            vec3 up = {0, 0, 30.0f};
            set_velocity(e, up);
        } else if (row == r.nb_kill_eng) {
            veh_float(N_SET_VEHICLE_ENGINE_HEALTH, e, 0.0f);
            engine_on(e, 0);
        } else if (row == r.nb_burst_tyres) {
            burst_tyres(e);
        } else if (row == r.nb_alarms) {
            veh_bool(N_SET_VEHICLE_ALARM, e, 1);
        }
    }
    return hit;
}

static void disco_lights_tick(nat_ref ped, float radius, int phase) {
    nat_ref list[64];
    int n = nearby(ped, 1, list, 64);
    vec3 me = coords_of(ped);
    float r2 = radius * radius;
    for (int i = 0; i < n; i++) {
        nat_ref e = list[i];
        vec3 p = coords_of(e);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        if (dx * dx + dy * dy + dz * dz > r2) continue;
        veh_int(N_SET_VEHICLE_LIGHTS, e, ((i + phase) & 1) ? 2 : 1);
    }
}

/* Weather manager: +0 count, +0x14/+0x18 cloud array (stride 0x170), +0x38 types (stride 0x38, +0x28 clouds), +0x310/+0x314/+0x34c active indices. */
#define WX_RVA 0xab45e80
static uintptr_t wx_saved[256];
static uintptr_t wx_base(void) {
    static const struct {
        uint32_t rva;
        int n;
        uint8_t b[40];
    } code[] = {
        {0x3eb0cf0, 21, {0x8b, 0x05, 0x9e, 0x54, 0xc9, 0x06, 0x48, 0x8b, 0x0d, 0xbb, 0x51, 0xc9, 0x06, 0x48, 0x6b, 0xc0,
                         0x38, 0x8b, 0x04, 0x01, 0xc3}},
        {0x3eb0580, 21, {0x8b, 0x05, 0x0a, 0x5c, 0xc9, 0x06, 0x48, 0x8b, 0x0d, 0x2b, 0x59, 0xc9, 0x06, 0x48, 0x6b, 0xc0,
                         0x38, 0x8b, 0x04, 0x01, 0xc3}},
        {0x5bd3c00, 40, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x89, 0xc8, 0x89, 0xce, 0xb9, 0x10, 0x00, 0x00,
                         0x00, 0x48, 0x69, 0xd0, 0x70, 0x01, 0x00, 0x00, 0xe8, 0x25, 0x85, 0x1c, 0xff, 0x8b,
                         0x0d, 0x73, 0x22, 0xf7, 0x04, 0x48, 0x85, 0xc9, 0x75, 0x20, 0x48, 0x8b}},
    };
    static int ok = -1;
    if (ok < 0) {
        ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof code / sizeof code[0]); i++) {
            uint8_t c[40];
            ok = mem_read(g_image_base + code[i].rva, c, (size_t)code[i].n) && !memcmp(c, code[i].b, (size_t)code[i].n);
        }
        if (!ok) log_printf("features: the weather manager code isn't the expected one");
    }
    return ok ? g_image_base + WX_RVA : 0;
}

static int clouds_apply(int pick) {
    uintptr_t b = wx_base(), tab = 0, arr = 0;
    uint32_t n = 0, an = 0;
    if (!b || !mem_read(b, &n, 4) || !mem_read(b + 0x38, &tab, 8) || !mem_read(b + 0x18, &arr, 8) ||
        !mem_read(b + 0x14, &an, 4) || !tab || !n || n > 256)
        return 0;
    int on = pick >= 1 && pick <= 9 && arr && an > 15u + (uint32_t)pick;
    /* Snapshot all weather cloud pointers upfront so previously patched entries can be restored. */
    static uintptr_t snap_tab;
    static uint32_t snap_n;
    if (snap_tab && (snap_tab != tab || snap_n != n)) snap_tab = 0; /* table rebuilt */
    if (!on) {
        if (snap_tab)
            for (uint32_t i = 0; i < n; i++) {
                uintptr_t *e = (uintptr_t *)(tab + i * 0x38 + 0x28);
                if (wx_saved[i] && *e != wx_saved[i]) *e = wx_saved[i];
            }
        snap_tab = 0;
        memset(wx_saved, 0, sizeof wx_saved);
        return 0;
    }
    if (!snap_tab) {
        for (uint32_t i = 0; i < n; i++) wx_saved[i] = *(uintptr_t *)(tab + i * 0x38 + 0x28);
        snap_tab = tab, snap_n = n;
    }
    uintptr_t target = arr + 0x1590 + (uintptr_t)pick * 0x170;
    static const uint32_t at[3] = {0x310, 0x314, 0x34c};
    int set = 0;
    for (int k = 0; k < 3; k++) {
        int32_t idx = -1;
        if (!mem_read(b + at[k], &idx, 4) || idx < 0 || (uint32_t)idx >= n) continue;
        uintptr_t *e = (uintptr_t *)(tab + (uint32_t)idx * 0x38 + 0x28);
        if (!*e) continue;
        if (!wx_saved[idx] && *e != target) wx_saved[idx] = *e;
        *e = target;
        set++;
    }
    return set;
}

/* Water struct: +0 quads (stride 0x2c: u16[4] bounds +0, height +0x18, flags +0x1c), +8 count, +0x138 cells (0xff0 x 0xc: heights +0/+4, count +8, first +0xa). */
/* Raising level >= 1 stretches each cell's lowest quad (<= 3.1 m) and fills empty cells with spare 0.3 m quads so water covers the map. */
#define WL_STRUCT_RVA 0x92db3b0u
#define WL_LEVEL_RVA 0xa91d744u
#define WL_QUAD 0x2cu
static struct {
    int init, last, logged;
    int n0, n1;
    uint16_t q0[0x160];
    uint64_t b0[0x160];
    struct {
        uint16_t cell, spare;
        uint64_t bounds, c138;
        uint32_t c140;
    } r1[0x3d];
} wl;

static int wl_check(void) {
    static const struct {
        uint32_t rva;
        uint8_t n, b[24];
    } code[] = {
        {0x13cd353, 7, {0x48, 0x8b, 0x05, 0x56, 0xe0, 0xf0, 0x07}},
        {0x13cd36c, 7, {0x0f, 0xb7, 0x50, 0x08, 0x48, 0x8b, 0x08}},
        {0x4e93a62, 7, {0x48, 0x8b, 0x15, 0x47, 0x79, 0x44, 0x04}},
        {0x4e93a74, 13, {0x4c, 0x8b, 0x02, 0x48, 0x6b, 0xc9, 0x2c, 0xc4, 0xc1, 0x7c, 0x10, 0x04, 0x08}},
        {0x4e93ad1, 13, {0xc5, 0xfa, 0x10, 0x05, 0x6b, 0x9c, 0xa8, 0x05, 0xc5, 0xfa, 0x58, 0x4b, 0x18}},
        {0x4e93ba1, 24, {0x48, 0x8b, 0x15, 0x08, 0x78, 0x44, 0x04, 0x48, 0x8d, 0x04, 0x40, 0x44,
                         0x0f, 0xbf, 0x84, 0x82, 0x42, 0x01, 0x00, 0x00, 0x44, 0x89, 0x41, 0x14}},
        {0x4e93b20, 4, {0x80, 0x79, 0x1c, 0x00}},
        {0x4aa1d90, 8, {0xc5, 0xfa, 0x11, 0x05, 0xac, 0xb9, 0xe7, 0x05}},
    };
    static int ok = -1;
    if (ok < 0) {
        ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof code / sizeof code[0]); i++) {
            uint8_t c[24];
            ok = mem_read(g_image_base + code[i].rva, c, code[i].n) && !memcmp(c, code[i].b, code[i].n);
            if (!ok) log_printf("features: water level: code at +0x%x doesn't match; Water level off", code[i].rva);
        }
    }
    return ok;
}

/* Packed u16[4] bounds (y0, x0, y1, x1) covering water cell i. */
static uint64_t wl_key(uint32_t i) {
    uint32_t col = i % 0x44, row = i / 0x44;
    uint16_t y0 = (uint16_t)(row * 0x200 - 0x4c00), x0 = (uint16_t)(col * 0x200 - 0x4400);
    uint16_t y1 = (uint16_t)(row * 0x200 - 0x4a00), x1 = (uint16_t)(col * 0x200 - 0x4200);
    return (uint64_t)y0 | (uint64_t)x0 << 16 | (uint64_t)y1 << 32 | (uint64_t)x1 << 48;
}

static void wl_raise(uintptr_t ws, int nq) {
    uintptr_t quads = 0;
    uint16_t spares[0x3d];
    int nsp = 0;
    if (!mem_read(ws, &quads, 8) || !quads) return;
    for (uint32_t i = 0; i < 0xff0 && wl.n0 < 0x160; i++) {
        uintptr_t c = ws + 0x138 + i * 0xc;
        int16_t cnt = *(int16_t *)(c + 8), first = *(int16_t *)(c + 0xa);
        uint64_t key = wl_key(i);
        float minh = 1e9f;
        if (first < 0 || cnt < 0 || first + cnt > nq) continue;
        int mid = 0, full = 0;
        for (int q = first; q < first + cnt; q++) {
            uintptr_t qa = quads + (uintptr_t)q * WL_QUAD;
            float h = *(float *)(qa + 0x18);
            if (h <= 0.29f || h >= 0.31f) {
                if (h < minh && 0.31f < h) minh = h;
            } else
                mid = 1;
            if (*(uint64_t *)qa == key) full = 1;
        }
        if (mid) minh = 0.3f;
        if (full || !(minh <= 3.1f)) continue;
        int j = -1;
        for (int q = first; q < first + cnt; q++) {
            uintptr_t qa = quads + (uintptr_t)q * WL_QUAD;
            float h = *(float *)(qa + 0x18);
            if (*(uint8_t *)(qa + 0x1c) == 0 && minh - 0.01f < h && h < minh + 0.01f) j = q;
        }
        if (j < 0) continue;
        if (mid)
            for (int q = first; q < first + cnt && nsp < 0x3d; q++) {
                uintptr_t qa = quads + (uintptr_t)q * WL_QUAD;
                float h = *(float *)(qa + 0x18);
                if (q != j && *(uint8_t *)(qa + 0x1c) == 0 && 0.295f < h && h < 0.305f) spares[nsp++] = (uint16_t)q;
            }
        uintptr_t qj = quads + (uintptr_t)j * WL_QUAD;
        wl.q0[wl.n0] = (uint16_t)j;
        wl.b0[wl.n0++] = *(uint64_t *)qj;
        *(uint64_t *)qj = key;
    }
    for (uint32_t i = 0; i < 0xff0 && wl.n1 < nsp; i++) {
        uintptr_t c = ws + 0x138 + i * 0xc;
        if (*(int16_t *)(c + 8) != 0) continue;
        uint16_t sp = spares[wl.n1];
        uintptr_t qa = quads + (uintptr_t)sp * WL_QUAD;
        wl.r1[wl.n1].cell = (uint16_t)i, wl.r1[wl.n1].spare = sp;
        wl.r1[wl.n1].c140 = *(uint32_t *)(c + 8);
        wl.r1[wl.n1].c138 = *(uint64_t *)c;
        wl.r1[wl.n1].bounds = *(uint64_t *)qa;
        wl.n1++;
        *(uint64_t *)qa = wl_key(i);
        float h = *(float *)(qa + 0x18);
        *(float *)(c + 4) = h;
        *(float *)c = h;
        *(uint32_t *)(c + 8) = (uint32_t)sp << 16 | 1;
    }
    log_printf("features: water level: %d quads stretched over their cells, %d spare quads into empty cells", wl.n0,
               wl.n1);
}

static void wl_restore(uintptr_t ws) {
    uintptr_t quads = 0;
    if (!ws || !mem_read(ws, &quads, 8) || !quads) {
        wl.n0 = wl.n1 = 0;
        return;
    }
    int n0 = wl.n0, n1 = wl.n1;
    while (wl.n1) {
        wl.n1--;
        uintptr_t c = ws + 0x138 + wl.r1[wl.n1].cell * 0xc;
        *(uint32_t *)(c + 8) = wl.r1[wl.n1].c140;
        *(uint32_t *)c = (uint32_t)wl.r1[wl.n1].c138;
        *(uint32_t *)(c + 4) = (uint32_t)(wl.r1[wl.n1].c138 >> 32);
        *(uint64_t *)(quads + (uintptr_t)wl.r1[wl.n1].spare * WL_QUAD) = wl.r1[wl.n1].bounds;
    }
    while (wl.n0) {
        wl.n0--;
        *(uint64_t *)(quads + (uintptr_t)wl.q0[wl.n0] * WL_QUAD) = wl.b0[wl.n0];
    }
    if (n0 || n1) log_printf("features: water level: %d quads and %d cells put back", n0, n1);
}

static void wl_tick(void) {
    if (r.wt_level < 0 || !wl_check()) return;
    float *level = (float *)(g_image_base + WL_LEVEL_RVA);
    if (!wl.init) {
        wl.init = 1;
        int v = (int)*level;
        if (*level >= 301.0f || *level <= -51.0f) v = 0;
        if (!menu_get(PG_WATER, r.wt_level)) menu_set(PG_WATER, r.wt_level, v);
        wl.last = 0x7fffffff;
    }
    int v = menu_get(PG_WATER, r.wt_level);
    if (v == wl.last) return;
    wl.last = v;
    uintptr_t ws = 0;
    mem_read(g_image_base + WL_STRUCT_RVA, &ws, 8);
    if (v < 1) {
        wl_restore(ws);
    } else if (ws && wl.n0 == 0) {
        uint16_t count = 0;
        mem_read(ws + 8, &count, 2);
        if (count == 0x1c30) wl_raise(ws, count);
        else if (!wl.logged++) log_printf("features: water level: %u quads, not the PS5's 0x1c30: only the level is set", count);
    }
    *level = (float)v;
    log_printf("features: water level %d m", v);
}

/* Water settings map (+0xab46948: sorted {u32 key, pad, ptr}, u16 count +8); weather entry +0x20 selects key. */
/* Rewrites entry WK_KEY's 8 items (ids 0x504..0x50a look, 0x4da wave) and redirects active weather indices to it. */
#define WK_MAP_RVA 0xab46948u
#define WK_KEY 0x45c49d82u
static struct {
    int saved, look, wave;
    uint8_t blk[0x60];
    uint32_t keys[256];
} wk = {0, -1, -1};

static int wk_check(void) {
    static const struct {
        uint32_t rva;
        uint8_t n, b[32];
    } code[] = {
        {0x181cbcc, 30, {0x48, 0x8b, 0x0d, 0xe5, 0x92, 0x32, 0x09, 0xc5, 0xc8, 0x57, 0xf6, 0x48, 0x6b, 0xc0, 0x38,
                         0x8b, 0x54, 0x01, 0x20, 0x85, 0xd2, 0x74, 0x29, 0x48, 0x8d, 0x0d, 0xd6, 0x9c, 0x32, 0x09}},
        {0x181cbf4, 15, {0x8b, 0x48, 0x04, 0x85, 0xc9, 0x7e, 0x11, 0x48, 0x8b, 0x40, 0x08, 0x81, 0x38, 0x8a, 0x04}},
        {0x181cc1b, 4, {0x48, 0x83, 0xc0, 0x0c}},
        {0x494d4b, 20, {0x44, 0x0f, 0xb7, 0x81, 0x90, 0x00, 0x00, 0x00, 0x4d, 0x85,
                        0xc0, 0x74, 0x52, 0x48, 0x8b, 0x89, 0x88, 0x00, 0x00, 0x00}},
    };
    static int ok = -1;
    if (ok < 0) {
        ok = wx_base() != 0;
        for (int i = 0; ok && i < (int)(sizeof code / sizeof code[0]); i++) {
            uint8_t c[32];
            ok = mem_read(g_image_base + code[i].rva, c, code[i].n) && !memcmp(c, code[i].b, code[i].n);
            if (!ok) log_printf("features: water look: code at +0x%x doesn't match; Water look off", code[i].rva);
        }
    }
    return ok;
}

static const float wk_table[11][6] = {
    {0, 0, 0, 1, 1, 1},        {0, 0, 0, 1, 1, 1},         {205, 160, 125, 399, 399, 499},
    {60, 0, 0, 1, 1, 1},       {.5f, 4, 8, 50, 15, 10},    {2, 10, 100, 100, 20, 1},
    {50, 50, 40, 150, 150, 150}, {15, 25, 10, 320, 300, 340}, {20, 99, 22, 100, 199, 400},
    {0, 0, 0, 1000, 1000, 1000}, {300, 300, 300, 300, 300, 300},
};

static void wk_tick(void) {
    if (r.wt_look < 0 || !wk_check()) return;
    int look = menu_get(PG_WATER, r.wt_look), wave = r.wt_wave >= 0 ? menu_get(PG_WATER, r.wt_wave) : 0;
    int active = look > 0 || wave > 0;
    if (!active && !wk.saved) return;
    uintptr_t wx = wx_base(), tab = 0, map = 0;
    uint32_t n = 0;
    uint16_t mn = 0;
    if (!mem_read(wx, &n, 4) || !mem_read(wx + 0x38, &tab, 8) || !mem_read(g_image_base + WK_MAP_RVA, &map, 8) ||
        !mem_read(g_image_base + WK_MAP_RVA + 8, &mn, 2) || !map || !tab || mn > 0x2000 || n - 1 >= 0x100)
        return;
    uint32_t lo = 0, hi = mn;
    uintptr_t p = 0;
    while (lo < hi) {
        uint32_t mid = (lo + hi) >> 1, k = 0;
        if (!mem_read(map + mid * 16, &k, 4)) return;
        if (k == WK_KEY) {
            mem_read(map + mid * 16 + 8, &p, 8);
            break;
        }
        if (k < WK_KEY) lo = mid + 1;
        else hi = mid;
    }
    int32_t cnt = 0;
    uint64_t z = 1;
    uintptr_t blk = 0;
    if (!p || !mem_read(p + 4, &cnt, 4) || cnt != 8 || !mem_read(p + 0x28, &z, 8) || z || !mem_read(p + 8, &blk, 8) ||
        !blk)
        return;
    if (active) {
        if (!wk.saved) {
            mem_read(blk, wk.blk, 0x60);
            wk.saved = 1;
        }
        if (look != wk.look || wave != wk.wave) {
            wk.look = look, wk.wave = wave;
            int row = look >= 1 && look <= 10 ? look : 0;
            uint8_t *b = (uint8_t *)blk;
            uint32_t id = 0x504, zero = 0;
            float f = row ? 1.0f : 0.0f;
            memcpy(b, &id, 4), memcpy(b + 4, &f, 4), memcpy(b + 8, &zero, 4);
            for (int i = 0; i < 6; i++) {
                id = 0x505 + i;
                memcpy(b + 0xc + 12 * i, &id, 4), memcpy(b + 0x10 + 12 * i, &wk_table[row][i], 4);
                memcpy(b + 0x14 + 12 * i, &zero, 4);
            }
            if (wave < 1) memcpy(b + 0x54, b, 12);
            else {
                id = 0x4da, f = (float)wave * 0.1f;
                memcpy(b + 0x54, &id, 4), memcpy(b + 0x58, &f, 4), memcpy(b + 0x5c, &zero, 4);
            }
            log_printf("features: water look %d, wave %d: entry %08x rewritten", look, wave, WK_KEY);
        }
        static const uint32_t at[3] = {0x310, 0x314, 0x34c};
        for (int k = 0; k < 3; k++) {
            int32_t idx = -1;
            if (!mem_read(wx + at[k], &idx, 4) || idx < 0 || (uint32_t)idx >= n) continue;
            uint32_t *key = (uint32_t *)(tab + (uint32_t)idx * 0x38 + 0x20);
            if (!wk.keys[idx] && *key != WK_KEY) wk.keys[idx] = *key;
            *key = WK_KEY;
        }
    } else {
        for (uint32_t i = 0; i < n; i++)
            if (wk.keys[i]) {
                *(uint32_t *)(tab + i * 0x38 + 0x20) = wk.keys[i];
                wk.keys[i] = 0;
            }
        memcpy((void *)blk, wk.blk, 0x60);
        wk.look = wk.wave = -1;
        wk.saved = 0;
        log_printf("features: water look: entry %08x and the weather keys put back", WK_KEY);
    }
}

/* Blood globals (floats 0.01 no blood / 2.0 extra gore, bytes 1/0) and no-blood ped flags 39, 245, 246. */
#define GR_F1_RVA 0xa9b0524u
#define GR_F2_RVA 0xab3cbc4u
#define GR_B_RVA 0xa9b0528u
static struct {
    int mode;
    float f1, f2;
    uint8_t b0, b1;
    unsigned rr;
    struct {
        nat_ref p;
        uint8_t flags;
    } slot[32];
    nat_ref pooled[64];
    unsigned npooled;
} gr;
static const uint8_t gr_flag[3] = {39, 245, 246};

static int gr_check(void) {
    static const struct {
        uint32_t rva;
        uint8_t n, b[27];
    } code[] = {
        {0x337e0f0, 27, {0xb8, 0xcd, 0xcc, 0xcc, 0x3e, 0x89, 0x05, 0x29, 0x24, 0x63, 0x07, 0x89, 0x05, 0xc3,
                         0xea, 0x7b, 0x07, 0x66, 0xc7, 0x05, 0x1e, 0x24, 0x63, 0x07, 0x01, 0x01, 0xc3}},
        {0x337e110, 27, {0xb8, 0x00, 0x00, 0x40, 0x3f, 0x89, 0x05, 0x09, 0x24, 0x63, 0x07, 0x89, 0x05, 0xa3,
                         0xea, 0x7b, 0x07, 0x66, 0xc7, 0x05, 0xfe, 0x23, 0x63, 0x07, 0x00, 0x00, 0xc3}},
        {0x591d950, 27, {0xb8, 0x00, 0x00, 0x80, 0x3f, 0x89, 0x05, 0xc9, 0x2b, 0x09, 0x05, 0x89, 0x05, 0x63,
                         0xf2, 0x21, 0x05, 0x66, 0xc7, 0x05, 0xbe, 0x2b, 0x09, 0x05, 0x00, 0x00, 0xc3}},
        {0x1451cc2, 15, {0x81, 0xfe, 0xf8, 0x58, 0x1d, 0xca, 0x0f, 0x94, 0xc1, 0x84, 0x0d, 0x58, 0xe8, 0x55, 0x09}},
    };
    static int ok = -1;
    if (ok < 0) {
        ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof code / sizeof code[0]); i++) {
            uint8_t c[27];
            ok = mem_read(g_image_base + code[i].rva, c, code[i].n) && !memcmp(c, code[i].b, code[i].n);
            if (!ok) log_printf("features: blood & gore: code at +0x%x doesn't match; Blood & gore off", code[i].rva);
        }
    }
    return ok;
}

static void gr_flags(int s, int on) {
    nat_ref p = gr.slot[s].p;
    for (int k = 0; k < 3; k++)
        nat_call(N_SET_PED_CONFIG_FLAG,
                 (uint64_t[4]){p.a, p.b, gr_flag[k], on ? 1u : (uint64_t)(gr.slot[s].flags >> k & 1)}, 4, NULL);
}

static void gr_tick(nat_ref ped, unsigned ticks) {
    if (r.in_gore < 0 || !gr_check()) return;
    int mode = menu_get(PG_INSANITY, r.in_gore);
    if (mode < 0 || mode > 2) mode = 0;
    float *f1 = (float *)(g_image_base + GR_F1_RVA), *f2 = (float *)(g_image_base + GR_F2_RVA);
    uint8_t *b = (uint8_t *)(g_image_base + GR_B_RVA);
    if (mode != gr.mode) {
        if (gr.mode) {
            *f1 = gr.f1, *f2 = gr.f2, b[0] = gr.b0, b[1] = gr.b1;
            log_printf("features: blood & gore: globals back (%.2f %.2f %d %d)", gr.f1, gr.f2, gr.b0, gr.b1);
        }
        for (int s = 0; s < 32; s++)
            if (gr.slot[s].p.a) {
                if (exists(gr.slot[s].p)) gr_flags(s, 0);
                gr.slot[s].p = (nat_ref){0, 0};
            }
        gr.mode = mode;
    }
    if (!mode) return;
    float v = mode == 1 ? 0.01f : 2.0f;
    if (*f1 != v || *f2 != v || b[0] != (mode == 1) || b[1] != b[0]) {
        gr.f1 = *f1, gr.f2 = *f2, gr.b0 = b[0], gr.b1 = b[1];
        *f1 = *f2 = v;
        b[0] = b[1] = mode == 1;
        log_printf("features: blood & gore mode %d: %.2f, bytes %d (were %.2f %.2f %d %d)", mode, v, mode == 1, gr.f1,
                   gr.f2, gr.b0, gr.b1);
    }
    vec3 me = coords_of(ped);
    if (mode == 1)
        for (int i = 0, left = 4; i < 32 && left; i++) {
            int s = gr.rr++ & 31;
            if (!gr.slot[s].p.a) continue;
            if (exists(gr.slot[s].p)) {
                vec3 q = coords_of(gr.slot[s].p);
                if ((q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y) <= 2025.0f) {
                    nat_ref p = gr.slot[s].p;
                    left--;
                    nat_call(N_CLEAR_PED_BLOOD_DAMAGE, (uint64_t[2]){p.a, p.b}, 2, NULL);
                    nat_call(N_CLEAR_PED_DAMAGE_DECAL_BY_ZONE, (uint64_t[4]){p.a, p.b, 0x11, 0}, 4, NULL);
                    continue;
                }
                gr_flags(s, 0);
            }
            gr.slot[s].p = (nat_ref){0, 0};
        }
    if (ticks & 3) return;
    int free_s = -1;
    for (int s = 0; mode == 1 && s < 32 && free_s < 0; s++)
        if (!gr.slot[s].p.a) free_s = s;
    if (mode == 1 && free_s < 0) return;
    nat_ref list[65];
    int n = nearby(ped, 0, list + 1, 64) + 1;
    list[0] = ped;
    float r2 = mode == 1 ? 900.0f : 1600.0f;
    for (int i = 0; i < n; i++) {
        nat_ref p = list[i];
        if (i && same(p, ped)) continue;
        if (!exists(p)) continue;
        vec3 q = coords_of(p);
        float dx = q.x - me.x, dy = q.y - me.y, dz = q.z - me.z;
        if (dx * dx + dy * dy + dz * dz > r2) continue;
        int dead = (int)(nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){p.a, p.b}, 2, NULL) & 1);
        if (mode == 2 && !dead) continue;
        int fresh = 1;
        for (int s = 0; mode == 1 && s < 32 && fresh; s++) fresh = !same(gr.slot[s].p, p);
        for (int s = 0; mode == 2 && s < 64 && fresh; s++) fresh = !same(gr.pooled[s], p);
        if (!fresh) continue;
        if (mode == 2) {
            nat_call(N_ADD_BLOOD_POOLS_FOR_PED, (uint64_t[2]){p.a, p.b}, 2, NULL);
            gr.pooled[gr.npooled++ & 63] = p;
            log_printf("features: blood & gore: blood pools for %llx", (unsigned long long)p.a);
        } else {
            gr.slot[free_s].p = p;
            gr.slot[free_s].flags = 0;
            for (int k = 0; k < 3; k++)
                gr.slot[free_s].flags |=
                    (uint8_t)((nat_call(N_GET_PED_CONFIG_FLAG, (uint64_t[3]){p.a, p.b, gr_flag[k]}, 3, NULL) & 1) << k);
            gr_flags(free_s, 1);
        }
        break;
    }
}

#define UFO_HELI 0x964e35f77d2e6f77ull
#define UFO_PROP 0x0fe0916fd0a26a71ull
static struct {
    int st; /* 0 off, 1 heli asked, 2 heli made, 3 UFO asked, 4 attached */
    unsigned t0;
    int warped, made;
    nat_ref heli, ufo, pre;
    nat_ref known[16];
    int nknown;
} ufo;

static void ufo_off(nat_ref ped, const char *why) {
    if (exists(ufo.ufo)) {
        nat_call(N_DETACH_ENTITY, (uint64_t[4]){ufo.ufo.a, ufo.ufo.b, 1, 1}, 4, NULL);
        delete_ped(ufo.ufo);
    }
    if (exists(ufo.heli)) {
        ped_bool(N_SET_ENTITY_VISIBLE, ufo.heli, 1);
        if (same(my_vehicle(ped), ufo.heli)) {
            if (vs.made.a && !same(vs.made, ufo.heli) && exists(vs.made) && !same(my_vehicle(ped), vs.made))
                delete_ped(vs.made);
            vs.made = ufo.heli;
        } else
            delete_ped(ufo.heli);
    }
    log_printf("features: ufo off (st %d): %s", ufo.st, why);
    memset(&ufo, 0, sizeof ufo);
    if (r.al_fly_ufo >= 0 && menu_get(PG_ALIEN, r.al_fly_ufo)) menu_set(PG_ALIEN, r.al_fly_ufo, 0);
}

static void ufo_tick(nat_ref ped, unsigned ticks) {
    int on = r.al_fly_ufo >= 0 && menu_get(PG_ALIEN, r.al_fly_ufo);
    if (!on && !ufo.st) return;
    if (!on) {
        ufo_off(ped, "row off");
        return;
    }
    if (ufo.st == 0) {
        if (!(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){UFO_HELI}, 1, NULL) & 1)) {
            menu_note("Fly UFO: the heli isn't a model in this build");
            ufo_off(ped, "heli model not valid");
            return;
        }
        model_request(UFO_HELI);
        model_request(UFO_PROP);
        nat_ref list[64];
        int n = nearby(ped, 1, list, 64);
        ufo.nknown = 0;
        for (int i = 0; i < n && ufo.nknown < 16; i++)
            if (model_of(list[i]) == UFO_HELI) ufo.known[ufo.nknown++] = list[i];
        ufo.st = 1, ufo.t0 = ticks;
        log_printf("features: ufo on");
        return;
    }
    if (ufo.st == 1) {
        if (ticks - ufo.t0 > 900) {
            ufo_off(ped, "the heli did not spawn");
            return;
        }
        if (!ufo.made) {
            if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){UFO_HELI}, 1, NULL) & 1)) {
                model_request(UFO_HELI);
                return;
            }
            vec3 p = coords_of(ped);
            float hd = entity_heading(ped);
            p.x -= sinf(hd * 0.0174533f) * 6.0f;
            p.y += cosf(hd * 0.0174533f) * 6.0f;
            vehicle_create(UFO_HELI, p, hd * 0.0174533f);
            ufo.made = 1;
            return;
        }
        nat_ref list[64];
        int n = nearby(ped, 1, list, 64);
        for (int i = 0; i < n; i++) {
            if (model_of(list[i]) != UFO_HELI) continue;
            int old = 0;
            for (int k = 0; k < ufo.nknown && !old; k++) old = same(ufo.known[k], list[i]);
            if (old) continue;
            ufo.heli = list[i];
            ufo.st = 2, ufo.t0 = ticks, ufo.made = 0;
            log_printf("features: ufo: heli %llx", (unsigned long long)ufo.heli.a);
            return;
        }
        return;
    }
    int in = exists(ufo.heli) && same(my_vehicle(ped), ufo.heli);
    if (!exists(ufo.heli) || (ufo.st >= 3 && !in)) {
        ufo_off(ped, exists(ufo.heli) ? "left the heli" : "the heli is gone");
        return;
    }
    if (ufo.st == 2) {
        if (in) {
            if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){UFO_PROP}, 1, NULL) & 1)) {
                model_request(UFO_PROP);
                if (ticks - ufo.t0 > 900) ufo_off(ped, "the UFO model did not load");
                return;
            }
            vec3 at = coords_of(ufo.heli);
            ped_bool(N_SET_ENTITY_VISIBLE, ufo.heli, 0);
            ufo.pre = closest_object(at, 30.0f, UFO_PROP);
            uint64_t a[11] = {0};
            float v[4] = {at.x, at.y, at.z, 0};
            a[0] = UFO_PROP;
            memcpy(&a[1], v, 16);
            a[4] = 1; /* dynamic */
            a[10] = ASYNC_RESULT_TYPE;
            uint64_t res = nat_call(N_VI_CREATE_OBJECT_ASYNC, a, 11, NULL);
            log_printf("features: ufo: prop create -> %llx", (unsigned long long)res);
            ufo.st = 3, ufo.t0 = ticks;
            return;
        }
        if (ticks - ufo.t0 >= 10 && !ufo.warped) {
            ufo.warped = 1;
            warp_into_veh(ped, ufo.heli);
        } else if (ticks - ufo.t0 > 300)
            ufo_off(ped, "not in the heli after 300 ticks");
        return;
    }
    if (ufo.st == 3) {
        nat_ref o = closest_object(coords_of(ufo.heli), 30.0f, UFO_PROP);
        if (!o.a || same(o, ufo.pre)) {
            if (ticks - ufo.t0 > 900) ufo_off(ped, "the UFO did not spawn");
            return;
        }
        ufo.ufo = o;
        nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){o.a, o.b, 0}, 3, NULL);
        float off[4] = {0.0f, -2.7f, -1.3f, 0}, rot[4] = {0, 0, 0, 0};
        uint64_t a[14] = {o.a, o.b, ufo.heli.a, ufo.heli.b, (uint64_t)(int64_t)-1, 0, 0, 0, 0, 0, 0, 0, 0, 2};
        memcpy(&a[5], off, 16);
        memcpy(&a[7], rot, 16);
        nat_call(N_ATTACH_ENTITY_TO_ENTITY, a, 14, NULL);
        nat_call(N_SET_ENTITY_COLLISION, (uint64_t[5]){o.a, o.b, 0, 0, 0}, 5, NULL);
        ufo.st = 4;
        log_printf("features: ufo attached %llx to heli %llx", (unsigned long long)o.a, (unsigned long long)ufo.heli.a);
        return;
    }
    if (!exists(ufo.ufo)) ufo_off(ped, "the UFO is gone");
}

/* World doors: CDoorComponent (CObject ECS comp 0x05) -> CDoorSystemData* (+0x40).
 * CDoorSystemData has 13 priority layers at +0x40..+0xa0 (layer 12 = highest priority, overrides scripts).
 * 0x1360120 = CDoorSystemData::ApplyStateRequest(dsd, layer, const u32 req[3], bool clear_first)
 * 0x1219100 = CDoorSystemData::ClearLayer(dsd, layer)
 * Both recompute [dsd+0x34] and apply the physics latch/unlatch to the live CDoorComponent. */
#define DOOR_ECS_NCOMP_RVA 0xabbe024ull
#define DOOR_ECS_INDEX_RVA 0xabbe030ull
#define DOOR_ECS_MGR_RVA   0xabbe040ull
#define DOOR_APPLY_REQ_RVA 0x1360120ull
#define DOOR_CLEAR_LYR_RVA 0x1219100ull
#define DOOR_LAYER         12u
#define DOOR_LOCK_MASK     0x00380001u /* bit 0 = locked, bits 19-21 = force-unlock/conditional overrides */

typedef void(__fastcall *door_apply_fn)(uintptr_t dsd, uint16_t layer, const uint32_t req[3], uint8_t clear_first);
typedef void(__fastcall *door_clear_fn)(uintptr_t dsd, uint16_t layer);

static int door_check(void) {
    static const uint8_t p_apply[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                        0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x58};
    static const uint8_t p_clear[13] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30,
                                        0x48, 0x89, 0xce, 0x0f, 0xb7, 0xda};
    static int ok = -1;
    if (ok < 0) {
        uint8_t b0[16], b1[13];
        ok = g_image_base != 0 &&
             mem_read(g_image_base + DOOR_APPLY_REQ_RVA, b0, sizeof b0) && !memcmp(b0, p_apply, sizeof b0) &&
             mem_read(g_image_base + DOOR_CLEAR_LYR_RVA, b1, sizeof b1) && !memcmp(b1, p_clear, sizeof b1);
        if (!ok) log_printf("features: doors: code signature mismatch; door toggles off");
    }
    return ok;
}

/* mode: 1 = force lock, 0 = force unlock, -1 = clear our layer-12 override */
static int doors_apply(nat_ref ped, int mode, float radius) {
    ep_hdr h;
    if (!door_check() || !ep_header(&h)) return 0;
    uint32_t ncomp = 0;
    uintptr_t idx_tbl = 0, comp_mgr = 0, pbase5 = 0;
    uint64_t esize5 = 0;
    if (!mem_read(g_image_base + DOOR_ECS_NCOMP_RVA, &ncomp, 4) || ncomp <= 5 || ncomp > 32 ||
        !mem_read(g_image_base + DOOR_ECS_INDEX_RVA, &idx_tbl, 8) || !idx_tbl ||
        !mem_read(g_image_base + DOOR_ECS_MGR_RVA, &comp_mgr, 8) || !comp_mgr ||
        !mem_read(comp_mgr + 5 * 0x10, &pbase5, 8) || !pbase5 ||
        !mem_read(comp_mgr + 5 * 0x10 + 8, &esize5, 8) || esize5 < 0xa0)
        return 0;
    door_apply_fn fn_apply = (door_apply_fn)(g_image_base + DOOR_APPLY_REQ_RVA);
    door_clear_fn fn_clear = (door_clear_fn)(g_image_base + DOOR_CLEAR_LYR_RVA);
    vec3 me = coords_of(ped);
    float r2 = radius * radius;
    int changed = 0;
    uint32_t fl[256];
    for (uint32_t i0 = 0; i0 < h.count; i0 += 256) {
        uint32_t chunk = h.count - i0 < 256 ? h.count - i0 : 256;
        if (!mem_read(h.flags + (uintptr_t)i0 * 4, fl, (size_t)chunk * 4)) continue;
        for (uint32_t j = 0; j < chunk; j++) {
            ep_ent e;
            if (!ep_slot(&h, i0 + j, fl[j], 4, &e)) continue;
            float dx = e.p.x - me.x, dy = e.p.y - me.y, dz = e.p.z - me.z;
            if (dx * dx + dy * dy + dz * dz > r2) continue;
            uint32_t so = e.id & 0x1ffffu;
            uint16_t cs = 0xffff;
            if (!mem_read(idx_tbl + ((uintptr_t)so * ncomp + 5) * 2, &cs, 2) || cs == 0xffff) continue;
            uintptr_t c5 = pbase5 + (uintptr_t)cs * (size_t)esize5;
            uintptr_t dsd = 0;
            if (!mem_read(c5 + 0x40, &dsd, 8) || !dsd) continue;
            uint32_t lyr[2] = {0, 0};
            if (!mem_read(dsd + 0x40 + DOOR_LAYER * 8, lyr, 8)) continue;
            if (mode < 0) {
                if (lyr[0] || lyr[1]) {
                    fn_clear(dsd, DOOR_LAYER);
                    changed++;
                }
            } else {
                uint32_t want_val = mode ? 1u : 0u;
                if ((lyr[0] & DOOR_LOCK_MASK) != DOOR_LOCK_MASK || (lyr[1] & DOOR_LOCK_MASK) != want_val) {
                    uint32_t req[3] = {DOOR_LOCK_MASK, want_val, 0u};
                    fn_apply(dsd, DOOR_LAYER, req, 0);
                    changed++;
                }
            }
        }
    }
    return changed;
}

static void doors_tick(nat_ref ped, unsigned ticks) {
    if (ticks % 10) return;
    int unlock_on = r.w_door_unlock >= 0 && menu_get(PG_WORLD, r.w_door_unlock);
    int lock_on = r.w_door_lock >= 0 && menu_get(PG_WORLD, r.w_door_lock);
    if (unlock_on)
        doors_apply(ped, 0, 25.0f);
    else if (lock_on)
        doors_apply(ped, 1, 15.0f);
}

static int lm_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_WORLD && e->row == r.w_door_unlock && r.w_door_unlock >= 0) {
        if (e->value) {
            if (r.w_door_lock >= 0 && menu_get(PG_WORLD, r.w_door_lock)) menu_set(PG_WORLD, r.w_door_lock, 0);
            int c = doors_apply(ped, 0, 25.0f);
            _snprintf_s(note, n, _TRUNCATE, "Keep doors unlocked ON (%d doors)", c);
        } else {
            int c = doors_apply(ped, -1, 35.0f);
            _snprintf_s(note, n, _TRUNCATE, "Keep doors unlocked OFF (%d restored)", c);
        }
        return 1;
    }
    if (e->page == PG_WORLD && e->row == r.w_door_lock && r.w_door_lock >= 0) {
        if (e->value) {
            if (r.w_door_unlock >= 0 && menu_get(PG_WORLD, r.w_door_unlock)) menu_set(PG_WORLD, r.w_door_unlock, 0);
            int c = doors_apply(ped, 1, 15.0f);
            _snprintf_s(note, n, _TRUNCATE, "Lock nearby doors ON (%d locked)", c);
        } else {
            int c = doors_apply(ped, -1, 35.0f);
            _snprintf_s(note, n, _TRUNCATE, "Lock nearby doors OFF (%d restored)", c);
        }
        return 1;
    }
    if (e->page == PG_ALIEN && e->row == r.al_fly_ufo && r.al_fly_ufo >= 0) {
        _snprintf_s(note, n, _TRUNCATE, e->value ? "Fly UFO: spawning the heli..." : "Fly UFO off");
        return 1;
    }
    if (e->page == PG_INSANITY && e->row == r.in_gore && r.in_gore >= 0) {
        if (!gr_check()) _snprintf_s(note, n, _TRUNCATE, "Blood & gore: the game's code isn't the expected one");
        return 1;
    }
    if (e->page == PG_WATER && (e->row == r.wt_level || e->row == r.wt_look) && e->row >= 0) {
        if (e->row == r.wt_level ? !wl_check() : !wk_check())
            _snprintf_s(note, n, _TRUNCATE, "The game's water code isn't the expected one");
        return 1;
    }
    return 0;
}

static void lm_tick(nat_ref ped, unsigned ticks) {
    wl_tick();
    wk_tick();
    gr_tick(ped, ticks);
    ufo_tick(ped, ticks);
    doors_tick(ped, ticks);
}
