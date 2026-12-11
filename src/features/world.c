/* Part of features.c, compiled only through it: Clear area, entity pool, Nearby, Clouds, Water, Blood & gore, Fly UFO. */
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
    uint64_t a[4] = {0, 0, 0, 1};
    memcpy(&a[0], v, 16);
    memcpy(&a[2], &rad, 4);
    nat_call(N_CLEAR_AREA, a, 4, NULL);
}

/* Clear area with types picked: deletes what GET_PED_NEARBY_VEHICLES /
 * _PEDS return within the radius (not the player or their vehicle); peds
 * split by IS_PED_HUMAN. Counts go into got[3]: vehicles, peds, animals. */
static int exists(nat_ref e);
static int same(nat_ref x, nat_ref y);
static int is_human(nat_ref p) { return (int)(nat_call(N_IS_PED_HUMAN, (uint64_t[2]){p.a, p.b}, 2, NULL) & 1); }
static void delete_ped(nat_ref p);
static nat_ref clr_seen[256];
static int clr_nseen; /* refs already deleted in this Clear area (deletion lands a frame later) */
static void clear_types(nat_ref ped, float rad, int veh, int peds, int animals, int got[3]) {
    nat_ref list[64], mine = my_vehicle(ped);
    vec3 me = coords_of(ped);
    got[0] = got[1] = got[2] = 0;
    /* the nearby lists are capped: go again while a round deleted something */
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

/* ---- Entity pool: Clear area 0x56 "Objects", ESP 0x1c "Object model hashes" ----
 * (ep_*; compile-checked only, untested in game)
 * The PS5 menu walks the game's object pool (g_eb99520, its copy of the
 * pointer [0xe0ebcb0] the handle lookup reads). The Xbox pool is
 * [image+0xabbe2e8]: the handle -> entity lookup 0x43694c reads it (flags
 * [+0x28], mask [+0x30], base [+0], stride [+8]); its init 0x16cbe00 lays the
 * header out as base +0, stride +8, count +0xc, flags +0x28 (u32 each),
 * mask +0x30 = 0x1ffff; the allocation at 0x5ad8f02 has 0x110-byte entries
 * as the PS5's. A slot is in use when (~flags[i] & mask) == 0.
 * The entity is the same as the PS5's: type byte +0x30 (2 vehicle, 3 ped,
 * 4 object: 0x350215 compares it), position +0x70 plus 32 * the shorts at
 * +0x7c / +0x7e (0x3501d6 reads +0x70, 0x4dc3790 applies the packed offset
 * with the {32, 32, 0, 0} at image+0x6159c90), z +0x78, id +0x9c (0x4f6cf).
 * The model hash as GET_ENTITY_MODEL's 0xc51659 gets it: [+0x20], its index
 * +0x5c through 0x4e929d0, +0x60 of what that returns.
 * PS5 FUN_00143bd5 (the object filter Clear uses): +0x38 set, component
 * game_897140(id) (Xbox 0x50bb780, the same body: table 0xabbf3b0, byte
 * +0x66) present, and not game_417710(id)'s byte +0x14c (Xbox 0x4dd11b0
 * tests it through 0x4de6250).
 * Entity -> handle: PS5 FUN_00139736 calls game_c962f0(ent, out, 0) and
 * mode 2 when that's empty and the guid pool has room; Xbox 0x2a6520 is the
 * same function (cmp r8d,2 / 1; mode 2 makes the handle). The guid pool's
 * headroom check isn't mapped on Xbox, so mode 2 runs without it (one
 * handle per object deleted, at most 6 a tick). */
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

/* What the walkers need of one entity (read in one go). */
typedef struct {
    uintptr_t at;
    uint32_t id;
    vec3 p;
} ep_ent;

/* Slot i: 1 when it holds an entity of `type` (its fields in *e). */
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

/* PS5 FUN_00143bd5. */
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

/* Clear area's object pass (PS5 menu_00100000.c ~6417-6460, mask bit 8):
 * while the clear runs, at most 6 objects a tick, from a cursor going round
 * the pool: within the radius, not at the player's own spot (d^2 >= 1),
 * passing the filter: SET_ENTITY_AS_MISSION_ENTITY(1, 1), DELETE_OBJECT. */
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

/* Objects Clear would take within rad (self-test). */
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

/* ESP "Object model hashes" (PS5 menu_00100000.c ~7872-8070): the object
 * pool, a quarter of it a frame, the nearest 16 within Max distance, each
 * labelled "0x" + its model hash's 16 hex digits at the object's position.
 * The PS5 rebuilds its list every frame from the quarter it walked; here a
 * full round (4 ticks) is gathered before it's shown, so the labels don't
 * blink, and each shown object is re-read (same id, still an object). */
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
/* ---- end of Entity pool ---- */

/* The nearby lists refresh over a few frames: Clear area with types goes on
 * for a second so what was past the list's cap goes too. */
static struct { int left, tv, tp, ta, to, got[3], gobj; float rad; } clr; /* to / gobj: Objects (entity pool block) */
static void clear_tick(nat_ref ped) {
    if (clr.left <= 0) return;
    clr.left--;
    int got[3];
    clear_types(ped, clr.rad, clr.tv, clr.tp, clr.ta, got);
    for (int k = 0; k < 3; k++) clr.got[k] += got[k];
    if (clr.to) clr.gobj += ep_clear_objects(coords_of(ped), clr.rad); /* Objects (entity pool block) */
    if (!clr.left) log_printf("features: clear area done: %d vehicles, %d peds, %d animals, %d objects", clr.got[0], clr.got[1], clr.got[2], clr.gobj);
}

static void fow_tick(void) {
    if (fow_tile < 0) return;
    for (int k = 0; k < 66 && fow_tile < 4356; k++, fow_tile++) {
        int gx = fow_tile % 66, gy = fow_tile / 66;
        float v[4] = {-6500.0f + gx * 200.0f, -6500.0f + gy * 200.0f, 0.0f, 0.0f};
        uint64_t a[3] = {0, 0, 0};
        memcpy(&a[0], v, 16);
        nat_call(N_SET_MINIMAP_FOW_REVEAL_COORDINATE, a, 3, NULL);
    }
    if (fow_tile >= 4356) {
        fow_tile = -1;
        menu_note("Map fog revealed");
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

/* Weather > Clouds (PS5 menu_main.c ~1982-2025, list var 0x1bad44). The
 * game's weather manager has the PS5's layout on Xbox: PS5 0xdb96a00 is
 * image+0xab45e80. +0 u32 count of weather types, +0x38 the type table
 * (0x38-byte entries, +0x28 the type's cloud settings), +0x18 / +0x14 the
 * cloud settings array (0x170 each) and its count, +0x310 / +0x314 / +0x34c
 * the previous / next / third weather index. Checked by the game's own
 * GET_PREV / GET_NEXT_WEATHER_TYPE_HASH_NAME helpers (0x3eb0580 / 0x3eb0cf0:
 * [+0x310] / [+0x314] into [+0x38] * 0x38, same as PS5 0x6fc7ebf) and the
 * cloud array's grow function 0x5bd3c00 (PS5 0x43d7cd0: +0x14 count, +0x18
 * array, +0x10 capacity, 0x170 stride). Option n (1..9) points the current
 * weathers at cloud settings 15 + n (PS5: array + 0x1590 + n * 0x170),
 * keeping the old pointers to put back on "Game". */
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

/* Returns how many weather entries point at the picked clouds (0 when off). */
static int clouds_apply(int pick) {
    uintptr_t b = wx_base(), tab = 0, arr = 0;
    uint32_t n = 0, an = 0;
    if (!b || !mem_read(b, &n, 4) || !mem_read(b + 0x38, &tab, 8) || !mem_read(b + 0x18, &arr, 8) ||
        !mem_read(b + 0x14, &an, 4) || !tab || !n || n > 256)
        return 0;
    int on = pick >= 1 && pick <= 9 && arr && an > 15u + (uint32_t)pick;
    /* Every type's pointer is kept when the row goes on, before any is
     * touched, and every one that's different is put back on "Game". Saving
     * only the entry being overwritten missed one in run6 (Clouds left on
     * 5 min, weather 125 kept the clouds after "Game"): an entry already
     * holding our pointer when it became prev / next was never saved. */
    static uintptr_t snap_tab;
    static uint32_t snap_n;
    if (snap_tab && (snap_tab != tab || snap_n != n)) snap_tab = 0; /* the game rebuilt its table */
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

/* ---- Water 0x24 (Water level, Water look), Insanity 0xd3 Blood & gore, Alien 0xbe Fly UFO ----
 * (wl_*, wk_*, gr_*, ufo_*; compile-checked only, untested in game) */

/* Water level (PS5 menu_main.c ~1670-1876). The level is the float
 * image+0xa91d744 (PS5 _g_e08b864): native 0x0E6AB09603F21411's 0x4aa1d90
 * stores it, the quad height code 0x4e93ad1 adds it to quad +0x18. The
 * water struct [image+0x92db3b0] (PS5 _g_c54ef98, both allocated 0xc170 at
 * 0x2620642): quads at +0, their count u16 +8 (0x13cd36c), cells at +0x138
 * + i * 0xc (i < 0xff0, 68 columns): floats +0x138 / +0x13c, short count
 * +0x140, short first quad +0x142 (0x4e93ba1). A quad is 0x2c bytes on Xbox
 * (0x4e93a77 imul 0x2c; the PS5's are 0x28): 4 shorts of bounds +0, height
 * +0x18, flag byte +0x1c (0x4e93b20).
 * On the first tick the slider takes the level ((int), 0 outside -51..301).
 * When it changes to >= 1 and nothing is saved yet (and the quad count is
 * the PS5's 0x1c30), every cell's lowest quad (height under 3.1, or 0.3 when
 * a quad is near 0.3) is stretched over the whole cell (bounds saved, at most
 * 0x160), and cells with no quad get a spare 0.3 quad (at most 0x3d); then
 * the level is set. Below 1 the saved bounds / cells go back, in reverse,
 * and the level is set to the value. */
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

/* The bounds a quad covering cell i gets (PS5: y0, x0, y1, x1 as u16, low first). */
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
        if (first < 0 || cnt < 0 || first + cnt > nq) continue; /* (not in the PS5's: the quads stay in the array) */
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

/* Water look (PS5 menu_main.c ~1876-1960). The game's sorted map of water
 * settings, [image+0xab46948] (16-byte entries {key u32, pad, ptr}), count
 * u16 [image+0xab46950] (PS5 0xdb97188 / 0xdb97190): 0x494d20 binary-searches
 * it (+0x88 / +0x90 of image+0xab468c0) for 0x181cbc0, which takes the key
 * from the weather type's entry +0x20 ([wx+0x38] + idx * 0x38) and reads the
 * result's items (count +4, array +8, 12 bytes each: id, float). While Water
 * look or Wave height is set, entry 0x45c49d82's 8 items (0x60 bytes, saved
 * the first time) are rewritten from the PS5 table 0x18a100 (11 looks x 6
 * values) and the current / next / third weather (wx +0x310 / +0x314 /
 * +0x34c) point their key at 0x45c49d82 (the old keys saved). Both off: the
 * keys and the 0x60 bytes go back. The item ids (0x504..0x50a, 0x4da) are
 * game data, not in code. */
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

/* Blood & gore (PS5 menu_00100000.c ~7680-7860): Game / No blood / Extra
 * gore. The blood globals: floats image+0xa9b0524 / image+0xab3cbc4 and bytes
 * image+0xa9b0528 / 0xa9b0529 (PS5 0xdb733f4 / 0xd1c6644 / 0xdb733f8 /
 * 0xdb733f9): the game's gore setting writes them through 0x337e0f0 (0.4,
 * bytes 1), 0x337e110 (0.75) and 0x591d950 (1.0) (PS5 0x6433270), and
 * 0x1451cc2 tests the second byte. A mode sets both floats to 0.01 (No
 * blood) / 2.0 (Extra gore) and both bytes to (No blood), the old values
 * saved; Game puts them back.
 * No blood also keeps up to 32 peds (the player and peds within 30 m, one
 * every 4 ticks) with config flags 39, 245, 246 set (their old values saved)
 * and, 4 of them a tick within 45 m (2D), CLEAR_PED_BLOOD_DAMAGE and
 * CLEAR_PED_DAMAGE_DECAL_BY_ZONE(ped, 0x11, 0); further away the flags go
 * back. Extra gore: _ADD_BLOOD_POOLS_FOR_PED once on each dead ped within
 * 40 m (one every 4 ticks, the last 64 remembered). The PS5 walks the ped
 * pool and reads the ped state byte (5 / 6) for "dead"; here
 * GET_PED_NEARBY_PEDS and IS_ENTITY_DEAD. */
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

/* Fly UFO (PS5 menu_main.c ~2470-2650, FUN_0013f320 off, FUN_0013f457 hide,
 * FUN_0013e447 keep / delete): on, the heli 0x964e35f77d2e6f77 is spawned
 * (900 ticks to turn up); once the player is in it (seated after 10 ticks,
 * 300 to get in) it is hidden (SET_ENTITY_VISIBLE 0: the PS5 calls the
 * entity's vtable +0x1e8 with 2, what that native's handler 0x6f60130 does)
 * and the UFO prop 0xfe0916fd0a26a71 is made at its spot; found (900 ticks),
 * it's unfrozen, attached to the heli at (0, -2.7, -1.3) (bone -1, rotation
 * order 2) and its collision turned off. Off (the row, leaving the heli,
 * the heli or UFO gone): the UFO is detached (0x4071352c9b321629 (1, 1)) and
 * deleted, the heli shown again and kept as the last spawned vehicle when
 * the player is in it (the one before deleted unless the player is in it),
 * else deleted. The PS5 seats the player through its player-info warp
 * (FUN_00139289); here warp_into_veh. */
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

/* Events: notes only (the ticks above read the rows). */
static int lm_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    (void)ped;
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
}
/* ---- end of Water / Blood & gore / Fly UFO ---- */
