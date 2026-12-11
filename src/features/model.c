/* Part of features.c, compiled only through it: Model Changer, strip, Outfit Changer, outfits, Body shape, Player Model Menu. */
/* --- Dynamic (runtime-populated) pages: all 32 NULL pages in menu_pages.h --- */


/* --- Model Changer (pages 0x11 -> 0x12): request, wait for load, swap --- */

static const char *model_labels[400]; /* the largest category has 389 */

static int fill_models(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= MODEL_CATS) return 0;
    const model_cat *c = &model_cats[arg];
    int n = c->count < 400 ? c->count : 400;
    for (int i = 0; i < n; i++) model_labels[i] = models[c->first + i].name;
    *title = c->name;
    *labels = model_labels;
    *base = c->first;
    return n;
}

/* SET_PLAYER_MODEL only queues a request that story mode never acts on (the
 * player keeps its model; see XBOX_NOTES.md), so a change spawns a ped of the
 * model where the player stands and moves control to it, like Possess. The
 * player's own ped stays hidden and frozen there for "Back to my character". */
static uint64_t spawn_ped_async(uint64_t model, vec3 pos, float heading);

static struct {
    int idx;            /* models[] index being changed to, -1 none */
    int spawned;        /* the ped was asked for; now looking for it */
    ULONGLONG deadline; /* give up after */
    nat_ref home;       /* the player's own ped while hidden */
    nat_ref body;       /* the ped we spawned and control */
} mc = {-1};

static void hide_body(nat_ref p, int hide) {
    ped_bool(N_SET_ENTITY_VISIBLE, p, !hide);
    collision(p, !hide);
    nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){p.a, p.b, (uint64_t)hide}, 3, NULL);
    ped_bool(N_SET_ENTITY_INVINCIBLE, p, hide);
}

/* Starts a change to models[idx]; model_tick finishes it over the next ticks. */
static void model_change(nat_ref ped, int idx, char *note, size_t n) {
    if (idx < 0 || idx >= MODEL_COUNT) return;
    uint64_t h = models[idx].hash;
    if (!(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){h}, 1, NULL) & 1)) {
        _snprintf_s(note, n, _TRUNCATE, "%s: not a model in this build", models[idx].name);
        return;
    }
    if (model_of(ped) == h) {
        _snprintf_s(note, n, _TRUNCATE, "Already %s", models[idx].name);
        return;
    }
    model_request(h);
    mc.idx = idx;
    mc.spawned = 0;
    mc.deadline = GetTickCount64() + 25000; /* streaming can be slow right after teleports */
    _snprintf_s(note, n, _TRUNCATE, "Loading %s...", models[idx].name);
}

static void model_done(const char *fmt, const char *name) {
    char note[64];
    _snprintf_s(note, sizeof note, _TRUNCATE, fmt, name);
    menu_note(note);
    log_printf("features: model change: %s", note);
    mc.idx = -1;
}

static void model_tick(nat_ref ped) {
    if (mc.idx < 0) return;
    uint64_t h = models[mc.idx].hash;
    const char *name = models[mc.idx].name;
    if (GetTickCount64() > mc.deadline) {
        model_done(mc.spawned ? "%s did not spawn" : "%s did not load", name);
        return;
    }
    if (!mc.spawned) {
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){h}, 1, NULL) & 1)) {
            model_request(h);
            return;
        }
        vec3 p = coords_of(ped);
        float hd = entity_heading(ped);
        p.x -= sinf(hd * 0.0174533f) * 1.5f;
        p.y += cosf(hd * 0.0174533f) * 1.5f;
        uint64_t rr = spawn_ped_async(h, p, hd * 0.0174533f);
        /* the load may take most of the 25 s: the spawn gets its own 10 s */
        log_printf("features: model change: %s loaded with %llu ms left, create -> %llx", name,
                   (unsigned long long)(mc.deadline - GetTickCount64()), (unsigned long long)rr);
        mc.deadline = GetTickCount64() + 10000;
        mc.spawned = 1;
        return;
    }
    nat_ref list[64];
    int cnt = nearby(ped, 0, list, 64);
    if (GetTickCount64() + 300 > mc.deadline) {
        /* about to give up: say what stands around (once) */
        static ULONGLONG said;
        if (said != mc.deadline) {
            said = mc.deadline;
            vec3 me = coords_of(ped);
            for (int i = 0, k = 0; i < cnt && k < 6; i++) {
                vec3 q = coords_of(list[i]);
                float d = sqrtf((q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y));
                if (d < 10.0f)
                    log_printf("features: model change: near %llx model %016llx at %.1f m", (unsigned long long)list[i].a,
                               (unsigned long long)model_of(list[i]), d), k++;
            }
            log_printf("features: model change: %d peds nearby, none of model %016llx", cnt, (unsigned long long)h);
        }
    }
    for (int i = 0; i < cnt; i++) {
        nat_ref e = list[i];
        if (same(e, ped) || model_of(e) != h) continue;
        if (nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1) continue;
        vec3 at = coords_of(ped);
        if (!change_player_ped(e)) {
            model_done("%s: could not take control", name);
            return;
        }
        nat_ref old_body = mc.body;
        if (!mc.home.a) mc.home = ped; /* the first change hides the player's own ped */
        if (same(ped, mc.home)) hide_body(ped, 1);
        if (old_body.a && !same(old_body, e)) delete_ped(old_body);
        mc.body = e;
        put_at(e, at);
        model_done("Model: %s", name);
        return;
    }
}

/* Back to the player's own ped, where the spawned one stands. */
static int model_restore(nat_ref ped) {
    if (!mc.home.a || same(ped, mc.home) || !exists(mc.home)) return 0;
    vec3 at = coords_of(ped);
    hide_body(mc.home, 0);
    if (!change_player_ped(mc.home)) {
        hide_body(mc.home, 1);
        return 0;
    }
    put_at(mc.home, at);
    delete_ped(mc.body);
    mc.body.a = mc.body.b = 0;
    mc.home.a = mc.home.b = 0;
    return 1;
}

/* Naked / strip (PS5 FUN_0013ba50 with -1, FUN_0013d758, menu_main.c ~968
 * and ~1050). An outfit "transaction" is opened for the ped, loaded with
 * what it wears, the clothing items are taken out, a dress request is built
 * from it and, once the game reports it ready, applied to the ped:
 *
 *   _0xF3C87E2F9F2FF6B1()                 new transaction id
 *   _0xB50C7619AE6B8700(ped, id)          load the ped's outfit into it
 *   record: image+0x78a34d8 + (id & 0xffff) * 0x80, valid while
 *           (id & 0xffff) < [image+0x78a34d4] and u16 +0x78 == id >> 16
 *           (Xbox 0x2772490); +0x4c item count, +0x50 u64 items (low u32
 *           the item hash). Same layout as the PS5 (0xb506570).
 *   _0x015459341C6A1F83(id, item)          take one item out
 *   image+0x27993d0(id, 6, &zero32, &zero32)  build the dress request; the
 *           PS5's game_6048470 (same checks, sets +0x7d); record +0..+0xc
 *           then holds the request
 *   _0xFCB8DFE9665755DB(req, req_d8)       ready yet (polled, up to 300 frames)
 *   _0x33E80177B03DA5B6(ped, req, req_d8, 0)  apply to the ped
 *   _0x8D7FC24751107432(id)                release the transaction
 *
 * Which items come off: the PS5 takes every item whose category is in its
 * own table (outfit_cats, PS5 0x181780) without flag bit 0 and that the
 * game's own table (0xe95fc38) doesn't protect. That second table isn't
 * mapped on Xbox, so this port only takes off the clothing kinds of the
 * menu table (2 head wear, 3 tops, 4 bottoms, 5 shoes, 6 accessories),
 * which never include hair, face, body or tattoos. The item's category
 * comes from ITEMDATABASE_FILLOUT_ITEM_INFO (output +0xc = item record
 * +0x18, the PS5's game_82deb0 lookup). */
#define OUTFIT_REC_RVA 0x78a34d8u
#define OUTFIT_REC_COUNT_RVA 0x78a34d4u
#define OUTFIT_BUILD_RVA 0x27993d0u

static uint8_t *outfit_rec(int32_t id) {
    static const uint8_t look[] = {0x0f, 0xb7, 0xc1, 0x3b, 0x05}; /* 0x2772490: movzx eax,cx; cmp eax,[..] */
    if (!g_image_base || (uint16_t)id == 0xffff) return NULL;
    uint8_t chk[sizeof look];
    if (!mem_read(g_image_base + 0x2772490, chk, sizeof chk) || memcmp(chk, look, sizeof look)) return NULL;
    uint32_t idx = (uint32_t)id & 0xffff, n = 0;
    if (!mem_read(g_image_base + OUTFIT_REC_COUNT_RVA, &n, 4) || idx >= n) return NULL;
    uint8_t *rec = (uint8_t *)(g_image_base + OUTFIT_REC_RVA + (uintptr_t)idx * 0x80);
    uint16_t gen = 0;
    if (!mem_read((uintptr_t)rec + 0x78, &gen, 2) || gen != ((uint32_t)id >> 16)) return NULL;
    return rec;
}

static int outfit_build(int32_t id) {
    static const uint8_t look[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0x98, 0x00, 0x00, 0x00};
    uint8_t chk[sizeof look];
    if (!g_image_base || !mem_read(g_image_base + OUTFIT_BUILD_RVA, chk, sizeof chk) || memcmp(chk, look, sizeof look))
        return 0;
    typedef char (*build_fn)(int32_t, int32_t, void *, void *);
    __declspec(align(32)) uint8_t z1[32] = {0}, z2[32] = {0};
    return ((build_fn)(g_image_base + OUTFIT_BUILD_RVA))(id, 6, z1, z2) != 0;
}

/* An outfit item's category: image+0x65fb0(0, item) looks the item up in
 * the game's apparel item map (image+0xab566c0, the PS5's 0xe95fb00 /
 * game_82deb0) and returns its record; the category is record +0x18.
 * image+0x11d6060(category) reads the game's own per-category byte (table
 * image+0xab567f8, PS5 0xe95fc38 / FUN_0013a0d2); strip leaves categories
 * where it is set. Both are checked by their first bytes before a call. */
#define OUTFIT_ITEM_RVA 0x65fb0u
#define OUTFIT_KEEP_RVA 0x11d6060u
static int outfit_fns_ok(void) {
    static int ok = -1;
    if (ok < 0) {
        static const uint8_t a[] = {0x0f, 0xb6, 0xc1, 0x48, 0x8d, 0x0c, 0x40, 0xc1, 0xe1, 0x04};
        static const uint8_t b[] = {0x56, 0x0f, 0xb7, 0x15};
        uint8_t ca[sizeof a], cb[sizeof b];
        ok = g_image_base && mem_read(g_image_base + OUTFIT_ITEM_RVA, ca, sizeof ca) && !memcmp(ca, a, sizeof a) &&
             mem_read(g_image_base + OUTFIT_KEEP_RVA, cb, sizeof cb) && !memcmp(cb, b, sizeof b);
        if (!ok) log_printf("features: strip: item lookup functions not found");
    }
    return ok;
}

static uint32_t outfit_item_cat(uint32_t item) {
    if (!outfit_fns_ok()) return 0;
    typedef uint8_t *(*lookup_fn)(uint8_t, uint32_t);
    uint8_t *rec = ((lookup_fn)(g_image_base + OUTFIT_ITEM_RVA))(0, item);
    uint32_t cat = 0;
    if (rec) mem_read((uintptr_t)rec + 0x18, &cat, 4);
    return cat;
}

static int outfit_cat_kept(uint32_t cat) {
    typedef char (*keep_fn)(uint32_t);
    return outfit_fns_ok() && ((keep_fn)(g_image_base + OUTFIT_KEEP_RVA))(cat) != 0;
}

static const outfit_cat *outfit_cat_info(uint32_t cat) {
    for (int i = 0; i < OUTFIT_CAT_COUNT; i++)
        if (outfit_cats[i].hash == cat) return &outfit_cats[i];
    return NULL;
}

/* As the PS5 strip (FUN_0013ba50, mode -1): an item comes off when it has a
 * category, the game doesn't keep that category and the menu's category
 * table lists it without flag bit 0. */
static int outfit_takes_off(uint32_t item) {
    uint32_t cat = outfit_item_cat(item);
    if (!cat || outfit_cat_kept(cat)) return 0;
    const outfit_cat *c = outfit_cat_info(cat);
    return c && !(c->flags & 1);
}

#define STRIP_QUEUE 64
static struct {
    nat_ref q[STRIP_QUEUE];
    int n;
    nat_ref ped;  /* the one being dressed */
    int32_t id;
    uint64_t req; /* record +0 .. +0xc once built */
    uint32_t req2;
    int wait, busy;
    int done, removed_last, applied; /* counters for the log and tests */
    nat_ref seen[256];                /* Strip everyone: already done */
    int nseen;
} strip;

static void strip_queue(nat_ref p) {
    if (!p.a || strip.n >= STRIP_QUEUE) return;
    for (int i = 0; i < strip.n; i++)
        if (same(strip.q[i], p)) return;
    if (strip.busy && same(strip.ped, p)) return;
    strip.q[strip.n++] = p;
}

static void strip_release(void) {
    if ((uint16_t)strip.id != 0xffff && strip.busy)
        nat_call(N_OUTFIT_TXN_RELEASE, (uint64_t[1]){(uint32_t)strip.id}, 1, NULL);
    strip.busy = 0;
}

/* Opens the transaction and builds the request; 1 if it is now waiting. */
static int strip_start(nat_ref p) {
    uint64_t r0[4] = {0};
    nat_call(N_OUTFIT_TXN_CREATE, NULL, 0, r0);
    strip.id = (int32_t)r0[0];
    strip.ped = p;
    strip.removed_last = 0;
    if ((uint16_t)strip.id == 0xffff) {
        log_printf("features: strip: no outfit transaction free");
        return 0;
    }
    strip.busy = 1;
    int loaded = (int)(nat_call(N_OUTFIT_TXN_FROM_PED, (uint64_t[3]){p.a, p.b, (uint32_t)strip.id}, 3, NULL) & 1);
    uint8_t *rec = outfit_rec(strip.id);
    uint32_t cnt = 0;
    uint64_t list_p = 0;
    if (!loaded || !rec || !mem_read((uintptr_t)rec + 0x4c, &cnt, 4) || !mem_read((uintptr_t)rec + 0x50, &list_p, 8) ||
        cnt == 0 || cnt > 255 || !list_p) {
        log_printf("features: strip %llx: outfit not loaded (loaded %d, record %p, %u items)", (unsigned long long)p.a,
                   loaded, rec, cnt);
        strip_release();
        return 0;
    }
    uint64_t items[256];
    if (!mem_read((uintptr_t)list_p, items, cnt * 8)) {
        strip_release();
        return 0;
    }
    char kept[160] = "";
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t it = (uint32_t)items[i];
        if (outfit_takes_off(it)) {
            if (nat_call(N_OUTFIT_TXN_REMOVE_ITEM, (uint64_t[2]){(uint32_t)strip.id, it}, 2, NULL) & 1)
                strip.removed_last++;
        } else if (strlen(kept) < sizeof kept - 24) {
            const outfit_cat *c = outfit_cat_info(outfit_item_cat(it));
            size_t l = strlen(kept);
            _snprintf_s(kept + l, sizeof kept - l, _TRUNCATE, " %s", c ? c->name : "?");
        }
    }
    log_printf("features: strip %llx: %u items, %d taken off; kept:%s", (unsigned long long)p.a, cnt,
               strip.removed_last, kept);
    if (!strip.removed_last || !outfit_build(strip.id)) {
        if (strip.removed_last) log_printf("features: strip: building the dress request failed");
        strip_release();
        return 0;
    }
    rec = outfit_rec(strip.id);
    if (!rec || !mem_read((uintptr_t)rec, &strip.req, 8) || !mem_read((uintptr_t)rec + 8, &strip.req2, 4)) {
        strip_release();
        return 0;
    }
    strip.wait = 0;
    return 1;
}

static void strip_tick(nat_ref me, unsigned tick_n) {
    if (menu_get(PG_NEARBY, r.nb_strip_all) && tick_n % 60 == 7) {
        nat_ref list[64];
        int n = nearby(me, 0, list, 64);
        for (int i = 0; i < n; i++) {
            if (same(list[i], me) || !is_human(list[i])) continue;
            int s = 0;
            for (int k = 0; k < strip.nseen && !s; k++) s = same(strip.seen[k], list[i]);
            if (s) continue;
            if (strip.nseen < 256) strip.seen[strip.nseen++] = list[i];
            strip_queue(list[i]);
        }
    }
    if (strip.busy) {
        if (!exists(strip.ped)) {
            strip_release();
            return;
        }
        uint64_t rd[4] = {0};
        nat_call(N_OUTFIT_TXN_IS_READY, (uint64_t[2]){strip.req, strip.req2}, 2, rd);
        if (rd[0] & 1) {
            uint64_t ok[4] = {0};
            nat_call(N_OUTFIT_TXN_APPLY_TO_PED, (uint64_t[5]){strip.ped.a, strip.ped.b, strip.req, strip.req2, 0}, 5, ok);
            strip.applied += (int)(ok[0] & 1);
            strip.done++;
            log_printf("features: strip %llx: applied %d after %d frames", (unsigned long long)strip.ped.a,
                       (int)(ok[0] & 1), strip.wait);
            strip_release();
        } else if (++strip.wait > 300) {
            log_printf("features: strip %llx: request never got ready", (unsigned long long)strip.ped.a);
            strip_release();
        }
        return;
    }
    while (strip.n > 0 && !strip.busy) {
        nat_ref p = strip.q[0];
        memmove(strip.q, strip.q + 1, (size_t)(strip.n - 1) * sizeof(nat_ref));
        strip.n--;
        if (exists(p)) strip_start(p);
    }
}

/* How many clothing items (the kinds strip takes off) the ped wears, read
 * back through a fresh transaction; -1 if it couldn't be read. */
static int outfit_clothes(nat_ref p) {
    uint64_t r0[4] = {0};
    nat_call(N_OUTFIT_TXN_CREATE, NULL, 0, r0);
    int32_t id = (int32_t)r0[0];
    if ((uint16_t)id == 0xffff) return -1;
    int n = -1;
    uint8_t *rec;
    uint32_t cnt = 0;
    uint64_t lp = 0, items[256];
    if ((nat_call(N_OUTFIT_TXN_FROM_PED, (uint64_t[3]){p.a, p.b, (uint32_t)id}, 3, NULL) & 1) && (rec = outfit_rec(id)) &&
        mem_read((uintptr_t)rec + 0x4c, &cnt, 4) && mem_read((uintptr_t)rec + 0x50, &lp, 8) && cnt <= 255 &&
        (cnt == 0 || mem_read((uintptr_t)lp, items, cnt * 8))) {
        n = 0;
        for (uint32_t i = 0; i < cnt; i++) n += outfit_takes_off((uint32_t)items[i]);
    }
    nat_call(N_OUTFIT_TXN_RELEASE, (uint64_t[1]){(uint32_t)id}, 1, NULL);
    return n;
}

/* Strip nearest (30 m) / nearby (Nearby radius) / Naked (the player). */
static int strip_peds(nat_ref me, float radius, int only_nearest) {
    nat_ref list[64], best = {0, 0};
    int n = nearby(me, 0, list, 64), q = 0;
    vec3 mp = coords_of(me);
    float bd = radius * radius;
    for (int i = 0; i < n; i++) {
        if (same(list[i], me) || !is_human(list[i]) || health(list[i]) <= 0) continue;
        vec3 p = coords_of(list[i]);
        float d = (p.x - mp.x) * (p.x - mp.x) + (p.y - mp.y) * (p.y - mp.y) + (p.z - mp.z) * (p.z - mp.z);
        if (d > radius * radius) continue;
        if (only_nearest) {
            if (d < bd) bd = d, best = list[i];
        } else {
            strip_queue(list[i]);
            q++;
        }
    }
    if (only_nearest && best.a) strip_queue(best), q = 1;
    log_printf("features: strip: %d ped(s) queued (%.0f m)", q, radius);
    return q;
}

/* ---- Outfit Changer (PS5 pages 0x16 .. 0x1a) ----
 *
 * 0x16  Ready outfits, Worn items, Body shape, then one row per clothing
 *       group (PS5 0x19b220: Hair .. Effects; the kind byte +0x12 of the
 *       category table outfit_cats)
 * 0x19  the group's categories (PS5 case 0x19). A category flagged 4 opens
 *       its items directly, others first ask Male / Female / Other
 * 0x18  Male / Female / Other with their counts (FUN_0013d9f9 buckets)
 * 0x17  "Undo last change", then the category's items; picking one wears
 *       it, picking a worn one takes it off
 * 0x1a  Worn items: "Remove all tattoos", then what the player wears
 *
 * The item list (FUN_00154a2d) walks the game's apparel item map: Xbox
 * [image+0xab566c0] (PS5 0xe95fb08): +0x10 records of 0x58 bytes (+0x18
 * category, +0x30 attributes, +0x38 their count, +4 parent), +0x18 group
 * count, +0x20 groups of 0xd0 bytes (16 control bytes, then 16 entries of
 * u32 hash, u32 record index, u32), +0x28 1 once loaded. Checked against
 * the game's own lookup at image+0x3e24460.
 *
 * Wearing (menu_00100000.c ~470): an outfit transaction is loaded from the
 * ped, the items of the same category come out, the new one goes in with
 * the default variant 0x44e21c90 (native 0x702229C7017811F7, PS5 0x6baf1d0),
 * then the dress request is built, polled and applied as in strip. Before a
 * change the items of the group are kept for "Undo last change".
 *
 * Not ported: the PS5's outfit_repair (re-adds parts other models lose,
 * reads the ped's component list) and outfit_unkit (kits, game table
 * 0xe95fc40, not mapped). Only the player is dressed. */
#include "data/outfit_data.h"
#define PG_OC 0x16
#define PG_OC_ITEMS 0x17
#define PG_OC_SEX 0x18
#define PG_OC_CATS 0x19
#define PG_OC_WORN 0x1a
#define OC_MAP_RVA 0xab566c0u
#define OC_LOOKUP_RVA 0x3e24460u
#define OC_VARIANT 0x44e21c90u
#define OC_MAX_ITEMS 0xa00
#define OC_GROUPS 10
#define OC_IVAL 0x320000 /* page 0x17 rows */
#define OC_WVAL 0x330000 /* page 0x1a rows */
static const char *const oc_group_names[OC_GROUPS] = {"Hair", "Face", "Head & Eyes", "Tops", "Bottoms",
                                                       "Feet", "Accessories", "Tattoos", "Body Hair", "Effects"};
static const char *const oc_sex_names[3] = {"Male", "Female", "Other"};

typedef struct oc_item { uint32_t hash, cat; uintptr_t rec; } oc_item;
static struct {
    oc_item *all; /* the whole apparel map, by record */
    int nall;
    int map_tries;
    /* page 0x19 */
    const char *crow[OUTFIT_CAT_COUNT];
    int ccat[OUTFIT_CAT_COUNT], ncrow;
    /* page 0x18 */
    volatile LONG sex_for; /* category index, -1 none */
    int sex_n[3];
    char sex_row[3][48];
    const char *sex_ptr[3];
    /* page 0x17 */
    volatile LONG items_for; /* (category << 2) | bucket, -1 none */
    int nitems;
    uint32_t item[OC_MAX_ITEMS];
    char (*iname)[64]; /* [OC_MAX_ITEMS + 1], row 0 "Undo last change" */
    const char *iptr[OC_MAX_ITEMS + 1];
    /* page 0x1a */
    volatile LONG worn_ready;
    int nworn;
    uint64_t worn[256];
    char (*wname)[80]; /* [257] */
    const char *wptr[257];
    /* undo, per group: the group's items before the last change */
    int undo_n[11];
    uint64_t undo[11][16];
    /* the change queued from the menu */
    int op;          /* 0 none, 1 wear / take off, 2 undo group, 3 remove tattoos, 4 take off,
                        5 random outfit, 6 wear (never takes off), 7 dress as the list set[] */
    uint32_t op_item;
    int op_group;
    nat_ref op_ped;  /* who the op dresses; {0} the player */
    int nset;        /* op 7 */
    uint64_t set[256];
    /* the request being dressed */
    int busy, wait;
    int32_t id;
    uint64_t req;
    uint32_t req2;
    nat_ref ped;
    int last_page;
} oc = {.sex_for = -1, .items_for = -1};

static const char *oc_wait_row[1];

/* The whole apparel map, read once it's loaded. */
static int oc_load_map(void) {
    if (oc.all) return 1;
    if (oc.map_tries > 20) return 0;
    uintptr_t m = wd_p(game_base + OC_MAP_RVA);
    uint8_t ready = 0;
    static const uint8_t look[] = {0x56, 0x57, 0x53, 0x80, 0x79, 0x28, 0x01}; /* push rsi/rdi/rbx; cmp byte [rcx+0x28],1 */
    uint8_t chk[sizeof look];
    if (!m || !mem_read(game_base + OC_LOOKUP_RVA, chk, sizeof chk) || memcmp(chk, look, sizeof look) ||
        !mem_read(m + 0x28, &ready, 1) || ready != 1) {
        if (oc.map_tries++ == 20) log_printf("features: outfit: apparel map not found (%p)", (void *)m);
        return 0;
    }
    uintptr_t recs = wd_p(m + 0x10), groups = wd_p(m + 0x20);
    uint32_t ng = wd_u32(m + 0x18);
    if (!recs || !groups || !ng || ng > 0x10000) {
        oc.map_tries++;
        return 0;
    }
    uint8_t *g = HeapAlloc(GetProcessHeap(), 0, (size_t)ng * 0xd0);
    oc_item *all = g ? HeapAlloc(GetProcessHeap(), 0, (size_t)ng * 16 * sizeof(oc_item)) : NULL;
    if (!all || !mem_read(groups, g, (size_t)ng * 0xd0)) {
        if (g) HeapFree(GetProcessHeap(), 0, g);
        if (all) HeapFree(GetProcessHeap(), 0, all);
        oc.map_tries++;
        return 0;
    }
    int n = 0;
    uint32_t maxi = 0;
    for (uint32_t i = 0; i < ng; i++)
        for (int j = 0; j < 16; j++) {
            if ((int8_t)g[i * 0xd0 + j] < 0) continue;
            const uint8_t *e = g + i * 0xd0 + 0x10 + j * 12;
            all[n].hash = *(const uint32_t *)e;
            uint32_t idx = *(const uint32_t *)(e + 4);
            all[n].rec = recs + (uintptr_t)idx * 0x58;
            if (idx > maxi) maxi = idx;
            n++;
        }
    HeapFree(GetProcessHeap(), 0, g);
    /* categories from one read of the records */
    uint8_t *r = HeapAlloc(GetProcessHeap(), 0, ((size_t)maxi + 1) * 0x58);
    if (!r || !mem_read(recs, r, ((size_t)maxi + 1) * 0x58)) {
        if (r) HeapFree(GetProcessHeap(), 0, r);
        HeapFree(GetProcessHeap(), 0, all);
        oc.map_tries++;
        return 0;
    }
    for (int i = 0; i < n; i++) all[i].cat = *(uint32_t *)(r + (all[i].rec - recs) + 0x18);
    HeapFree(GetProcessHeap(), 0, r);
    oc.nall = n;
    oc.all = all;
    log_printf("features: outfit: apparel map %p: %d items in %u groups", (void *)m, n, ng);
    return 1;
}

/* the item's record, through the game's own lookup (as outfit_item_cat) */
static uintptr_t oc_record(uint32_t hash) {
    if (!hash || !outfit_fns_ok()) return 0;
    typedef uint8_t *(*lookup_fn)(uint8_t, uint32_t);
    return (uintptr_t)((lookup_fn)(game_base + OUTFIT_ITEM_RVA))(0, hash);
}

static uint32_t oc_cat_of(uint32_t hash) { return outfit_item_cat(hash); }

static int oc_cat_index(uint32_t cat) {
    for (int i = 0; i < OUTFIT_CAT_COUNT; i++)
        if (outfit_cats[i].hash == cat) return i;
    return -1;
}

static int oc_group_of(uint32_t cat) {
    int i = oc_cat_index(cat);
    return i < 0 ? -1 : outfit_cats[i].kind;
}

/* FUN_0013b0dd: an attribute's values, following the item's parents */
static uintptr_t oc_attr(uintptr_t rec, uint32_t key, uint32_t *count) {
    for (int depth = 0; rec && depth < 8; depth++) {
        uintptr_t at = wd_p(rec + 0x30);
        uint16_t n = wd_u16(rec + 0x38);
        for (uint16_t i = 0; at && i < n && i < 64; i++) {
            uint8_t a[0x18];
            if (!mem_read(at + (uintptr_t)i * 0x18, a, sizeof a)) break;
            if (*(uint32_t *)a == key && *(uint32_t *)(a + 0xc)) {
                *count = *(uint32_t *)(a + 0xc);
                return *(uint64_t *)(a + 0x10);
            }
        }
        uint32_t parent = wd_u32(rec + 4);
        rec = parent ? oc_record(parent) : 0;
    }
    *count = 0;
    return 0;
}

/* FUN_0013d9f9: 0 Male, 1 Female, 2 Other (both or neither) */
static int oc_bucket(uintptr_t rec) {
    uint32_t n = 0;
    uintptr_t tags = oc_attr(rec, 0x3a57a0fc, &n);
    uint32_t t[32];
    if (n > 32) n = 32;
    int male = 0, female = 0;
    if (tags && n && mem_read(tags, t, n * 4))
        for (uint32_t i = 0; i < n; i++) {
            male |= t[i] == 0x1c2b2213 || t[i] == 0x69bf94f9 || t[i] == 0xec8426cf;
            female |= t[i] == 0x5c0bdd1f || t[i] == 0x6d155a1b || t[i] == 0x581034ce;
        }
    return male && !female ? 0 : female && !male ? 1 : 2;
}

static const outfit_name *oc_name_row(uint32_t h) {
    int lo = 0, hi = OUTFIT_NAME_COUNT - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (outfit_names[m].hash == h) return &outfit_names[m];
        if (h < outfit_names[m].hash) hi = m - 1;
        else lo = m + 1;
    }
    return NULL;
}

/* ui_hair_0013a7c3: the item registry's labels, then the menu's own name
 * table, then "<category> XXXX" */
static void oc_name(uint32_t h, char *out, size_t n) {
    out[0] = 0;
    uintptr_t reg = wd_p(game_base + WED_ITEM_REG), arr = reg ? wd_p(reg + 0x110) : 0;
    int lo = 0, hi = arr ? wd_u16(reg + 0x118) - 1 : -1;
    uint32_t label = 0, name = 0;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uintptr_t e = arr + (uintptr_t)mid * 0x30;
        uint32_t eh = wd_u32(e);
        if (eh == h) {
            uintptr_t at = wd_p(e + 0x10);
            uint32_t c = wd_u32(e + 0x18) & 0xffff;
            if (c > 16) c = 16;
            for (uint32_t i = 0; at && i < c; i++) {
                uint8_t a[0x18];
                if (!mem_read(at + i * 0x18, a, sizeof a) || !*(int16_t *)(a + 0x10)) continue;
                uint32_t key = *(uint32_t *)a;
                if (key == 0x73186832) label = wd_u32(*(uint64_t *)(a + 8));
                else if (key == 0x1e32a1bb) name = wd_u32(*(uint64_t *)(a + 8));
            }
            break;
        }
        if (h < eh) hi = mid - 1;
        else lo = mid + 1;
    }
    const char *t;
    if (name && (t = wed_text(name))) {
        strcpy_s(out, n, t);
        const char *l;
        if (label && label != name && (l = wed_text(label))) {
            strcat_s(out, n, " - ");
            strncat_s(out, n, l, _TRUNCATE);
        }
        return;
    }
    const outfit_name *r = oc_name_row(h);
    if (r) {
        if (r->label && (t = wed_text(r->label))) {
            strncpy_s(out, n, t, _TRUNCATE);
            return;
        }
        if (r->name && r->name[0]) {
            strncpy_s(out, n, r->name, _TRUNCATE);
            return;
        }
    }
    int ci = oc_cat_index(oc_cat_of(h));
    _snprintf_s(out, n, _TRUNCATE, "%s %04X", ci >= 0 ? outfit_cats[ci].name : "Item", h & 0xffff);
}

/* The player's worn items (u64: item, variant << 32), -1 when unreadable. */
static int oc_read_worn(nat_ref ped, uint64_t *out, int max) {
    uint64_t r0[4] = {0};
    nat_call(N_OUTFIT_TXN_CREATE, NULL, 0, r0);
    int32_t id = (int32_t)r0[0];
    if ((uint16_t)id == 0xffff) return -1;
    int n = -1;
    uint8_t *rec;
    uint32_t cnt = 0;
    uint64_t lp = 0;
    if ((nat_call(N_OUTFIT_TXN_FROM_PED, (uint64_t[3]){ped.a, ped.b, (uint32_t)id}, 3, NULL) & 1) &&
        (rec = outfit_rec(id)) && mem_read((uintptr_t)rec + 0x4c, &cnt, 4) && mem_read((uintptr_t)rec + 0x50, &lp, 8) &&
        cnt <= 255 && (int)cnt <= max && (cnt == 0 || mem_read((uintptr_t)lp, out, cnt * 8)))
        n = (int)cnt;
    nat_call(N_OUTFIT_TXN_RELEASE, (uint64_t[1]){(uint32_t)id}, 1, NULL);
    return n;
}

static int oc_wears(const uint64_t *w, int n, uint32_t h) {
    for (int i = 0; i < n; i++)
        if ((uint32_t)w[i] == h) return 1;
    return 0;
}

/* page 0x18: counts per bucket */
static void oc_read_sex(int ci) {
    oc.sex_n[0] = oc.sex_n[1] = oc.sex_n[2] = 0;
    if (oc_load_map())
        for (int i = 0; i < oc.nall; i++)
            if (oc.all[i].cat == outfit_cats[ci].hash) oc.sex_n[oc_bucket(oc.all[i].rec)]++;
    for (int b = 0; b < 3; b++) {
        _snprintf_s(oc.sex_row[b], sizeof oc.sex_row[b], _TRUNCATE, "%s (%d)", oc_sex_names[b], oc.sex_n[b]);
        oc.sex_ptr[b] = oc.sex_row[b];
    }
    InterlockedExchange(&oc.sex_for, ci);
}

/* page 0x17: the category's items in one bucket, sorted by hash as on PS5 */
static void oc_read_items(nat_ref ped, int arg) {
    int ci = arg >> 2, b = arg & 3;
    oc.nitems = 0;
    if (!oc.iname) oc.iname = HeapAlloc(GetProcessHeap(), 0, sizeof(*oc.iname) * (OC_MAX_ITEMS + 1));
    if (!oc.iname) return;
    int any = (outfit_cats[ci].flags & 4) != 0;
    if (oc_load_map())
        for (int i = 0; i < oc.nall && oc.nitems < OC_MAX_ITEMS; i++)
            if (oc.all[i].cat == outfit_cats[ci].hash && (any || oc_bucket(oc.all[i].rec) == b))
                oc.item[oc.nitems++] = oc.all[i].hash;
    for (int i = 1; i < oc.nitems; i++) {
        uint32_t h = oc.item[i];
        int j = i;
        while (j > 0 && oc.item[j - 1] > h) oc.item[j] = oc.item[j - 1], j--;
        oc.item[j] = h;
    }
    uint64_t w[256];
    int nw = oc_read_worn(ped, w, 256);
    strcpy_s(oc.iname[0], sizeof oc.iname[0], "Undo last change");
    for (int i = 0; i < oc.nitems; i++) {
        oc_name(oc.item[i], oc.iname[i + 1], sizeof oc.iname[0] - 10);
        if (nw > 0 && oc_wears(w, nw, oc.item[i])) strcat_s(oc.iname[i + 1], sizeof oc.iname[0], "  (worn)");
    }
    for (int i = 0; i <= oc.nitems; i++) oc.iptr[i] = oc.iname[i];
    InterlockedExchange(&oc.items_for, arg);
}

/* page 0x1a */
static void oc_read_worn_page(nat_ref ped) {
    if (!oc.wname) oc.wname = HeapAlloc(GetProcessHeap(), 0, sizeof(*oc.wname) * 257);
    if (!oc.wname) return;
    int n = oc_read_worn(ped, oc.worn, 256);
    oc.nworn = n < 0 ? 0 : n;
    strcpy_s(oc.wname[0], sizeof oc.wname[0], "Remove all tattoos");
    for (int i = 0; i < oc.nworn; i++) {
        uint32_t h = (uint32_t)oc.worn[i];
        int ci = oc_cat_index(oc_cat_of(h));
        char nm[64];
        oc_name(h, nm, sizeof nm);
        _snprintf_s(oc.wname[i + 1], sizeof oc.wname[0], _TRUNCATE, "%s: %s", ci >= 0 ? outfit_cats[ci].name : "?", nm);
    }
    for (int i = 0; i <= oc.nworn; i++) oc.wptr[i] = oc.wname[i];
    InterlockedExchange(&oc.worn_ready, n < 0 ? -1 : 1);
}

/* ---- fills (menu lock: no menu_* calls) ---- */
static const char *oc_rows16[3 + OC_GROUPS];
static int fill_oc(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    oc_rows16[0] = "Ready outfits";
    oc_rows16[1] = "Worn items (pick one to take it off)";
    oc_rows16[2] = "Body shape";
    for (int k = 0; k < OC_GROUPS; k++) oc_rows16[3 + k] = oc_group_names[k];
    *base = -1000000;
    if (arg == 1) { /* Edit entity > Outfit Changer (PS5 DAT_001a27b4): no Ready outfits / Body shape */
        static const char *ent_rows[1 + OC_GROUPS];
        ent_rows[0] = oc_rows16[1];
        for (int k = 0; k < OC_GROUPS; k++) ent_rows[1 + k] = oc_group_names[k];
        *labels = ent_rows;
        return 1 + OC_GROUPS;
    }
    *labels = oc_rows16;
    return 3 + OC_GROUPS;
}
static int fill_oc_sub(int arg, int row, int *sub_arg) {
    *sub_arg = 0;
    if (arg == 1) row += row ? 2 : 1; /* the entity's page: Worn items, then the groups */
    if (row == 0) return 0x14;
    if (row == 1) return PG_OC_WORN;
    if (row == 2) return 0x1b;
    if (row < 3 + OC_GROUPS) return *sub_arg = row - 3, PG_OC_CATS;
    return -1;
}
static int fill_oc_cats(int arg, const char **title, const char *const **labels, int *base) {
    oc.ncrow = 0;
    for (int i = 0; i < OUTFIT_CAT_COUNT; i++)
        if (outfit_cats[i].kind == arg) oc.crow[oc.ncrow] = outfit_cats[i].name, oc.ccat[oc.ncrow++] = i;
    if (arg >= 0 && arg < OC_GROUPS) *title = oc_group_names[arg];
    *base = -1000000;
    if (!oc.ncrow) {
        oc_wait_row[0] = "No items";
        *labels = oc_wait_row;
        return 1;
    }
    *labels = oc.crow;
    return oc.ncrow;
}
static int fill_oc_cats_sub(int arg, int row, int *sub_arg) {
    (void)arg;
    if (row < 0 || row >= oc.ncrow) return -1;
    int ci = oc.ccat[row];
    if (outfit_cats[ci].flags & 4) return *sub_arg = ci << 2 | 2, PG_OC_ITEMS;
    return *sub_arg = ci, PG_OC_SEX;
}
static int fill_oc_sex(int arg, const char **title, const char *const **labels, int *base) {
    if (arg >= 0 && arg < OUTFIT_CAT_COUNT) *title = outfit_cats[arg].name;
    *base = -1000000;
    if (oc.sex_for != arg) {
        oc_wait_row[0] = "Reading...";
        *labels = oc_wait_row;
        return 1;
    }
    *labels = oc.sex_ptr;
    return 3;
}
static int fill_oc_sex_sub(int arg, int row, int *sub_arg) {
    if (oc.sex_for != arg || row < 0 || row > 2) return -1;
    *sub_arg = arg << 2 | row;
    return PG_OC_ITEMS;
}
static int fill_oc_items(int arg, const char **title, const char *const **labels, int *base) {
    int ci = arg >> 2;
    if (ci >= 0 && ci < OUTFIT_CAT_COUNT) *title = outfit_cats[ci].name;
    if (oc.items_for == arg) {
        *labels = oc.iptr, *base = OC_IVAL;
        return oc.nitems + 1;
    }
    oc_wait_row[0] = oc.all || oc.map_tries <= 20 ? "Reading..." : "Clothing list not found";
    *labels = oc_wait_row, *base = -1000000;
    return 1;
}
static int fill_oc_worn(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    if (oc.worn_ready == 1) {
        *labels = oc.wptr, *base = OC_WVAL;
        return oc.nworn + 1;
    }
    oc_wait_row[0] = oc.worn_ready < 0 ? "Couldn't read the outfit" : "Reading...";
    *labels = oc_wait_row, *base = -1000000;
    return 1;
}

/* A row on 0x17 or 0x1a picked. */
static void oc_event(const menu_event *e, char *note, size_t n) {
    if (oc.op || oc.busy || strip.busy) {
        _snprintf_s(note, n, _TRUNCATE, "Busy dressing...");
        return;
    }
    if (e->page == PG_OC_ITEMS) {
        int arg = menu_page_arg(PG_OC_ITEMS), i = e->value - OC_IVAL;
        if (arg != oc.items_for || i < 0 || i > oc.nitems) return;
        if (i == 0) {
            oc.op = 2, oc.op_group = outfit_cats[arg >> 2].kind;
        } else {
            oc.op = 1, oc.op_item = oc.item[i - 1];
        }
    } else {
        int i = e->value - OC_WVAL;
        if (oc.worn_ready != 1 || i < 0 || i > oc.nworn) return;
        if (i == 0) oc.op = 3;
        else oc.op = 4, oc.op_item = (uint32_t)oc.worn[i - 1];
    }
    _snprintf_s(note, n, _TRUNCATE, "Dressing...");
}

/* Can't come off (FUN_0013a0d2 and the "Colour" check, menu_00100000.c ~585) */
static int oc_locked(uint32_t cat) {
    if (!outfit_cat_kept(cat)) return 0;
    int ci = oc_cat_index(cat);
    if (ci < 0) return 1;
    int k = outfit_cats[ci].kind;
    if (k != 1 && k != 7 && k != 8) return 1;
    size_t l = strlen(outfit_cats[ci].name);
    return l > 5 && !strcmp(outfit_cats[ci].name + l - 6, "Colour");
}

static void oc_release(void) {
    if (oc.busy && (uint16_t)oc.id != 0xffff) nat_call(N_OUTFIT_TXN_RELEASE, (uint64_t[1]){(uint32_t)oc.id}, 1, NULL);
    oc.busy = 0;
}

/* Runs the queued change: loads the transaction, takes items out, puts
 * items in and builds the dress request. */
static int ocx_random_plan(const uint64_t *w, int n, uint64_t *out, int *nout, uint64_t *in, int *nin);
static void oc_start(nat_ref ped) {
    int op = oc.op;
    oc.op = 0;
    if (oc.op_ped.a) ped = oc.op_ped;
    oc.op_ped = (nat_ref){0, 0};
    if (!exists(ped)) {
        menu_note("Nobody to dress");
        return;
    }
    uint64_t r0[4] = {0};
    nat_call(N_OUTFIT_TXN_CREATE, NULL, 0, r0);
    oc.id = (int32_t)r0[0];
    if ((uint16_t)oc.id == 0xffff) {
        menu_note("No outfit change free, try again");
        return;
    }
    oc.busy = 1, oc.ped = ped;
    uint8_t *rec = NULL;
    uint32_t cnt = 0;
    uint64_t lp = 0, w[256];
    if (!(nat_call(N_OUTFIT_TXN_FROM_PED, (uint64_t[3]){ped.a, ped.b, (uint32_t)oc.id}, 3, NULL) & 1) ||
        !(rec = outfit_rec(oc.id)) || !mem_read((uintptr_t)rec + 0x4c, &cnt, 4) ||
        !mem_read((uintptr_t)rec + 0x50, &lp, 8) || cnt > 255 || (cnt && !mem_read((uintptr_t)lp, w, cnt * 8))) {
        log_printf("features: outfit: couldn't load the outfit (record %p, %u items)", rec, cnt);
        menu_note("Couldn't read the outfit");
        oc_release();
        return;
    }
    uint64_t out[256], in[256];
    int nout = 0, nin = 0, group = -1;
    uint32_t item = oc.op_item, cat = 0;
    if (op == 1 || op == 4 || op == 6) {
        cat = oc_cat_of(item);
        group = oc_group_of(cat);
        int worn = oc_wears(w, (int)cnt, item);
        if (worn && op == 6) {
            menu_note("Already worn");
            oc_release();
            return;
        }
        if (worn) {
            if (oc_locked(cat)) {
                menu_note("This part cannot be taken off");
                oc_release();
                return;
            }
            out[nout++] = item;
        } else if (op == 1 || op == 6) {
            for (uint32_t i = 0; i < cnt && nout < 16; i++)
                if (oc_cat_of((uint32_t)w[i]) == cat) out[nout++] = w[i];
            in[nin++] = (uint64_t)OC_VARIANT << 32 | item;
        }
    } else if (op == 5) {
        ocx_random_plan(w, (int)cnt, out, &nout, in, &nin);
    } else if (op == 7) {
        /* a whole outfit (preset, undo): off what isn't in it, on what isn't worn */
        for (uint32_t i = 0; i < cnt && nout < 256; i++) {
            int keep = 0;
            for (int j = 0; j < oc.nset && !keep; j++) keep = (uint32_t)oc.set[j] == (uint32_t)w[i];
            if (!keep) out[nout++] = w[i];
        }
        for (int j = 0; j < oc.nset && nin < 256; j++) {
            uint64_t v = oc.set[j];
            if (!oc_wears(w, (int)cnt, (uint32_t)v)) in[nin++] = v >> 32 ? v : (uint64_t)OC_VARIANT << 32 | (uint32_t)v;
        }
    } else if (op == 2) {
        group = oc.op_group;
        if (group < 0 || group > 10 || !oc.undo_n[group]) {
            menu_note("Nothing to undo here yet");
            oc_release();
            return;
        }
        for (uint32_t i = 0; i < cnt && nout < 256; i++)
            if (oc_group_of(oc_cat_of((uint32_t)w[i])) == group) out[nout++] = w[i];
        for (int i = 0; i < oc.undo_n[group]; i++) {
            uint64_t v = oc.undo[group][i];
            in[nin++] = v >> 32 ? v : (uint64_t)OC_VARIANT << 32 | (uint32_t)v;
        }
    } else if (op == 3) {
        for (uint32_t i = 0; i < cnt && nout < 256; i++)
            if (oc_group_of(oc_cat_of((uint32_t)w[i])) == 7) out[nout++] = w[i];
        if (!nout) {
            menu_note("No tattoos");
            oc_release();
            return;
        }
    }
    if (!nout && !nin) {
        menu_note("Nothing to change");
        oc_release();
        return;
    }
    /* keep the group as it was for "Undo last change" */
    uint64_t before[16];
    int nbefore = 0;
    if (op != 2 && group >= 0 && group <= 10)
        for (uint32_t i = 0; i < cnt && nbefore < 12; i++)
            if (oc_group_of(oc_cat_of((uint32_t)w[i])) == group) before[nbefore++] = w[i];
    int removed = 0, added = 0;
    for (int i = 0; i < nout; i++)
        removed += (int)(nat_call(N_OUTFIT_TXN_REMOVE_ITEM, (uint64_t[2]){(uint32_t)oc.id, (uint32_t)out[i]}, 2, NULL) & 1);
    for (int i = 0; i < nin; i++)
        added += (int)(nat_call(N_OUTFIT_TXN_ADD_ITEM, (uint64_t[2]){(uint32_t)oc.id, in[i]}, 2, NULL) & 1);
    log_printf("features: outfit: op %d item %08x cat %08x group %d: %d of %d out, %d of %d in", op, item, cat, group,
               removed, nout, added, nin);
    if (nin && !added) {
        menu_note("The game refused this item");
        oc_release();
        return;
    }
    if (!outfit_build(oc.id) || !(rec = outfit_rec(oc.id)) || !mem_read((uintptr_t)rec, &oc.req, 8) ||
        !mem_read((uintptr_t)rec + 8, &oc.req2, 4)) {
        log_printf("features: outfit: building the dress request failed");
        menu_note("The game refused this change");
        oc_release();
        return;
    }
    if (op != 2 && group >= 0 && group <= 10) {
        memcpy(oc.undo[group], before, sizeof(uint64_t) * nbefore);
        oc.undo_n[group] = nbefore;
    } else if (op == 2) {
        oc.undo_n[group] = 0;
    }
    oc.wait = 0;
}

static void ocx_tick(nat_ref ped);
static int ro_busy(void);
static nat_ref oc_target(nat_ref ped);
static void oc_tick(nat_ref ped) {
    ocx_tick(ped);
    ped = oc_target(ped); /* Edit entity > Outfit Changer dresses the selected ped */
    if (oc.busy) {
        if (!exists(oc.ped)) {
            oc_release();
            return;
        }
        uint64_t rd[4] = {0};
        nat_call(N_OUTFIT_TXN_IS_READY, (uint64_t[2]){oc.req, oc.req2}, 2, rd);
        if (rd[0] & 1) {
            uint64_t ok[4] = {0};
            nat_call(N_OUTFIT_TXN_APPLY_TO_PED, (uint64_t[5]){oc.ped.a, oc.ped.b, oc.req, oc.req2, 0}, 5, ok);
            log_printf("features: outfit: applied %d after %d frames", (int)(ok[0] & 1), oc.wait);
            oc_release();
            menu_note(ok[0] & 1 ? "Done" : "The game refused this change");
            /* re-read the lists on screen so "(worn)" follows */
            InterlockedExchange(&oc.items_for, -1);
            InterlockedExchange(&oc.worn_ready, 0);
        } else if (++oc.wait > 300) {
            log_printf("features: outfit: request never got ready");
            menu_note("The game didn't finish the change");
            oc_release();
        }
        return;
    }
    if (oc.op && !strip.busy && !ro_busy()) oc_start(ped);
    int pg = menu_current_page(), was = oc.last_page;
    oc.last_page = pg;
    if (pg == PG_OC_SEX) {
        int ci = menu_page_arg(PG_OC_SEX);
        if (ci >= 0 && ci < OUTFIT_CAT_COUNT && oc.sex_for != ci) {
            oc_read_sex(ci);
            menu_refill(PG_OC_SEX);
        }
    } else if (pg == PG_OC_ITEMS) {
        int arg = menu_page_arg(PG_OC_ITEMS);
        if (arg >= 0 && (arg >> 2) < OUTFIT_CAT_COUNT && oc.items_for != arg && !oc.op) {
            oc_read_items(ped, arg);
            menu_refill(PG_OC_ITEMS);
        }
    } else if (pg == PG_OC_WORN) {
        if (was != PG_OC_WORN) InterlockedExchange(&oc.worn_ready, 0);
        if (oc.worn_ready == 0 && !oc.op) {
            oc_read_worn_page(ped);
            menu_refill(PG_OC_WORN);
        }
    }
}

/* ---- Ready outfits (PS5 page 0x14), Body shape (0x1b), Outfit presets (0x3e) ----
 *
 * 0x14 Ready outfits (PS5 menu_00100000.c ~13565 lists, menu_0014bad2.c
 *      command 0x11 picks, menu_00100000.c ~380 applies): the game's ready
 *      outfits for the ped's model. Arg 0 the player (Outfit Changer's row),
 *      1 the other protagonist (Outfit presets' "Their ready outfits").
 *      The PS5 walks the game's hash table at [0xb50c730] (Xbox
 *      [image+0x78a9640]: u32 size, 0x18-byte entries of u32 model key,
 *      +0xc count, +0x10 outfits of 32 bytes, u32 hash first); the port asks
 *      the game's own lookup over it, image+0x1d6fce0(model, index) (the
 *      default-outfit path image+0x115b1e0 of ped creation, which the PS5
 *      inlines into 0x2ec0430), for the model of the ped's archetype +0x60
 *      (CPed resolver image+0x526e340, archetype +0x20, as the Xbox handler
 *      of native 0xAAB1DA038E5C18C0 reads it).
 *      Picking one builds the request with image+0x27946f0(&req, model,
 *      hash) (PS5 game_2ec0430: the call in image+0x115b1e0 that matches
 *      PS5 0x2ec0151, same 0xff03000000000000 / 0xff030025 request words),
 *      starts it with image+0x7a0e80(&ret, &req, 0, &zero16, cb, cb) (PS5
 *      game_1d07e80: the call at the same place of the dress-request builder
 *      image+0x27993d0 / PS5 game_6048470), polls and applies it with
 *      _0xFCB8DFE9665755DB / _0x33E80177B03DA5B6 as strip does, and frees it
 *      with image+0xc3c670 (PS5 game_2eee7d0; native 0x73D9CF64D8561193
 *      calls it on both). The PS5 names them from LeonidaLoader's data file,
 *      which the Xbox doesn't have: rows read "Outfit #N" as on PS5 without it.
 *
 * 0x1b Body shape (PS5 menu_00100000.c ~1035 / ~1060, rows menu_0014f476.c
 *      case 0x1b): a slider per body category of the PS5 table 0x187570
 *      (39) over that category's apparel items (at most 32, by hash); Build
 *      lists the items whose tag 0xfa177698 is the body's (the PS5 takes the
 *      sex from archetype +0x294, not mapped: the port uses the tag of the
 *      Build worn now). Sliders start on what's worn; moving one wears that
 *      item through the Outfit Changer's path (op 6, never takes it off).
 *
 * 0x3e Outfit presets (PS5 command 0x34, menu_main.c ~1125, FUN_0013ba50):
 *      20 slots of model + worn items in leonida_outfits.txt next to the DLL
 *      (PS5 /data/leonida/outfits.cfg). Load changes the model first through
 *      the Model Changer when it differs, then dresses the whole list (op 7).
 *      Random outfit (FUN_0013ba50 mode -2, op 5): each clothing category
 *      worn (kinds 0-6 and body hair, without flag 1), plus a top, bottoms
 *      and shoes when missing (0xb7174333, 0x1d4c528a or 0x917311a8,
 *      0xd7c6badd), gets a random apparel item of the body's sex unless the
 *      category has flag 4 (sex from the buckets of what's worn; the PS5
 *      reads archetype +0x294). Remove tattoos (mode -5) is op 3. Before
 *      Load / Random / Remove tattoos / Naked the player's outfit is kept
 *      (the PS5's slot 21) for "Undo last change". Nearest ped: the closest
 *      human within 30 m. "Load this slot on them" dresses the other
 *      protagonist when they have the slot's model. */
#define PG_READY 0x14
#define PG_BODY 0x1b
#define RO_VAL 0x340000
#define RO_ENTRY_RVA 0x1d6fce0u
#define RO_MAKE_RVA 0x27946f0u
#define RO_LOAD_RVA 0x7a0e80u
#define RO_FREE_RVA 0xc3c670u
#define CPED_RVA 0x526e340u
#define RO_MAX 128

static struct {
    volatile LONG for_arg; /* the arg the list was read for, -1 none */
    int n, failed;
    uint32_t hash[RO_MAX];
    char name[RO_MAX][24];
    const char *ptr[RO_MAX];
    int last_page;
    int pending, pick_arg; /* picked from the menu */
    uint32_t pick;
    int busy, wait, applied, done; /* the request being applied */
    nat_ref ped;
    __declspec(align(16)) uint8_t req[16];
} ro = {.for_arg = -1};

static int ro_busy(void) { return ro.busy; }

static int ro_fns_ok(void) {
    static int ok = -1;
    static const struct {
        uint32_t rva;
        int n;
        uint8_t b[10];
    } fn[] = {
        {RO_ENTRY_RVA, 10, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x1d}},
        {RO_MAKE_RVA, 10, {0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0x48, 0xb8}},
        {RO_LOAD_RVA, 10, {0x56, 0x57, 0x48, 0x83, 0xec, 0x78, 0x4c, 0x89, 0xc8, 0x4c}},
        {RO_FREE_RVA, 10, {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83, 0x39, 0x00}},
        {CPED_RVA, 6, {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8}},
    };
    if (ok < 0) {
        ok = g_image_base != 0;
        for (size_t i = 0; ok && i < sizeof fn / sizeof *fn; i++) {
            uint8_t c[10];
            ok = mem_read(g_image_base + fn[i].rva, c, (size_t)fn[i].n) && !memcmp(c, fn[i].b, (size_t)fn[i].n);
            if (!ok) log_printf("features: ready outfits: image+0x%x isn't the expected function", fn[i].rva);
        }
    }
    return ok;
}

/* The model key the outfit table is keyed on: archetype +0x60. */
static uint64_t ro_model_key(nat_ref p) {
    if (!ro_fns_ok() || !exists(p)) return 0;
    __declspec(align(16)) uint64_t h[2] = {p.a, p.b};
    typedef uint8_t *(*cped_fn)(void *);
    uint8_t *c = ((cped_fn)(g_image_base + CPED_RVA))(h);
    uint64_t arch = c ? wd_p((uintptr_t)c + 0x20) : 0;
    return arch ? wd_p((uintptr_t)arch + 0x60) : 0;
}

static nat_ref ro_other(void) {
    uint64_t r0[4] = {0};
    nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, r0);
    return (nat_ref){r0[0], r0[1]};
}

static void ro_read(nat_ref me, int arg) {
    InterlockedExchange(&ro.for_arg, -1);
    ro.n = 0;
    nat_ref p = arg ? ro_other() : me;
    uint64_t key = arg && same(p, me) ? 0 : ro_model_key(p);
    ro.failed = !key;
    typedef uint8_t *(*entry_fn)(uint64_t, uint32_t);
    for (int i = 0; key && i < RO_MAX; i++) {
        uint8_t *e = ((entry_fn)(g_image_base + RO_ENTRY_RVA))(key, (uint32_t)i);
        uint32_t h = e ? wd_u32((uintptr_t)e) : 0;
        if (!h) break;
        ro.hash[ro.n] = h;
        _snprintf_s(ro.name[ro.n], sizeof ro.name[0], _TRUNCATE, "Outfit #%d", ro.n + 1);
        ro.ptr[ro.n] = ro.name[ro.n];
        ro.n++;
    }
    log_printf("features: ready outfits (%s): model key %llx, %d outfits", arg ? "other protagonist" : "player",
               (unsigned long long)key, ro.n);
    InterlockedExchange(&ro.for_arg, arg);
}

static const char *ro_wait_row[1];
static int fill_ro(int arg, const char **title, const char *const **labels, int *base) {
    *title = arg ? "Their ready outfits" : "Ready outfits";
    if (ro.for_arg == arg && ro.n) {
        *labels = ro.ptr, *base = RO_VAL;
        return ro.n;
    }
    ro_wait_row[0] = ro.for_arg != arg ? "Reading..."
                     : ro.failed       ? (arg ? "No other protagonist here" : "Outfit data not available")
                                       : "No outfits";
    *labels = ro_wait_row, *base = -1000000;
    return 1;
}

static void ro_event(const menu_event *e, char *note, size_t n) {
    int arg = menu_page_arg(PG_READY), i = e->value - RO_VAL;
    if (arg != ro.for_arg || i < 0 || i >= ro.n) return;
    if (ro.busy || ro.pending || oc.busy || strip.busy) {
        _snprintf_s(note, n, _TRUNCATE, "Busy dressing...");
        return;
    }
    ro.pick = ro.hash[i], ro.pick_arg = arg, ro.pending = 1;
    _snprintf_s(note, n, _TRUNCATE, "Dressing...");
}

static void ro_free(void) {
    typedef void (*free_fn)(void *);
    if (*(uint32_t *)ro.req) ((free_fn)(g_image_base + RO_FREE_RVA))(ro.req);
    memset(ro.req, 0, sizeof ro.req);
    ro.busy = 0;
}

static void ro_start(nat_ref me) {
    ro.pending = 0;
    nat_ref p = ro.pick_arg ? ro_other() : me;
    uint64_t key = ro.pick_arg && same(p, me) ? 0 : ro_model_key(p);
    if (!key) {
        menu_note(ro.pick_arg ? "No other protagonist here" : "Couldn't read the model");
        return;
    }
    typedef void *(*make_fn)(void *, uint64_t, uint32_t);
    typedef void *(*load_fn)(void *, void *, uint32_t, void *, void *, void *);
    memset(ro.req, 0, sizeof ro.req);
    ((make_fn)(g_image_base + RO_MAKE_RVA))(ro.req, key, ro.pick);
    if (!*(uint32_t *)ro.req) {
        log_printf("features: ready outfit %08x: no request for model key %llx", ro.pick, (unsigned long long)key);
        menu_note("The game refused this outfit");
        return;
    }
    __declspec(align(32)) uint8_t z16[16] = {0}, cb1[32] = {0}, cb2[32] = {0}, ret[16] = {0};
    ((load_fn)(g_image_base + RO_LOAD_RVA))(ret, ro.req, 0, z16, cb1, cb2);
    ro.busy = 1, ro.wait = 0, ro.ped = p;
    log_printf("features: ready outfit %08x: request %016llx/%08x", ro.pick, *(unsigned long long *)ro.req,
               *(uint32_t *)(ro.req + 8));
}

static void ro_tick(nat_ref me) {
    if (ro.busy) {
        if (!exists(ro.ped)) {
            ro_free();
            return;
        }
        uint64_t req = *(uint64_t *)ro.req, rd[4] = {0};
        uint32_t req2 = *(uint32_t *)(ro.req + 8);
        nat_call(N_OUTFIT_TXN_IS_READY, (uint64_t[2]){req, req2}, 2, rd);
        if (rd[0] & 1) {
            uint64_t ok[4] = {0};
            nat_call(N_OUTFIT_TXN_APPLY_TO_PED, (uint64_t[5]){ro.ped.a, ro.ped.b, req, req2, 0}, 5, ok);
            ro.done++, ro.applied += (int)(ok[0] & 1);
            log_printf("features: ready outfit %08x applied %d after %d frames", ro.pick, (int)(ok[0] & 1), ro.wait);
            menu_note(ok[0] & 1 ? "Done" : "The game refused this outfit");
            ro_free();
            InterlockedExchange(&oc.items_for, -1);
            InterlockedExchange(&oc.worn_ready, 0);
        } else if (++ro.wait > 300) {
            ro.done++;
            log_printf("features: ready outfit %08x: request never got ready", ro.pick);
            menu_note("The game didn't finish the change");
            ro_free();
        }
        return;
    }
    if (ro.pending && !oc.busy && !strip.busy) ro_start(me);
    int pg = menu_current_page(), was = ro.last_page;
    ro.last_page = pg;
    if (pg == PG_READY) {
        int arg = menu_page_arg(PG_READY);
        if (was != PG_READY || ro.for_arg != arg) {
            ro_read(me, arg);
            menu_refill(PG_READY);
        }
    }
}

/* ---- Body shape (0x1b) ---- */
#define BS_ROWS 39
#define BS_MAX 32
static const uint32_t bs_cats[BS_ROWS] = {
    0x1e047664u, 0x17602c9cu, 0x06ace83bu, 0x0d1e1e17u, 0x0fb7213cu, 0x127bfc6au, 0x19e080d1u, 0x1a1d2a69u,
    0x1bf7abf8u, 0x1f4b44fbu, 0x209f6d73u, 0x2f4a4518u, 0x3cb669d0u, 0x3d021a99u, 0x4267dd15u, 0x455c2057u,
    0x472d14afu, 0x5cd3731au, 0x6a110f78u, 0x6dd0c267u, 0x767601eeu, 0x79e3b7fcu, 0x7adb761fu, 0x7bea1930u,
    0x89082baeu, 0x8b6ed8a8u, 0x90dcc65au, 0xa0247e2du, 0xaf401fa6u, 0xb9cb66e9u, 0xbd8b3095u, 0xc3f0ff7du,
    0xe52a2d00u, 0xe6ddd8d7u, 0xe740422fu, 0xf40f8855u, 0xfabd7980u, 0xfc5db08du, 0xfec9c3cdu}; /* PS5 0x187570 */
static struct {
    int n[BS_ROWS], applied[BS_ROWS];
    uint32_t item[BS_ROWS][BS_MAX];
    menu_rowdef rows[BS_ROWS];
    int ready, waiting, last_page;
} bs;

static void bs_wait_row(const char *text) {
    static menu_rowdef w[1];
    w[0] = (menu_rowdef){text, ROW_INFO, 0};
    menu_set_page_rows(PG_BODY, NULL, w, 1);
}

static uint32_t bs_tag(uintptr_t rec) {
    uint32_t c = 0;
    uintptr_t v = rec ? oc_attr(rec, 0xfa177698u, &c) : 0;
    return v && c ? wd_u32(v) : 0;
}

/* Lists, worn values and rows; 0 while the apparel map isn't there. */
static int bs_read(nat_ref me) {
    if (!oc_load_map()) {
        if (!bs.waiting) bs_wait_row(oc.map_tries > 20 ? "Body list not found" : "Reading...");
        bs.waiting = 1;
        return 0;
    }
    uint64_t w[256];
    int nw = oc_read_worn(me, w, 256);
    if (nw < 0) nw = 0;
    uint32_t tag = 0;
    for (int i = 0; i < nw && !tag; i++)
        if (oc_cat_of((uint32_t)w[i]) == bs_cats[0]) tag = bs_tag(oc_record((uint32_t)w[i]));
    memset(bs.n, 0, sizeof bs.n);
    for (int i = 0; i < oc.nall; i++) {
        int k = 0;
        while (k < BS_ROWS && bs_cats[k] != oc.all[i].cat) k++;
        if (k == BS_ROWS || bs.n[k] >= BS_MAX) continue;
        if (k == 0 && tag && bs_tag(oc.all[i].rec) != tag) continue;
        bs.item[k][bs.n[k]++] = oc.all[i].hash;
    }
    for (int k = 0; k < BS_ROWS; k++) {
        for (int i = 1; i < bs.n[k]; i++) {
            uint32_t h = bs.item[k][i];
            int j = i;
            while (j > 0 && bs.item[k][j - 1] > h) bs.item[k][j] = bs.item[k][j - 1], j--;
            bs.item[k][j] = h;
        }
        int cur = -1;
        for (int j = 0; j < bs.n[k] && cur < 0; j++)
            if (oc_wears(w, nw, bs.item[k][j])) cur = j;
        int v = cur >= 0 ? cur + (k == 0) : k == 0 ? 1 : k == 1 ? 0 : bs.n[k] / 2;
        int ci = oc_cat_index(bs_cats[k]);
        const char *lbl = k == 0 ? "Build" : k == 1 ? "Muscle" : ci >= 0 ? outfit_cats[ci].name : "Body part";
        if (bs.n[k] > 1)
            bs.rows[k] = (menu_rowdef){lbl, ROW_SLIDER, 1, 0, NULL, k == 0, k == 0 ? bs.n[k] : bs.n[k] - 1, 1, v};
        else
            bs.rows[k] = (menu_rowdef){lbl, ROW_INFO, 0};
        bs.applied[k] = v;
    }
    menu_set_page_rows(PG_BODY, NULL, bs.rows, BS_ROWS);
    menu_no_save(PG_BODY, -1);
    for (int k = 0; k < BS_ROWS; k++)
        if (bs.n[k] <= 1) menu_set_info(PG_BODY, k, "not available");
    log_printf("features: body shape: %d worn, build tag %08x", nw, tag);
    bs.ready = 1, bs.waiting = 0;
    return 1;
}

/* Wears slider k's value v (1-based for Build, as on PS5). */
static int bs_apply(int k, int v) {
    int j = v - (k == 0);
    bs.applied[k] = v;
    if (k < 0 || k >= BS_ROWS || j < 0 || j >= bs.n[k]) return 0;
    oc.op_ped = (nat_ref){0, 0};
    oc.op_item = bs.item[k][j], oc.op = 6;
    return 1;
}

static void bs_tick(nat_ref me) {
    int pg = menu_current_page(), was = bs.last_page;
    bs.last_page = pg;
    if (pg != PG_BODY) return;
    if (was != PG_BODY) bs.ready = 0;
    if (oc.op || oc.busy || strip.busy || ro.busy) return;
    if (!bs.ready) {
        bs_read(me);
        return;
    }
    for (int k = 0; k < BS_ROWS; k++) {
        if (bs.n[k] <= 1) continue;
        int v = menu_get(PG_BODY, k);
        if (v != bs.applied[k] && bs_apply(k, v)) break;
    }
}

/* ---- Outfit presets (0x3e) ---- */
#define OPR_SLOTS 20
#define OPR_ITEMS 200
static struct {
    int slot, info, save, load, clear, rnd, tat, undo, n_rnd, n_tat, them, file, naked; /* rows */
    int loaded, wrote; /* wrote: 1 saved, -1 write error */
    uint64_t model[OPR_SLOTS];
    int n[OPR_SLOTS];
    uint64_t item[OPR_SLOTS][OPR_ITEMS];
    uint64_t undo_model; /* the player's outfit before the last change */
    int nundo;
    uint64_t undo_items[256];
    int wait_slot; /* Load: the model change runs first */
    ULONGLONG wait_until;
} opr = {.slot = -1, .info = -1, .file = -1, .naked = -1, .wait_slot = -1};

static uint32_t ocx_seed;
static uint32_t ocx_rand(uint32_t n) {
    if (!ocx_seed) ocx_seed = (uint32_t)GetTickCount64() * 2654435761u | 1;
    ocx_seed ^= ocx_seed << 13, ocx_seed ^= ocx_seed >> 17, ocx_seed ^= ocx_seed << 5;
    return n ? ocx_seed % n : 0;
}

/* FUN_0013ba50 mode -2: what to take off and put on for a random outfit. */
static int ocx_random_plan(const uint64_t *w, int n, uint64_t *out, int *nout, uint64_t *in, int *nin) {
    uint32_t cats[64], pick[64] = {0};
    int nc = 0, male = 0, female = 0, seen[64] = {0}, done[64] = {0};
    if (!oc_load_map()) return 0;
    for (int i = 0; i < n; i++) {
        uint32_t c = oc_cat_of((uint32_t)w[i]);
        uintptr_t rec = oc_record((uint32_t)w[i]);
        if (rec) {
            int b = oc_bucket(rec);
            male += b == 0, female += b == 1;
        }
        int ci = oc_cat_index(c), dup = 0;
        if (ci < 0 || (outfit_cats[ci].flags & 1) || nc >= 64) continue;
        int k = outfit_cats[ci].kind;
        for (int j = 0; j < nc; j++) dup |= cats[j] == c;
        if (!dup && (k < 7 || k == 8)) cats[nc++] = c;
    }
    int norig = nc;
    static const uint32_t def[3] = {0xb7174333u, 0x1d4c528au, 0xd7c6baddu};
    for (int k = 3; k <= 5 && nc < 64; k++) {
        int have = 0;
        for (int j = 0; j < nc; j++) {
            int ci = oc_cat_index(cats[j]);
            have |= ci >= 0 && outfit_cats[ci].kind == k;
        }
        if (!have) cats[nc++] = k == 4 && ocx_rand(2) ? 0x917311a8u : def[k - 3];
    }
    int sex = male > female ? 0 : female > male ? 1 : -1;
    for (int i = 0; i < oc.nall; i++) {
        int j = 0;
        while (j < nc && cats[j] != oc.all[i].cat) j++;
        if (j == nc) continue;
        int ci = oc_cat_index(cats[j]);
        if (ci < 0 || !(outfit_cats[ci].flags & 4)) {
            int b = oc_bucket(oc.all[i].rec);
            if (sex >= 0 ? b != sex : b == 2) continue;
        }
        if (ocx_rand((uint32_t)++seen[j]) == 0) pick[j] = oc.all[i].hash;
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < norig; j++)
            if (pick[j] == (uint32_t)w[i]) done[j] = 1;
    for (int i = 0; i < n && *nout < 256; i++) {
        uint32_t c = oc_cat_of((uint32_t)w[i]);
        for (int j = 0; j < norig; j++) {
            if (cats[j] != c || !pick[j] || pick[j] == (uint32_t)w[i]) continue;
            out[(*nout)++] = w[i];
            if (!done[j] && *nin < 256) in[(*nin)++] = (uint64_t)OC_VARIANT << 32 | pick[j], done[j] = 1;
            break;
        }
    }
    for (int j = norig; j < nc && *nin < 256; j++)
        if (pick[j]) in[(*nin)++] = (uint64_t)OC_VARIANT << 32 | pick[j];
    log_printf("features: random outfit: %d worn, %d categories (%d added), sex %d: %d off, %d on", n, nc, nc - norig, sex,
               *nout, *nin);
    return *nout + *nin;
}

static void opr_path(wchar_t *p) { _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%sleonida_outfits.txt", log_dir()); }

static void opr_read(void) {
    opr.loaded = 1;
    wchar_t path[MAX_PATH];
    opr_path(path);
    FILE *f = NULL;
    if (_wfopen_s(&f, path, L"r") || !f) return;
    static char line[4096];
    int slots = 0;
    while (fgets(line, sizeof line, f)) {
        int s = 0, cnt = 0, at = 0, k = 0;
        unsigned long long m = 0;
        if (line[0] == '#' || sscanf_s(line, "%d %llx %d%n", &s, &m, &cnt, &at) < 3 || s < 1 || s > OPR_SLOTS || cnt < 0)
            continue;
        const char *p = line + at;
        while (k < cnt && k < OPR_ITEMS) {
            unsigned long long v = 0;
            int adv = 0;
            if (sscanf_s(p, " %llx%n", &v, &adv) < 1) break;
            opr.item[s - 1][k++] = v, p += adv;
        }
        opr.model[s - 1] = m, opr.n[s - 1] = k, slots++;
    }
    fclose(f);
    log_printf("features: outfit presets: %d slots read", slots);
}

static int opr_write(void) {
    wchar_t path[MAX_PATH];
    opr_path(path);
    FILE *f = NULL;
    if (_wfopen_s(&f, path, L"w") || !f) return 0;
    fprintf(f, "# Leonida outfit presets: slot, model (hex), item count, items (hex: variant << 32 | item)\n");
    for (int s = 0; s < OPR_SLOTS; s++) {
        if (!opr.n[s]) continue;
        fprintf(f, "%d %llx %d", s + 1, (unsigned long long)opr.model[s], opr.n[s]);
        for (int i = 0; i < opr.n[s]; i++) fprintf(f, " %llx", (unsigned long long)opr.item[s][i]);
        fputc('\n', f);
    }
    int ok = !ferror(f);
    ok &= fclose(f) == 0;
    return ok;
}

static const char *opr_model_name(uint64_t h) {
    for (int i = 0; i < MODEL_COUNT; i++)
        if (models[i].hash == h) return models[i].name;
    return NULL;
}

static int opr_cur_slot(void) {
    int s = opr.slot >= 0 ? menu_get(PG_OUTFIT_PRE, opr.slot) - 1 : 0;
    return s < 0 || s >= OPR_SLOTS ? 0 : s;
}

static void opr_info(void) {
    int s = opr_cur_slot(), used = 0;
    char t[64];
    if (!opr.n[s]) {
        strcpy_s(t, sizeof t, "Empty");
    } else {
        const char *nm = opr_model_name(opr.model[s]);
        if (nm) _snprintf_s(t, sizeof t, _TRUNCATE, "%s, %d items", nm, opr.n[s]);
        else _snprintf_s(t, sizeof t, _TRUNCATE, "Model %llX, %d items", (unsigned long long)opr.model[s], opr.n[s]);
    }
    if (opr.info >= 0) menu_set_info(PG_OUTFIT_PRE, opr.info, t);
    for (int i = 0; i < OPR_SLOTS; i++) used += opr.n[i] > 0;
    _snprintf_s(t, sizeof t, _TRUNCATE, "leonida_outfits.txt, %d used%s", used,
                opr.wrote < 0 ? " (write error)" : "");
    if (opr.file >= 0) menu_set_info(PG_OUTFIT_PRE, opr.file, t);
}

static int ocx_busy(void) { return oc.op || oc.busy || strip.busy || ro.busy || ro.pending; }

static void opr_keep_undo(nat_ref me) {
    int k = oc_read_worn(me, opr.undo_items, 256);
    if (k >= 0) opr.nundo = k, opr.undo_model = model_of(me);
}

static void opr_dress(nat_ref who, const uint64_t *items, int n) {
    oc.nset = n > 256 ? 256 : n;
    memcpy(oc.set, items, sizeof(uint64_t) * (size_t)oc.nset);
    oc.op_ped = who, oc.op = 7;
}

/* Same items (by hash, any order). */
static int ocx_same(const uint64_t *a, int na, const uint64_t *b, int nb) {
    if (na != nb || na < 0) return 0;
    for (int i = 0; i < na; i++)
        if (!oc_wears(b, nb, (uint32_t)a[i])) return 0;
    return 1;
}

static nat_ref opr_nearest(nat_ref me) {
    nat_ref list[64], best = {0, 0};
    int cnt = nearby(me, 0, list, 64);
    vec3 m = coords_of(me);
    float bd = 30.0f * 30.0f;
    for (int i = 0; i < cnt; i++) {
        if (same(list[i], me) || !is_human(list[i]) || health(list[i]) <= 0) continue;
        vec3 p = coords_of(list[i]);
        float d = (p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y) + (p.z - m.z) * (p.z - m.z);
        if (d < bd) bd = d, best = list[i];
    }
    return best;
}

/* Rows of 0x3e (other than Naked, which on_event runs) and 0x14. */
static void ocx_event(nat_ref me, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_READY) {
        ro_event(e, note, n);
        return;
    }
    if (e->page != PG_OUTFIT_PRE || e->row < 0) return;
    if (!opr.loaded) opr_read();
    int row = e->row, s = opr_cur_slot();
    if (row == opr.slot) {
        opr_info();
        return;
    }
    if (row == opr.naked) {
        opr_keep_undo(me); /* before on_event's strip runs */
        return;
    }
    if (row == opr.save) {
        uint64_t w[256];
        int k = oc_read_worn(me, w, 256);
        if (k <= 0) {
            _snprintf_s(note, n, _TRUNCATE, "Couldn't read the outfit");
            return;
        }
        if (k > OPR_ITEMS) k = OPR_ITEMS;
        memcpy(opr.item[s], w, sizeof(uint64_t) * (size_t)k);
        opr.n[s] = k, opr.model[s] = model_of(me);
        opr.wrote = opr_write() ? 1 : -1;
        _snprintf_s(note, n, _TRUNCATE, opr.wrote > 0 ? "Saved to slot %d (%d items)" : "Slot %d kept, file write error",
                    s + 1, k);
        opr_info();
        return;
    }
    if (row == opr.clear) {
        if (!opr.n[s]) {
            _snprintf_s(note, n, _TRUNCATE, "Slot %d is already empty", s + 1);
        } else {
            opr.n[s] = 0;
            opr.wrote = opr_write() ? 1 : -1;
            _snprintf_s(note, n, _TRUNCATE, "Slot %d cleared", s + 1);
        }
        opr_info();
        return;
    }
    if (row != opr.load && row != opr.rnd && row != opr.tat && row != opr.undo && row != opr.n_rnd && row != opr.n_tat &&
        row != opr.them)
        return;
    if (ocx_busy() || opr.wait_slot >= 0 || mc.idx >= 0) {
        _snprintf_s(note, n, _TRUNCATE, "Busy, try again");
        return;
    }
    if (row == opr.load || row == opr.them) {
        if (!opr.n[s]) {
            _snprintf_s(note, n, _TRUNCATE, "Slot %d is empty", s + 1);
            return;
        }
        if (row == opr.them) {
            nat_ref o = ro_other();
            if (!exists(o) || same(o, me)) _snprintf_s(note, n, _TRUNCATE, "No other protagonist here");
            else if (model_of(o) != opr.model[s]) _snprintf_s(note, n, _TRUNCATE, "They aren't the slot's model");
            else opr_dress(o, opr.item[s], opr.n[s]), _snprintf_s(note, n, _TRUNCATE, "Dressing them (slot %d)...", s + 1);
            return;
        }
        opr_keep_undo(me);
        if (model_of(me) != opr.model[s]) {
            int idx = -1;
            for (int i = 0; i < MODEL_COUNT && idx < 0; i++)
                if (models[i].hash == opr.model[s]) idx = i;
            if (idx < 0) {
                _snprintf_s(note, n, _TRUNCATE, "The slot's model isn't in the Model Changer list");
                return;
            }
            model_change(me, idx, note, n);
            if (mc.idx >= 0) opr.wait_slot = s, opr.wait_until = GetTickCount64() + 40000;
            return;
        }
        opr_dress((nat_ref){0, 0}, opr.item[s], opr.n[s]);
        _snprintf_s(note, n, _TRUNCATE, "Dressing (slot %d)...", s + 1);
    } else if (row == opr.rnd || row == opr.tat) {
        opr_keep_undo(me);
        oc.op_ped = (nat_ref){0, 0}, oc.op = row == opr.rnd ? 5 : 3;
        _snprintf_s(note, n, _TRUNCATE, "Dressing...");
    } else if (row == opr.undo) {
        if (!opr.nundo) _snprintf_s(note, n, _TRUNCATE, "Nothing to undo yet");
        else if (model_of(me) != opr.undo_model) _snprintf_s(note, n, _TRUNCATE, "The last change was on another model");
        else opr_dress((nat_ref){0, 0}, opr.undo_items, opr.nundo), _snprintf_s(note, n, _TRUNCATE, "Undoing...");
    } else {
        nat_ref p = opr_nearest(me);
        if (!p.a) {
            _snprintf_s(note, n, _TRUNCATE, "No ped within 30 m");
            return;
        }
        oc.op_ped = p, oc.op = row == opr.n_rnd ? 5 : 3;
        _snprintf_s(note, n, _TRUNCATE, "Dressing the nearest ped...");
    }
}

static void ocx_tick(nat_ref me) {
    if (!opr.loaded) {
        opr_read();
        opr_info();
    }
    ro_tick(me);
    bs_tick(me);
    if (opr.wait_slot >= 0 && mc.idx < 0 && !ocx_busy()) {
        int s = opr.wait_slot;
        opr.wait_slot = -1;
        if (model_of(me) == opr.model[s] && opr.n[s]) opr_dress((nat_ref){0, 0}, opr.item[s], opr.n[s]);
        else menu_note("Model change failed: outfit not loaded");
    } else if (opr.wait_slot >= 0 && GetTickCount64() > opr.wait_until) {
        opr.wait_slot = -1;
    }
}

static void ocx_init(void) {
    opr.slot = find(PG_OUTFIT_PRE, "Slot");
    opr.info = find(PG_OUTFIT_PRE, "In this slot");
    opr.save = find(PG_OUTFIT_PRE, "Save current outfit here");
    opr.load = find(PG_OUTFIT_PRE, "Load (model, then outfit)");
    opr.clear = find(PG_OUTFIT_PRE, "Clear this slot");
    opr.rnd = find(PG_OUTFIT_PRE, "Random outfit");
    opr.tat = find(PG_OUTFIT_PRE, "Remove tattoos");
    opr.undo = find(PG_OUTFIT_PRE, "Undo last change");
    opr.n_rnd = find(PG_OUTFIT_PRE, "Random outfit for nearest ped");
    opr.n_tat = find(PG_OUTFIT_PRE, "Remove tattoos of nearest ped");
    opr.them = find(PG_OUTFIT_PRE, "Load this slot on them (same model)");
    opr.file = find(PG_OUTFIT_PRE, "Presets file");
    opr.naked = menu_row(PG_OUTFIT_PRE, "Naked (take off all clothes)");
    int t = find(PG_OUTFIT_PRE, "Their ready outfits");
    if (t >= 0) menu_set_row_arg(PG_OUTFIT_PRE, t, 1);
    menu_set_fill(PG_READY, fill_ro);
    bs_wait_row("Reading...");
}

/* ==== Player Model Menu (page 0x13): Soft swap (0xd5), Lock outfit, Animal attack (R2) ====
 *
 * Soft swap (PS5 menu_main.c ~1026-1400 on, ~760-790 every frame,
 * soft_swap_off_0013c3fb / soft_swap_undo_0013cd2e off): the game's model map
 * (hash -> model index) and model store (index -> model info) are read as the
 * PS5 does. Xbox addresses, from the game's own lookups:
 *   map   [image+0x76d5cd0] (PS5 0xe961800): +4 bucket count, buckets of 0x58
 *         from +0 indexed by hash % count: +0xc count, +0x10 u64 keys, +0x20
 *         u32 values. image+0xbf810 (what IS_MODEL_VALID / HAS_MODEL_LOADED
 *         call: 0x445f9b0 -> 0x166ae10, 0x44695e0 -> 0x1b95e00) walks it so.
 *   store [image+0x76d5c98] base (PS5 0xeb58058), u32 stride [image+0x76d5ca0]
 *         (PS5 0xeb58060), loaded bitmap [image+0x76d5cc0] (PS5 0xeb58078):
 *         image+0x4e929d0 (the tail of 0xbf810) = PS5 FUN_0013cdb9.
 *   model info: +0x60 model hash (GET_ENTITY_MODEL's), +0x68 the name's joaat
 *         (FUN_0013ce68: 0xae2449ef Jason, 0xe472b687 Lucia, the model_data.h
 *         joaats of models[1] / models[0]); ped -> info = CPed (image+0x526e340)
 *         +0x20. Both confirmed at run time: the swap refuses unless +0x60 is
 *         what GET_ENTITY_MODEL returns and the protagonist ped's +0x68 is its joaat.
 * On: the protagonist's map slot gets the body's index and the body's info
 * +0x60 the protagonist's hash (kept every tick); loading a save then spawns
 * the body as Lucia / Jason. Off puts both back (the story keeps working).
 * "Keep the model's walk & voice" off copies the protagonist's personality
 * fields into the body's info (+0x17c and the u32 fields equal to 0xd058819f
 * Lucia / 0x072b3ff4 Jason); the PS5 also copies 8-byte pointers into its
 * game's 0xb400000..0xb440000 data window, which has no confirmed Xbox
 * counterpart: those are only logged ("soft swap voice: pointer field").
 *
 * Lock outfit (PS5 ui_lucia_0013d4bc mode 2, called every 60 frames): the
 * look (what's worn, hashed) is stored; when the game changes it (no menu
 * outfit / model change in the last 10 s) the stored look is put back through
 * the Outfit Changer (op 7, as FUN_0013ba50 mode -3), at most 3 times per
 * foreign look, retries reset after 15 s.
 *
 * Animal attack (PS5 menu_00100000.c ~3330-3850, mode "auto"): R2 with the
 * menu closed while the player is an animal (not human): the nearest human in
 * front within 8 m (behind / outside 60 degrees counts 2x as far; the PS5
 * walks its ped pool, here GET_PED_NEARBY_PEDS), excluding the hidden own ped
 * and the other protagonist. Kind from the model's name (PS5 0x160cd0) and
 * the per-kind dict / clips / reach / bite phase (PS5 0x18b1e0). The animal
 * charges (0x30660C9711C55BEB, ends within reach + 0.6 m or after 4 s), slides
 * the rest, the target is placed and turned, both clips play
 * (PLAY_ENTITY_SCRIPTED_ANIM, the PS5's FUN_00144900 block), and at the bite
 * phase the target's health drops (small dog / snake by a third, else to 0). */
#define PMX_MAP_RVA 0x76d5cd0u
#define PMX_STORE_RVA 0x76d5c98u
#define PMX_LOOKUP_RVA 0xbf810u
#define PMX_INFO_RVA 0x4e929d0u

static int pmx_code_ok(void) {
    static int ok = -1;
    static const uint8_t lookup[39] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xc9, 0x74, 0x4b, 0x44, 0x8b, 0x15, 0xb4,
                                       0x64, 0x61, 0x07, 0x4d, 0x85, 0xd2, 0x74, 0x3f, 0x49, 0x89, 0xd1, 0x48, 0x89,
                                       0xc8, 0x31, 0xd2, 0x49, 0xf7, 0xf2, 0x4c, 0x8d, 0x15, 0x99, 0x64, 0x61, 0x07};
    static const uint8_t info[72] = {
        0x81, 0xe1, 0xff, 0xff, 0x3f, 0x00, 0x81, 0xf9, 0xff, 0xff, 0x3f, 0x00, 0x74, 0x3b, 0x48, 0x8b, 0x05, 0xdb,
        0x32, 0x84, 0x02, 0x89, 0xca, 0x41, 0x89, 0xc9, 0xc1, 0xea, 0x03, 0x41, 0x83, 0xe1, 0x07, 0x44, 0x0f, 0xb6,
        0x04, 0x10, 0x48, 0x8b, 0x05, 0x9b, 0x32, 0x84, 0x02, 0x48, 0x85, 0xc0, 0x0f, 0x94, 0xc2, 0x45, 0x0f, 0xa3,
        0xc8, 0x73, 0x17, 0x84, 0xd2, 0x75, 0x17, 0x0f, 0xaf, 0x0d, 0x8c, 0x32, 0x84, 0x02, 0x48, 0x8b, 0x04, 0x08};
    if (ok < 0) {
        uint8_t c[72];
        ok = g_image_base && ro_fns_ok() && mem_read(g_image_base + PMX_LOOKUP_RVA, c, sizeof lookup) &&
             !memcmp(c, lookup, sizeof lookup) && mem_read(g_image_base + PMX_INFO_RVA, c, sizeof info) &&
             !memcmp(c, info, sizeof info);
        log_printf("features: player model: model map / store code %s", ok ? "as expected" : "differs: soft swap off");
    }
    return ok;
}

static int pmx_ptr_ok(uint64_t v) { return v && !(v & 7) && v >= 0x10000 && v < 0x7fffffff0000ull; }

static int pmx_put(uintptr_t at, const void *v, size_t n) {
    uint8_t chk[8];
    if (n > 8 || !mem_read(at, chk, n)) return 0;
    memcpy((void *)at, v, n);
    return 1;
}

/* PS5 FUN_0013ccc5: the map's value slot for a model hash (NULL: not there). */
static uintptr_t pmx_slot(uint64_t hash) {
    uintptr_t m = g_image_base + PMX_MAP_RVA;
    uint32_t n = wd_u32(m + 4);
    if (!n || !hash) return 0;
    uintptr_t bk = m + (uintptr_t)(hash % n) * 0x58;
    uint32_t cnt = wd_u32(bk + 0xc);
    uint64_t keys = wd_p(bk + 0x10), vals = wd_p(bk + 0x20);
    if (!keys || !vals || cnt > 0x10000) return 0;
    for (uint32_t i = 0; i < cnt; i++)
        if (wd_p(keys + 8ull * i) == hash) return (uintptr_t)vals + 4ull * i;
    return 0;
}

/* PS5 FUN_0013cdb9: model index -> model info (loaded: only when its bit is set). */
static uintptr_t pmx_info_of(uint32_t idx, int loaded) {
    idx &= 0x3fffff;
    if (idx == 0x3fffff) return 0;
    uintptr_t b = g_image_base + PMX_STORE_RVA;
    uint64_t base = wd_p(b), bits = wd_p(b + 0x28);
    uint32_t stride = wd_u32(b + 8);
    uint8_t byte = 0;
    if (!base || !stride) return 0;
    if (loaded && (!bits || !mem_read((uintptr_t)bits + idx / 8, &byte, 1) || !((byte >> (idx & 7)) & 1))) return 0;
    uint64_t v = wd_p(base + (uint64_t)stride * idx);
    return pmx_ptr_ok(v) ? (uintptr_t)v : 0;
}

static uintptr_t pmx_arch(nat_ref p) {
    if (!ro_fns_ok() || !exists(p)) return 0;
    __declspec(align(16)) uint64_t h[2] = {p.a, p.b};
    typedef uint8_t *(*cped_fn)(void *);
    uint8_t *c = ((cped_fn)(g_image_base + CPED_RVA))(h);
    uint64_t a = c ? wd_p((uintptr_t)c + 0x20) : 0;
    return pmx_ptr_ok(a) ? (uintptr_t)a : 0;
}

/* PS5 FUN_0013ce68: 1 Jason, 0 Lucia, -1 neither (by the name joaat at +0x68). */
static int pmx_prot(uintptr_t info) {
    uint32_t v = info ? wd_u32(info + 0x68) : 0;
    return v == 0xae2449efu ? 1 : v == 0xe472b687u ? 0 : -1;
}

static const char *const pmx_who[2] = {"Lucia", "Jason"};
static struct {
    int row_on[2], row_keep, row_status;
    struct {
        int on;
        uint64_t prot, body;
        uintptr_t info, slot;
        uint32_t slot_orig, body_idx;
        int nv;
        uint16_t off[8];
        uint32_t own[8], theirs[8];
        ULONGLONG next_req;
    } r[2];
    char status[64];
} sw = {{-1, -1}, -1, -1};

static void pmx_status(const char *s) {
    strcpy_s(sw.status, sizeof sw.status, s);
    if (sw.row_status >= 0) menu_set_info(PG_SOFTSWAP, sw.row_status, s);
}

static void pmx_voice(int i, int keep) {
    for (int k = 0; k < sw.r[i].nv; k++) {
        uintptr_t at = sw.r[i].info + sw.r[i].off[k];
        uint32_t want = keep ? sw.r[i].own[k] : sw.r[i].theirs[k];
        if (wd_u32(at) != want) pmx_put(at, &want, 4);
    }
}

static void pmx_swap_on(nat_ref me, int i, char *note, size_t n) {
    const char *why = NULL;
    uintptr_t info = 0, pinfo_ped = 0, sp = 0, sb = 0;
    uint64_t body = 0, prot = models[i].hash;
    if (sw.r[i].on) why = "already on (switch it off first)";
    else if (!pmx_code_ok()) why = "the game's model map code differs (see log)";
    else if (!(info = pmx_arch(me))) why = "no player ped";
    else if ((body = wd_p(info + 0x60)) != model_of(me)) why = "model info layout differs (see log)";
    else if (pmx_prot(info) >= 0) why = "change model first (you are Jason / Lucia)";
    else if (sw.r[i ^ 1].on && sw.r[i ^ 1].info == info) why = i ? "this model already plays Lucia" : "this model already plays Jason";
    else if (body == models[0].hash || body == models[1].hash) why = "body renamed: restart the game";
    if (!why) {
        nat_ref c[2] = {mc.home, ro_other()};
        for (int k = 0; k < 2 && !pinfo_ped; k++) {
            if (!c[k].a || same(c[k], me)) continue;
            uintptr_t a = pmx_arch(c[k]);
            if (a && pmx_prot(a) == i && wd_p(a + 0x60) == prot) pinfo_ped = a;
        }
        if (!pinfo_ped) why = i ? "Jason not found: change model from him" : "Lucia not found: change model from her";
        else if (!(sp = pmx_slot(prot)) || !(sb = pmx_slot(body))) why = "model not in the game's model map";
    }
    if (why) {
        log_printf("features: soft swap refused: %s (info %llx +0x60 %llx, model %llx)", why, (unsigned long long)info,
                   (unsigned long long)(info ? wd_p(info + 0x60) : 0), (unsigned long long)model_of(me));
        _snprintf_s(note, n, _TRUNCATE, "Soft swap: %s", why);
        if (sw.row_on[i] >= 0) menu_set(PG_SOFTSWAP, sw.row_on[i], 0);
        return;
    }
    uint32_t vp = wd_u32(sp), vb = wd_u32(sb);
    uintptr_t pinfo = pmx_info_of(vp, 0);
    if (!pinfo) pinfo = pinfo_ped;
    sw.r[i].prot = prot, sw.r[i].body = body, sw.r[i].info = info, sw.r[i].slot = sp;
    sw.r[i].slot_orig = vp, sw.r[i].body_idx = vb, sw.r[i].nv = 0, sw.r[i].next_req = 0;
    if (pinfo == info) {
        log_printf("features: soft swap voice: the protagonist's model info not found, voice not copied");
    } else {
        uint32_t pers = i ? 0x072b3ff4u : 0xd058819fu;
        int ptrs = 0;
        for (uint32_t off = 0; off < 0x3f9 && sw.r[i].nv < 8; off += 4) {
            if ((off & 0x3f4) == 0x60) continue;
            uint32_t pv = wd_u32(pinfo + off), bv = wd_u32(info + off);
            if (off == 0x17c || pv == pers) {
                int k = sw.r[i].nv++;
                sw.r[i].off[k] = (uint16_t)off, sw.r[i].own[k] = bv, sw.r[i].theirs[k] = pv;
                log_printf("features: soft swap voice: info +%x (4 B) %x -> %x", off, bv, pv);
            } else if (!(off & 4) && ptrs < 16) {
                uint64_t p8 = wd_p(pinfo + off), b8 = wd_p(info + off);
                uint64_t lo = g_image_base, hi = g_image_base + 0x10000000ull;
                if (p8 != b8 && p8 >= lo && p8 < hi && b8 >= lo && b8 < hi) {
                    ptrs++;
                    log_printf("features: soft swap voice: pointer field +%x image+%llx -> image+%llx (not copied)", off,
                               (unsigned long long)(b8 - lo), (unsigned long long)(p8 - lo));
                }
            }
        }
        if (!sw.r[i].nv) log_printf("features: soft swap voice: personality %x not in the protagonist's model info", pers);
    }
    sw.r[i].on = 1;
    log_printf("features: soft swap ON: %s %llx -> body %llx", pmx_who[i], (unsigned long long)prot, (unsigned long long)body);
    log_printf("features: soft swap ON: map slot %llx %x -> %x, info %llx +0x60 %llx -> %llx, protagonist info %llx",
               (unsigned long long)sp, vp, vb, (unsigned long long)info, (unsigned long long)body,
               (unsigned long long)prot, (unsigned long long)pinfo);
    char s[64];
    _snprintf_s(s, sizeof s, _TRUNCATE, sw.r[i].nv ? "ON for %s: now load a save" : "ON (voice not found): load a save",
                pmx_who[i]);
    pmx_status(s);
    _snprintf_s(note, n, _TRUNCATE, "Soft swap %s", s);
}

static void pmx_swap_off(int i, char *note, size_t n) {
    char s[64];
    if (!sw.r[i].on) {
        log_printf("features: soft swap off: %s was not on", pmx_who[i]);
        strcpy_s(s, sizeof s, "off (was not on)");
    } else {
        pmx_voice(i, 1);
        uintptr_t info = sw.r[i].info;
        uint32_t was = wd_u32(sw.r[i].slot);
        uint64_t p60 = wd_p(info + 0x60);
        log_printf("features: soft swap undo: map slot %llx %x -> %x, info %llx +0x60 %llx -> %llx",
                   (unsigned long long)sw.r[i].slot, was, sw.r[i].slot_orig, (unsigned long long)info,
                   (unsigned long long)p60, (unsigned long long)sw.r[i].body);
        pmx_put(sw.r[i].slot, &sw.r[i].slot_orig, 4);
        if (p60 == sw.r[i].prot && pmx_prot(info) < 0) pmx_put(info + 0x60, &sw.r[i].body, 8);
        sw.r[i].on = 0;
        log_printf("features: soft swap off: %s", pmx_who[i]);
        _snprintf_s(s, sizeof s, _TRUNCATE, "%s off (load your save)", pmx_who[i]);
    }
    pmx_status(s);
    if (note) _snprintf_s(note, n, _TRUNCATE, "Soft swap %s", s);
}

/* menu_main.c ~760-790: kept every tick while on. */
static void pmx_swap_tick(void) {
    int keep = sw.row_keep >= 0 && menu_get(PG_SOFTSWAP, sw.row_keep);
    for (int i = 0; i < 2; i++) {
        if (!sw.r[i].on) continue;
        uint32_t v = wd_u32(sw.r[i].slot);
        if (v != sw.r[i].body_idx && pmx_info_of(sw.r[i].body_idx, 1)) pmx_put(sw.r[i].slot, &sw.r[i].body_idx, 4);
        if (wd_p(sw.r[i].info + 0x60) != sw.r[i].prot) pmx_put(sw.r[i].info + 0x60, &sw.r[i].prot, 8);
        pmx_voice(i, keep);
        ULONGLONG now = GetTickCount64();
        if (now >= sw.r[i].next_req) { /* PS5: REQUEST_MODEL on the body every 150 frames */
            sw.r[i].next_req = now + 5000;
            model_request(sw.r[i].body);
        }
    }
}

/* ---- Lock outfit ---- */
static struct {
    int n, tries, restored;
    uint64_t items[256], model;
    uint32_t hash, gave_up;
    ULONGLONG next, menu_at, last_fix;
} lk;

static uint32_t pmx_look_hash(const uint64_t *w, int n) {
    uint32_t s[256], h = 0x811c9dc5u;
    for (int i = 0; i < n && i < 256; i++) {
        uint32_t v = (uint32_t)w[i];
        int j = i;
        while (j > 0 && s[j - 1] > v) s[j] = s[j - 1], j--;
        s[j] = v;
    }
    for (int i = 0; i < n && i < 256; i++) h = (h ^ s[i]) * 0x1000193u;
    return h;
}

static int pmx_attacking(void);
static void pmx_lock_tick(nat_ref me) {
    ULONGLONG now = GetTickCount64();
    if (r.md_lock < 0 || !menu_get(PG_MODEL, r.md_lock)) {
        lk.n = 0, lk.hash = 0, lk.tries = 0, lk.gave_up = 0;
        return;
    }
    if (ocx_busy() || mc.idx >= 0 || opr.wait_slot >= 0 || pmx_attacking()) {
        lk.menu_at = now; /* the menu is changing the look / model */
        return;
    }
    if (now < lk.next) return;
    lk.next = now + 2000;
    uint64_t w[256];
    int n = oc_read_worn(me, w, 256);
    if (n < 0) return;
    uint64_t m = model_of(me);
    if (m != lk.model) lk.model = m, lk.hash = 0, lk.n = 0;
    uint32_t h = pmx_look_hash(w, n);
    if (now - lk.last_fix > 15000) lk.tries = 0, lk.gave_up = 0;
    if (!lk.hash || h == lk.hash || now - lk.menu_at < 10000) {
        if (!n || h == lk.hash) return;
        memcpy(lk.items, w, sizeof(uint64_t) * (size_t)n);
        lk.n = n, lk.hash = h;
        log_printf("features: lock outfit: look stored (%d items, hash %08x)", n, h);
        return;
    }
    log_printf("features: lock outfit: the game changed the look (%08x -> %08x)", lk.hash, h);
    if (lk.tries > 2) {
        if (!lk.gave_up) {
            lk.gave_up = h;
            return;
        }
        if (lk.gave_up == h) return;
        lk.gave_up = 0, lk.tries = 0;
    }
    lk.tries++, lk.last_fix = now;
    if (lk.n) {
        opr_dress((nat_ref){0, 0}, lk.items, lk.n);
        lk.restored++;
        lk.hash = 0;
        log_printf("features: lock outfit: its own look back (%d items, try %d)", lk.n, lk.tries);
    }
}

/* ---- Animal attack ---- */
static const struct {
    uint32_t dict, pf, tf, pb, tb; /* dict, player / target clip from the front, from behind */
    float reach, bite;
} pa_kinds[6] = {
    {0x170b2e73u, 0x724ac7e4u, 0, 0x724ac7e4u, 0, 0.9f, 0.35f},                     /* small dog */
    {0x84fc10a2u, 0xd043287du, 0x58fbeb8eu, 0x3194ced3u, 0x9b5153e5u, 1.0f, 0.6f},   /* dog */
    {0xbe1501c1u, 0x22ff2e69u, 0xa6b194e2u, 0x978f7c12u, 0x17325eeau, 1.0f, 0.6f},   /* big cat */
    {0x0185c121u, 0x22ff2e69u, 0xa6b194e2u, 0x978f7c12u, 0x17325eeau, 1.0f, 0.6f},   /* bear */
    {0x504e4ad5u, 0x22ff2e69u, 0xa6b194e2u, 0x978f7c12u, 0x17325eeau, 1.0f, 0.6f},   /* alligator */
    {0x64559388u, 0x244ec3f6u, 0, 0x244ec3f6u, 0, 1.0f, 0.4f},                        /* snake */
};
static const char *const pa_kind_names[6] = {"small dog", "dog", "big cat", "bear", "alligator", "snake"};
static struct {
    int state, kind, behind, charge, test_press, bites, ends, hp0, hp1;
    float reach;
    nat_ref tgt;
    uint32_t dict, pclip, tclip;
    ULONGLONG t0, t_state, t_step, last;
    float rt_prev;
} pa;

static int pmx_attacking(void) { return pa.state != 0; }

/* PS5 0x160cd0: the first keyword (case-insensitive) in the model's name; dog when none, -1 unknown model. */
static int pa_kind_of(uint64_t model) {
    static const struct { const char *kw; int kind; } kw[12] = {
        {"chihuahua", 0}, {"maltese", 0}, {"yorkshire", 0}, {"bulldogfrench", 0}, {"tiger", 2}, {"panther", 2},
        {"bobcat", 2},    {"cougar", 2},  {"bear", 3},      {"alligator", 4},    {"crocodile", 4}, {"snake", 5}};
    const char *name = NULL;
    for (int i = 0; i < MODEL_COUNT && !name; i++)
        if (models[i].hash == model) name = models[i].name;
    if (!name) return -1;
    int kind = 1;
    for (int k = 11; k >= 0; k--)
        for (const char *p = name; *p; p++) {
            int j = 0;
            while (kw[k].kw[j] && (p[j] | 0x20) == kw[k].kw[j]) j++;
            if (!kw[k].kw[j]) {
                kind = kw[k].kind;
                break;
            }
        }
    return kind;
}

static void pa_play(nat_ref t, uint32_t dict, uint32_t clip, uint64_t flags) {
    __declspec(align(16)) uint8_t blk[0xa0] = {0};
    float one = 1.0f, q = 0.25f;
    int32_t dur = -1;
    memcpy(blk + 0x08, &dict, 4);
    memcpy(blk + 0x0c, &clip, 4);
    memcpy(blk + 0x14, &one, 4);
    memcpy(blk + 0x18, &one, 4);
    memcpy(blk + 0x20, &q, 4);
    memcpy(blk + 0x24, &q, 4);
    memcpy(blk + 0x28, &dur, 4);
    memcpy(blk + 0x38, &flags, 8);
    memcpy(blk + 0x50, &q, 4);
    nat_call(N_PLAY_ENTITY_SCRIPTED_ANIM, (uint64_t[3]){t.a, t.b, (uint64_t)(uintptr_t)blk}, 3, NULL);
}

static void pa_heading(nat_ref e, float deg) {
    uint64_t a[3] = {e.a, e.b, 0};
    memcpy(&a[2], &deg, 4);
    nat_call(N_SET_ENTITY_HEADING, a, 3, NULL);
}

static float pa_face(float dx, float dy) { return atan2f(-dx, dy) * 57.29578f; }

static void pa_end(nat_ref me, const char *why) {
    ped_only(N_CLEAR_PED_TASKS, me);
    if (exists(pa.tgt)) ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, pa.tgt, 0);
    nat_call(N_REMOVE_ANIM_DICT, (uint64_t[1]){pa.dict}, 1, NULL);
    log_printf("features: animal attack end (%s) after %llu ms", why, (unsigned long long)(GetTickCount64() - pa.t0));
    pa.state = 0, pa.ends++;
}

static void pa_start(nat_ref me) {
    uint64_t m = model_of(me);
    int kind = pa_kind_of(m);
    if (kind < 0) {
        log_printf("features: animal attack: model %llx not in the model list (no name)", (unsigned long long)m);
        menu_note("Animal attack: model name not known");
        return;
    }
    nat_ref list[64], other = ro_other(), best = {0, 0};
    int cnt = nearby(me, 0, list, 64);
    vec3 p = coords_of(me);
    float hd = entity_heading(me) * 0.0174533f, fx = -sinf(hd), fy = cosf(hd), bd = 64.0f;
    for (int i = 0; i < cnt; i++) {
        nat_ref q = list[i];
        if (same(q, me) || same(q, mc.home) || same(q, other) || !is_human(q) ||
            nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){q.a, q.b}, 2, NULL) == 0)
            continue;
        vec3 t = coords_of(q);
        float dx = t.x - p.x, dy = t.y - p.y, dot = dx * fx + dy * fy, d2 = dx * dx + dy * dy;
        if (dot <= 0.0f || dot * dot <= d2 * 0.25f) d2 *= 4.0f;
        if (d2 < bd) bd = d2, best = q;
    }
    if (!best.a) {
        log_printf("features: animal attack: nobody in front");
        menu_note("Animal attack: nobody in front");
        return;
    }
    vec3 t = coords_of(best);
    float th = entity_heading(best) * 0.0174533f;
    pa.behind = (t.x - p.x) * -sinf(th) + (t.y - p.y) * cosf(th) > 0.0f;
    pa.kind = kind, pa.tgt = best;
    pa.dict = pa_kinds[kind].dict;
    pa.pclip = pa.behind ? pa_kinds[kind].pb : pa_kinds[kind].pf;
    pa.tclip = pa.behind ? pa_kinds[kind].tb : pa_kinds[kind].tf;
    pa.reach = pa_kinds[kind].reach;
    pa.hp0 = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){best.a, best.b}, 2, NULL), pa.hp1 = -1;
    nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){pa.dict}, 1, NULL);
    pa.t0 = pa.t_state = pa.t_step = pa.last = GetTickCount64();
    pa.state = 1, pa.charge = 1;
    nat_call(N_TASK_ANIMAL_CHARGE, (uint64_t[6]){me.a, me.b, best.a, best.b, 0, 0}, 6, NULL);
    log_printf("features: animal attack %llx at %d dm: %s, dict %x, %s; charge given, target health %d",
               (unsigned long long)best.a, (int)(sqrtf(bd) * 10.0f), pa_kind_names[kind], pa.dict,
               pa.behind ? "from behind" : "from the front", pa.hp0);
}

static void pa_tick(nat_ref me) {
    ULONGLONG now = GetTickCount64();
    game_pad g;
    input_game_pad(&g);
    int pressed = g.rt >= 0.5f && pa.rt_prev < 0.5f;
    pa.rt_prev = g.rt;
    if (pa.test_press) pressed = 1, pa.test_press = 0;
    if (pa.state == 0) {
        if (!pressed || r.md_anim < 0 || !menu_get(PG_MODEL, r.md_anim) || menu_is_open() || is_human(me) ||
            ocx_busy() || mc.idx >= 0)
            return;
        pa_start(me);
        return;
    }
    if (!exists(pa.tgt) || (pa.state == 1 && nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){pa.tgt.a, pa.tgt.b}, 2, NULL) == 0)) {
        pa_end(me, "target gone");
        return;
    }
    vec3 p = coords_of(me), t = coords_of(pa.tgt);
    float dx = t.x - p.x, dy = t.y - p.y, dist = sqrtf(dx * dx + dy * dy) + 0.001f;
    float dt = (float)(now - pa.last);
    pa.last = now;
    if (pa.state == 1) {
        if (now - pa.t0 > 15000) {
            pa_end(me, "timed out");
            return;
        }
        if (pa.charge) {
            if (now - pa.t_step >= 500) pa.t_step = now, pa.reach += 0.6f; /* every 15 frames */
            if (pa.reach + 0.6f < dist && now - pa.t_state < 4000) return;
            ped_only(N_CLEAR_PED_TASKS, me);
            pa.charge = 0;
            log_printf("features: animal charge %s at %d dm after %llu ms", pa.reach + 0.6f >= dist ? "reached it" : "ended, slide the rest",
                       (int)(dist * 10.0f), (unsigned long long)(now - pa.t_state));
            return;
        }
        float lim = pa_kinds[pa.kind].reach + (pa.tclip ? 1.5f : 0.2f), face = pa_face(dx, dy);
        pa_heading(me, face);
        if (dist > lim) { /* slide the rest, 0.3 m a frame */
            float step = dist - lim, cap = 0.3f * (dt > 0 ? dt : 33.0f) / 33.0f;
            if (step > cap) step = cap;
            put_at(me, (vec3){p.x + dx / dist * step, p.y + dy / dist * step, p.z});
            return;
        }
        if (!(nat_call(N_HAS_ANIM_DICT_LOADED, (uint64_t[1]){pa.dict}, 1, NULL) & 1)) {
            nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){pa.dict}, 1, NULL);
            if (now - pa.t0 > 8000) pa_end(me, "dict not loaded");
            return;
        }
        if (pa.tclip) {
            float rch = pa_kinds[pa.kind].reach;
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, pa.tgt, 1);
            put_at(pa.tgt, (vec3){p.x + dx / dist * rch, p.y + dy / dist * rch, t.z});
            pa_heading(pa.tgt, pa.behind ? face : face + 180.0f);
            pa_play(pa.tgt, pa.dict, pa.tclip, 2);
        }
        pa_play(me, pa.dict, pa.pclip, 0);
        pa.state = 2, pa.t_state = now;
        log_printf("features: animal clips %x/%x on player, %x on target (%s, %s) at %d dm", pa.dict, pa.pclip, pa.tclip,
                   pa_kind_names[pa.kind], pa.behind ? "behind" : "front", (int)(dist * 10.0f));
        return;
    }
    ULONGLONG el = now - pa.t_state;
    int playing = (int)(nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){me.a, me.b, pa.dict, pa.pclip, 1}, 5, NULL) & 1);
    uint64_t tr[4] = {0};
    nat_call(N_GET_ENTITY_ANIM_CURRENT_TIME, (uint64_t[4]){me.a, me.b, pa.dict, pa.pclip}, 4, tr);
    float phase;
    memcpy(&phase, tr, 4);
    if (pa.state == 2 && el > 170 && !(el < 1033 && phase < pa_kinds[pa.kind].bite && playing)) {
        int hp = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){pa.tgt.a, pa.tgt.b}, 2, NULL);
        int nh = pa.kind == 0 || pa.kind == 5 ? hp - hp / 3 : 0;
        if (!pa.tclip) ped_only(N_CLEAR_PED_TASKS, pa.tgt);
        nat_call(N_SET_ENTITY_HEALTH, (uint64_t[7]){pa.tgt.a, pa.tgt.b, (uint64_t)(uint32_t)nh, me.a, me.b, 0, 0}, 7, NULL);
        pa.hp1 = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){pa.tgt.a, pa.tgt.b}, 2, NULL);
        pa.state = 3, pa.bites++;
        log_printf("features: animal bite at %llu ms phase %d%%: health %d -> %d (now %d)", (unsigned long long)el,
                   (int)(phase * 100.0f), hp, nh, pa.hp1);
        return;
    }
    if ((pa.state == 3 && el > 170 && !playing) || el > 8000) pa_end(me, pa.state == 3 ? "clip done" : "clip timed out");
}

static void pmx_tick(nat_ref me) {
    pmx_swap_tick();
    pmx_lock_tick(me);
    pa_tick(me);
}

/* Rows of 0xd5 (and Lock outfit / Animal attack switching off). */
static int pmx_event(nat_ref me, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_MODEL && e->row == r.md_anim && !e->value && pa.state) pa_end(me, "switched off");
    if (e->page != PG_SOFTSWAP) return 0;
    for (int i = 0; i < 2; i++)
        if (e->row == sw.row_on[i] && sw.row_on[i] >= 0) {
            if (e->value) pmx_swap_on(me, i, note, n);
            else pmx_swap_off(i, note, n);
            return 1;
        }
    if (e->row == sw.row_keep && sw.row_keep >= 0) {
        _snprintf_s(note, n, _TRUNCATE, e->value ? "Keeps the model's walk & voice" : "Takes the protagonist's voice");
        return 1;
    }
    return 0;
}

static void pmx_init(void) {
    find(PG_MODEL, "Animal attack (R2)");
    find(PG_MODEL, "Lock outfit");
    find(PG_SOFTSWAP, "1.");
    find(PG_SOFTSWAP, "2.");
    find(PG_SOFTSWAP, "3.");
    find(PG_SOFTSWAP, "Both");
    sw.row_on[0] = find(PG_SOFTSWAP, "Lucia plays as this model");
    sw.row_on[1] = find(PG_SOFTSWAP, "Jason plays as this model");
    sw.row_keep = find(PG_SOFTSWAP, "Keep the model's walk & voice");
    sw.row_status = find(PG_SOFTSWAP, "Status");
    menu_no_save(PG_SOFTSWAP, -1); /* a swap never comes back on by itself at start */
    pmx_status("off");
}

/* Self-tests: the first valid model of a Model Changer category (animal kind
 * `kind`, -1 any), and a backup of leonida_outfits.txt (the user's presets)
 * taken before a test writes it and put back after. */
static int pmx_test_model(const char *cat, int kind) {
    for (int c = 0; c < MODEL_CATS; c++) {
        if (strcmp(model_cats[c].name, cat)) continue;
        for (int i = model_cats[c].first; i < model_cats[c].first + model_cats[c].count; i++)
            if ((kind < 0 || pa_kind_of(models[i].hash) == kind) &&
                (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1))
                return i;
    }
    return -1;
}

static int opr_bak_had;
static void opr_test_file(int restore) {
    wchar_t p[MAX_PATH], b[MAX_PATH];
    opr_path(p);
    _snwprintf_s(b, MAX_PATH, _TRUNCATE, L"%s.testbak", p);
    if (!restore) {
        opr_bak_had = CopyFileW(p, b, FALSE) != 0;
    } else if (opr_bak_had) {
        CopyFileW(b, p, FALSE);
        DeleteFileW(b);
    } else {
        DeleteFileW(p);
    }
    log_printf("features: outfit presets test: file %s", restore ? "put back" : opr_bak_had ? "backed up" : "absent");
}

/* Outfit Changer opened from the entity page (arg 1): dress that ped. */
static nat_ref oc_ent_last;
static nat_ref oc_target(nat_ref ped) {
    int pg = menu_current_page();
    nat_ref t = ped;
    if (menu_page_arg(PG_OC) == 1 && pg >= PG_OC && pg <= PG_OC_WORN) {
        int i = ent_sel_index();
        t = i >= 0 && spawned[i].animal ? spawned[i].ent : (nat_ref){0, 0};
    }
    if (!same(t, oc_ent_last)) { /* another ped: read its outfit again */
        oc_ent_last = t;
        InterlockedExchange(&oc.items_for, -1);
        InterlockedExchange(&oc.worn_ready, 0);
    }
    return t;
}
