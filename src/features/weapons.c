/* Part of features.c, compiled only through it: Give weapon, Weapon Editor, Weapon Inventory, No recoil, Rapid fire, Aimbot. */
static int fill_weapons(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= WEAPON_CATS) return 0;
    const list_cat *c = &weapon_cats[arg];
    for (int i = 0; i < c->count && i < 64; i++) weap_labels[i] = weapons[c->first + i].name;
    *title = c->name;
    *labels = weap_labels;
    *base = c->first;
    return c->count < 64 ? c->count : 64;
}

/* VI_GIVE_ITEM_TO_PED_ASYNC(ped, 48-byte item block, ...): nativedb puts the
 * item hash at +0x10, count +0x18, -1 +0x1C, 0xE4DF46D5 +0x24, a flag +0x28.
 * The handler copies the block from cells 2..7 (inline, not a pointer),
 * then a cancellation token (cell 8) and a task type (cell 9). Weapons and
 * inventory items (food, drinks, armour) go through the same native. */
static uint64_t item_give_type = ASYNC_RESULT_TYPE;
static uint32_t item_give_reason = 0xe4df46d5u;
static uint64_t item_give(nat_ref ped, uint32_t h, uint32_t count) {
    uint64_t a[10] = {ped.a, ped.b};
    uint8_t *blk = (uint8_t *)&a[2];
    /* The request builder (0x192da80, called from the handler through
     * 0x192ce10) reads +0x18 as an amount mode, a switch over 0..4: 0 the
     * item's default amount times +0x1C, 1 exactly +0x1C, 2..4 other
     * sources. nativedb's "count +0x18, -1 +0x1C" so asked for exactly -1
     * of the item (with count 1): mode 1 and the count at +0x1C instead. */
    uint32_t mode = 1, k = item_give_reason;
    memcpy(blk + 0x10, &h, 4);
    memcpy(blk + 0x18, &mode, 4);
    memcpy(blk + 0x1c, &count, 4);
    memcpy(blk + 0x24, &k, 4);
    blk[0x28] = 1;
    a[9] = item_give_type; /* cell 8: pointer to a cancellation token, none */
    return nat_call(N_VI_GIVE_ITEM_TO_PED_ASYNC, a, 10, NULL);
}

/* The count native takes an inventory id (the player's comes from
 * _INVENTORY_GET_INVENTORY_ID_FROM_PED), not a fixed 1. */
static int item_count(uint32_t h) {
    nat_ref me = nat_player_ped();
    uint64_t inv = nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){me.a, me.b}, 2, NULL) & 0xffffffffu;
    return (int)nat_call(N_INVENTORY_GET_ITEM_COUNT, (uint64_t[3]){inv, h, 0}, 3, NULL);
}

static void weapon_give(nat_ref ped, int idx, char *note, size_t n) {
    if (idx < 0 || idx >= WEAPON_COUNT) return;
    uint32_t h = weapons[idx].hash;
    if (has_weapon(ped, h)) {
        _snprintf_s(note, n, _TRUNCATE, "Already have %s", weapons[idx].name);
        return;
    }
    uint64_t r = item_give(ped, h, 1);
    log_printf("features: give %s %08x -> %llx", weapons[idx].name, h, (unsigned long long)r);
    _snprintf_s(note, n, _TRUNCATE, "Giving %s...", weapons[idx].name);
}

/* --- Weapon Editor (held gun): pages 0x64, 0x6b (one kind), 0x65 (one slot) ---
 * As the PS5 (menu_main.c ~10320-11000, menu_00145864.c FUN_001470e8..wed_00147a29,
 * menu_0014f476.c FUN_0014fab9 / FUN_00153f97 / ui_fitted_001540dd):
 *  - the held gun's GUID from GET_PED_WEAPON_GUID_AT_ATTACH_POINT; its item
 *    definition from the game's item registry (PS5 0xe0edb10, Xbox image +
 *    0xabb75a0: +0x58 entries of 0x68 sorted by hash, u16 count +0x60, the
 *    definition at entry +8); the definition's slot list (+0x18, 12-byte
 *    entries, u16 count +0x20) has the kit slot (s16 +4 == -1);
 *  - the kit item fitted in that slot (inventory natives), then the kit's own
 *    slots; every item whose definition lists a slot (+0x28 u32s, u16 count
 *    +0x30, 1..16) can go in it;
 *  - names from the registry's item info (+0x110 entries of 0x30, u16 count
 *    +0x118; attributes 0x73186832 label, 0xdca6e6 colour) and the game text;
 *  - fitting: an owned item is equipped (_INVENTORY_EQUIP_ITEM_WITH_GUID),
 *    a new one is made by an inventory transaction; a single-item slot first
 *    has its item taken out; then the gun is put away and drawn again;
 *  - "Max out" picks the rarest part (registry PS5 0xe0f0030, Xbox
 *    0xabb9aa8: +0x30 entries of 0x28, value record 0x7c407083). */
#include "data/wed_data.h"
#define PG_WED 0x64
#define PG_WED_ITEMS 0x65
#define PG_WED_GROUP 0x6b
#define WED_ITEM_REG 0xabb75a0
#define WED_RARITY_REG 0xabb9aa8
#define WED_SLOTS 40
#define WED_ITEMS 136
#define WED_VAL 0x300000  /* page 0x64 rows */
#define WED_IVAL 0x310000 /* page 0x65 rows */
#define WED_UNARMED 0xa2719263u

static uint32_t joaat_part(uint32_t h, const char *s);
static uint32_t joaat_end(uint32_t h);

typedef struct wed_slot {
    uint32_t slot, cur, last, best_item, best;
    int count;
    const char *label;
    char row[64]; /* "Label: current" */
    uint8_t kind, order, allow_none, group, removable;
} wed_slot;

static struct {
    volatile LONG state; /* 0 to read, 1 ready, -1 message */
    char msg[64];
    nat_ref ped;
    uint32_t weapon, kit, inv;
    uint8_t wguid[16], kguid[16];
    int n;
    wed_slot s[WED_SLOTS];
    char wrow[80];
    int nrows;
    const char *rows[WED_SLOTS + 8];
    int rowto[WED_SLOTS + 8], rowarg[WED_SLOTS + 8]; /* page (-1 action), arg */
    /* page 0x6b */
    const char *grow[WED_SLOTS];
    int gslot[WED_SLOTS], ngrow, gkind;
    /* page 0x65 */
    volatile LONG items_for; /* slot index the list is for, -1 none */
    int nitems, none_row;
    uint32_t item[WED_ITEMS];
    char iname[WED_ITEMS + 1][64];
    const char *iptr[WED_ITEMS + 1];
    /* fitting */
    int q[WED_SLOTS][2], nq, qi, sent, phase;
    unsigned since;
    int last_page;
    unsigned next_check;
} wd = {.items_for = -1};

static uint64_t wd_p(uintptr_t a) { uint64_t v = 0; mem_read(a, &v, 8); return v; }
static uint32_t wd_u32(uintptr_t a) { uint32_t v = 0; mem_read(a, &v, 4); return v; }
static uint16_t wd_u16(uintptr_t a) { uint16_t v = 0; mem_read(a, &v, 2); return v; }

/* FUN_001470e8: the item's definition, 0 when unknown */
static uintptr_t wed_def(uint32_t hash) {
    uintptr_t reg = wd_p(game_base + WED_ITEM_REG), arr = reg ? wd_p(reg + 0x58) : 0;
    int lo = 0, hi = arr ? wd_u16(reg + 0x60) - 1 : -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t h = wd_u32(arr + (uintptr_t)mid * 0x68);
        if (h == hash) return wd_p(arr + (uintptr_t)mid * 0x68 + 8);
        if (hash < h) hi = mid - 1;
        else lo = mid + 1;
    }
    return 0;
}

/* FUN_0014767a: the item's text label hash, and its colour's in *colour */
static uint32_t wed_info(uint32_t hash, uint32_t *colour) {
    uintptr_t reg = wd_p(game_base + WED_ITEM_REG), arr = reg ? wd_p(reg + 0x110) : 0;
    int lo = 0, hi = arr ? wd_u16(reg + 0x118) - 1 : -1;
    uint32_t label = 0;
    *colour = 0;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uintptr_t e = arr + (uintptr_t)mid * 0x30;
        uint32_t h = wd_u32(e);
        if (h == hash) {
            uintptr_t at = wd_p(e + 0x10);
            uint32_t n = wd_u32(e + 0x18) & 0xffff;
            if (n > 16) n = 16;
            for (uint32_t i = 0; at && i < n; i++) {
                uint8_t rec[0x18];
                if (!mem_read(at + i * 0x18, rec, sizeof rec) || !*(int16_t *)(rec + 0x10)) continue;
                uint32_t key = *(uint32_t *)rec;
                uintptr_t vp = *(uint64_t *)(rec + 8);
                if (key == 0xdca6e6) *colour = wd_u32(vp);
                else if (key == 0x73186832) label = wd_u32(vp);
            }
            return label;
        }
        if (hash < h) hi = mid - 1;
        else lo = mid + 1;
    }
    return 0;
}

/* FUN_0014759b: how good a part is (0 unknown) */
static uint32_t wed_rarity(uint32_t hash) {
    uintptr_t reg = wd_p(game_base + WED_RARITY_REG), arr = reg ? wd_p(reg + 0x30) : 0;
    int lo = 0, hi = arr ? wd_u16(reg + 0x38) - 1 : -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uintptr_t e = arr + (uintptr_t)mid * 0x28;
        uint32_t h = wd_u32(e);
        if (h == hash) {
            uintptr_t o = wd_p(e + 0x18);
            if (!o || !wd_u16(e + 0x20)) return 0;
            uintptr_t p = wd_p(o + 0x10);
            return p && wd_u32(p) == 0x7c407083 ? wd_u32(p + 4) : 0;
        }
        if (hash < h) hi = mid - 1;
        else lo = mid + 1;
    }
    return 0;
}

static uint32_t wed_alias(uint32_t item) {
    for (int i = 0; i < 120; i++)
        if (wed_alias_tab[i][0] == item) return wed_alias_tab[i][1];
    return item;
}

static int wed_children(const uint8_t *guid, uint32_t slot) {
    int n = (int)nat_call(N_INVENTORY_GET_CHILDREN_IN_SLOT_COUNT,
                          (uint64_t[3]){wd.inv, (uint64_t)(uintptr_t)guid, slot}, 3, NULL);
    return n < 0 ? 0 : n > 32 ? 32 : n;
}

/* out: 64 bytes, +0 the item's GUID, +0x10 its hash, +0x28 bit 0 fitted */
static int wed_child(const uint8_t *guid, uint32_t slot, int i, uint8_t *out) {
    memset(out, 0, 64);
    return (int)(nat_call(N_INVENTORY_GET_ITEM_IN_SLOT,
                          (uint64_t[5]){wd.inv, (uint64_t)(uintptr_t)guid, slot, (uint64_t)i, (uint64_t)(uintptr_t)out},
                          5, NULL) & 1);
}

/* FUN_0014719f: the fitted item in a slot (hash, 0 none), its record in rec */
static uint32_t wed_fitted(const uint8_t *guid, uint32_t slot, uint8_t *rec) {
    uint8_t out[64];
    int n = wed_children(guid, slot);
    for (int i = 0; i < n; i++)
        if (wed_child(guid, slot, i, out) && (out[0x28] & 1)) {
            if (rec) memcpy(rec, out, 64);
            return *(uint32_t *)(out + 0x10);
        }
    return 0;
}

static void wed_equip(const uint8_t *rec, int on) {
    static uint8_t buf[16];
    memcpy(buf, rec, 16);
    nat_call(N_INVENTORY_EQUIP_ITEM_WITH_GUID, (uint64_t[4]){wd.inv, (uint64_t)(uintptr_t)buf, (uint64_t)on, 0x5a6c39d},
             4, NULL);
}

/* wed_00147a29: makes `item` in `slot` of the kit (rec NULL), or takes out the
 * item `rec` describes. 1 when the game took the request. */
static int wed_tx(const uint8_t *rec, uint32_t item, uint32_t slot) {
    static uint8_t head[0x30], buf[0x50], d_remove[32], d_create[32];
    memcpy(d_remove, wed_tx_remove, 32);
    memcpy(d_create, wed_tx_create, 32);
    memset(head, 0, sizeof head);
    memset(buf, 0, sizeof buf);
    *(uint32_t *)(buf + 8) = 0x5a6c39d;
    *(uint32_t *)(buf + 0x28) = 1;
    if (!rec) {
        *(uint64_t *)buf = (uint64_t)(uintptr_t)d_create;
        *(uint32_t *)(buf + 0x24) = item;
        memcpy(buf + 0x2c, wd.kguid, 16);
        *(uint32_t *)(buf + 0x3c) = slot;
    } else {
        *(uint64_t *)buf = (uint64_t)(uintptr_t)d_remove;
        *(uint32_t *)(buf + 0x14) = *(const uint32_t *)(rec + 0x10);
        memcpy(buf + 0x18, rec, 16);
    }
    *(uint64_t *)(head + 8) = 0x100000001ull;
    *(uint64_t *)(head + 0x10) = 8;
    *(uint64_t *)(head + 0x28) = (uint64_t)(uintptr_t)buf;
    uint32_t check = (uint32_t)nat_call(N_INVENTORY_TX_CHECK, (uint64_t[3]){wd.inv, (uint64_t)(uintptr_t)head, 0}, 3, NULL);
    if (!check) {
        uint64_t t = nat_call(N_INVENTORY_TX_BEGIN, (uint64_t[3]){wd.inv, 0x5a6c39d, (uint64_t)-1}, 3, NULL);
        if (t < 0xf) {
            if ((int32_t)nat_call(N_INVENTORY_TX_ADD, (uint64_t[3]){t, (uint64_t)(uintptr_t)buf, 0}, 3, NULL) >= 0) {
                nat_call(N_INVENTORY_TX_COMMIT, (uint64_t[3]){t, 0, 0}, 3, NULL);
                return 1;
            }
            nat_call(N_INVENTORY_TX_CANCEL, (uint64_t[3]){t, 0, 0}, 3, NULL);
        }
    }
    log_printf("features: wed: %s %08x refused (check %x)", rec ? "remove" : "add", rec ? *(const uint32_t *)(rec + 0x10) : item,
               check);
    return 0;
}

/* FUN_0014725b: every item that fits slot `only` (-1 all): mode 0 counts
 * (s.count, s.last), 1 keeps the rarest kind-0 part (s.best_item), 2 lists
 * slot `only`'s items in wd.item. */
static void wed_walk(int mode, int only) {
    uintptr_t reg = wd_p(game_base + WED_ITEM_REG), arr = reg ? wd_p(reg + 0x58) : 0;
    int n = arr ? wd_u16(reg + 0x60) : 0;
    if (!n) return;
    uint8_t *all = HeapAlloc(GetProcessHeap(), 0, (size_t)n * 0x68);
    if (!all) return;
    if (!mem_read(arr, all, (size_t)n * 0x68)) n = 0;
    for (int e = 0; e < n; e++) {
        uint32_t hash = *(uint32_t *)(all + e * 0x68);
        uintptr_t def = *(uint64_t *)(all + e * 0x68 + 8);
        if (!def || (def & 7)) continue;
        uint16_t c = wd_u16(def + 0x30);
        if (c < 1 || c > 16) continue;
        uint32_t list[16];
        uintptr_t lp = wd_p(def + 0x28);
        if (!lp || !mem_read(lp, list, c * 4u)) continue;
        for (int k = 0; k < c; k++)
            for (int j = only < 0 ? 0 : only; j < (only < 0 ? wd.n : only + 1); j++) {
                wed_slot *s = &wd.s[j];
                if (list[k] != s->slot) continue;
                uint32_t col;
                if (s->kind == 1 && !wed_info(hash, &col)) continue;
                if (s->order == 200 && wed_alias(hash) == hash) continue;
                if (mode == 0) s->count++, s->last = hash;
                else if (mode == 1) {
                    if (s->kind == 0 && s->group) {
                        uint32_t r = wed_rarity(hash);
                        if (r > s->best) s->best = r, s->best_item = hash;
                    }
                } else if (wd.nitems < WED_ITEMS) {
                    wd.item[wd.nitems++] = hash;
                }
            }
    }
    HeapFree(GetProcessHeap(), 0, all);
}

static const char *wed_text(uint32_t label) {
    const char *t = label ? text_label(label) : NULL;
    return t && t[0] ? t : NULL;
}

/* ui_fitted_001540dd / FUN_00147788: a part's name */
static void wed_name(const wed_slot *s, uint32_t item, int index, char *out, size_t n) {
    out[0] = 0;
    uint32_t disp = wed_alias(item), col = 0, label = wed_info(disp, &col);
    if (s->order == 114) { /* Wood: "oil_"/"varnish_" + laminate/maple/walnut + _0N */
        static const char *const woods[3] = {"laminate_0", "maple_0", "walnut_0"}, *const wn[3] = {"Birch", "Maple", "Walnut"};
        static const uint32_t wl[3] = {0x2bf46a35, 0x1c8bce9c, 0xb1f11b50};
        uint32_t base = joaat_part(0, "weapondeco_material_wood_");
        for (int f = 0; f < 2 && !out[0]; f++)
            for (int w = 0; w < 3 && !out[0]; w++)
                for (char d = '1'; d <= '5'; d++) {
                    char dd[2] = {d, 0};
                    if (joaat_end(joaat_part(joaat_part(joaat_part(base, f ? "varnish_" : "oil_"), woods[w]), dd)) == item) {
                        const char *t = wed_text(wl[w]);
                        _snprintf_s(out, n, _TRUNCATE, "%s ", t ? t : wn[w]);
                        break;
                    }
                }
    }
    const char *t = wed_text(label);
    if (t) {
        strcat_s(out, n, t);
        if (disp == item) {
            if (!col && s->kind == 2) {
                uint32_t b = joaat_part(0, "weapondeco_material_");
                for (int i = 0; i < 6; i++)
                    if (joaat_end(joaat_part(joaat_part(b, wed_satin[i]), "_finish_coatrez_metallic_satin")) == item)
                        col = 0x112431ec;
            }
            const char *c = wed_text(col);
            if (c) {
                strcat_s(out, n, " (");
                strcat_s(out, n, c);
                strcat_s(out, n, ")");
            }
        }
        return;
    }
    for (int i = 0; i < 3; i++)
        if (wed_finish_names[i].item == item) {
            strcat_s(out, n, wed_finish_names[i].name);
            return;
        }
    static const char *const cross[9] = {"crosshair_01", "crosshair_02", "dot_01", "dot_02", "holo_01",
                                         "holo_02", "holo_03", "holo_04", "dot_character_tyrone_01"};
    static const char *const tints[6] = {"blue", "cyan", "green", "orange", "pink", "yellow"};
    uint32_t rb = joaat_part(0, "weapondeco_material_opticreticle_");
    for (int i = 0; i < 9; i++) {
        uint32_t h = joaat_part(joaat_part(rb, cross[i]), "_tint_");
        for (int c = 0; c < 6; c++)
            if (joaat_end(joaat_part(h, tints[c])) == item) {
                char nm[32];
                if (i == 8) strcpy_s(nm, sizeof nm, "Tyrone's dot");
                else {
                    const char *u = strchr(cross[i], '_');
                    _snprintf_s(nm, sizeof nm, _TRUNCATE, "%.*s %c", (int)(u - cross[i]), cross[i], u[2]);
                    nm[0] = (char)(nm[0] - 32);
                }
                char tc[12];
                strcpy_s(tc, sizeof tc, tints[c]);
                tc[0] = (char)(tc[0] - 32);
                _snprintf_s(out + strlen(out), n - strlen(out), _TRUNCATE, "%s (%s)", nm, tc);
                return;
            }
    }
    if (index < 0) strcat_s(out, n, "Fitted");
    else _snprintf_s(out + strlen(out), n - strlen(out), _TRUNCATE, "%s %d", s->label, index + 1);
}

static const char *wed_weapon_name(uint32_t h) {
    for (int i = 0; i < WEAPON_COUNT; i++)
        if (weapons[i].hash == h) return weapons[i].name;
    return NULL;
}

static void wed_fail(const char *m) {
    strcpy_s(wd.msg, sizeof wd.msg, m);
    wd.n = 0;
    InterlockedExchange(&wd.state, -1);
}

/* Reads the held gun's slots (the PS5's "wed: spec %x kit %x slots %d"). */
static void wed_read(nat_ref ped) {
    InterlockedExchange(&wd.state, 0); /* the fills show "Reading..." meanwhile */
    InterlockedExchange(&wd.items_for, -1);
    wd.ped = ped;
    wd.weapon = current_weapon(ped);
    if (!wd.weapon || wd.weapon == WED_UNARMED || wd.weapon == 0x5595784fu) { wed_fail("Hold a gun to edit it"); return; }
    if (!game_base) { wed_fail("Not available in this build"); return; }
    wd.inv = (uint32_t)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    memset(wd.wguid, 0, 16);
    if (!(nat_call(N_GET_PED_WEAPON_GUID_AT_ATTACH_POINT,
                   (uint64_t[5]){ped.a, ped.b, (uint64_t)(uintptr_t)wd.wguid, 0, 0}, 5, NULL) & 1))
        { wed_fail("Hold a gun to edit it"); return; }
    uintptr_t def = wed_def(wd.weapon);
    uint32_t kit_slot = 0;
    if (def) {
        uintptr_t sl = wd_p(def + 0x18);
        int c = wd_u16(def + 0x20);
        if (c > 8) c = 8;
        for (int i = 0; sl && i < c && !kit_slot; i++)
            if ((int16_t)wd_u16(sl + i * 12 + 4) == -1) kit_slot = wd_u32(sl + i * 12);
    }
    uint8_t rec[64];
    wd.kit = kit_slot ? wed_fitted(wd.wguid, kit_slot, rec) : 0;
    log_printf("features: wed: weapon %08x def %llx kit slot %08x kit %08x inv %u", wd.weapon, (unsigned long long)def,
               kit_slot, wd.kit, wd.inv);
    if (!wd.kit) { wed_fail(def ? "This gun has no parts to change" : "Gun not found in the item registry"); return; }
    memcpy(wd.kguid, rec, 16);
    uintptr_t kd = wed_def(wd.kit), sl = kd ? wd_p(kd + 0x18) : 0;
    int c = kd ? wd_u16(kd + 0x20) : 0;
    if (c > WED_SLOTS) c = WED_SLOTS;
    const char *base = NULL;
    for (int i = 0; i < (int)(sizeof wed_bases / sizeof *wed_bases); i++)
        if (wed_bases[i].weapon == wd.weapon) base = wed_bases[i].base;
    uint32_t pre = base ? joaat_part(joaat_part(joaat_part(0, "slotid_weaponmod_"), base), "_") : 0;
    wd.n = 0;
    for (int i = 0; sl && i < c; i++) {
        wed_slot *s = &wd.s[wd.n];
        memset(s, 0, sizeof *s);
        s->slot = wd_u32(sl + i * 12);
        if (!s->slot) continue;
        s->removable = (int16_t)wd_u16(sl + i * 12 + 4) == -1;
        s->kind = 3, s->label = "Signature", s->allow_none = 1, s->order = 200;
        s->cur = wed_fitted(wd.kguid, s->slot, NULL);
        for (int k = 0; k < 18; k++)
            if (wed_named[k].slot == s->slot) s->kind = wed_named[k].kind, s->label = wed_named[k].label, s->order = (uint8_t)(100 + k);
        for (int p = 0; base && s->order == 200 && p < 33; p++) {
            uint32_t h = joaat_part(pre, wed_parts[p].suffix);
            if (joaat_end(h) == s->slot || joaat_end(joaat_part(h, "_default")) == s->slot) {
                s->kind = 0, s->label = wed_parts[p].label, s->order = (uint8_t)p, s->group = wed_parts[p].group;
                s->allow_none = !s->cur || ((0x27e4180du >> p) & 1);
            }
        }
        wd.n++;
    }
    wed_walk(0, -1);
    /* keep slots with a choice, sorted the PS5's way */
    int m = 0;
    for (int i = 0; i < wd.n; i++) {
        wed_slot s = wd.s[i];
        if (!s.count || (s.count == 1 && !s.allow_none && s.cur == s.last)) continue;
        int j = m++;
        while (j > 0 && wd.s[j - 1].order > s.order) wd.s[j] = wd.s[j - 1], j--;
        wd.s[j] = s;
    }
    wd.n = m;
    for (int i = 0; i < wd.n; i++) {
        char nm[48];
        if (wd.s[i].cur) wed_name(&wd.s[i], wd.s[i].cur, -1, nm, sizeof nm);
        else strcpy_s(nm, sizeof nm, "None");
        _snprintf_s(wd.s[i].row, sizeof wd.s[i].row, _TRUNCATE, "%s: %s", wd.s[i].label, nm);
    }
    /* page 0x64 rows (FUN_0014fab9) */
    const char *wn = wed_weapon_name(wd.weapon);
    char hx[12];
    _snprintf_s(hx, sizeof hx, _TRUNCATE, "%08x", wd.weapon);
    _snprintf_s(wd.wrow, sizeof wd.wrow, _TRUNCATE, "Weapon: %s", wn ? wn : hx);
    static const char *const groups[3] = {"Attachments", "Colours", "Finishes"};
    int r = 0, seen = 0, any = 0;
    wd.rows[r] = wd.wrow, wd.rowto[r] = -1, wd.rowarg[r++] = 0;
    for (int i = 0; i < wd.n; i++) {
        int k = wd.s[i].kind;
        any |= k != 0;
        if (k == 3) wd.rows[r] = wd.s[i].row, wd.rowto[r] = PG_WED_ITEMS, wd.rowarg[r++] = i;
        else if (!(seen & 1 << k)) seen |= 1 << k, wd.rows[r] = groups[k], wd.rowto[r] = PG_WED_GROUP, wd.rowarg[r++] = k;
    }
    if (any) wd.rows[r] = "Reset look to stock", wd.rowto[r] = -1, wd.rowarg[r++] = 1;
    wd.rows[r] = "Max out (best parts)", wd.rowto[r] = -1, wd.rowarg[r++] = 2;
    wd.rows[r] = "Max out + gold", wd.rowto[r] = -1, wd.rowarg[r++] = 3;
    wd.nrows = r;
    log_printf("features: wed: kit %08x, %d slots with a choice", wd.kit, wd.n);
    if (!wd.n) { wed_fail("No parts for this gun"); return; }
    InterlockedExchange(&wd.state, 1);
}

/* page 0x65: the parts for slot k, "None" first when the slot may be empty */
static void wed_read_items(int k) {
    wd.nitems = 0;
    wed_walk(2, k);
    wed_slot *s = &wd.s[k];
    /* names, then alphabetical (the PS5 sorts its list by name) */
    for (int i = 0; i < wd.nitems; i++) wed_name(s, wd.item[i], i, wd.iname[i + 1], sizeof wd.iname[0]);
    for (int i = 1; i < wd.nitems; i++) {
        char t[64];
        uint32_t h = wd.item[i];
        strcpy_s(t, sizeof t, wd.iname[i + 1]);
        int j = i;
        while (j > 0 && _stricmp(wd.iname[j], t) > 0) {
            strcpy_s(wd.iname[j + 1], sizeof wd.iname[0], wd.iname[j]);
            wd.item[j] = wd.item[j - 1];
            j--;
        }
        strcpy_s(wd.iname[j + 1], sizeof wd.iname[0], t);
        wd.item[j] = h;
    }
    for (int i = 0; i < wd.nitems; i++)
        if (wd.item[i] == s->cur) strcat_s(wd.iname[i + 1], sizeof wd.iname[0], "  (current)");
    wd.none_row = s->allow_none;
    _snprintf_s(wd.iname[0], sizeof wd.iname[0], _TRUNCATE, s->cur ? "None" : "None  (current)");
    for (int i = 0; i <= wd.nitems; i++) wd.iptr[i] = wd.iname[i];
    InterlockedExchange(&wd.items_for, k);
}

static const char *wed_wait_row[1];
static int fill_wed(int arg, const char **title, const char *const **labels, int *base) {
    (void)arg, (void)title;
    if (wd.state == 1) {
        *labels = wd.rows, *base = WED_VAL;
        return wd.nrows;
    }
    wed_wait_row[0] = wd.state < 0 ? wd.msg : "Reading...";
    *labels = wed_wait_row, *base = -1000000;
    return 1;
}
static int fill_wed_sub(int arg, int row, int *sub_arg) {
    (void)arg;
    if (wd.state != 1 || row < 0 || row >= wd.nrows) return -1;
    *sub_arg = wd.rowarg[row];
    return wd.rowto[row];
}
static int fill_wed_group(int arg, const char **title, const char *const **labels, int *base) {
    static const char *const groups[3] = {"Attachments", "Colours", "Finishes"};
    wd.ngrow = 0;
    for (int i = 0; wd.state == 1 && i < wd.n; i++)
        if (wd.s[i].kind == arg) wd.grow[wd.ngrow] = wd.s[i].row, wd.gslot[wd.ngrow++] = i;
    if (arg >= 0 && arg < 3) *title = groups[arg];
    if (!wd.ngrow) {
        wed_wait_row[0] = "Nothing to change";
        *labels = wed_wait_row, *base = -1000000;
        return 1;
    }
    *labels = wd.grow, *base = -1000000;
    return wd.ngrow;
}
static int fill_wed_group_sub(int arg, int row, int *sub_arg) {
    (void)arg;
    if (row < 0 || row >= wd.ngrow) return -1;
    *sub_arg = wd.gslot[row];
    return PG_WED_ITEMS;
}
static int fill_wed_items(int arg, const char **title, const char *const **labels, int *base) {
    if (wd.state == 1 && arg >= 0 && arg < wd.n) *title = wd.s[arg].label;
    if (wd.items_for == arg && wd.state == 1) {
        if (wd.none_row) {
            *labels = wd.iptr, *base = WED_IVAL;
            return wd.nitems + 1;
        }
        *labels = wd.iptr + 1, *base = WED_IVAL + 1;
        return wd.nitems;
    }
    wed_wait_row[0] = wd.state < 0 ? wd.msg : "Reading...";
    *labels = wed_wait_row, *base = -1000000;
    return 1;
}

static void wed_queue(int slot, uint32_t item) {
    if (wd.nq < WED_SLOTS) wd.q[wd.nq][0] = slot, wd.q[wd.nq++][1] = (int)item;
}

/* A row on 0x64 or 0x65 picked. */
static void wed_event(const menu_event *e, char *note, size_t n) {
    if (wd.state != 1 || wd.nq) {
        if (wd.nq) _snprintf_s(note, n, _TRUNCATE, "Busy fitting parts...");
        return;
    }
    wd.qi = wd.sent = wd.phase = 0;
    if (e->page == PG_WED_ITEMS) {
        int k = menu_page_arg(PG_WED_ITEMS), i = e->value - WED_IVAL - 1;
        if (k != wd.items_for || k < 0 || k >= wd.n || i >= wd.nitems) return;
        uint32_t item = i < 0 ? 0 : wd.item[i];
        if (item == wd.s[k].cur) {
            _snprintf_s(note, n, _TRUNCATE, "Already fitted");
            return;
        }
        wed_queue(k, item);
    } else {
        /* the event's value is WED_VAL + the row; the row's action is its arg */
        int row = e->value - WED_VAL;
        if (row < 0 || row >= wd.nrows || wd.rowto[row] != -1) return;
        int code = wd.rowarg[row];
        if (code < 1 || code > 3) return;
        for (int k = 0; k < wd.n; k++) {
            wed_slot *s = &wd.s[k];
            if (code == 1) {
                if (s->removable && s->cur) wed_queue(k, 0);
                continue;
            }
            s->best_item = s->cur, s->best = s->cur ? wed_rarity(s->cur) : 0;
        }
        if (code > 1) {
            wed_walk(1, -1);
            for (int k = 0; k < wd.n; k++) {
                wed_slot *s = &wd.s[k];
                uint32_t t = s->best_item;
                if (code == 3) {
                    for (int g = 0; g < 6; g++)
                        if (wed_gold[g][0] == s->slot) t = wed_gold[g][1];
                    for (int g = 0; g < 7; g++)
                        if (wed_gold_clear[g] == s->slot) t = 0;
                    if (s->order == 200) t = 0;
                }
                if (t != s->cur) wed_queue(k, t);
            }
        }
    }
    {
        int ranked = 0;
        for (int k = 0; k < wd.n; k++) ranked += wd.s[k].best != 0;
        log_printf("features: wed: action on page 0x%x value %d: %d to change, %d slots ranked", e->page, e->value, wd.nq,
                   ranked);
    }
    _snprintf_s(note, n, _TRUNCATE, wd.nq ? "Fitting %d part%s..." : "Nothing to change", wd.nq, wd.nq == 1 ? "" : "s");
}

/* The fitting queue, one part at a time (menu_main.c ~10770). */
static void wed_apply_tick(nat_ref ped) {
    if (!wd.nq) return;
    if (wd.qi < wd.nq) {
        wed_slot *s = &wd.s[wd.q[wd.qi][0]];
        uint32_t want = (uint32_t)wd.q[wd.qi][1];
        uint8_t out[64], have[64], other[64];
        int got_have = 0, got_other = 0, c = wed_children(wd.kguid, s->slot);
        for (int i = 0; i < c; i++) {
            if (!wed_child(wd.kguid, s->slot, i, out)) continue;
            uint32_t h = *(uint32_t *)(out + 0x10);
            if (!want || h != want) {
                if (!s->removable || (out[0x28] & 1)) memcpy(other, out, 64), got_other = 1;
            } else {
                memcpy(have, out, 64), got_have = 1;
            }
        }
        if (!s->removable && got_other) {
            /* a single-part slot: take the old part out first */
            if (wd.sent != 1) {
                wd.sent = 1, wd.since = ticks;
                if (wed_tx(other, 0, 0)) return;
            } else if (ticks - wd.since < 150) {
                return;
            }
        } else if (got_have || !want) {
            if (got_other) wed_equip(other, 0);
            if (want && !(have[0x28] & 1)) wed_equip(have, 1);
            log_printf("features: wed: %s = %08x", s->label, want);
            wd.qi++, wd.sent = 0;
            return;
        } else {
            if (wd.sent != 2) {
                wd.sent = 2, wd.since = ticks;
                if (wed_tx(NULL, want, s->slot)) return;
            } else if (ticks - wd.since < 150) {
                return;
            }
        }
        log_printf("features: wed: %s %08x failed (sent %d)", s->label, want, wd.sent);
        menu_note("The game refused this item");
        wd.qi++, wd.sent = 0;
        return;
    }
    /* put the gun away and draw it again so the new parts show */
    if (wd.phase == 0) {
        wd.phase = 1, wd.since = ticks;
        return;
    }
    if (wd.phase == 1 && ticks - wd.since > 2) {
        nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){ped.a, ped.b, WED_UNARMED, 1, 0, 0, 0, 0}, 8, NULL);
        wd.phase = 2, wd.since = ticks;
        return;
    }
    if (wd.phase == 2 && ticks - wd.since > 8) {
        nat_call(N_SET_ALLOW_ANY_WEAPON_DROP, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL);
        nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){ped.a, ped.b, wd.weapon, 1, 0, 0, 0, 0}, 8, NULL);
        wd.nq = wd.qi = wd.phase = 0;
        wed_read(ped);
        menu_refill(PG_WED);
        menu_refill(PG_WED_GROUP);
        menu_refill(PG_WED_ITEMS);
        menu_note("Parts fitted");
    }
}

static void wed_tick(nat_ref ped) {
    wed_apply_tick(ped);
    int pg = menu_current_page();
    int was = wd.last_page;
    wd.last_page = pg;
    if (wd.nq) return;
    if (pg == PG_WED) {
        /* read on opening, and again when the held gun changes (PS5: every 90 frames) */
        if (was != PG_WED && was != PG_WED_GROUP && was != PG_WED_ITEMS) InterlockedExchange(&wd.state, 0);
        if (wd.state == 1 && ticks >= wd.next_check) {
            wd.next_check = ticks + 90;
            if (current_weapon(ped) != wd.weapon) InterlockedExchange(&wd.state, 0);
        }
        if (wd.state == 0) {
            wed_read(ped);
            menu_refill(PG_WED);
        }
    } else if (pg == PG_WED_ITEMS && wd.state == 1) {
        int k = menu_page_arg(PG_WED_ITEMS);
        if (k >= 0 && k < wd.n && wd.items_for != k) {
            wed_read_items(k);
            menu_refill(PG_WED_ITEMS);
        }
    }
}

/* Give weapon's 15th row, "Hidden weapons" (PS5 0x2f row 14 -> 0x30 with
 * category 14, FUN_0014c497): the weapons[] entries whose u32 at +4 of the
 * PS5 record (0x188a80) is 0. Their rows carry WEAPON_COUNT + k as the event
 * value; hidden_weapon() turns that back into a weapons[] index. */
#define WEAPON_CAT_HIDDEN WEAPON_CATS
static const int hidden_weapons[] = {53, 59, 60, 61, 109};
#define HIDDEN_N ((int)(sizeof hidden_weapons / sizeof *hidden_weapons))
static const char *hidden_labels[HIDDEN_N], *give_cat_labels[WEAPON_CATS + 1];

static int hidden_weapon(int value) {
    int k = value - WEAPON_COUNT;
    return k >= 0 && k < HIDDEN_N ? hidden_weapons[k] : value;
}

static int fill_weapons_all(int arg, const char **title, const char *const **labels, int *base) {
    if (arg != WEAPON_CAT_HIDDEN) return fill_weapons(arg, title, labels, base);
    for (int i = 0; i < HIDDEN_N; i++) hidden_labels[i] = weapons[hidden_weapons[i]].name;
    *title = "Hidden weapons";
    *labels = hidden_labels;
    *base = WEAPON_COUNT;
    return HIDDEN_N;
}

/* After Give weapon's own setup: adds the Hidden weapons row. */
static void all_objects_pages(void) {
    for (int i = 0; i < OBJ_CATS; i++) obj_cat_labels[i] = obj_cats[i].name;
    menu_set_page_subs_arg(PG_ALL_OBJ, obj_cat_labels, PG_ALL_OBJ_LIST, OBJ_CATS);
    menu_set_fill(PG_ALL_OBJ_LIST, fill_all_objects);
    for (int i = 0; i < WEAPON_CATS; i++) give_cat_labels[i] = weapon_cats[i].name;
    give_cat_labels[WEAPON_CATS] = "Hidden weapons";
    menu_set_page_subs_arg(PG_GIVE_CATS, give_cat_labels, PG_GIVE_LIST, WEAPON_CATS + 1);
    menu_set_fill(PG_GIVE_LIST, fill_weapons_all);
}

/* ==== Weapon Menu > Inventory 0xdc: Put moved weapons back, Remove all
 * weapons (reset owned) (`wi_*`; PS5 menu_00100000.c ~10350-10580,
 * FUN_00146aac / FUN_00146c3c / FUN_00146c0c / FUN_00146d78) ====
 * The ped's inventory (inv_of = PS5 FUN_0014083e) holds its items in an
 * array of pointers at inv +0x3b8, count u32 +0x3b4: the game's item
 * iterator reads them there (0x4f97250 `mov rcx,[rsi+0x3b8]`, 0x4f97192
 * `cmp eax,[rcx+0x3b4]`, used by native 0xD809B4AB263B9F59's 0x4ab38e0, the
 * PS5 0x71dc640 that walks inv+0x3b8). Item: GUID +0x20 / +0x28 (0x4ab3bdc),
 * definition +0x38 with the item hash at +8 (0x2ec0eb9 / 0x2ec0ec1), and its
 * location object at +0x48 (the item dtor 0xceff20 puts the location vtable
 * image+0x6396a20 back at +0x48; PS5 vtable 0xa7685f0): +0x50 holster index
 * (-1 none), +0x54, +0x58 who carries it (the inventory id when on you, 0 in
 * storage), +0x5c owner (0x2ec0ede compares +0x5c), +0x64 byte, +0x65 bits.
 * Moves and removes go through the inventory transaction natives (PS5
 * 0x6be23e0 check / 0x6be3b90 begin / 0x6be8eb0 add / 0x6be1f00 commit /
 * 0x6be3da0 cancel). The set-location op 0x86ba714288f9bb91 (PS5 0x18b830):
 * Xbox converter 0x3eaccd0 -> 0x1dcc7f0 reads record +8 reason, +0xc u64,
 * +0x14 GUID (script words), +0x24 byte, +0x28 the location (desc
 * 0xc71d41d80ab4970c, PS5 0x18b810, parsed by 0x5eff400: +8..+0x17 copied as
 * the location's +8 index / +0xc / +0x10 carrier / +0x14 owner, +0x1c float
 * * 255 into a byte, +0x24..+0x26 flag bits), the PS5 record layout. Remove
 * op 0x5c1d1191fbc36cf7 (PS5 0x18b850, = wed_tx_remove). */
static const struct {
    uint32_t rva;
    uint8_t n, b[12];
} wi_code[] = {
    {0x4f9725e, 7, {0x48, 0x8b, 0x8e, 0xb8, 0x03, 0x00, 0x00}},
    {0x4f97192, 6, {0x3b, 0x81, 0xb4, 0x03, 0x00, 0x00}},
    {0xceff20, 11, {0x48, 0x8d, 0x05, 0xf9, 0x6a, 0x6a, 0x05, 0x48, 0x89, 0x41, 0x48}},
    {0x2ec0eb9, 4, {0x48, 0x8b, 0x48, 0x38}},
    {0x2ec0ec1, 4, {0x48, 0x8d, 0x51, 0x08}},
    {0x2ec0ede, 3, {0x8b, 0x48, 0x5c}},
    {0x4ab3bdc, 8, {0x4c, 0x8b, 0x78, 0x20, 0x4c, 0x8b, 0x68, 0x28}},
    {0x3eaccf1, 10, {0x48, 0xb9, 0x91, 0xbb, 0xf9, 0x88, 0x42, 0x71, 0xba, 0x86}},
    {0x1dcc7f6, 12, {0x8b, 0x01, 0x48, 0x89, 0xd6, 0x48, 0x89, 0xcf, 0x89, 0x42, 0x10, 0xc6}},
    {0x1dcc805, 4, {0x48, 0x8b, 0x41, 0x04}},
    {0x1dcc81a, 3, {0x8a, 0x47, 0x1c}},
    {0x1dcc820, 4, {0x48, 0x8b, 0x57, 0x20}},
    {0x5eff40e, 10, {0x48, 0xbb, 0x0c, 0x97, 0xb4, 0x0a, 0xd8, 0x41, 0x1d, 0xc7}},
    {0x5eff452, 6, {0xc4, 0xc1, 0x7a, 0x10, 0x47, 0x1c}},
    {0x5eff467, 5, {0xc4, 0xc1, 0x78, 0x10, 0x47}},
    {0x5eff470, 4, {0x41, 0x8a, 0x4f, 0x25}},
    {0x5eff481, 4, {0x41, 0x8a, 0x57, 0x26}},
};
#define WI_LOC_VTABLE 0x6396a20u
#define WI_REASON 0x5a6c39du
/* The ammo type of each weapon record (PS5 0x188a80 + 28 * i + 0xc), for the
 * ammo pass of Remove all. */
static const uint32_t wi_ammo[WEAPON_COUNT] = {
    0x743d4f54u, 0x743d4f54u, 0x743d4f54u, 0x743d4f54u, 0x743d4f54u, 0x743d4f54u, 0x743d4f54u, 0x743d4f54u,
    0x64356159u, 0x64356159u, 0x64356159u, 0x64356159u, 0x64356159u, 0x6c7d23b8u, 0x6c7d23b8u, 0x6c7d23b8u,
    0x6c7d23b8u, 0x6c7d23b8u, 0x6c7d23b8u, 0x6c7d23b8u, 0x6c7d23b8u, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu,
    0x90083d3bu, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu, 0x90083d3bu,
    0x0d05319fu, 0x0d05319fu, 0x0d05319fu, 0x0d05319fu, 0x0d05319fu, 0x0d05319fu, 0x7bcb8955u, 0x7bcb8955u,
    0x7bcb8955u, 0x7bcb8955u, 0x0fbfda6fu, 0x4c98087bu, 0x4c98087bu, 0x4c98087bu, 0x4c98087bu, 0x4c98087bu,
    0x6aa1343fu, 0x6aa1343fu, 0x785b097bu, 0x57bd498fu, 0x96a68870u, 0x96a68870u, 0x57bd498fu, 0x9aaa64acu,
    0x2144350eu, 0x5633f9d5u, 0xf84b15c2u, 0x0d05319fu, 0x743d4f54u, 0x90083d3bu, 0x171f0cf9u, 0x7ee6caa1u,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x6d3194f3u, 0, 0, 0x6d3194f3u, 0, 0x6d3194f3u, 0x6d3194f3u, 0x03b11851u, 0, 0x6d3194f3u, 0,
    0, 0, 0, 0, 0x7e2caa45u, 0, 0,
};

static struct {
    int ok;               /* 0 unchecked, 1 code as expected, -1 off */
    int put;              /* PS5 DAT_001d0d8c: 1 from the row */
    int put_cur, put_n;   /* item cursor, weapons put back */
    uint32_t put_kept;    /* the melee weapon kept on you */
    int rem;              /* PS5 DAT_001d0da0: 1 items, 2 ammo */
    int rem_idx, rem_taken, rem_refused;
    uint8_t rem_done[(WEAPON_COUNT + 7) / 8];
    ULONGLONG next, armed_at;
    int last_put, last_rem; /* for the self-test */
} wi;

static int wi_code_ok(void) {
    if (!wi.ok) {
        wi.ok = 1;
        for (int i = 0; wi.ok > 0 && i < (int)(sizeof wi_code / sizeof *wi_code); i++) {
            uint8_t b[12];
            if (!mem_read(g_image_base + wi_code[i].rva, b, wi_code[i].n) || memcmp(b, wi_code[i].b, wi_code[i].n)) {
                log_printf("weap inv: code at 0x%x doesn't match, Put back / Remove all off", wi_code[i].rva);
                wi.ok = -1;
            }
        }
        if (wi.ok > 0 && !inv_fns_ok()) wi.ok = -1;
    }
    return wi.ok > 0;
}

/* PS5 FUN_00146d78: the weapon record index of an item hash, -1 none */
static int wi_index(uint32_t h) {
    for (int i = 0; i < WEAPON_COUNT; i++)
        if (weapons[i].hash == h) return i;
    return -1;
}

/* One inventory item, read: 0 when not a weapon-location item. */
typedef struct wi_item {
    uint64_t g0, g1;
    uint32_t hash, f54, carrier, owner;
    int32_t holster;
    uint8_t b64, b65;
} wi_item;
static int wi_read(uintptr_t inv, int i, wi_item *it) {
    uintptr_t arr = 0, p = 0, def = 0, vt = 0;
    uint8_t b[0x68];
    if (!mem_read(inv + 0x3b8, &arr, 8) || !arr || !mem_read(arr + 8ull * i, &p, 8) || !p || !mem_read(p, b, sizeof b))
        return 0;
    memcpy(&vt, b + 0x48, 8);
    if (vt != g_image_base + WI_LOC_VTABLE) return 0;
    memcpy(&def, b + 0x38, 8);
    if (!def || !mem_read(def + 8, &it->hash, 4)) return 0;
    memcpy(&it->g0, b + 0x20, 8), memcpy(&it->g1, b + 0x28, 8);
    memcpy(&it->holster, b + 0x50, 4), memcpy(&it->f54, b + 0x54, 4);
    memcpy(&it->carrier, b + 0x58, 4), memcpy(&it->owner, b + 0x5c, 4);
    it->b64 = b[0x64], it->b65 = b[0x65];
    return 1;
}
static int wi_count(uintptr_t inv) {
    uint32_t n = 0;
    if (!inv || !mem_read(inv + 0x3b4, &n, 4)) return 0;
    return n < 0x400 ? (int)n : 0x400;
}

/* PS5 FUN_00146c3c: check, begin, add, commit one op; 1 when the game took it */
static int wi_submit(uint32_t id, void *rec, uint32_t *check) {
    static uint8_t head[0x30];
    memset(head, 0, sizeof head);
    *(uint64_t *)(head + 8) = 0x100000001ull;
    *(uint64_t *)(head + 0x10) = 8;
    *(uint64_t *)(head + 0x28) = (uint64_t)(uintptr_t)rec;
    *check = (uint32_t)nat_call(N_INVENTORY_TX_CHECK, (uint64_t[3]){id, (uint64_t)(uintptr_t)head, 0}, 3, NULL);
    if (*check) return 0;
    uint64_t t = nat_call(N_INVENTORY_TX_BEGIN, (uint64_t[3]){id, WI_REASON, (uint64_t)-1}, 3, NULL);
    if (t >= 0xf) return 0;
    if ((int32_t)nat_call(N_INVENTORY_TX_ADD, (uint64_t[3]){t, (uint64_t)(uintptr_t)rec, 0}, 3, NULL) < 0) {
        nat_call(N_INVENTORY_TX_CANCEL, (uint64_t[3]){t, 0, 0}, 3, NULL);
        return 0;
    }
    uint32_t c = (uint32_t)nat_call(N_INVENTORY_TX_COMMIT, (uint64_t[3]){t, 0, 0}, 3, NULL);
    return c != 0 && c != inv_refused();
}

static void wi_guid_words(const wi_item *it, uint8_t *at) {
    uint32_t w[4] = {(uint32_t)(it->g0 >> 32), (uint32_t)it->g0, (uint32_t)(it->g1 >> 32), (uint32_t)it->g1};
    memcpy(at, w, 16);
}

/* PS5 FUN_00146aac: move the item to holster `index` of `carrier` (0, -1 =
 * storage) */
static int wi_set_loc(uint32_t id, const wi_item *it, uint32_t carrier, int index) {
    static uint8_t rec[0x30], sub[0x28], d_op[32], d_sub[32];
    uint64_t op = 0x86ba714288f9bb91ull, so = 0xc71d41d80ab4970cull;
    memset(d_op, 0, 32), memcpy(d_op + 0x10, &op, 8);
    memset(d_sub, 0, 32), memcpy(d_sub + 0x10, &so, 8);
    memset(rec, 0, sizeof rec), memset(sub, 0, sizeof sub);
    *(uint64_t *)rec = (uint64_t)(uintptr_t)d_op;
    *(uint32_t *)(rec + 8) = WI_REASON;
    wi_guid_words(it, rec + 0x14);
    *(uint64_t *)(rec + 0x28) = (uint64_t)(uintptr_t)sub;
    *(uint64_t *)sub = (uint64_t)(uintptr_t)d_sub;
    *(int32_t *)(sub + 8) = index;
    *(uint32_t *)(sub + 0xc) = it->f54;
    *(uint32_t *)(sub + 0x10) = carrier;
    *(uint32_t *)(sub + 0x14) = it->owner;
    *(float *)(sub + 0x1c) = ((float)it->b64 + 0.5f) / 255.0f;
    sub[0x24] = it->b65 & 1, sub[0x25] = it->b65 >> 1 & 1, sub[0x26] = it->b65 >> 2 & 1;
    uint32_t check = 0;
    int ok = wi_submit(id, rec, &check);
    if (!ok)
        log_printf("weap set loc %08x -> %x at %d refused (check %x)", it->hash, carrier, index, check);
    return ok;
}

static int wi_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page != PG_WEAP_INV || e->row < 0 || (e->row != r.wi_putback && e->row != r.wi_remall)) return 0;
    if (!wi_code_ok()) {
        _snprintf_s(note, n, _TRUNCATE, "Not available in this game version");
        return 1;
    }
    if (wi.put || wi.rem) {
        _snprintf_s(note, n, _TRUNCATE, "Busy with the last weapon job");
        return 1;
    }
    ULONGLONG now = GetTickCount64();
    if (e->row == r.wi_putback) {
        /* PS5 action 5: DAT_001d0710 = 1, DAT_001d0714 = the held weapon */
        uint32_t held = current_weapon(ped);
        int k = wi_index(held);
        wi.put = 1, wi.put_cur = 0, wi.put_n = 0;
        wi.put_kept = k >= 0x40 && k <= 0x67 ? held : 0;
        wi.next = now;
        _snprintf_s(note, n, _TRUNCATE, "Putting weapons back...");
        return 1;
    }
    /* PS5 action 4: a second press within 90 frames (1.5 s) starts it */
    if (!wi.armed_at || now - wi.armed_at > 1500) {
        wi.armed_at = now;
        _snprintf_s(note, n, _TRUNCATE, "Press again to remove all weapons you own and their ammo");
        return 1;
    }
    wi.armed_at = 0;
    nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){ped.a, ped.b, 0xa2719263u, 1, 0, 1, 1, 0}, 8, NULL);
    memset(wi.rem_done, 0, sizeof wi.rem_done);
    wi.rem = 1, wi.rem_idx = 0, wi.rem_taken = 0, wi.rem_refused = 0;
    wi.next = now + 180; /* PS5: 0xb frames */
    _snprintf_s(note, n, _TRUNCATE, "Removing weapons...");
    return 1;
}

static void wi_tick(nat_ref ped) {
    if (!wi.put && !wi.rem) return;
    ULONGLONG now = GetTickCount64();
    if (now < wi.next) return;
    wi.next = now + 60; /* PS5: more than 3 frames between steps */
    uintptr_t inv = inv_of(ped, NULL);
    uint32_t id = (uint32_t)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    int cnt = wi_count(inv);
    wi_item it;
    if (wi.put) {
        for (; inv && wi.put_cur < cnt; ) {
            int i = wi.put_cur++;
            if (!wi_read(inv, i, &it) || it.carrier != id || it.owner != id) continue;
            int k = wi_index(it.hash);
            if (k < 0 || (k >= 0x68 && k <= 0x6e)) continue;
            if (k >= 0x40 && k <= 0x67) {
                if (!wi.put_kept || it.hash == wi.put_kept) {
                    wi.put_kept = it.hash; /* one melee weapon stays on you */
                    continue;
                }
            } else if (it.holster == -1)
                continue;
            wi.put_n += wi_set_loc(id, &it, 0, -1);
            return;
        }
        log_printf("weap put back: %d of %d items (kept %x)", wi.put_n, cnt, wi.put_kept);
        if (wi.put == 1 || wi.put_n) {
            char m[64];
            _snprintf_s(m, sizeof m, _TRUNCATE, "Put back in storage: %d weapons", wi.put_n);
            menu_note(m);
        }
        wi.last_put = wi.put_n;
        wi.put = 0;
        return;
    }
    if (wi.rem == 1) {
        for (int i = 0; inv && i < cnt; i++) {
            if (!wi_read(inv, i, &it) || it.owner != id) continue;
            int k = wi_index(it.hash);
            if (k < 0 || (k >= 0x37 && k <= 0x3a) || (k >= 0x68 && k <= 0x6e)) continue;
            if (wi.rem_done[k >> 3] >> (k & 7) & 1) continue;
            wi.rem_done[k >> 3] |= (uint8_t)(1 << (k & 7));
            static uint8_t rec[0x30], d_rm[32];
            uint64_t op = 0x5c1d1191fbc36cf7ull;
            memset(d_rm, 0, 32), memcpy(d_rm + 0x10, &op, 8);
            memset(rec, 0, sizeof rec);
            *(uint64_t *)rec = (uint64_t)(uintptr_t)d_rm;
            *(uint32_t *)(rec + 8) = WI_REASON;
            *(uint32_t *)(rec + 0x14) = weapons[k].hash;
            wi_guid_words(&it, rec + 0x18);
            *(int64_t *)(rec + 0x28) = 1;
            uint32_t check = 0;
            int ok = wi_submit(id, rec, &check);
            if (ok) wi.rem_taken++;
            else wi.rem_refused++;
            log_printf("weap remove %x (%s) %s (check %x)", weapons[k].hash, it.carrier == id ? "on you" : "stored",
                       ok ? "taken" : "refused", check);
            return;
        }
        wi.rem = 2;
    }
    /* ammo: one SET_PED_AMMO_BY_TYPE(0) per ammo type held, each type once */
    while (wi.rem_idx < WEAPON_COUNT) {
        int k = wi.rem_idx++;
        uint32_t a = wi_ammo[k];
        if ((k >= 0x37 && k <= 0x3a) || (k >= 0x68 && k <= 0x6e) || !a) continue;
        int first = k;
        for (int j = 0; j < k; j++)
            if (wi_ammo[j] == a) {
                first = j;
                break;
            }
        if (first < k || inv_have(inv, a) < 1) continue;
        nat_call(N_SET_PED_AMMO_BY_TYPE, (uint64_t[5]){ped.a, ped.b, a, 0, 0x3b8f078au}, 5, NULL);
        return;
    }
    log_printf("weap remove all: %d weapons taken, %d refused", wi.rem_taken, wi.rem_refused);
    char m[64];
    _snprintf_s(m, sizeof m, _TRUNCATE, "Weapons removed: %d (not owned any more)", wi.rem_taken);
    menu_note(m);
    wi.last_rem = wi.rem_taken;
    wi.rem = 0;
}
/* ---- end of Weapon Menu > Inventory ---- */

/* ==== Aimbot 0xdd: No recoil / No sway (`nr_*`; PS5 menu_main.c ~5280-5370,
 * FUN_001423e4 / FUN_00142842) ====
 * The PS5 zeroes the u16 at +0x30 of records looked up by hash in the game's
 * record registry ([0xc986260]: +4 count, +8 array of maps; map +0x18
 * buckets, +0x20 bucket count; node +0 key, +8 record, +0x10 next; record +8
 * = its hash): 10 hashes (PS5 0x18aef0) for No recoil, the 11th for No sway.
 * The originals are kept (up to 20) and written back when the row goes off.
 * Xbox: the same registry is [image+0xab5d090]: 0x11c5ea0 (the lookup used by
 * native 0x2FAF2B180658430A's 0x30a660, = PS5 0x9fb8d0 used by the same
 * native) loads it and passes +4 / +8 to 0x1cc3de0, which reads each map's
 * +0x18 / +0x20 and walks the buckets with 0x504440 (key +0, record +8, next
 * +0x10); the record's hash at +8 is compared by 0x1c80b5f. The u16 at +0x30
 * is taken from the PS5 (no Xbox code reading it was found); the record's +8
 * must equal the hash before anything is written. Not ported: the held
 * weapon's own two records (PS5 FUN_00142472: item definition lookup
 * game_1ed7be0, +0x28, +0x10 -> +0x22c / +0x230) and the weapon component
 * fields FUN_00142526 zeroes (vtable 0xa518270, tables 0x18af20 / 0x18af40):
 * neither lookup is mapped on Xbox. */
static const struct {
    uint32_t rva;
    uint8_t n, b[12];
} nr_code[] = {
    {0x11c5ea5, 7, {0x48, 0x8b, 0x05, 0xe4, 0x71, 0x99, 0x09}},
    {0x11c5eb2, 7, {0x8b, 0x48, 0x04, 0x48, 0x8b, 0x50, 0x08}},
    {0x1cc3e01, 7, {0x48, 0x8b, 0x48, 0x18, 0x8b, 0x50, 0x20}},
    {0x504444, 12, {0x41, 0x89, 0xd1, 0x44, 0x89, 0xc0, 0x31, 0xd2, 0x41, 0xf7, 0xf1, 0x48}},
    {0x50445c, 3, {0x44, 0x39, 0x01}},
    {0x504461, 4, {0x48, 0x8b, 0x49, 0x10}},
    {0x50446e, 4, {0x48, 0x8b, 0x41, 0x08}},
    {0x1c80b5f, 3, {0x3b, 0x43, 0x08}},
};
#define NR_REGISTRY 0xab5d090u
static const uint32_t nr_hash[11] = {0x588d49f4u, 0x9b40cfecu, 0xb1466f77u, 0xe9008dddu, 0x25e81695u, 0xd6187df6u,
                                     0xec4b1c5eu, 0x82065ddfu, 0xe1233cf9u, 0x9c63898au, 0xd4c691cbu};
static struct {
    int ok, n;
    struct {
        uint32_t hash;
        uint16_t orig, sway;
    } e[20];
    ULONGLONG next;
} nr;

static int nr_code_ok(void) {
    if (!nr.ok) {
        nr.ok = 1;
        for (int i = 0; nr.ok > 0 && i < (int)(sizeof nr_code / sizeof *nr_code); i++) {
            uint8_t b[12];
            if (!mem_read(g_image_base + nr_code[i].rva, b, nr_code[i].n) || memcmp(b, nr_code[i].b, nr_code[i].n)) {
                log_printf("no recoil: code at 0x%x doesn't match, No recoil / No sway off", nr_code[i].rva);
                nr.ok = -1;
            }
        }
    }
    return nr.ok > 0;
}

/* PS5 FUN_00142842: the record with this hash, 0 none */
static uintptr_t nr_lookup(uint32_t h) {
    uintptr_t reg = 0, arr = 0;
    int32_t cnt = 0;
    if (!h || !mem_read(g_image_base + NR_REGISTRY, &reg, 8) || !reg || !mem_read(reg + 4, &cnt, 4) ||
        !mem_read(reg + 8, &arr, 8) || !arr)
        return 0;
    if (cnt > 0x100) cnt = 0x100;
    for (int i = 0; i < cnt; i++) {
        uintptr_t map = 0, bk = 0, node = 0;
        uint32_t size = 0;
        if (!mem_read(arr + 8ull * i, &map, 8) || !map || !mem_read(map + 0x18, &bk, 8) || !bk ||
            !mem_read(map + 0x20, &size, 4) || !size || !mem_read(bk + 8ull * (h % size), &node, 8))
            continue;
        for (int guard = 0; node && guard < 4096; guard++) {
            uint32_t key = 0;
            if (!mem_read(node, &key, 4)) break;
            if (key == h) {
                uintptr_t rec = 0;
                uint32_t rh = 0;
                if (!mem_read(node + 8, &rec, 8) || !rec || !mem_read(rec + 8, &rh, 4) || rh != h) return 0;
                return rec;
            }
            if (!mem_read(node + 0x10, &node, 8)) break;
        }
    }
    return 0;
}

/* PS5 FUN_001423e4: remember a record (once) and its original */
static void nr_add(uint32_t h, int sway) {
    for (int i = 0; i < nr.n; i++)
        if (nr.e[i].hash == h) return;
    if (nr.n >= 20) return;
    uintptr_t rec = nr_lookup(h);
    uint16_t v = 0;
    if (!rec || !mem_read(rec + 0x30, &v, 2)) return;
    uintptr_t vt = 0;
    mem_read(rec, &vt, 8);
    log_printf("no recoil: record %08x at %p (vtable image+0x%llx) +0x30 = %u (%s)", h, (void *)rec,
               (unsigned long long)(vt - g_image_base), v, sway ? "sway" : "recoil");
    nr.e[nr.n].hash = h, nr.e[nr.n].orig = v, nr.e[nr.n].sway = (uint16_t)sway;
    nr.n++;
}

static void nr_tick(void) {
    int rec_on = r.ab_norecoil >= 0 && menu_get(PG_AIMBOT, r.ab_norecoil);
    int sway_on = r.ab_nosway >= 0 && menu_get(PG_AIMBOT, r.ab_nosway);
    if (!rec_on && !sway_on && !nr.n) return;
    ULONGLONG now = GetTickCount64();
    if (now < nr.next) return;
    nr.next = now + 100;
    if (!nr_code_ok()) return;
    for (int i = 0; i < 11; i++)
        if (i == 10 ? sway_on : rec_on) nr_add(nr_hash[i], i == 10);
    for (int i = 0; i < nr.n; i++) {
        uintptr_t rec = nr_lookup(nr.e[i].hash);
        if (!rec) continue;
        int on = nr.e[i].sway ? sway_on : rec_on;
        uint16_t want = on ? 0 : nr.e[i].orig, cur = 0;
        if (mem_read(rec + 0x30, &cur, 2) && cur != want) {
            *(volatile uint16_t *)(rec + 0x30) = want;
            if (!on) log_printf("no recoil: record %08x +0x30 back to %u", nr.e[i].hash, want);
        }
    }
    if (!rec_on && !sway_on) nr.n = 0;
}
/* ---- end of No recoil / No sway ---- */

/* --- Bullets, Rapid fire (hold R2) (PS5 menu_main.c ~10086): while RT is
 * held with the menu closed and a gun in hand (not melee / thrown, PS5
 * weapon flags & 0x11), a bullet is shot every 2 frames (every 6 for flags
 * & 0x06) from 1.2 m along the aim, 0.6 m up, to 300 m along the aim from
 * the camera: damage 30, the held weapon, the player as owner. */
static int rapid_shots;
static void rapid_fire_tick(nat_ref ped) {
    static ULONGLONG next;
    if (!menu_get(PG_BULLETS, r.bl_rapid) || menu_is_open()) return;
    game_pad g;
    input_game_pad(&g);
    if (g.rt < 0.5f) return;
    uint32_t w = current_weapon(ped);
    if (!w || w == 0xa2719263u || w == 0x5595784fu) return;
    int flags = 0;
    for (int i = 0; i < WEAPON_FLAG_COUNT; i++)
        if (weapon_flags[i].hash == w) flags = weapon_flags[i].flags;
    if (flags & 0x11) return;
    ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + ((flags & 6) ? 200 : 66);
    float yaw = cam_yaw(), pitch = cam_pitch();
    vec3 d = {-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
    vec3 me = coords_of(ped);
    uint64_t cr[4] = {0};
    nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
    float cam[3];
    memcpy(cam, cr, 12);
    float from[4] = {me.x + d.x * 1.2f, me.y + d.y * 1.2f, me.z + d.z * 1.2f + 0.6f, 0};
    float to[4] = {cam[0] + d.x * 300.0f, cam[1] + d.y * 300.0f, cam[2] + d.z * 300.0f, 0};
    float speed = -1.0f;
    uint64_t a[12] = {0};
    memcpy(&a[0], from, 16);
    memcpy(&a[2], to, 16);
    a[4] = 30;
    a[5] = 1;
    a[6] = w;
    a[7] = ped.a, a[8] = ped.b;
    a[9] = 1;
    memcpy(&a[10], &speed, 4);
    a[11] = 1;
    nat_call(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS, a, 12, NULL);
    rapid_shots++;
}

/* Aimbot page (PS5 menu_main.c ~5270, FUN_00141d78 target pick, aimbot_00141ad7
 * knock-down). Targets: peds within 150 m (over 1 m away), not the player or
 * our guards, with a clear line of sight; ranked by how close they are to the
 * camera's forward direction (cos > 0.77 for the aimbot, 0.97 for silent aim,
 * which also takes anyone within 40 m). Animals only with Target animals,
 * police (relationship groups 0xa49e591c / 0xad7b8c13) only with Target
 * police, peds in vehicles only with Target people in vehicles. Aim point:
 * 0.65 m (Head) or 0.2 m (Body) above the ped's origin.
 * Aimbot: while LT is held with a gun, turns the gameplay camera onto the
 * target (_0x19A22EB794602C16: heading relative to the player, pitch, in
 * radians). Silent aim: each time the player shoots, one more bullet goes
 * from 0.75 m before the aim point to 0.3 m past it (50 damage, the gun in
 * hand); Knock down mode instead sets off four type-10 explosions (no
 * damage, invisible) 0.8 m in front of the ped, 10 frames apart, until it
 * is ragdolled. */
static int aim_shots, aim_turns, aim_knocks;
static nat_ref aim_last, aim_lock;

static int aim_gun(nat_ref ped, uint32_t *wout) {
    uint32_t w = current_weapon(ped);
    *wout = w;
    if (!w || w == 0xa2719263u || w == 0x5595784fu) return 0;
    int flags = 0x10;
    for (int i = 0; i < WEAPON_FLAG_COUNT; i++)
        if (weapon_flags[i].hash == w) flags = weapon_flags[i].flags;
    return !(flags & 0x13);
}

static vec3 aim_point(nat_ref t) {
    vec3 p = coords_of(t);
    p.z += menu_get(PG_AIMBOT, r.ab_at) == 0 ? 0.65f : 0.2f;
    return p;
}

static int aim_target_ok(nat_ref me, nat_ref t) {
    if (same(t, me) || !exists(t) || health(t) <= 0) return 0;
    uint64_t c[2] = {t.a, t.b};
    if (!(nat_call(N_IS_PED_HUMAN, c, 2, NULL) & 1) && !menu_get(PG_AIMBOT, r.ab_anim)) return 0;
    if (!menu_get(PG_AIMBOT, r.ab_veh) && (nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){t.a, t.b, 0}, 3, NULL) & 1))
        return 0;
    if (!menu_get(PG_AIMBOT, r.ab_pol)) {
        uint32_t g = (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, c, 2, NULL);
        if (g == 0xa49e591cu || g == 0xad7b8c13u) return 0;
    }
    for (int i = 0; i < bg.n; i++)
        if (same(bg.ped[i], t)) return 0;
    return 1;
}

static nat_ref aim_test_pref; /* self-test only: the ped the test placed */

static nat_ref aim_pick(nat_ref me, int silent) {
    if (aim_test_pref.a && aim_target_ok(me, aim_test_pref)) return aim_test_pref;
    nat_ref list[64], best = {0, 0};
    int n = nearby(me, 0, list, 64);
    uint64_t cr[4] = {0};
    nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
    float cam[3];
    memcpy(cam, cr, 12);
    float yaw = cam_yaw(), pitch = cam_pitch();
    vec3 f = {-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
    vec3 mp = coords_of(me);
    float best_score = 0.0f, need = silent ? 0.97f : 0.77f;
    for (int i = 0; i < n; i++) {
        vec3 p = coords_of(list[i]);
        p.z += 0.3f;
        float dx = p.x - cam[0], dy = p.y - cam[1], dz = p.z - cam[2];
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d > 150.0f) continue;
        float md = sqrtf((p.x - mp.x) * (p.x - mp.x) + (p.y - mp.y) * (p.y - mp.y) + (p.z - mp.z) * (p.z - mp.z));
        if (md < 1.0f) continue;
        float c = (dx * f.x + dy * f.y + dz * f.z) / (d + 0.01f);
        float score = c > need ? c + 2.0f : (silent && md < 40.0f ? 1.0f - md / 40.0f : 0.0f);
        if (score <= best_score || !aim_target_ok(me, list[i])) continue;
        if (!(nat_call(N_HAS_ENTITY_CLEAR_LOS_TO_ENTITY, (uint64_t[6]){me.a, me.b, list[i].a, list[i].b, 0, 1}, 6, NULL) & 1))
            continue;
        best_score = score;
        best = list[i];
    }
    return best;
}

/* The setter takes the camera's heading relative to its own reference
 * (not simply the ped's heading, as it turned out) and an absolute pitch,
 * in radians. So: read the current relative heading and pitch back
 * (GET_GAMEPLAY_CAM_RELATIVE_HEADING / _PITCH) and add what is still
 * missing between the camera's direction and the target. */
static float cam_rel_get(int pitch) {
    uint64_t ret[4] = {0};
    nat_call(pitch ? N_GET_GAMEPLAY_CAM_RELATIVE_PITCH : N_GET_GAMEPLAY_CAM_RELATIVE_HEADING, NULL, 0, ret);
    float v;
    memcpy(&v, ret, 4);
    return v;
}

static float wrap_pi(float a) {
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}

static int aim_turn_log_to; /* self-test: log turns up to this count too */
static void aim_turn_to(nat_ref me, vec3 p) {
    uint64_t cr[4] = {0};
    nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
    float cam[3];
    memcpy(cam, cr, 12);
    float dx = p.x - cam[0], dy = p.y - cam[1], dz = p.z - cam[2];
    float want_yaw = atan2f(-dx, dy), want_pitch = atan2f(dz, sqrtf(dx * dx + dy * dy));
    float cy = cam_yaw(), cp = cam_pitch(), rh = cam_rel_get(0), rp = cam_rel_get(1);
    float hd = wrap_pi(rh + wrap_pi(want_yaw - cy)), pt = rp + (want_pitch - cp);
    if (aim_turns < 8 || aim_turns < aim_turn_log_to)
        log_printf("aimbot: turn %d: cam yaw %.2f pitch %.2f, rel %.2f %.2f; target yaw %.2f pitch %.2f -> set %.2f %.2f",
                   aim_turns, cy, cp, rh, rp, want_yaw, want_pitch, hd, pt);
    uint64_t a[2] = {0};
    memcpy(&a[0], &hd, 4);
    memcpy(&a[1], &pt, 4);
    nat_call(N_SET_GAMEPLAY_CAM_REL_HEADING_PITCH, a, 2, NULL);
    aim_turns++;
    (void)me;
}

static float aim_dist(nat_ref x, nat_ref y) {
    vec3 a = coords_of(x), b = coords_of(y);
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

static float aim_off_deg(nat_ref t) {
    uint64_t cr[4] = {0};
    nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
    float cam[3];
    memcpy(cam, cr, 12);
    vec3 q = aim_point(t);
    return fabsf(wrap_pi(cam_yaw() - atan2f(-(q.x - cam[0]), q.y - cam[1]))) * 57.2958f;
}

static void aim_silent_shot(nat_ref me, nat_ref t, uint32_t w) {
    vec3 p = aim_point(t), mp = coords_of(me);
    float dx = p.x - mp.x, dy = p.y - mp.y, dz = (p.z - mp.z) - 0.6f;
    float d = sqrtf(dx * dx + dy * dy + dz * dz) + 0.01f;
    dx /= d, dy /= d, dz /= d;
    float from[4] = {p.x - dx * 0.75f, p.y - dy * 0.75f, p.z - dz * 0.75f, 0};
    float to[4] = {p.x + dx * 0.3f, p.y + dy * 0.3f, p.z + dz * 0.3f, 0};
    float speed = -1.0f;
    uint64_t a[12] = {0};
    memcpy(&a[0], from, 16);
    memcpy(&a[2], to, 16);
    a[4] = 50;
    a[5] = 1;
    a[6] = w;
    a[7] = me.a, a[8] = me.b;
    a[9] = 1;
    memcpy(&a[10], &speed, 4);
    a[11] = 1;
    nat_call(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS, a, 12, NULL);
    aim_shots++;
}

static void aim_knock(nat_ref me, nat_ref t) {
    vec3 p = coords_of(t), mp = coords_of(me);
    float dx = p.x - mp.x, dy = p.y - mp.y, d = sqrtf(dx * dx + dy * dy);
    if (d < 4.0f) return;
    float at[4] = {p.x - 0.8f * dx / d, p.y - 0.8f * dy / d, p.z - 1.0f, 0};
    uint64_t a[8] = {0};
    memcpy(&a[0], at, 16);
    a[2] = 10; /* explosion type */
    a[6] = 1;  /* invisible */
    nat_call(N_ADD_EXPLOSION_WITH_USER_VFX, a, 8, NULL);
    aim_knocks++;
}

static void aimbot_tick(nat_ref ped, unsigned tick_n) {
    static nat_ref knock_t;
    static int knock_left;
    static unsigned knock_next;
    if (knock_left > 0 && (int)(tick_n - knock_next) >= 0) {
        knock_next = tick_n + 10;
        knock_left--;
        if (exists(knock_t) && !(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){knock_t.a, knock_t.b}, 2, NULL) & 1))
            aim_knock(ped, knock_t);
        else
            knock_left = 0;
    }
    int on = menu_get(PG_AIMBOT, r.ab_on), silent = menu_get(PG_AIMBOT, r.ab_silent);
    if ((!on && !silent) || menu_is_open()) return;
    uint32_t w;
    if (!aim_gun(ped, &w)) return;
    game_pad g;
    input_game_pad(&g);
    if (g.lt < 0.5f) aim_lock.a = aim_lock.b = 0;
    static int lt_logged;
    if (on && g.lt >= 0.5f && lt_logged < 3) lt_logged++, log_printf("aimbot: LT %.2f, tick %u", g.lt, tick_n);
    if (on && g.lt >= 0.5f) {
        /* like the PS5 (DAT_001c7c58), keep the target while it stays valid */
        nat_ref t = aim_lock;
        if (!t.a || !aim_target_ok(ped, t) ||
            !(nat_call(N_HAS_ENTITY_CLEAR_LOS_TO_ENTITY, (uint64_t[6]){ped.a, ped.b, t.a, t.b, 0, 1}, 6, NULL) & 1))
            t = aim_pick(ped, 0);
        aim_lock = t;
        if (t.a) {
            aim_last = t;
            aim_turn_to(ped, aim_point(t));
        }
    }
    if (silent && (nat_call(N_IS_PED_SHOOTING, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1)) {
        nat_ref t = aim_pick(ped, 1);
        if (!t.a) return;
        aim_last = t;
        if (menu_get(PG_AIMBOT, r.ab_mode) == 0) {
            aim_silent_shot(ped, t, w);
        } else if (!same(t, knock_t) || knock_left == 0) {
            knock_t = t;
            knock_left = 4;
            knock_next = tick_n;
        }
    }
}
