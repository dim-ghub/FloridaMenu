/* Part of features.c, compiled only through it: Animations: anims.bin, browser pages, playing, Sync with partner. */
/* ---- Animations (PS5 Animations Menu 0x3f, browser pages 0x46 / 0x47,
 * menu_main.c ~12460-13340, sync_00148d00, FUN_00149226 / FUN_001493b4).
 *
 * anims.bin (the PS5 loader's file, next to the DLL): "LAN1", u32 version,
 * u32 node count @8, u32 node offset @0xc (0x40), u32 clip count @0x10,
 * u32 clip table offset @0x14, u32 name pool offset @0x18. Nodes are 32
 * bytes: u32 first child, u32 child count, char name[24] ('~' when cut);
 * the first 14 are the menu's categories. A node with no children is an
 * anim dictionary and its first field is the dictionary's id, the joaat of
 * its path joined with '@' ("face@face_creatures@gestures@alligator").
 * The clip table is 8-byte {u32 clip hash, u32 name offset} sorted by hash.
 *
 * A dictionary's clips aren't in the file: as the PS5, they're read from
 * the loaded dictionary in game memory. The anim store's hash map (Xbox
 * 0xab3ce78 entries {hash, slot, next}, 0xab3ce88 buckets, 0xab3ce90 bucket
 * count; the HAS_ANIM_DICT_LOADED handler 0x446ccc0 walks it) gives the
 * slot; the pool (0xab3ce30: u64 base, u32 stride 0x10 @+8, u32 count @+0xc)
 * gives the dictionary,
 * whose +0x48 / +0x50 are its clip buckets: lists of {u32 clip hash, u32
 * dict hash, clip * @+8, next @+0x10}. Dictionary ids go through the game's
 * remap first (0x311360). Many Xbox clips aren't in anims.bin's names, so a
 * clip's name is read from the clip itself: a pointer at clip +0x28 leads to
 * "pack:/<name>.clip"; anims.bin, then hex, are the fallbacks.
 *
 * Playing: PLAY_ENTITY_SCRIPTED_ANIM(ped, &params) with the PS5's 0x98-byte
 * block (dict @8, clip @0xc, rates @0x14/0x18, blend in @0x20, blend out
 * @0x24/@0x50, duration -1 @0x28 (u32: @0x2c is another field), loop flag
 * @0x38), or PLAY_FACIAL_ANIM for
 * the Facial category and "Type facial animation". */
#define PG_ANIM_TREE 0x46
#define PG_ANIM_CLIPS 0x47
#define ANIM_CATS 14
#define ANIM_MAX_CLIPS 1024

static struct {
    uint8_t *d;
    uint32_t len, nnode, nclip, clip_off, name_off;
    int tried;
} ab;

/* Checks the header and takes the file; 0 if it isn't anims.bin. */
static int anims_take(uint8_t *d, uint32_t size) {
    uint32_t h[8];
    if (!d || size < 0x40 || memcmp(d, "LAN1", 4)) return 0;
    memcpy(h, d, sizeof h);
    if (h[3] != 0x40 || 0x40 + (uint64_t)h[2] * 32 > size || h[5] + (uint64_t)h[4] * 8 > size || h[6] >= size) return 0;
    ab.d = d, ab.len = size, ab.nnode = h[2], ab.nclip = h[4], ab.clip_off = h[5], ab.name_off = h[6];
    return 1;
}

/* anims.bin is built into the DLL (leonida.rc); an anims.bin next to the
 * DLL is only read if that resource is missing. */
static int anims_load(void) {
    if (ab.d) return 1;
    if (ab.tried) return 0;
    ab.tried = 1;
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(void *)anims_load, &self);
    HRSRC rs = self ? FindResourceW(self, L"ANIMS", MAKEINTRESOURCEW(10) /* RT_RCDATA */) : NULL;
    HGLOBAL rg = rs ? LoadResource(self, rs) : NULL;
    if (rg && anims_take((uint8_t *)LockResource(rg), SizeofResource(self, rs))) {
        log_printf("features: anims: %u nodes, %u clip names (built in)", ab.nnode, ab.nclip);
        return 1;
    }
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sanims.bin", log_dir());
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        log_printf("features: anims: not built in and no anims.bin next to the DLL");
        return 0;
    }
    DWORD size = GetFileSize(f, NULL), got = 0;
    uint8_t *d = size > 0x40 && size < 64u << 20 ? (uint8_t *)HeapAlloc(GetProcessHeap(), 0, size) : NULL;
    if (!(d && ReadFile(f, d, size, &got, NULL) && got == size && anims_take(d, size)) && d) HeapFree(GetProcessHeap(), 0, d);
    CloseHandle(f);
    if (ab.d) log_printf("features: anims: %u nodes, %u clip names (anims.bin)", ab.nnode, ab.nclip);
    else log_printf("features: anims: anims.bin not readable");
    return ab.d != NULL;
}

static void anim_node(int i, uint32_t *first, uint32_t *count, char name[25]) {
    const uint8_t *r_ = ab.d + 0x40 + (size_t)i * 32;
    memcpy(first, r_, 4);
    memcpy(count, r_ + 4, 4);
    memcpy(name, r_ + 8, 24);
    name[24] = 0;
}

static const char *anim_clip_name(uint32_t h) {
    if (!ab.d) return NULL;
    uint32_t lo = 0, hi = ab.nclip;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2, mh;
        memcpy(&mh, ab.d + ab.clip_off + (size_t)mid * 8, 4);
        if (mh == h) {
            uint32_t off;
            memcpy(&off, ab.d + ab.clip_off + (size_t)mid * 8 + 4, 4);
            return ab.name_off + off < ab.len ? (const char *)ab.d + ab.name_off + off : NULL;
        }
        if (mh < h) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}

/* The anim store (see above). */
#define ANIM_MAP_RVA 0xab3ce78u
#define ANIM_POOL_RVA 0xab3ce30u /* {u64 base, u32 stride 0x10, u32 count} (log dump) */
#define ANIM_REMAP_RVA 0x311360u

static int anim_ptr_ok(uint64_t p) { return p && !(p & 7) && p >= 0x10000 && p < 0x7fffffff0000ull; }

static uint32_t anim_remap(uint32_t h) {
    static int ok = -1;
    if (ok < 0) {
        static const uint8_t look[] = {0x56, 0x53, 0x85, 0xd2, 0x74, 0x67};
        uint8_t c[sizeof look];
        ok = g_image_base && mem_read(g_image_base + ANIM_REMAP_RVA, c, sizeof c) && !memcmp(c, look, sizeof look);
        if (!ok) log_printf("features: anims: remap function not found");
    }
    if (!ok) return h;
    typedef void (*remap_fn)(uint32_t *, uint32_t);
    __declspec(align(16)) uint32_t out[4] = {h};
    ((remap_fn)(g_image_base + ANIM_REMAP_RVA))(out, h);
    return out[0] ? out[0] : h;
}

/* The loaded dictionary's clip hashes; -1 when it can't be read. */
/* A clip's name from its object: some pointer in the first 0x80 bytes leads
 * to "pack:/<name>.clip" (seen next to a dictionary's nodes); "" if not. */
static void anim_game_clip_name(uint64_t clip, char *out, size_t n, int dump) {
    out[0] = 0;
    if (!anim_ptr_ok(clip)) return;
    uint64_t q[16] = {0};
    if (!mem_read(clip, q, sizeof q)) return;
    static int str_at = -1; /* which field held it last time */
    for (int pass = 0; pass < 2 && !out[0]; pass++)
        for (int i = pass ? 0 : (str_at < 0 ? 16 : str_at); i < (pass ? 16 : (str_at < 0 ? 16 : str_at + 1)); i++) {
            char b[96] = {0};
            if (!anim_ptr_ok(q[i] & ~7ull) && !(q[i] > 0x10000 && q[i] < 0x7fffffff0000ull)) continue;
            if (!mem_read(q[i], b, sizeof b - 1)) continue;
            const char *t = !strncmp(b, "pack:/", 6) ? b + 6 : NULL;
            if (!t) continue;
            size_t len = 0;
            while (t[len] && t[len] != '.' && len < n - 1) len++;
            memcpy(out, t, len);
            out[len] = 0;
            if (str_at != i) log_printf("features: anims: clip names at clip +0x%x", i * 8), str_at = i;
            break;
        }
    if (dump && !out[0]) {
        log_printf("features: anims: clip %llx has no name pointer:", (unsigned long long)clip);
        for (int i = 0; i < 16; i += 4)
            log_printf("features: anims: clip +%02x %016llx %016llx %016llx %016llx", i * 8, q[i], q[i + 1], q[i + 2], q[i + 3]);
    }
}

static int anim_dict_clips(uint32_t dict, uint32_t *out, char (*names)[40], int max) {
    if (!g_image_base) return -1;
    uint32_t h = anim_remap(dict);
    uint64_t entries = 0, buckets = 0;
    uint32_t nb = 0;
    if (!mem_read(g_image_base + ANIM_MAP_RVA, &entries, 8) || !mem_read(g_image_base + ANIM_MAP_RVA + 0x10, &buckets, 8) ||
        !mem_read(g_image_base + ANIM_MAP_RVA + 0x18, &nb, 4) || !anim_ptr_ok(entries) || !anim_ptr_ok(buckets) || !nb)
        return -1;
    int32_t idx = -1;
    mem_read(buckets + (uint64_t)(h % nb) * 4, &idx, 4);
    uint32_t slot = 0x3fffff;
    for (int guard = 0; idx != -1 && guard < 4096; guard++) {
        uint32_t e[3];
        if (!mem_read(entries + (uint64_t)(uint32_t)idx * 12, e, 12)) return -1;
        if (e[0] == h) {
            slot = e[1] & 0x3fffff;
            break;
        }
        idx = (int32_t)e[2];
    }
    if (slot == 0x3fffff) {
        log_printf("features: anims: dict %08x (%08x) not in the store map", dict, h);
        return -1;
    }
    struct { uint64_t base; uint32_t stride, count; } pool;
    if (!mem_read(g_image_base + ANIM_POOL_RVA, &pool, sizeof pool) || !anim_ptr_ok(pool.base) || !pool.stride ||
        slot >= pool.count) {
        log_printf("features: anims: pool not as expected (base %llx stride %u count %u slot %u)",
                   (unsigned long long)pool.base, pool.stride, pool.count, slot);
        return -1;
    }
    uint64_t obj = 0;
    mem_read(pool.base + (uint64_t)pool.stride * slot, &obj, 8);
    if (!anim_ptr_ok(obj)) {
        log_printf("features: anims: dict %08x slot %u: no object (%llx)", dict, slot, (unsigned long long)obj);
        return -1;
    }
    /* The clip buckets, as the PS5's FUN_001493b4: {node *buckets, u32
     * count} at +0x48; a node is {u32 clip hash, u32 dict hash, clip *,
     * node *next}. */
    uint64_t arr = 0;
    uint32_t n = 0;
    if (!mem_read(obj + 0x48, &arr, 8) || !mem_read(obj + 0x50, &n, 4) || !anim_ptr_ok(arr) || n > 0x10000) {
        log_printf("features: anims: dict %08x slot %u object %llx: clips %llx/%u not readable", dict, slot,
                   (unsigned long long)obj, (unsigned long long)arr, n);
        return -1;
    }
    int k = 0;
    for (uint32_t i = 0; i < n && k < max; i++) {
        uint64_t node = 0;
        if (!mem_read(arr + (uint64_t)i * 8, &node, 8)) break;
        for (int guard = 0; anim_ptr_ok(node) && guard < 4096 && k < max; guard++) {
            uint64_t nd[3] = {0};
            if (!mem_read(node, nd, sizeof nd)) break;
            if (names) anim_game_clip_name(nd[1], names[k], 40, k == 0);
            out[k++] = (uint32_t)nd[0];
            node = nd[2];
        }
    }
    return k;
}

/* Page 0x47's clips: filled by anim_browse_tick once the dictionary loaded. */
static struct {
    volatile LONG ready; /* 1 clips listed, < 0 error */
    int node, state;     /* state 0 idle, 1 asked */
    uint32_t dict;
    ULONGLONG since;
    int n;
    uint32_t clip[ANIM_MAX_CLIPS];
    char (*label)[40];
    char err[48];
} ac = {.node = -1};

static int anim_top_cat(int node) {
    /* which of the 14 categories a node is under: walk down from each */
    for (int c = 0; c < ANIM_CATS; c++) {
        int lo = c, hi = c; /* the subtree's node range at each depth is contiguous */
        for (int depth = 0; depth < 32; depth++) {
            if (node >= lo && node <= hi) return c;
            uint32_t f1, n1;
            char nm[25];
            int nlo = -1, nhi = -1;
            for (int i = lo; i <= hi; i++) {
                anim_node(i, &f1, &n1, nm);
                if (!n1) continue;
                if (nlo < 0) nlo = (int)f1;
                nhi = (int)(f1 + n1 - 1);
            }
            if (nlo < 0) break;
            lo = nlo, hi = nhi;
        }
    }
    return -1;
}

#include "data/anim_quick.h"
#define ANIM_QUICK_N ((int)(sizeof anim_quick / sizeof *anim_quick))
#define ANIM_QUICK_ARG 0x100000 /* page 0x46's arg for Quick list k (the PS5's) */
#define ANIM_QUICK_VAL 0x200000 /* an event value: ANIM_QUICK_VAL + place in quick_order */
static const char *const quick_titles[5] = {"Dances", "Strip club", "Sexy", "Gestures", "Fun"};
static int quick_order[ANIM_QUICK_N], quick_start[6];
static const char *quick_labels[ANIM_QUICK_N];

/* anim_quick[] grouped by list, keeping the PS5's order within each. */
static void anim_quick_init(void) {
    int k = 0;
    for (int l = 0; l < 5; l++) {
        quick_start[l] = k;
        for (int i = 0; i < ANIM_QUICK_N; i++)
            if (anim_quick[i].list == l) quick_labels[k] = anim_quick[i].label, quick_order[k++] = i;
    }
    quick_start[5] = k;
}

static char (*tree_labels)[28];
static const char **tree_ptrs;
static char tree_title[28];

static int fill_anim_tree(int arg, const char **title, const char *const **labels, int *base) {
    static const char *none[1] = {"Not ported yet"};
    if (arg >= ANIM_QUICK_ARG && arg < ANIM_QUICK_ARG + 5) {
        int l = arg - ANIM_QUICK_ARG;
        *title = quick_titles[l];
        *labels = quick_labels + quick_start[l];
        *base = ANIM_QUICK_VAL + quick_start[l];
        return quick_start[l + 1] - quick_start[l];
    }
    if (!anims_load() || arg < 0 || (uint32_t)arg >= ab.nnode) {
        *labels = none, *base = -1000000;
        return 1;
    }
    uint32_t first, count;
    anim_node(arg, &first, &count, tree_title);
    if (!count || first + count > ab.nnode) return 0;
    HeapFree(GetProcessHeap(), 0, tree_labels);
    HeapFree(GetProcessHeap(), 0, tree_ptrs);
    tree_labels = HeapAlloc(GetProcessHeap(), 0, count * sizeof *tree_labels);
    tree_ptrs = HeapAlloc(GetProcessHeap(), 0, count * sizeof *tree_ptrs);
    if (!tree_labels || !tree_ptrs) return 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t f, n;
        char nm[25];
        anim_node((int)(first + i), &f, &n, nm);
        strcpy_s(tree_labels[i], sizeof tree_labels[i], nm);
        tree_ptrs[i] = tree_labels[i];
    }
    *title = tree_title;
    *labels = tree_ptrs;
    *base = (int)first;
    return (int)count;
}

static int fill_anim_tree_sub(int arg, int row, int *sub_arg) {
    if (!ab.d || arg < 0 || (uint32_t)arg >= ab.nnode) return -1;
    uint32_t first, count, f, n;
    char nm[25];
    anim_node(arg, &first, &count, nm);
    if ((uint32_t)row >= count) return -1;
    anim_node((int)(first + row), &f, &n, nm);
    *sub_arg = (int)(first + row);
    return n ? PG_ANIM_TREE : PG_ANIM_CLIPS;
}

static const char *clip_ptrs[ANIM_MAX_CLIPS];
static char clip_title[28];
static int fill_anim_clips(int arg, const char **title, const char *const **labels, int *base) {
    static const char *msg[1];
    if (ab.d && arg >= 0 && (uint32_t)arg < ab.nnode) {
        uint32_t f, n;
        anim_node(arg, &f, &n, clip_title);
        *title = clip_title;
    }
    if (ac.node == arg && ac.ready > 0 && ac.n > 0) {
        for (int i = 0; i < ac.n; i++) clip_ptrs[i] = ac.label[i];
        *labels = clip_ptrs, *base = 0;
        return ac.n;
    }
    msg[0] = ac.node == arg && ac.ready < 0 ? ac.err : "Loading...";
    *labels = msg, *base = -1000000;
    return 1;
}

/* Loads page 0x47's dictionary when it's opened and lists its clips. */
static void anim_browse_tick(void) {
    if (menu_current_page() != PG_ANIM_CLIPS) return;
    int node = menu_page_arg(PG_ANIM_CLIPS);
    if (!ab.d || node < 0 || (uint32_t)node >= ab.nnode) return;
    if (node != ac.node) {
        uint32_t f, n;
        char nm[25];
        anim_node(node, &f, &n, nm);
        ac.node = node, ac.dict = f, ac.ready = 0, ac.n = 0, ac.state = 0;
    }
    if (ac.ready) return;
    if (ac.state == 0) {
        if (!(nat_call(N_DOES_ANIM_DICT_EXIST, (uint64_t[1]){ac.dict}, 1, NULL) & 1)) {
            strcpy_s(ac.err, sizeof ac.err, "Not in this game");
            InterlockedExchange(&ac.ready, -1);
            log_printf("features: anims: dict %08x not in this game", ac.dict);
            menu_refill(PG_ANIM_CLIPS);
            return;
        }
        nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){ac.dict}, 1, NULL);
        ac.state = 1, ac.since = GetTickCount64();
        return;
    }
    if (!(nat_call(N_HAS_ANIM_DICT_LOADED, (uint64_t[1]){ac.dict}, 1, NULL) & 1)) {
        if (GetTickCount64() - ac.since > 10000) {
            strcpy_s(ac.err, sizeof ac.err, "Didn't load");
            InterlockedExchange(&ac.ready, -2);
            menu_refill(PG_ANIM_CLIPS);
        } else {
            nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){ac.dict}, 1, NULL);
        }
        return;
    }
    if (!ac.label) ac.label = HeapAlloc(GetProcessHeap(), 0, ANIM_MAX_CLIPS * sizeof *ac.label);
    int n = ac.label ? anim_dict_clips(ac.dict, ac.clip, ac.label, ANIM_MAX_CLIPS) : -1;
    if (n <= 0) {
        strcpy_s(ac.err, sizeof ac.err, n < 0 ? "Couldn't read its clips" : "No clips");
        InterlockedExchange(&ac.ready, -3);
        menu_refill(PG_ANIM_CLIPS);
        return;
    }
    int named = 0;
    for (int i = 0; i < n; i++) {
        const char *nm = ac.label[i][0] ? NULL : anim_clip_name(ac.clip[i]);
        if (nm) strncpy_s(ac.label[i], sizeof ac.label[i], nm, _TRUNCATE);
        named += ac.label[i][0] != 0;
        if (!ac.label[i][0]) _snprintf_s(ac.label[i], sizeof ac.label[i], _TRUNCATE, "0x%08x", ac.clip[i]);
    }
    ac.n = n;
    InterlockedExchange(&ac.ready, 1);
    log_printf("features: anims: dict %08x: %d clips, %d named, loaded after %llu ms", ac.dict, n, named,
               (unsigned long long)(GetTickCount64() - ac.since));
    menu_refill(PG_ANIM_CLIPS);
}

/* Who "Play on" means (opts_20), or the bodyguards when the page was
 * opened from the Bodyguard menu. */
static int anim_targets_who(nat_ref ped, nat_ref *out, int max, int who);
static int anim_targets(nat_ref ped, nat_ref *out, int max) {
    int who = r.an_play >= 0 ? menu_get(PG_ANIM, r.an_play) : 0;
    if (menu_parent_of(PG_ANIM) == PG_BODYGUARD) who = 3;
    if (menu_parent_of(PG_ANIM) == PG_ENT_ONE) who = 5; /* Edit entity > Animations (play on it) */
    return anim_targets_who(ped, out, max, who);
}
static int ent_anim_targets(nat_ref *out, int max, int who);
static int anim_targets_who(nat_ref ped, nat_ref *out, int max, int who) {
    int n = 0;
    if (who == 5 || who == 6) return ent_anim_targets(out, max, who); /* Spooner ped (selected) / all */
    if (who == 0) {
        out[n++] = ped;
        return n;
    }
    if (who == 3) {
        for (int i = 0; i < bg.n && n < max; i++)
            if (exists(bg.ped[i])) out[n++] = bg.ped[i];
        return n;
    }
    nat_ref list[64];
    int cnt = nearby(ped, 0, list, 64);
    vec3 me = coords_of(ped);
    float rad = (float)(r.an_rad >= 0 ? menu_get(PG_ANIM, r.an_rad) : 15), best = 30.0f * 30.0f;
    uint64_t mdl = model_of(ped);
    for (int i = 0; i < cnt && n < max; i++) {
        nat_ref q = list[i];
        if (same(q, ped) || !is_human(q) || (nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){q.a, q.b}, 2, NULL) & 1)) continue;
        vec3 p = coords_of(q);
        float d2 = (p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y) + (p.z - me.z) * (p.z - me.z);
        if (who == 1) {
            if (d2 < best) best = d2, out[0] = q, n = 0;
            continue;
        }
        if (who == 2 && d2 <= rad * rad && !my_vehicle(q).a) out[n++] = q;
        if (who == 4 && model_of(q) == mdl) out[n++] = q;
    }
    if (who == 1 && best < 30.0f * 30.0f) n = 1;
    return n;
}

/* A queued play: waits for the dictionary, then plays on the targets. */
static struct {
    int on, facial;
    uint32_t dict, clip;
    ULONGLONG since;
    /* after playing: targets the game didn't start it on are asked again
     * (it sometimes refuses a request; the PS5 forced its own through) */
    int check, tries, nt;
    ULONGLONG next;
    nat_ref t[32];
} ap;

static int anim_sync_pick(uint32_t *dict, uint32_t *clip, int facial, char *note, size_t n);
static void anim_sync_partner(nat_ref ped, const nat_ref *mine, int n_mine);
static void anim_play(uint32_t dict, uint32_t clip, int facial, char *note, size_t n) {
    if (!(nat_call(N_DOES_ANIM_DICT_EXIST, (uint64_t[1]){dict}, 1, NULL) & 1)) {
        _snprintf_s(note, n, _TRUNCATE, "Animation dictionary not in this game");
        log_printf("features: anim: dict %08x not in this game", dict);
        return;
    }
    if (anim_sync_pick(&dict, &clip, facial, note, n)) return; /* Sync with partner: the first of two picks */
    nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){dict}, 1, NULL);
    ap.on = 1, ap.facial = facial, ap.dict = dict, ap.clip = clip, ap.since = GetTickCount64();
}

static void anim_play_on(nat_ref t) {
    if (ap.facial) {
        nat_call(N_PLAY_FACIAL_ANIM, (uint64_t[4]){t.a, t.b, ap.clip, ap.dict}, 4, NULL);
        return;
    }
    int loop = r.an_loop >= 0 && menu_get(PG_ANIM, r.an_loop), blend = r.an_blend >= 0 ? menu_get(PG_ANIM, r.an_blend) : 0;
    __declspec(align(16)) uint8_t blk[0xa0] = {0};
    float one = 1.0f, bin = 0.25f, bout = 0.25f;
    if (blend > 0) bin = blend > 1 ? 1.0f : 0.5f;
    if (loop) bout = bin;
    int32_t dur = -1; /* +0x28 is 4 bytes: +0x2c is its own field (the PS5 sets it
                       * apart; the task copies it), so an 8-byte -1 broke the task */
    uint64_t lf = loop ? 1 : 0;
    memcpy(blk + 0x08, &ap.dict, 4);
    memcpy(blk + 0x0c, &ap.clip, 4);
    memcpy(blk + 0x14, &one, 4);
    memcpy(blk + 0x18, &one, 4);
    memcpy(blk + 0x20, &bin, 4);
    memcpy(blk + 0x24, &bout, 4);
    memcpy(blk + 0x28, &dur, 4);
    memcpy(blk + 0x38, &lf, 8);
    memcpy(blk + 0x50, &bout, 4);
    nat_call(N_PLAY_ENTITY_SCRIPTED_ANIM, (uint64_t[3]){t.a, t.b, (uint64_t)(uintptr_t)blk}, 3, NULL);
}

static int anim_playing(nat_ref t) {
    return (int)(nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){t.a, t.b, ap.dict, ap.clip, 1}, 5, NULL) & 1);
}

/* As the PS5 (menu_main.c ~12689): a moment after playing, targets the game
 * doesn't report playing it are asked again, up to twice; the player first
 * gets VI_CLEAR_TASKS_REVIVE(ped, 0, 0, 1, 1, 0) as the PS5 does (its
 * 0x6d293e0 with 0x16fb50's flags). Nothing here clears a playing ped. */
static void anim_check_tick(void) {
    if (!ap.check || GetTickCount64() < ap.next) return;
    nat_ref me = nat_player_ped();
    int left = 0;
    for (int i = 0; i < ap.nt; i++) {
        if (!exists(ap.t[i])) continue;
        int playing = anim_playing(ap.t[i]);
        log_printf("features: anim %08x/%08x: check %d target %d playing %d", ap.dict, ap.clip, ap.tries + 1, i, playing);
        if (playing) continue;
        left++;
        if (same(ap.t[i], me))
            nat_call(N_VI_CLEAR_TASKS_REVIVE, (uint64_t[7]){ap.t[i].a, ap.t[i].b, 0, 0, 1, 1, 0}, 7, NULL);
        anim_play_on(ap.t[i]);
    }
    if (left) log_printf("features: anim %08x/%08x: asked again on %d (try %d)", ap.dict, ap.clip, left, ap.tries + 2);
    if (!left || ++ap.tries >= 2) ap.check = 0;
    ap.next = GetTickCount64() + 1200; /* a request takes ~0.5-0.8 s to start: asking sooner restarts it */
}

static void anim_play_tick(nat_ref ped) {
    anim_check_tick();
    if (!ap.on) return;
    if (!(nat_call(N_HAS_ANIM_DICT_LOADED, (uint64_t[1]){ap.dict}, 1, NULL) & 1)) {
        if (GetTickCount64() - ap.since > 10000) {
            ap.on = 0;
            menu_note("Animation didn't load");
        } else {
            nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){ap.dict}, 1, NULL);
        }
        return;
    }
    ap.on = 0;
    if (!ap.facial && !ap.clip) {
        /* a Quick entry names only the dictionary (the PS5 passes clip 0):
         * its "base" clip, else its first */
        static uint32_t cl[ANIM_MAX_CLIPS];
        static char nm[ANIM_MAX_CLIPS][40];
        int k = anim_dict_clips(ap.dict, cl, nm, ANIM_MAX_CLIPS);
        for (int i = 0; i < k && !ap.clip; i++)
            if (!strcmp(nm[i], "base")) ap.clip = cl[i];
        if (!ap.clip && k > 0) ap.clip = cl[0];
        int at = 0;
        for (int i = 0; i < k; i++)
            if (cl[i] == ap.clip) at = i;
        log_printf("features: anim %08x: clip 0 -> %08x \"%s\" (%d clips)", ap.dict, ap.clip, k > 0 ? nm[at] : "", k);
    }
    nat_ref t[32];
    int n = anim_targets(ped, t, 32);
    for (int i = 0; i < n; i++) anim_play_on(t[i]);
    ap.nt = 0;
    for (int i = 0; i < n; i++) ap.t[ap.nt++] = t[i];
    ap.check = !ap.facial && ap.clip && n > 0, ap.tries = 0, ap.next = GetTickCount64() + 1200;
    anim_sync_partner(ped, t, n); /* Sync with partner: the partner's animation on its target */
    char note[64];
    _snprintf_s(note, sizeof note, _TRUNCATE, n ? "Playing on %d" : "Nobody to play it on", n);
    menu_note(note);
    log_printf("features: anim %08x/%08x facial %d on %d", ap.dict, ap.clip, ap.facial, n);
}

static void anim_stop(nat_ref ped) {
    nat_ref t[32];
    int n = anim_targets(ped, t, 32);
    for (int i = 0; i < n; i++) ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, t[i]);
    ap.on = 0, ap.check = 0;
}

/* "dict clip" typed: each a name (hashed) or 0x... */
static int anim_typed(const char *t, uint32_t *dict, uint32_t *clip) {
    char a[48], b[48];
    if (sscanf_s(t, "%47s %47s", a, (unsigned)sizeof a, b, (unsigned)sizeof b) != 2) return 0;
    uint64_t x = typed_hex(a), y = typed_hex(b);
    *dict = x ? (uint32_t)x : joaat(a);
    *clip = y ? (uint32_t)y : joaat(b);
    return 1;
}

/* ---- Sync with partner ---- */
static int sync_row = -1;
static const int sync_who[5] = {0, 0, 1, 3, 5}; /* PS5 0x18c760: option -> "Play on" value */
static struct {
    int pending, armed, wait, nt;
    uint32_t dict, clip, pdict, pclip;
    ULONGLONG since;
    nat_ref t[32];
} sy;

static int anim_sync_pick(uint32_t *dict, uint32_t *clip, int facial, char *note, size_t n) {
    int s = sync_row >= 0 ? menu_get(PG_ANIM, sync_row) : 0;
    if (facial || s <= 0 || s > 4) {
        sy.pending = sy.armed = 0;
        return 0;
    }
    if (!sy.pending) {
        sy.pending = 1, sy.dict = *dict, sy.clip = *clip;
        _snprintf_s(note, n, _TRUNCATE, "Sync: now pick the partner's animation");
        return 1;
    }
    sy.pending = 0, sy.armed = 1;
    sy.pdict = *dict, sy.pclip = *clip;
    nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){sy.pdict}, 1, NULL);
    *dict = sy.dict, *clip = sy.clip;
    log_printf("features: anim sync: mine %08x/%08x, partner %08x/%08x", sy.dict, sy.clip, sy.pdict, sy.pclip);
    return 0;
}

static void anim_sync_partner(nat_ref ped, const nat_ref *mine, int n_mine) {
    if (!sy.armed) return;
    sy.armed = 0;
    int s = sync_row >= 0 ? menu_get(PG_ANIM, sync_row) : 0;
    nat_ref t[32];
    int k = anim_targets_who(ped, t, 32, sync_who[s > 0 && s < 5 ? s : 1]);
    sy.nt = 0;
    for (int i = 0; i < k; i++) {
        int dup = 0;
        for (int j = 0; j < n_mine; j++) dup |= same(t[i], mine[j]);
        if (!dup) sy.t[sy.nt++] = t[i];
    }
    sy.wait = 1, sy.since = GetTickCount64();
}

static void anim_sync_tick(void) {
    if (!sy.wait) return;
    if (!(nat_call(N_HAS_ANIM_DICT_LOADED, (uint64_t[1]){sy.pdict}, 1, NULL) & 1)) {
        if (GetTickCount64() - sy.since > 10000) sy.wait = 0, menu_note("Partner's animation didn't load");
        else nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){sy.pdict}, 1, NULL);
        return;
    }
    sy.wait = 0;
    if (!sy.pclip) { /* a Quick entry: its "base" clip, else its first (as anim_play_tick) */
        static uint32_t cl[ANIM_MAX_CLIPS];
        static char nm[ANIM_MAX_CLIPS][40];
        int k = anim_dict_clips(sy.pdict, cl, nm, ANIM_MAX_CLIPS);
        for (int i = 0; i < k && !sy.pclip; i++)
            if (!strcmp(nm[i], "base")) sy.pclip = cl[i];
        if (!sy.pclip && k > 0) sy.pclip = cl[0];
    }
    uint32_t d = ap.dict, c = ap.clip;
    int f = ap.facial;
    ap.dict = sy.pdict, ap.clip = sy.pclip, ap.facial = 0;
    for (int i = 0; i < sy.nt; i++)
        if (exists(sy.t[i])) anim_play_on(sy.t[i]);
    ap.dict = d, ap.clip = c, ap.facial = f;
    char note[64];
    _snprintf_s(note, sizeof note, _TRUNCATE, sy.nt ? "Partner playing on %d" : "No partner to play it on", sy.nt);
    menu_note(note);
    log_printf("features: anim sync: partner %08x/%08x on %d", sy.pdict, sy.pclip, sy.nt);
}
