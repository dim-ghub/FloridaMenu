/* Vehicle part record (entity +0x9c -> 0x4e68150): installed parts at +0x304/+0x308,
 * last style at +0x2e4; entries have def +0x10 (slot +0xc), valid +0x19, hash +0x20. */
static const struct {
    uint32_t rva;
    uint8_t n, b[28];
} vp_code[] = {
    {0xd35050, 6, {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8}},
    {0x4e68150, 14, {0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00, 0x04, 0x00, 0x75, 0x3a}},
    /* part record lookup */
    {0x4abe022, 21, {0xe8, 0x29, 0x70, 0x27, 0xfc, 0x48, 0x85, 0xc0, 0x74, 0x1a, 0x8b, 0x88, 0x9c, 0x00, 0x00, 0x00, 0xe8,
                     0x19, 0xa1, 0x3a, 0x00}},
    /* installed parts */
    {0x3d1e9b0, 25, {0x85, 0xc9, 0x74, 0x27, 0x89, 0xc8, 0x45, 0x31, 0xc9, 0x48, 0x8d, 0x0c, 0xc5, 0xf8, 0xff, 0xff, 0xff,
                     0x4a, 0x8b, 0x04, 0x0a, 0x44, 0x39, 0x40, 0x20}},
    {0x3d1e580, 16, {0x8b, 0x89, 0x04, 0x03, 0x00, 0x00, 0x44, 0x89, 0xcd, 0x48, 0x8b, 0x96, 0x08, 0x03, 0x00, 0x00}},
    {0x3d1e716, 7, {0x48, 0x8b, 0x46, 0x10, 0x8b, 0x48, 0x0c}},
    /* part list & store */
    {0x3d1e492, 7, {0x48, 0x8b, 0x05, 0x1f, 0x5a, 0xe6, 0x06}},
    {0x3d1e4bb, 21, {0x44, 0x8b, 0x40, 0x14, 0x4d, 0x85, 0xc0, 0x0f, 0x84, 0x94, 0x00, 0x00, 0x00, 0x4c, 0x8b, 0x48, 0x18,
                     0x4c, 0x8b, 0x15, 0xed}},
    {0x3d1e4e9, 3, {0x39, 0x56, 0x20}},
    {0x3d1e546, 4, {0x80, 0x78, 0x19, 0x01}},
    /* style list */
    {0x3815bf0, 7, {0x48, 0x8b, 0x2d, 0x21, 0xd3, 0x10, 0x07}},
    {0x3815c1f, 27, {0x8b, 0x45, 0x14, 0x48, 0x85, 0xc0, 0x0f, 0x84, 0xa4, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x4d, 0x18, 0x4c,
                     0x8b, 0x25, 0x8a, 0xe2, 0x36, 0x07, 0x48, 0xc1, 0xe0, 0x02}},
    {0x3815c4b, 4, {0x45, 0x39, 0x41, 0x20}},
    {0x3815caa, 28, {0x41, 0x80, 0x7d, 0x19, 0x01, 0x75, 0x1e, 0x49, 0x8b, 0x45, 0x28, 0x48, 0x8b, 0x4f, 0x20, 0x48, 0x85,
                     0xc9, 0x74, 0x06, 0x48, 0x8b, 0x49, 0x60, 0xeb, 0x02, 0x31, 0xc9}},
    {0x3d4550f, 6, {0x89, 0x91, 0xe4, 0x02, 0x00, 0x00}},
};
#define VP_PART_LIST 0xab83eb8
#define VP_STYLE_LIST 0xa922f18
#define VP_STORE 0xab83ec0
#define VP_BODY 0xfdb508cbu /* body paint slot */
/* Paint colour slots, finish slots, and finish parts (Gloss..Chrome). */
static const uint32_t vp_col_slot[2][5] = {{0xfdb508cb, 0x96853611, 0x5a3d8325, 0xe2a9482f, 0xca4430c4},
                                           {0xace68306, 0x7f520968, 0x05271c29, 0x68dbe4f2, 0x69d2023b}};
static const uint32_t vp_fin_slot[3] = {0xc22b0bd3, 0x1fd596cb, 0xdd9e4400};
static const uint32_t vp_fin_part[7][3] = {{0xfb76ceb1, 0x6fdfbf3f, 0xf33fd98e}, {0x11682522, 0x642a68ca, 0xde2f9a81},
                                           {0x630af3e6, 0xf36e3644, 0xfe2c6d59}, {0xe3f888f4, 0xcdc6cd1e, 0x2cc959a4},
                                           {0x3ec79964, 0x3afa0810, 0x19a3fa89}, {0xb9fdd85a, 0x9edc4db3, 0x14be0963},
                                           {0xd7d4faba, 0xe82e4e98, 0x147395c8}};
/* Colour slider gradient: 7 segments of 20 steps. */
static const uint32_t vp_grad[8] = {0xffffff, 0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0x000000};
/* Stance slots: 0..17 sliders, 18 headlight tint, 19 tail light tint. */
static const uint32_t vp_stn_slot[20] = {0xe6de018f, 0x5dabd1fe, 0xd2ba6a19, 0x22102152, 0xf75a745a, 0x96c92330, 0x2709d15c,
                                         0x45331854, 0x7c20a488, 0x39d5e253, 0xc603838c, 0x8cbb1281, 0x70cc453c, 0x011a656d,
                                         0xf58f0e57, 0xaff34718, 0x5b3d6626, 0x3e67c803, 0x1ead7c99, 0x95786aeb};
static const char *const vp_stn_group[6] = {"suspension", "wheel_camber", "wheel_spacing", "rim_size", "wheel_size", "wheel_width"};
static const uint8_t vp_stn_neg[6] = {30, 10, 8, 15, 8, 6}, vp_stn_pos[6] = {30, 10, 30, 20, 15, 10};
static const char *const vp_tint[13] = {"none",     "red_01",  "black_30", "black_50",  "black_70", "black_90", "blue_01",
                                        "cyan_01",  "green_01", "orange_01", "pink_01", "purple_01", "yellow_01"};
static const char *const vp_stn_label[20] = {
    "Ride height", "Ride height front", "Ride height rear", "Camber", "Camber front", "Camber rear", "Track width",
    "Track width front", "Track width rear", "Rim size", "Rim size front", "Rim size rear", "Wheel size",
    "Wheel size front", "Wheel size rear", "Wheel width", "Wheel width front", "Wheel width rear",
    "Headlight tint (?)", "Tail light tint (?)"};

#define VP_PAINT_MAX 4096
#define VP_DEBOUNCE_MS 270 /* ~8 frames */
static struct {
    int ok; /* 0 unchecked, 1 ok, -1 mismatch */
    int col, fin, rb, rbspd, rand, reset, stn[20];
    int col_last, fin_last;
    ULONGLONG col_at, fin_at;
    struct { uint32_t hash, slot, rgb; } paint[VP_PAINT_MAX];
    int npaint, built;
    uint32_t list_n;
    uint32_t rb_part[256];
    int rb_n, rb_i, rb_on;
    ULONGLONG rb_next;
    nat_ref rb_veh;
    uint32_t rb_saved;
    nat_ref last_made;
    ULONGLONG style_at;
    uint32_t style_set;
    int stn_last[20];
    ULONGLONG stn_at[20];
    nat_ref stn_veh[20];
    uint32_t stn_stock[20];
    uint32_t rng;
} vp = {.col = -1, .fin = -1, .rb = -1, .rbspd = -1, .rand = -1, .reset = -1, .col_last = -1, .fin_last = -1};

static int vp_code_ok(void) {
    if (!vp.ok) {
        int ok = g_image_base != 0;
        for (int i = 0; ok && i < (int)(sizeof vp_code / sizeof *vp_code); i++) {
            uint8_t b[28];
            ok = mem_read(g_image_base + vp_code[i].rva, b, vp_code[i].n) && !memcmp(b, vp_code[i].b, vp_code[i].n);
            if (!ok) log_printf("vparts: code at 0x%x doesn't match, vehicle parts off", vp_code[i].rva);
        }
        vp.ok = ok ? 1 : -1;
    }
    return vp.ok > 0;
}

static uintptr_t vp_entity(nat_ref v) {
    if (!v.a || !vp_code_ok()) return 0;
    uint64_t ref[2] = {v.a, v.b};
    return (uintptr_t)((uint8_t * (TITLE_ABI *)(uint64_t *))(void *)(g_image_base + 0xd35050))(ref);
}

static uintptr_t vp_record(nat_ref v) {
    uintptr_t e = vp_entity(v);
    uint32_t idx;
    if (!e || !mem_read(e + 0x9c, &idx, 4)) return 0;
    return (uintptr_t)((uint8_t * (TITLE_ABI *)(uint32_t))(void *)(g_image_base + 0x4e68150))(idx);
}

static uint32_t vp_installed(nat_ref v, uint32_t slot) {
    uintptr_t rec = vp_record(v), arr = 0, p[64];
    uint32_t n = 0;
    if (!rec || !mem_read(rec + 0x304, &n, 4) || n >= 0x400 || !mem_read(rec + 0x308, &arr, 8) || !arr) return 0;
    for (uint32_t i = 0; i < n; i += 64) {
        uint32_t k = n - i < 64 ? n - i : 64;
        if (!mem_read(arr + 8ull * i, p, 8ull * k)) return 0;
        for (uint32_t j = 0; j < k; j++) {
            uintptr_t def = 0;
            uint32_t s = 0, h = 0;
            if (p[j] && mem_read(p[j] + 0x10, &def, 8) && def && mem_read(def + 0xc, &s, 4) && s == slot &&
                mem_read(p[j] + 0x20, &h, 4))
                return h;
        }
    }
    return 0;
}

/* Read a store-backed offset list (caller frees returned array). */
static uint32_t *vp_list(uint32_t rva, uint32_t *count, uintptr_t *store) {
    uintptr_t l = 0, offs = 0;
    uint32_t n = 0;
    *count = 0;
    if (!vp_code_ok() || !mem_read(g_image_base + rva, &l, 8) || !l || !mem_read(g_image_base + VP_STORE, store, 8) ||
        !*store || !mem_read(l + 0x14, &n, 4) || !n || n >= 200000 || !mem_read(l + 0x18, &offs, 8) || !offs)
        return NULL;
    uint32_t *o = malloc(4ull * n);
    if (o && !mem_read(offs, o, 4ull * n)) free(o), o = NULL;
    if (o) *count = n;
    return o;
}

static int vp_colour(uint32_t part, uint32_t *rgb) {
    int32_t c[3] = {0, 0, 0};
    uint64_t a[4] = {part, (uint64_t)(uintptr_t)&c[0], (uint64_t)(uintptr_t)&c[1], (uint64_t)(uintptr_t)&c[2]};
    if (!(nat_call(N_VI_GET_PART_COLOUR, a, 4, NULL) & 1)) return 0;
    *rgb = (uint32_t)(c[0] & 0xff) << 16 | (uint32_t)(c[1] & 0xff) << 8 | (uint32_t)(c[2] & 0xff);
    return 1;
}

/* Cache all paint parts across the colour slots with their RGB values. */
static int vp_paints(void) {
    uint32_t n;
    uintptr_t store;
    uint32_t *o = vp_list(VP_PART_LIST, &n, &store);
    if (!o) return 0;
    if (vp.built && n == vp.list_n) {
        free(o);
        return vp.npaint;
    }
    vp.npaint = 0;
    for (uint32_t i = 0; i < n && vp.npaint < VP_PAINT_MAX; i++) {
        uint8_t e[0x24];
        uintptr_t def;
        uint32_t s, rgb;
        if (!o[i] || !mem_read(store + o[i], e, sizeof e) || e[0x19] != 1) continue;
        memcpy(&def, e + 0x10, 8);
        if (!def || !mem_read(def + 0xc, &s, 4)) continue;
        int want = 0;
        for (int t = 0; t < 2 && !want; t++)
            for (int k = 0; k < 5 && !want; k++) want = s == vp_col_slot[t][k];
        if (!want) continue;
        uint32_t h;
        memcpy(&h, e + 0x20, 4);
        if (!vp_colour(h, &rgb)) continue;
        vp.paint[vp.npaint].hash = h, vp.paint[vp.npaint].slot = s, vp.paint[vp.npaint].rgb = rgb;
        vp.npaint++;
    }
    free(o);
    vp.built = 1, vp.list_n = n;
    log_printf("vparts: %u parts, %d paints in the colour slots", n, vp.npaint);
    return vp.npaint;
}

static void vp_part(enum nat_id id, nat_ref v, uint32_t part) {
    uint64_t a[3] = {v.a, v.b, part};
    nat_call(id, a, 3, NULL);
}

static uint32_t vp_nearest(int k, int r, int g, int b) {
    uint32_t best = 0, bd = 0xffffffffu;
    for (int i = 0; i < vp.npaint; i++) {
        if (vp.paint[i].slot != vp_col_slot[0][k]) continue;
        uint32_t c = vp.paint[i].rgb;
        int db = (int)(c & 0xff) - b, dr = (int)(c >> 16) - r, dg = (int)(c >> 8 & 0xff) - g;
        uint32_t d = (uint32_t)(db * db * 3 + dr * dr * 2 + dg * dg * 4);
        if (d < bd) bd = d, best = vp.paint[i].hash;
    }
    return best;
}

/* Apply part and matching-RGB paints to colour slots lo..hi. */
static void vp_paint_apply(nat_ref v, uint32_t part, int lo, int hi) {
    uint32_t rgb = 0;
    int have = 0;
    for (int i = 0; i < vp.npaint && !have; i++)
        if (vp.paint[i].hash == part) rgb = vp.paint[i].rgb, have = 1;
    vp_part(N_VI_ADD_VEHICLE_PART, v, part);
    if (!have) return;
    for (int k = lo; k <= hi; k++)
        for (int t = 0; t < 2; t++) {
            if (k == lo && t == 0) continue;
            for (int i = 0; i < vp.npaint; i++)
                if (vp.paint[i].slot == vp_col_slot[t][k] && vp.paint[i].rgb == rgb) {
                    vp_part(N_VI_ADD_VEHICLE_PART, v, vp.paint[i].hash);
                    break;
                }
        }
}

static uint32_t vp_rand(uint32_t n) {
    if (!vp.rng) vp.rng = (uint32_t)GetTickCount64() | 1;
    vp.rng ^= vp.rng << 13, vp.rng ^= vp.rng >> 17, vp.rng ^= vp.rng << 5;
    return n ? vp.rng % n : 0;
}

/* Collect style hashes matching vehicle v's model info (+0x28). */
static int vp_styles(nat_ref v, uint32_t *out, int max) {
    uintptr_t e = vp_entity(v), a = 0, mi = 0, store;
    uint32_t n;
    if (!e || !mem_read(e + 0x20, &a, 8) || !a || !mem_read(a + 0x60, &mi, 8) || !mi) return 0;
    uint32_t *o = vp_list(VP_STYLE_LIST, &n, &store);
    int k = 0;
    for (uint32_t i = 0; o && i < n && k < max; i++) {
        uint8_t s[0x30];
        uintptr_t m;
        if (!o[i] || !mem_read(store + o[i], s, sizeof s) || s[0x19] != 1) continue;
        memcpy(&m, s + 0x28, 8);
        if (m == mi) memcpy(&out[k++], s + 0x20, 4);
    }
    free(o);
    return k;
}

static uint32_t vp_random_style(nat_ref v) {
    uint32_t st[256];
    int n = vp_styles(v, st, 256);
    if (!n) return 0;
    uint32_t h = st[vp_rand((uint32_t)n)];
    vp_part(N_VI_APPLY_VEHICLE_STYLE, v, h);
    return h;
}

static uint32_t vp_style_of(nat_ref v) {
    uintptr_t rec = vp_record(v);
    uint32_t h = 0;
    if (rec) mem_read(rec + 0x2e4, &h, 4);
    return h;
}

/* Build hue-sorted list of saturated body paints (chroma > 0x3b). */
static void vp_rainbow_list(void) {
    int hue[256];
    vp.rb_n = 0;
    for (int i = 0; i < vp.npaint && vp.rb_n < 256; i++) {
        if (vp.paint[i].slot != VP_BODY) continue;
        uint32_t c = vp.paint[i].rgb;
        int r = (int)(c >> 16), g = (int)(c >> 8 & 0xff), b = (int)(c & 0xff);
        int mx = r > g ? r : g, mn = r < g ? r : g;
        if (b > mx) mx = b;
        if (b < mn) mn = b;
        int d = mx - mn, h;
        if (d <= 0x3b) continue;
        if (mx == r) h = (g - b) * 0x100 / d;
        else if (mx == g) h = (b - r) * 0x100 / d + 0x200;
        else h = (r - g) * 0x100 / d + 0x400;
        if (h < 0) h += 0x600;
        int j = vp.rb_n++;
        while (j > 0 && hue[j - 1] > h) hue[j] = hue[j - 1], vp.rb_part[j] = vp.rb_part[j - 1], j--;
        hue[j] = h, vp.rb_part[j] = vp.paint[i].hash;
    }
}

/* Build stance part name for slot i and val ("" = stock, NULL = out of range). */
static const char *vp_stance_name(int i, int val, char *buf, size_t n) {
    if (!val) return "";
    if (i >= 18) {
        if (val < 1 || val > 13) return NULL;
        _snprintf_s(buf, n, _TRUNCATE, "%s%s", i == 18 ? "light_tint_front_" : "light_tint_rear_", vp_tint[val - 1]);
        return buf;
    }
    int g = i / 3, sub = i % 3, mag = val < 0 ? -val : val;
    if (mag > (val < 0 ? vp_stn_neg[g] : vp_stn_pos[g])) return NULL;
    const char *verb = i < 3 ? (val < 0 ? "lower" : "raise") : (val < 0 ? "decrease" : "increase");
    int us = !(i >= 15 && sub != 0 && val >= 4);
    _snprintf_s(buf, n, _TRUNCATE, "cmn_statmod_%s%s%s%s%02d", vp_stn_group[g], sub == 1 ? "_front_" : sub == 2 ? "_rear_" : "_",
                verb, us ? "_" : "", mag);
    return buf;
}

static void vp_stance_tick(nat_ref ped, ULONGLONG now) {
    nat_ref v = {0, 0};
    int got_v = 0;
    for (int i = 0; i < 20; i++) {
        if (vp.stn[i] < 0) continue;
        int val = menu_get(PG_STANCE, vp.stn[i]);
        if (val == vp.stn_last[i] || now - vp.stn_at[i] < VP_DEBOUNCE_MS) continue;
        if (!got_v) v = my_vehicle(ped), got_v = 1;
        if (!v.a) return;
        char buf[80];
        const char *name = vp_stance_name(i, val, buf, sizeof buf);
        if (!name) continue;
        uint32_t cur = vp_installed(v, vp_stn_slot[i]);
        if (vp.stn_veh[i].a != v.a || vp.stn_veh[i].b != v.b) vp.stn_veh[i] = v, vp.stn_stock[i] = cur;
        uint32_t want = *name ? joaat(name) : vp.stn_stock[i];
        if (cur != want) {
            if (cur) vp_part(N_VI_REMOVE_TRACKER, v, cur);
            if (want) vp_part(N_VI_ADD_VEHICLE_PART, v, want);
        }
        log_printf("vparts: stance %d = %d: %08x -> %08x (%s)", i, val, cur, want, *name ? name : "stock");
        vp.stn_last[i] = val, vp.stn_at[i] = now;
    }
}

static void cu_tick(nat_ref ped, ULONGLONG now);
static void cu_init(void);
static void vp_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    cu_tick(ped, now);
    if (vp.col < 0) return;
    /* Debounce Colour/Finish changes; seed initial values without applying. */
    int c = menu_get(PG_PAINT, vp.col), f = menu_get(PG_PAINT, vp.fin);
    if (vp.col_last < 0) vp.col_last = c;
    if (vp.fin_last < 0) vp.fin_last = f;
    if (c != vp.col_last) vp.col_last = c, vp.col_at = now;
    if (f != vp.fin_last) vp.fin_last = f, vp.fin_at = now;
    if (vp.col_at && now - vp.col_at >= VP_DEBOUNCE_MS) {
        vp.col_at = 0;
        nat_ref v = my_vehicle(ped);
        uint32_t rgb = 0;
        if (c >= 0 && c < 140)
            for (int sh = 0; sh < 24; sh += 8)
                rgb |= (uint32_t)((int)(vp_grad[c / 20 + 1] >> sh & 0xff) * (c % 20) +
                                  (int)(vp_grad[c / 20] >> sh & 0xff) * (20 - c % 20)) / 20 << sh;
        uint32_t part = v.a && vp_paints() ? vp_nearest(0, (int)(rgb >> 16), (int)(rgb >> 8 & 0xff), (int)(rgb & 0xff)) : 0;
        if (part) vp_paint_apply(v, part, 0, 2);
        else menu_note(v.a ? "No paint found" : "Get in a vehicle first");
    }
    if (vp.fin_at && now - vp.fin_at >= VP_DEBOUNCE_MS) {
        vp.fin_at = 0;
        nat_ref v = my_vehicle(ped);
        if (!v.a || f < 0 || f > 6) {
            if (!v.a) menu_note("Get in a vehicle first");
        } else {
            for (int k = 0; k < 3; k++) {
                uint32_t cur = vp_installed(v, vp_fin_slot[k]);
                if (cur == vp_fin_part[f][k]) continue;
                if (cur) vp_part(N_VI_REMOVE_TRACKER, v, cur);
                vp_part(N_VI_ADD_VEHICLE_PART, v, vp_fin_part[f][k]);
            }
        }
    }
    int rb = menu_get(PG_PAINT, vp.rb);
    if (rb && !vp.rb_on) {
        vp.rb_veh = my_vehicle(ped);
        vp.rb_saved = vp.rb_veh.a ? vp_installed(vp.rb_veh, VP_BODY) : 0;
        if (vp_paints() && !vp.rb_n) vp_rainbow_list();
        vp.rb_on = 1, vp.rb_next = now;
    } else if (!rb && vp.rb_on) {
        vp.rb_on = 0;
        nat_ref v = my_vehicle(ped);
        if (v.a && v.a == vp.rb_veh.a && v.b == vp.rb_veh.b && vp.rb_saved) vp_paint_apply(v, vp.rb_saved, 0, 2);
    } else if (rb && vp.rb_n && now >= vp.rb_next) {
        int spd = menu_get(PG_PAINT, vp.rbspd);
        vp.rb_next = now + (ULONGLONG)(72 - 6 * spd) * 1000 / 30;
        nat_ref v = my_vehicle(ped);
        if (v.a) vp.rb_i = (vp.rb_i + 1) % vp.rb_n, vp_paint_apply(v, vp.rb_part[vp.rb_i], 0, 2);
    }
    if (!same(vs.made, vp.last_made)) {
        vp.last_made = vs.made;
        /* Always overwrite/clear pending timer on a new spawn so an older spawn doesn't leak. */
        vp.style_at = vs.made.a && vp.rand >= 0 && menu_get(PG_SPAWN_OPT, vp.rand) ? now + 170 : 0;
    }
    if (vp.style_at && now >= vp.style_at) {
        vp.style_at = 0;
        if (exists(vs.made)) {
            uint32_t h = vp_random_style(vs.made);
            vp.style_set = h;
            log_printf("vparts: random style %08x", h);
        }
    }
    vp_stance_tick(ped, now);
}

static void vp_event(const menu_event *e) {
    if (e->page == PG_STANCE && e->row == vp.reset)
        for (int i = 0; i < 20; i++)
            if (vp.stn[i] >= 0) menu_set(PG_STANCE, vp.stn[i], 0);
}

static void vp_init(void) {
    /* "Colour" is the section heading first, then the slider */
    vp.col = menu_row(PG_PAINT, "Colour") + 1;
    if (vp.col > 0) menu_mark_live(PG_PAINT, vp.col);
    else vp.col = -1;
    vp.fin = find(PG_PAINT, "Finish");
    vp.rb = find(PG_PAINT, "Rainbow paint");
    vp.rbspd = find(PG_PAINT, "Rainbow speed");
    vp.rand = find(PG_SPAWN_OPT, "Random style");
    vp.reset = menu_row(PG_STANCE, "Reset to stock");
    for (int i = 0; i < 20; i++) vp.stn[i] = find(PG_STANCE, vp_stn_label[i]);
    if (vp.fin < 0 || vp.rb < 0 || vp.rbspd < 0) vp.col = -1;
    cu_init();
}

/* Customize / Max out / Spawn customized: kit hash at record +0x2e0 (kit parts at def +0x2c/+0x30),
 * style parts at def +0x24/+0x28, wheel-type array at part +0x4c/+0x50 from index +0x71. */
#include "data/part_data.h"
#define PG_CUSTOMIZE 0x28
#define PG_CUST_PARTS 0x29
#define PG_CUST_SLOTS 0x2b
#define VP_KIT_LIST 0xa922f20
#define VP_LIST_MAX 0xa00
#define VP_RIMS 0x5fbd8e4du
#define CU_VAL 0x3a0000
#define CU_NONE (-100)
static const struct {
    uint32_t rva;
    uint8_t n, b[12];
} cu_code[] = {
    {0x3816646, 7, {0x48, 0x8b, 0x0d, 0xd3, 0xc8, 0x10, 0x07}},
    {0x3816656, 6, {0x8b, 0x80, 0xe0, 0x02, 0x00, 0x00}},
    {0x381669d, 4, {0x41, 0x39, 0x43, 0x20}},
    {0x381670a, 4, {0x80, 0x79, 0x19, 0x01}},
    {0x32ec830, 4, {0x48, 0x8b, 0x41, 0x10}},
    {0x32ec84c, 3, {0x8b, 0x70, 0x2c}},
    {0x32ec854, 4, {0x4c, 0x8b, 0x70, 0x30}},
    {0x3744e0, 5, {0x48, 0x8d, 0x41, 0x20, 0xc3}},
    {0x1698297, 4, {0x8b, 0x48, 0x04, 0x48}},
    {0x16982b8, 4, {0x4c, 0x8b, 0x70, 0x08}},
    {0x4e68350, 12, {0x0f, 0xb6, 0x47, 0x71, 0x48, 0xc1, 0xe0, 0x02, 0x48, 0x03, 0x47, 0x50}},
    /* part queue flush & mount bitset (used by vcust self-test) */
    {0x51d6b69, 7, {0x4c, 0x8b, 0xa1, 0x88, 0x02, 0x00, 0x00}},
    {0x31a5e3, 5, {0x41, 0x0f, 0xb7, 0x50, 0x6c}},
    {0x55c6180, 6, {0x81, 0xfa, 0x1f, 0x04, 0x00, 0x00}},
    {0x55c618d, 7, {0x8b, 0x84, 0x81, 0xd0, 0x03, 0x00, 0x00}},
};
/* Performance slots/parts fitted by Max out. */
static const uint32_t cu_perf_slot[4] = {0x3a25339a, 0xda2aa669, 0x03bc4fb4, 0xcf237743};
static const uint32_t cu_perf_part[4] = {0xe9c70ed1, 0x03b0dbd7, 0x20d4dd0a, 0x587b20f4};

typedef struct vp_pent {
    uint32_t hash, slot, off;
    uint8_t valid;
} vp_pent;
static struct {
    int ok;
    vp_pent *e;
    uint32_t *byh; /* indexes into e sorted by hash */
    uint32_t n;
    uintptr_t store;
    int allparts, maxnb, cust;
    int mode; /* 0 random, 1 kit last, 2 empty slots only */
    uint32_t pick[VP_SLOTS], cnt[VP_SLOTS];
    uint32_t before[VP_SLOTS];
    uint32_t list[VP_LIST_MAX];
    int nlist;
    volatile LONG slots_ready;
    uint8_t slot_idx[VP_SLOTS];
    int nslots;
    char slot_name[VP_SLOTS][48], cat_name[VP_CATS][48];
    const char *cat_rows[VP_CATS + 1];
    int cat_of_row[VP_CATS + 1], ncat_rows;
    const char *slot_rows[VP_SLOTS];
    int slot_of_row[VP_SLOTS], nslot_rows;
    volatile LONG parts_for;
    uint32_t part[VP_LIST_MAX];
    int nparts;
    char pname[VP_LIST_MAX][48];
    const char *pptr[VP_LIST_MAX];
    int last_page;
    nat_ref nb[32];
    int nnb, nbdone, nb_on;
    nat_ref last_made;
    ULONGLONG cust_at;
    int cust_added, cust_picked, cust_fitted;
} cu = {.allparts = -1, .maxnb = -1, .cust = -1, .parts_for = CU_NONE, .last_page = -1};

static int cu_code_ok(void) {
    if (!cu.ok) {
        int ok = vp_code_ok();
        for (int i = 0; ok && i < (int)(sizeof cu_code / sizeof *cu_code); i++) {
            uint8_t b[12];
            ok = mem_read(g_image_base + cu_code[i].rva, b, cu_code[i].n) && !memcmp(b, cu_code[i].b, cu_code[i].n);
            if (!ok) log_printf("vparts: kit code at 0x%x doesn't match, Customize off", cu_code[i].rva);
        }
        cu.ok = ok ? 1 : -1;
    }
    return cu.ok > 0;
}

static int cu_cmp(const void *a, const void *b) {
    uint32_t x = cu.e[*(const uint32_t *)a].hash, y = cu.e[*(const uint32_t *)b].hash;
    return x < y ? -1 : x > y;
}

static int vp_cache(void) {
    uint32_t n;
    uintptr_t store;
    if (!cu_code_ok()) return 0;
    uint32_t *o = vp_list(VP_PART_LIST, &n, &store);
    if (!o) return 0;
    if (cu.e && cu.n == n && cu.store == store) {
        free(o);
        return 1;
    }
    free(cu.e), free(cu.byh);
    cu.e = calloc(n, sizeof *cu.e), cu.byh = malloc(4ull * n), cu.n = 0;
    if (!cu.e || !cu.byh) {
        free(o), free(cu.e), free(cu.byh);
        cu.e = NULL, cu.byh = NULL;
        return 0;
    }
    for (uint32_t i = 0; i < n; i++) {
        uint8_t b[0x24];
        uintptr_t def = 0;
        vp_pent *p = &cu.e[i];
        p->off = o[i];
        if (!o[i] || !mem_read(store + o[i], b, sizeof b)) continue;
        memcpy(&def, b + 0x10, 8), memcpy(&p->hash, b + 0x20, 4);
        p->valid = b[0x19];
        if (def) mem_read(def + 0xc, &p->slot, 4);
    }
    for (uint32_t i = 0; i < n; i++) cu.byh[i] = i;
    cu.n = n, cu.store = store;
    qsort(cu.byh, n, 4, cu_cmp);
    free(o);
    log_printf("vparts: part list cached, %u parts", n);
    return 1;
}

static const vp_pent *vp_lookup(uint32_t h) {
    int lo = 0, hi = (int)cu.n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const vp_pent *p = &cu.e[cu.byh[mid]];
        if (p->hash == h) return p->off ? p : NULL;
        if (h < p->hash) hi = mid - 1;
        else lo = mid + 1;
    }
    return NULL;
}

/* Count wheel-type entries equal to 0x10. */
static int vp_wheel_type(const vp_pent *p) {
    uint8_t b[0x78];
    if (!p || !mem_read(cu.store + p->off, b, sizeof b)) return 0;
    uint32_t n, v[256];
    uintptr_t arr;
    memcpy(&n, b + 0x4c, 4), memcpy(&arr, b + 0x50, 8);
    uint32_t i = b[0x71];
    if (!arr || n >= 0x100 || i >= n || !mem_read(arr + 4ull * i, v, 4ull * (n - i))) return 0;
    int k = 0;
    for (; i < n; i++) k += v[i - b[0x71]] == 0x10;
    return k;
}

/* Extract member hashes of a pack part (extension type 0x1b; packs install their
 * members instead of themselves). Returns member count, or -1 if not a pack. */
static int vp_pack_members(const vp_pent *p, uint32_t *out, int max) {
    static const struct {
        uint32_t rva;
        uint8_t n, b[17];
    } code[] = {
        {0x4e6831e, 8, {0x8b, 0x47, 0x2c, 0x44, 0x0f, 0xb6, 0x7f, 0x70}},
        {0x4e68332, 8, {0x41, 0xc1, 0xe7, 0x03, 0x4c, 0x03, 0x7f, 0x30}},
        {0x4e683c9, 4, {0x48, 0x8b, 0x4a, 0x10}},
        {0x55bdc33, 17, {0xc7, 0x41, 0x30, 0xc9, 0xab, 0xe1, 0x0d, 0x48, 0x89, 0x10, 0xc7, 0x40, 0x10, 0x1b, 0x00, 0x00, 0x00}},
        {0x3812a65, 5, {0xe8, 0x76, 0x58, 0x65, 0x01}},
        {0x3812a7f, 3, {0x8b, 0x40, 0x04}},
        {0x3812aa9, 7, {0x48, 0x8b, 0x40, 0x08, 0x8b, 0x04, 0xb8}},
    };
    static int ok;
    if (!ok) {
        ok = 1;
        for (int i = 0; ok > 0 && i < (int)(sizeof code / sizeof *code); i++) {
            uint8_t b[17];
            if (!mem_read(g_image_base + code[i].rva, b, code[i].n) || memcmp(b, code[i].b, code[i].n)) {
                log_printf("vparts: pack code at 0x%x doesn't match, packs not told", code[i].rva);
                ok = -1;
            }
        }
    }
    uint8_t b[0x78];
    if (ok < 0 || !p || !mem_read(cu.store + p->off, b, sizeof b)) return -1;
    uint32_t cnt, bits;
    uintptr_t exts, types;
    memcpy(&cnt, b + 0x2c, 4), memcpy(&exts, b + 0x30, 8), memcpy(&types, b + 0x50, 8), memcpy(&bits, b + 0x58, 4);
    if (!(bits >> 0x1b & 1) || !exts || !types || cnt <= b[0x70] || cnt - b[0x70] > 0x100) return -1;
    for (uint32_t i = 0; i < cnt - b[0x70]; i++) {
        uint32_t ty = 0, n = 0;
        uintptr_t x = 0, obj = 0, arr = 0;
        if (!mem_read(types + 4ull * (b[0x71] + i), &ty, 4) || ty != 0x1b) continue;
        if (!mem_read(exts + 8ull * (b[0x70] + i), &x, 8) || !x || !mem_read(x + 0x10, &obj, 8) || !obj) continue;
        if (!mem_read(obj + 0x14, &n, 4) || !mem_read(obj + 0x18, &arr, 8) || n > 0x100) return -1;
        if ((int)n > max) n = (uint32_t)max;
        if (n && (!arr || !mem_read(arr, out, 4ull * n))) return -1;
        return (int)n;
    }
    return -1;
}

static int cu_in_list(uint32_t h) {
    for (int i = 0; i < cu.nlist; i++)
        if (cu.list[i] == h) return 1;
    return 0;
}

/* Scan a part array: buf=1 picks one per slot (mode 0 random, 1 last, 2 empty only); buf=0 appends to cu.list. */
static void cu_parts_of(uintptr_t arr, uint32_t n, uint32_t slot, int buf) {
    static uint32_t h[0x1000];
    if (!arr || n >= 0x1000 || !n || !mem_read(arr, h, 4ull * n)) return;
    for (uint32_t i = 0; i < n; i++) {
        const vp_pent *p = vp_lookup(h[i]);
        if (buf) {
            if (!p || p->valid != 1 || !p->slot) continue;
            for (int k = 12; k < VP_SLOTS; k++) {
                if (vp_slots[k].hash != p->slot) continue;
                if (cu.mode == 2 && cu.pick[k]) continue;
                if (cu.mode == 0 && vp_rand(++cu.cnt[k])) continue;
                cu.pick[k] = h[i];
            }
            continue;
        }
        if (cu.nlist >= VP_LIST_MAX) break;
        if (!cu_in_list(h[i]) && p && p->valid == 1 && (!slot || p->slot == slot)) cu.list[cu.nlist++] = h[i];
    }
}

/* Collect parts from the vehicle's kit and model styles (or style hashes if styles_only). */
static int cu_collect(nat_ref v, uint32_t slot, int styles_only, int buf) {
    uintptr_t e = vp_entity(v), rec = vp_record(v), a = 0, mi = 0, store, def;
    uint32_t n, kit = 0;
    cu.nlist = 0;
    if (!e || !rec || !vp_cache() || !mem_read(e + 0x20, &a, 8) || !a || !mem_read(a + 0x60, &mi, 8)) return 0;
    if (cu.mode) cu.mode = 1;
    if (!styles_only && mem_read(rec + 0x2e0, &kit, 4) && kit) {
        uint32_t *o = vp_list(VP_KIT_LIST, &n, &store);
        for (uint32_t i = 0; o && n < 10000 && i < n; i++) {
            uint8_t b[0x24];
            uint32_t h;
            if (!o[i] || !mem_read(store + o[i], b, sizeof b)) continue;
            memcpy(&h, b + 0x20, 4), memcpy(&def, b + 0x10, 8);
            if (h != kit || !def) continue;
            uint32_t cnt = 0;
            uintptr_t arr = 0;
            if (mem_read(def + 0x2c, &cnt, 4) && mem_read(def + 0x30, &arr, 8)) cu_parts_of(arr, cnt, slot, buf);
            break;
        }
        free(o);
    }
    if (cu.mode) cu.mode = 2;
    uint32_t *o = vp_list(VP_STYLE_LIST, &n, &store);
    for (uint32_t i = 0; o && n <= 100000 && i < n && cu.nlist < VP_LIST_MAX; i++) {
        uint8_t s[0x30];
        uintptr_t m;
        if (!o[i] || !mem_read(store + o[i], s, sizeof s) || s[0x19] != 1) continue;
        memcpy(&m, s + 0x28, 8);
        if (m != mi) continue;
        if (styles_only) {
            if (!buf) memcpy(&cu.list[cu.nlist++], s + 0x20, 4);
            continue;
        }
        memcpy(&def, s + 0x10, 8);
        uint32_t cnt = 0;
        uintptr_t arr = 0;
        if (def && mem_read(def + 0x24, &cnt, 4) && mem_read(def + 0x28, &arr, 8)) cu_parts_of(arr, cnt, slot, buf);
    }
    free(o);
    return cu.nlist;
}

/* mode 1: random parts + paint; mode 2: max out (last kit/first style part, chrome + perf). */
static int vp_customize(nat_ref v, int mode) {
    if (!vp_record(v) || !vp_cache()) return -1;
    memset(cu.pick, 0, sizeof cu.pick), memset(cu.cnt, 0, sizeof cu.cnt), memset(cu.before, 0, sizeof cu.before);
    vp_rand(1);
    vp.rng ^= (uint32_t)GetTickCount64() * 0x9e3779b1u;
    if (!vp.rng) vp.rng = 1;
    cu.mode = mode == 2;
    cu_collect(v, 0, 0, 1);
    cu.mode = 0;
    /* Pick rims matching the current wheel type. */
    uint32_t ih = vp_installed(v, VP_RIMS);
    if (ih) {
        int t = vp_wheel_type(vp_lookup(ih)), c = 0;
        for (uint32_t i = 0; i < cu.n; i++) {
            const vp_pent *p = &cu.e[i];
            if (!p->off || p->valid != 1 || p->slot != VP_RIMS || vp_wheel_type(p) != t) continue;
            if (mode != 2 && vp_rand((uint32_t)++c)) continue;
            cu.pick[0] = p->hash;
        }
    }
    int added = 0;
    cu.cust_picked = 0;
    /* Queue Chrome and perf parts first: when two parts queue for a slot in one frame, the first wins. */
    uint32_t fs[7], fp[7];
    int nf = 0;
    if (mode == 2) {
        for (int k = 0; k < 3; k++) fs[nf] = vp_fin_slot[k], fp[nf++] = vp_fin_part[6][k];
        for (int i = 0; i < 4; i++) fs[nf] = cu_perf_slot[i], fp[nf++] = cu_perf_part[i];
    }
    for (int i = 0; i < nf; i++) {
        uint32_t cur = vp_installed(v, fs[i]);
        if (cur == fp[i]) continue;
        if (cur) vp_part(N_VI_REMOVE_TRACKER, v, cur);
        vp_part(N_VI_ADD_VEHICLE_PART, v, fp[i]);
        added++;
    }
    for (int k = 0; k < VP_SLOTS; k++) {
        if (!cu.pick[k]) continue;
        cu.cust_picked++;
        int taken = 0;
        for (int i = 0; i < nf; i++) taken |= fs[i] == vp_slots[k].hash;
        if (taken) continue; /* already queued above */
        uint32_t cur = vp_installed(v, vp_slots[k].hash);
        cu.before[k] = cur;
        if (cur == cu.pick[k]) continue;
        if (cur) vp_part(N_VI_REMOVE_TRACKER, v, cur);
        vp_part(N_VI_ADD_VEHICLE_PART, v, cu.pick[k]);
        added++;
    }
    uint32_t paint = 0;
    if (vp_paints()) {
        if (mode == 2) paint = vp_nearest(0, 200, 200, 0xce);
        else
            for (int i = 0, c = 0; i < vp.npaint; i++)
                if (vp.paint[i].slot == VP_BODY && !vp_rand((uint32_t)++c)) paint = vp.paint[i].hash;
    }
    if (paint) vp_paint_apply(v, paint, 0, 2);
    log_printf("vparts: customize mode %d: %d slots picked, %d parts put on, paint %08x", mode, cu.cust_picked, added, paint);
    return added;
}

static void cu_name(uint32_t text, const char *fallback, char *out, size_t n) {
    const char *t = text ? text_label(text) : NULL;
    _snprintf_s(out, n, _TRUNCATE, "%s", t && t[0] ? t : fallback);
}

static void cu_read_slots(nat_ref ped) {
    nat_ref v = my_vehicle(ped);
    cu.nslots = 0;
    if (v.a && vp_record(v) && cu_code_ok()) {
        if (cu.allparts >= 0 && menu_get(PG_VEHICLE, cu.allparts)) {
            for (int k = 0; k < VP_SLOTS; k++) cu.slot_idx[cu.nslots++] = (uint8_t)k;
        } else {
            uint8_t c[VP_SLOTS] = {0};
            int n = cu_collect(v, 0, 0, 0);
            for (int i = 0; i < n; i++) {
                const vp_pent *p = vp_lookup(cu.list[i]);
                uint32_t s = p ? p->slot : 0;
                for (int k = 0; k < VP_SLOTS; k++)
                    if (vp_slots[k].hash == s && c[k] != 0xff) c[k]++;
            }
            for (int k = 0; k < VP_SLOTS; k++) {
                int fitted = c[k] < 2 && vp_installed(v, vp_slots[k].hash) != 0;
                if (c[k] >= 2 || (c[k] == 1 && !fitted) || (fitted && (vp_slots[k].flags & 1)))
                    cu.slot_idx[cu.nslots++] = (uint8_t)k;
            }
        }
    }
    unsigned seen = 0;
    cu.cat_rows[0] = "Styles (whole car)", cu.cat_of_row[0] = -1, cu.ncat_rows = 1;
    for (int i = 0; i < cu.nslots; i++) {
        int k = cu.slot_idx[i], c = vp_slots[k].cat;
        cu_name(vp_slots[k].text ? vp_slots[k].hash : 0, vp_slots[k].name, cu.slot_name[k], sizeof cu.slot_name[k]);
        if (c >= VP_CATS || (seen >> c & 1)) continue;
        seen |= 1u << c;
        cu_name(vp_cats[c].text, vp_cats[c].name, cu.cat_name[c], sizeof cu.cat_name[c]);
        cu.cat_rows[cu.ncat_rows] = cu.cat_name[c], cu.cat_of_row[cu.ncat_rows++] = c;
    }
    log_printf("vparts: Customize: %d slots in %d categories%s", cu.nslots, cu.ncat_rows - 1, v.a ? "" : " (no vehicle)");
    InterlockedExchange(&cu.slots_ready, 1);
}

/* Populate parts for slot k (k == -1 for model styles). */
static void cu_read_parts(nat_ref ped, int k) {
    nat_ref v = my_vehicle(ped);
    cu.nparts = 0;
    if (v.a && k >= -1 && k < VP_SLOTS && vp_record(v) && vp_cache()) {
        uint32_t slot = k >= 0 ? vp_slots[k].hash : 0;
        int n = cu_collect(v, slot, k < 0, 0), done = 0;
        if (k >= 0 && (vp_slots[k].flags & 1)) {
            uint32_t ih = vp_installed(v, slot);
            if (ih) {
                int t = vp_wheel_type(vp_lookup(ih));
                done = 1;
                for (uint32_t i = 0; i < cu.n && cu.nlist < VP_LIST_MAX; i++) {
                    const vp_pent *p = &cu.e[i];
                    if (p->off && p->valid == 1 && p->slot == slot && vp_wheel_type(p) == t && !cu_in_list(p->hash))
                        cu.list[cu.nlist++] = p->hash;
                }
            }
        }
        if (!done && slot && cu.allparts >= 0 && menu_get(PG_VEHICLE, cu.allparts) && !(vp_slots[k].flags & 1))
            for (uint32_t i = 0; i < cu.n && cu.nlist < VP_LIST_MAX; i++) {
                const vp_pent *p = &cu.e[i];
                if (p->off && p->valid == 1 && p->slot == slot && !cu_in_list(p->hash)) cu.list[cu.nlist++] = p->hash;
            }
        (void)n;
        cu.nparts = cu.nlist;
        memcpy(cu.part, cu.list, 4ull * cu.nparts);
    }
    for (int i = 0; i < cu.nparts; i++) {
        int lo = 0, hi = VP_PART_NAMES - 1;
        const char *nm = NULL;
        while (lo <= hi && k >= 0) {
            int mid = (lo + hi) / 2;
            if (vp_part_names[mid].hash == cu.part[i]) {
                nm = vp_part_names[mid].name;
                break;
            }
            if (cu.part[i] < vp_part_names[mid].hash) hi = mid - 1;
            else lo = mid + 1;
        }
        if (nm) _snprintf_s(cu.pname[i], sizeof cu.pname[i], _TRUNCATE, "%s", nm);
        else _snprintf_s(cu.pname[i], sizeof cu.pname[i], _TRUNCATE, "%s %d", k < 0 ? "Style" : cu.slot_name[k], i + 1);
        cu.pptr[i] = cu.pname[i];
    }
    log_printf("vparts: Customize slot %d: %d parts", k, cu.nparts);
    InterlockedExchange(&cu.parts_for, k);
}

static const char *cu_msg_row[1];
static int fill_customize(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    if (!cu.slots_ready) {
        cu_msg_row[0] = "Reading...";
        *labels = cu_msg_row, *base = -1000000;
        return 1;
    }
    *labels = cu.cat_rows, *base = -1000000;
    return cu.ncat_rows;
}
static int fill_customize_sub(int arg, int row, int *sub_arg) {
    (void)arg;
    if (!cu.slots_ready || row < 0 || row >= cu.ncat_rows) return -1;
    *sub_arg = cu.cat_of_row[row];
    return row ? PG_CUST_SLOTS : PG_CUST_PARTS;
}
static int fill_cust_slots(int arg, const char **title, const char *const **labels, int *base) {
    cu.nslot_rows = 0;
    if (arg >= 0 && arg < VP_CATS) *title = cu.cat_name[arg][0] ? cu.cat_name[arg] : vp_cats[arg].name;
    for (int i = 0; cu.slots_ready && i < cu.nslots; i++) {
        int k = cu.slot_idx[i];
        if (vp_slots[k].cat == arg) cu.slot_rows[cu.nslot_rows] = cu.slot_name[k], cu.slot_of_row[cu.nslot_rows++] = k;
    }
    if (!cu.nslot_rows) {
        cu_msg_row[0] = "Nothing for this vehicle";
        *labels = cu_msg_row, *base = -1000000;
        return 1;
    }
    *labels = cu.slot_rows, *base = -1000000;
    return cu.nslot_rows;
}
static int fill_cust_slots_sub(int arg, int row, int *sub_arg) {
    (void)arg;
    if (row < 0 || row >= cu.nslot_rows) return -1;
    *sub_arg = cu.slot_of_row[row];
    return PG_CUST_PARTS;
}
static int fill_cust_parts(int arg, const char **title, const char *const **labels, int *base) {
    *title = arg < 0 ? "Styles" : arg < VP_SLOTS ? (cu.slot_name[arg][0] ? cu.slot_name[arg] : vp_slots[arg].name) : NULL;
    if (cu.parts_for == arg && cu.nparts) {
        *labels = cu.pptr, *base = CU_VAL;
        return cu.nparts;
    }
    cu_msg_row[0] = cu.parts_for == arg ? "Nothing for this vehicle" : "Reading...";
    *labels = cu_msg_row, *base = -1000000;
    return 1;
}

static void cu_pick(nat_ref ped, int k, int i, char *note, size_t n);
static void cu_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_VEHICLE && e->row == cu.maxnb && cu.maxnb >= 0) {
        /* Cars and bikes within 60 m (2D), up to 32. */
        nat_ref list[64], mine = my_vehicle(ped);
        int k = nearby(ped, 1, list, 64), have_mine = 0;
        vec3 me = coords_of(ped);
        cu.nnb = cu.nbdone = 0;
        for (int i = 0; i < k && cu.nnb < 32; i++) {
            int kind = veh_kind(model_of(list[i]));
            vec3 p = coords_of(list[i]);
            float dx = p.x - me.x, dy = p.y - me.y;
            if ((kind != 1 && kind != 2) || dx * dx + dy * dy > 3600.0f) continue;
            have_mine |= same(list[i], mine);
            cu.nb[cu.nnb++] = list[i];
        }
        if (mine.a && !have_mine && cu.nnb < 32) cu.nb[cu.nnb++] = mine;
        cu.nb_on = cu.nnb > 0;
        if (!cu.nnb) _snprintf_s(note, n, _TRUNCATE, "No cars nearby");
        return;
    }
    if (e->page == PG_CUST_PARTS) cu_pick(ped, menu_page_arg(PG_CUST_PARTS), e->value - CU_VAL, note, n);
}

static void cu_pick(nat_ref ped, int k, int i, char *note, size_t n) {
    if (k != cu.parts_for || i < 0 || i >= cu.nparts) return;
    nat_ref v = my_vehicle(ped);
    if (!v.a) {
        _snprintf_s(note, n, _TRUNCATE, "Get in a vehicle first");
        return;
    }
    uint32_t h = cu.part[i];
    if (k < 0) {
        vp_part(N_VI_APPLY_VEHICLE_STYLE, v, h);
    } else {
        uint32_t cur = vp_installed(v, vp_slots[k].hash);
        if (cur != h) {
            if (cur) vp_part(N_VI_REMOVE_TRACKER, v, cur);
            vp_part(N_VI_ADD_VEHICLE_PART, v, h);
        }
        log_printf("vparts: Customize: slot %s %08x -> %08x", vp_slots[k].name, cur, h);
    }
    _snprintf_s(note, n, _TRUNCATE, "%s", cu.pname[i]);
}

static void cu_tick(nat_ref ped, ULONGLONG now) {
    int pg = menu_current_page();
    if (pg != cu.last_page) {
        int from = cu.last_page;
        cu.last_page = pg;
        if (pg == PG_CUSTOMIZE && from != PG_CUST_SLOTS && from != PG_CUST_PARTS) {
            InterlockedExchange(&cu.slots_ready, 0);
            cu_read_slots(ped);
            menu_refill(PG_CUSTOMIZE);
        }
        if (pg == PG_CUST_PARTS) {
            InterlockedExchange(&cu.parts_for, CU_NONE);
            cu_read_parts(ped, menu_page_arg(PG_CUST_PARTS));
            menu_refill(PG_CUST_PARTS);
        }
    }
    /* Max out nearby: one vehicle per frame. */
    if (cu.nb_on) {
        if (cu.nnb == 0) {
            char m[48];
            cu.nb_on = 0;
            _snprintf_s(m, sizeof m, _TRUNCATE, "Maxed out: %d cars", cu.nbdone);
            menu_note(m);
            log_printf("max out nearby: %d cars", cu.nbdone);
        } else {
            nat_ref c = cu.nb[--cu.nnb];
            if (exists(c) && vp_customize(c, 2) >= 0) cu.nbdone++;
        }
    }
    /* Delay 170 ms after spawn (3 s if Random style is also on). */
    if (!same(vs.made, cu.last_made)) {
        cu.last_made = vs.made;
        /* Always clear pending timer on a new spawn when the option is off. */
        cu.cust_at = vs.made.a && cu.cust >= 0 && menu_get(PG_SPAWN_OPT, cu.cust)
                         ? now + (vp.rand >= 0 && menu_get(PG_SPAWN_OPT, vp.rand) ? 3000 : 170)
                         : 0;
    }
    if (cu.cust_at && now >= cu.cust_at) {
        cu.cust_at = 0;
        if (exists(vs.made)) {
            cu.cust_added = vp_customize(vs.made, 1);
            cu.cust_fitted = 0;
            for (int k = 0; k < VP_SLOTS; k++)
                if (cu.pick[k] && vp_installed(vs.made, vp_slots[k].hash) == cu.pick[k]) cu.cust_fitted++;
            log_printf("vparts: spawn customized: %d parts put on", cu.cust_added);
        }
    }
}

static void cu_init(void) {
    cu.allparts = find(PG_VEHICLE, "All parts (modded)");
    cu.maxnb = find(PG_VEHICLE, "Max out nearby cars (chrome)");
    cu.cust = find(PG_SPAWN_OPT, "Spawn customized");
    menu_set_fill(PG_CUSTOMIZE, fill_customize);
    menu_set_fill_subs(PG_CUSTOMIZE, fill_customize_sub);
    menu_set_fill(PG_CUST_SLOTS, fill_cust_slots);
    menu_set_fill_subs(PG_CUST_SLOTS, fill_cust_slots_sub);
    menu_set_fill(PG_CUST_PARTS, fill_cust_parts);
}

/* Remove vehicle tracker part (slot 0x8c570222) every 15 frames. */
static void notracker_tick(nat_ref ped) {
    static int logged;
    if (ticks % 15 != 7 || r.v_notracker < 0 || !menu_get(PG_VEHICLE, r.v_notracker)) return;
    nat_ref v = my_vehicle(ped);
    if (!v.a) return;
    uint32_t part = vp_installed(v, 0x8c570222u);
    if (!part) return;
    vp_part(N_VI_REMOVE_TRACKER, v, part);
    if (logged < 4) logged++, log_printf("features: tracker %08x removed from %llx", part, (unsigned long long)v.a);
}
