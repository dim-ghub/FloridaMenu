/* Kerosene-ported Player, Wanted/Heat, First Person in Vehicles, and Model features.
 * All memory reads use mem_read (ReadProcessMemory) rather than SEH (VIctory/Wine safe). */

static uint64_t f2u(float f) {
    uint32_t u = 0;
    memcpy(&u, &f, 4);
    return (uint64_t)u;
}
static float u2f(uint64_t u) {
    uint32_t v = (uint32_t)u;
    float f = 0.f;
    memcpy(&f, &v, 4);
    return f;
}
static int row_live(int pg, const char *label, int ok) {
    int idx = menu_row(pg, label);
    if (idx >= 0 && ok) menu_mark_live(pg, idx);
    return idx;
}

enum {
    PG_HEAT = 0xe0,
    PG_AUTODRIVE = 0xe1,
    PG_VEHSAVED = 0xe2,
    PG_LOADOUTS = 0xe3,
    PG_BOOKMARKS = 0xe4,
    PG_NPC = 0xe5,
    PG_NPC_ACT = 0xe6,
    PG_NPC_TASK = 0xe7,
};

/* ---- Row indices for Kerosene player/wanted/stats/model additions ---- */
static struct {
    int fast_regen;
    int armour_vest, armour_info;
    int refill_focus;
    int jump_fwd, freeze_player;
    int bring_other;
    int lock_rel, lock_prof;
    int cash_info, bank_info, lock_cash, lock_bank, set_cash, set_bank;
    int fp_veh;
    int phone_guard, fight_like_me, copy_nearest;
    /* Heat page (PG_HEAT) */
    int ht_level, ht_clear, ht_clear_id, ht_cloth, ht_appear, ht_veh;
} kr_p = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

/* ---- Fast Health Regeneration ---- */
static struct {
    nat_ref ped;
    int last_hp;
    ULONGLONG regen_at, next_tick;
} kp_regen;

static void kp_regen_tick(nat_ref ped, ULONGLONG now) {
    if (kr_p.fast_regen < 0 || !menu_get(PG_HEALTH, kr_p.fast_regen)) return;
    if (now < kp_regen.next_tick) return;
    kp_regen.next_tick = now + 500;
    int hp = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    int mx = (int)nat_call(N_GET_ENTITY_MAX_HEALTH, (uint64_t[3]){ped.a, ped.b, 0}, 3, NULL);
    if (ped.a != kp_regen.ped.a || ped.b != kp_regen.ped.b) {
        kp_regen.ped = ped;
        kp_regen.last_hp = hp;
    }
    if (hp < kp_regen.last_hp) kp_regen.regen_at = now + 1500;
    kp_regen.last_hp = hp;
    if (hp <= 0 || mx <= 0 || hp >= mx || now < kp_regen.regen_at) return;
    if (nat_ok(N_IS_PED_DEAD_OR_DYING) &&
        (nat_call(N_IS_PED_DEAD_OR_DYING, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL) & 1))
        return;
    int step = mx / 25;
    if (step < 1) step = 1;
    int next = hp + step;
    if (next > mx) next = mx;
    nat_call(N_SET_ENTITY_HEALTH, (uint64_t[6]){ped.a, ped.b, (uint64_t)next, 0, 0, 0}, 6, NULL);
    kp_regen.last_hp = next;
}

/* ---- Armour Vest (profile + wardrobe vest fallback + vital 1 readout) ---- */
#define KP_ARMOUR_VITAL 1
#define KP_VEST_MALE 0x63eebfa8u
#define KP_VEST_FEMALE 0xaa9decefu

static struct {
    int stage; /* 0 idle, 1 profile wait, 2 wearing vest wait */
    ULONGLONG until, next_poll, next_info;
    nat_ref ped;
} kp_vest;

static float kp_vital_get(nat_ref ped, int slot) {
    uint64_t r[4] = {0};
    nat_call(N_VI_GET_PED_VITAL, (uint64_t[3]){ped.a, ped.b, (uint64_t)slot}, 3, r);
    return u2f(r[0]);
}

static float kp_vital_max(nat_ref ped, int slot) {
    uint64_t r[4] = {0};
    nat_call(N_VI_GET_PED_VITAL_MAX, (uint64_t[3]){ped.a, ped.b, (uint64_t)slot}, 3, r);
    return u2f(r[0]);
}

static void kp_fill_vitals(nat_ref ped) {
    for (int i = 0; i < 6; i++) {
        float mx = kp_vital_max(ped, i);
        if (mx > 0.f) nat_call(N_VI_SET_PED_VITAL, (uint64_t[4]){ped.a, ped.b, f2u(mx), (uint64_t)i}, 4, NULL);
    }
}

static void kp_armour_profile(nat_ref ped) {
    if (!nat_ok(N_VI_SET_ARMOUR_PROFILE)) return;
    /* joaat("standard_player_armour") */
    uint32_t h = joaat("standard_player_armour");
    nat_call(N_VI_SET_ARMOUR_PROFILE, (uint64_t[3]){ped.a, ped.b, h}, 3, NULL);
}

static void kp_vest_start(nat_ref ped, char *note, size_t n) {
    if (!exists(ped)) {
        strcpy(note, "No player ped");
        return;
    }
    if (kp_vest.stage != 0) {
        strcpy(note, "Armour vest already in progress");
        return;
    }
    if (kp_vital_max(ped, KP_ARMOUR_VITAL) > 0.f) {
        kp_armour_profile(ped);
        kp_fill_vitals(ped);
        _snprintf_s(note, n, _TRUNCATE, "Armour refilled: %.0f / %.0f", kp_vital_get(ped, KP_ARMOUR_VITAL),
                    kp_vital_max(ped, KP_ARMOUR_VITAL));
        return;
    }
    kp_armour_profile(ped);
    kp_vest.ped = ped;
    kp_vest.stage = 1;
    kp_vest.until = GetTickCount64() + 750;
    kp_vest.next_poll = 0;
    strcpy(note, "Applying armour profile...");
}

static void kp_vest_tick(nat_ref ped, ULONGLONG now) {
    if (kr_p.armour_info >= 0 && now >= kp_vest.next_info) {
        kp_vest.next_info = now + 500;
        char buf[32];
        if (kp_vest.stage != 0) {
            strcpy(buf, "Applying...");
        } else {
            float mx = kp_vital_max(ped, KP_ARMOUR_VITAL);
            if (mx > 0.f)
                _snprintf_s(buf, sizeof buf, _TRUNCATE, "%.0f / %.0f", kp_vital_get(ped, KP_ARMOUR_VITAL), mx);
            else
                strcpy(buf, "None");
        }
        menu_set_info(PG_SELF, kr_p.armour_info, buf);
    }
    if (kp_vest.stage == 0 || now < kp_vest.next_poll) return;
    kp_vest.next_poll = now + 250;
    if (ped.a != kp_vest.ped.a || ped.b != kp_vest.ped.b || !exists(ped)) {
        kp_vest.stage = 0;
        return;
    }
    float mx = kp_vital_max(ped, KP_ARMOUR_VITAL);
    if (mx > 0.f) {
        kp_armour_profile(ped);
        kp_fill_vitals(ped);
        char msg[64];
        _snprintf_s(msg, sizeof msg, _TRUNCATE, "Armour on: %.0f / %.0f", kp_vital_get(ped, KP_ARMOUR_VITAL),
                    kp_vital_max(ped, KP_ARMOUR_VITAL));
        menu_note(msg);
        kp_vest.stage = 0;
        return;
    }
    if (now < kp_vest.until) return;
    if (kp_vest.stage == 1) {
        /* Step 2: equip Body Armor vest via outfit transaction. */
        int male = !nat_ok(N_IS_PED_MALE) || (nat_call(N_IS_PED_MALE, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1);
        uint32_t vest = male ? KP_VEST_MALE : KP_VEST_FEMALE;
        if (nat_ok(N_OUTFIT_TXN_FROM_PED) && nat_ok(N_OUTFIT_TXN_ADD_ITEM) && nat_ok(N_OUTFIT_TXN_APPLY_TO_PED)) {
            uint64_t txn = nat_call(N_OUTFIT_TXN_FROM_PED, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
            if (txn) {
                nat_call(N_OUTFIT_TXN_ADD_ITEM, (uint64_t[3]){txn, vest, 0}, 3, NULL);
                nat_call(N_OUTFIT_TXN_APPLY_TO_PED, (uint64_t[3]){txn, ped.a, ped.b}, 3, NULL);
                if (nat_ok(N_OUTFIT_TXN_RELEASE)) nat_call(N_OUTFIT_TXN_RELEASE, (uint64_t[1]){txn}, 1, NULL);
            }
        }
        kp_vest.stage = 2;
        kp_vest.until = now + 8000;
        return;
    }
    kp_vest.stage = 0;
    menu_note("Armour vest did not activate vital slot");
}

/* ---- Heat System (police search records in private memory < 8 GB) ---- */
static const uint32_t ht_tiers[6] = {0xdce6e966u, 0xb846a9f9u, 0x79899614u, 0x622eeb4eu, 0x5d81effbu, 0x9326a70cu};
#define HT_TAG 0x6b1418b5u
#define HT_PAIR_OFF 0xc0
#define HT_TIER_OFF 0xd0
#define HT_REC_SIZE 0xd8
#define HT_FACE_FROM 0x10
#define HT_FACE_TO 0x30
#define HT_OUTFIT_FROM 0x30
#define HT_OUTFIT_TO 0x3c
#define HT_CAR_FROM 0x70
#define HT_CAR_TO 0x78
#define HT_MAX_RECS 32

typedef struct ht_part {
    size_t from, to;
    uint32_t saved[8];
    int hidden;
} ht_part;

typedef struct ht_rec {
    uintptr_t at;
    ht_part face, outfit, car;
} ht_rec;

static struct {
    ht_rec recs[HT_MAX_RECS];
    int nrecs;
    int cloth_on, appear_on, veh_on;
    ULONGLONG next_check;
} ht = {.cloth_on = 1, .appear_on = 1, .veh_on = 1};

static int ht_tier_of(uint32_t v) {
    for (int i = 0; i < 6; i++)
        if (ht_tiers[i] == v) return i + 1;
    return 0;
}

static int ht_is_record(uintptr_t r, uint32_t *out_tier) {
    uint8_t b[HT_REC_SIZE];
    if (r < 0x10000 || !mem_read(r, b, sizeof b)) return 0;
    uint32_t head[2], pair[2], t = 0, tag = 0;
    memcpy(head, b, 8);
    memcpy(pair, b + HT_PAIR_OFF, 8);
    memcpy(&t, b + HT_TIER_OFF, 4);
    memcpy(&tag, b + HT_TIER_OFF + 4, 4);
    if (head[1] != 1 || head[0] == 0 || head[0] > 255 || pair[1] == 0 || pair[1] > pair[0] || pair[0] > 255 ||
        tag != HT_TAG || !ht_tier_of(t))
        return 0;
    if (out_tier) *out_tier = t;
    return 1;
}

static int ht_write32_if(uintptr_t at, uint32_t want, uint32_t put) {
    uint32_t cur = 0;
    if (!mem_read(at, &cur, 4) || cur != want) return 0;
    SIZE_T w = 0;
    return WriteProcessMemory(GetCurrentProcess(), (void *)at, &put, 4, &w) && w == 4;
}

static void ht_forget_gone(int reset_switches) {
    int k = 0;
    for (int i = 0; i < ht.nrecs; i++) {
        if (ht_is_record(ht.recs[i].at, NULL)) ht.recs[k++] = ht.recs[i];
    }
    ht.nrecs = k;
    if (k == 0 && reset_switches) {
        ht.cloth_on = ht.appear_on = ht.veh_on = 1;
        if (kr_p.ht_cloth >= 0) menu_set(PG_HEAT, kr_p.ht_cloth, 1);
        if (kr_p.ht_appear >= 0) menu_set(PG_HEAT, kr_p.ht_appear, 1);
        if (kr_p.ht_veh >= 0) menu_set(PG_HEAT, kr_p.ht_veh, 1);
    }
}

static int ht_scan(void) {
    static uint32_t chunk[0x4000]; /* 64 KB */
    uintptr_t at = 0x10000;
    const uintptr_t limit = 0x200000000ull;
    MEMORY_BASIC_INFORMATION mi;
    int added = 0;
    while (at < limit && ht.nrecs < HT_MAX_RECS && VirtualQuery((const void *)at, &mi, sizeof mi)) {
        uintptr_t end = (uintptr_t)mi.BaseAddress + mi.RegionSize;
        if (end <= at) break;
        int ok = mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE &&
                 (mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) &&
                 !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
        if (ok) {
            for (uintptr_t p = at; p < end && p < limit && ht.nrecs < HT_MAX_RECS; p += sizeof chunk) {
                size_t len = (size_t)((end - p) < sizeof chunk ? (end - p) : sizeof chunk);
                if (len < 8 || !mem_read(p, chunk, len)) continue;
                size_t n32 = len / 4;
                for (size_t i = 0; i + 1 < n32 && ht.nrecs < HT_MAX_RECS; i += 2) {
                    if (chunk[i + 1] != HT_TAG || !ht_tier_of(chunk[i])) continue;
                    uintptr_t hit = p + i * 4;
                    if (hit < HT_TIER_OFF) continue;
                    uintptr_t rec = hit - HT_TIER_OFF;
                    if (!ht_is_record(rec, NULL)) continue;
                    int dup = 0;
                    for (int j = 0; j < ht.nrecs; j++)
                        if (ht.recs[j].at == rec) {
                            dup = 1;
                            break;
                        }
                    if (!dup) {
                        ht_rec *r = &ht.recs[ht.nrecs++];
                        memset(r, 0, sizeof *r);
                        r->at = rec;
                        r->face.from = HT_FACE_FROM;
                        r->face.to = HT_FACE_TO;
                        r->outfit.from = HT_OUTFIT_FROM;
                        r->outfit.to = HT_OUTFIT_TO;
                        r->car.from = HT_CAR_FROM;
                        r->car.to = HT_CAR_TO;
                        added++;
                    }
                }
            }
        }
        at = end;
    }
    return added;
}

static void ht_hide_part(uintptr_t rec, ht_part *p) {
    if (p->hidden) return;
    uint32_t cur[8] = {0};
    size_t cnt = (p->to - p->from) / 4;
    if (!mem_read(rec + p->from, cur, cnt * 4)) return;
    for (size_t k = 0; k < cnt; k++) p->saved[k] = (cur[k] && ht_write32_if(rec + p->from + 4 * k, cur[k], 0)) ? cur[k] : 0;
    p->hidden = 1;
}

static void ht_show_part(uintptr_t rec, ht_part *p) {
    if (!p->hidden) return;
    size_t cnt = (p->to - p->from) / 4;
    for (size_t k = 0; k < cnt; k++)
        if (p->saved[k]) ht_write32_if(rec + p->from + 4 * k, 0, p->saved[k]);
    p->hidden = 0;
}

static void ht_apply_icons(void) {
    ht_forget_gone(0);
    for (int i = 0; i < ht.nrecs; i++) {
        if (!ht_is_record(ht.recs[i].at, NULL)) continue;
        if (ht.appear_on) ht_show_part(ht.recs[i].at, &ht.recs[i].face);
        else ht_hide_part(ht.recs[i].at, &ht.recs[i].face);
        if (ht.cloth_on) ht_show_part(ht.recs[i].at, &ht.recs[i].outfit);
        else ht_hide_part(ht.recs[i].at, &ht.recs[i].outfit);
        if (ht.veh_on) ht_show_part(ht.recs[i].at, &ht.recs[i].car);
        else ht_hide_part(ht.recs[i].at, &ht.recs[i].car);
    }
}

static void ht_clear_all(char *note, size_t n) {
    ht_forget_gone(0);
    ht_scan();
    int cleared = 0;
    for (int i = 0; i < ht.nrecs; i++) {
        uint32_t t = 0;
        if (ht_is_record(ht.recs[i].at, &t) && ht_write32_if(ht.recs[i].at + HT_TIER_OFF, t, 0)) cleared++;
    }
    ht_forget_gone(1);
    if (cleared) _snprintf_s(note, n, _TRUNCATE, "Heat cleared (%d record%s)", cleared, cleared == 1 ? "" : "s");
    else strcpy(note, "No active heat records found");
}

static void ht_clear_id(char *note, size_t n) {
    ht_forget_gone(0);
    if (ht.nrecs == 0) ht_scan();
    if (ht.nrecs == 0) {
        strcpy(note, "No active heat records found");
        return;
    }
    ht.cloth_on = ht.appear_on = ht.veh_on = 0;
    if (kr_p.ht_cloth >= 0) menu_set(PG_HEAT, kr_p.ht_cloth, 0);
    if (kr_p.ht_appear >= 0) menu_set(PG_HEAT, kr_p.ht_appear, 0);
    if (kr_p.ht_veh >= 0) menu_set(PG_HEAT, kr_p.ht_veh, 0);
    ht_apply_icons();
    _snprintf_s(note, n, _TRUNCATE, "Identification cleared (%d record%s)", ht.nrecs, ht.nrecs == 1 ? "" : "s");
}

static void ht_tick(ULONGLONG now) {
    if (kr_p.ht_level < 0 || now < ht.next_check) return;
    ht.next_check = now + 1000;
    ht_forget_gone(1);
    int max_lv = 0;
    for (int i = 0; i < ht.nrecs; i++) {
        uint32_t t = 0;
        if (ht_is_record(ht.recs[i].at, &t)) {
            int lv = ht_tier_of(t);
            if (lv > max_lv) max_lv = lv;
        }
    }
    char buf[32];
    if (max_lv > 0) _snprintf_s(buf, sizeof buf, _TRUNCATE, "Tier %d (%d rec)", max_lv, ht.nrecs);
    else strcpy(buf, "None / not scanned");
    menu_set_info(PG_HEAT, kr_p.ht_level, buf);
}

/* ---- First Person in Vehicles (Kerosene camera component hook, build 1.0.2.1) ---- */
#define FP_CALL_SITE 0x04224457u
#define FP_SWITCH_RVA 0x00aa00f0u
#define FP_VTABLE_RVA 0x065b7d70u
#define FP_UPDATE_RVA 0x042240e0u
#define FP_MODE_OFF 0x98u
#define FP_REQ_OFF 0xa8u

static struct {
    int state; /* 0 unchecked, 1 ok, -1 unsupported */
    int patched, applied, restoring;
    int saved_req;
    int32_t orig_rel;
    uint8_t *stub;
    uintptr_t comp;
    ULONGLONG next_verify, restore_by;
} fpv = {.saved_req = -1};

static int fpv_check(void) {
    if (fpv.state) return fpv.state > 0;
    fpv.state = -1;
    if (!g_image_base) return 0;
    static const uint8_t sig0[11] = {0x48, 0x89, 0xf1, 0xe8, 0x94, 0xbc, 0x87, 0xfc, 0x48, 0x89, 0xf1};
    static const uint8_t sig1[22] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0x8b,
                                     0x89, 0xa4, 0x00, 0x00, 0x00, 0x8b, 0x9e, 0xa8, 0x00, 0x00, 0x00};
    uint8_t buf[24];
    if (!mem_read(g_image_base + FP_CALL_SITE - 3, buf, 11) || memcmp(buf, sig0, 11) != 0) return 0;
    if (!mem_read(g_image_base + FP_SWITCH_RVA, buf, 22) || memcmp(buf, sig1, 22) != 0) return 0;
    uint64_t slot5 = 0;
    if (!mem_read(g_image_base + FP_VTABLE_RVA + 5 * 8, &slot5, 8) || slot5 != g_image_base + FP_UPDATE_RVA) return 0;
    if (!mem_read(g_image_base + FP_CALL_SITE + 1, &fpv.orig_rel, 4)) return 0;
    fpv.state = 1;
    return 1;
}

static uint8_t *fpv_alloc_near(uintptr_t at) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    uintptr_t lo = at > 0x7ff00000ull ? at - 0x7ff00000ull : gran;
    uintptr_t hi = at + 0x7ff00000ull;
    for (uintptr_t d = gran; d < 0x7ff00000ull; d += gran) {
        for (int sgn = 0; sgn < 2; sgn++) {
            uintptr_t a = sgn ? ((at + d) & ~(gran - 1)) : ((at - d) & ~(gran - 1));
            if (a < lo || a > hi) continue;
            MEMORY_BASIC_INFORMATION mi;
            if (!VirtualQuery((const void *)a, &mi, sizeof mi) || mi.State != MEM_FREE) continue;
            void *p = VirtualAlloc((void *)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return (uint8_t *)p;
        }
    }
    return NULL;
}

static int fpv_write_rel(int32_t rel) {
    void *at = (void *)(g_image_base + FP_CALL_SITE + 1);
    DWORD old = 0, tmp = 0;
    if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    SIZE_T w = 0;
    int ok = WriteProcessMemory(GetCurrentProcess(), at, &rel, 4, &w) && w == 4;
    VirtualProtect(at, 4, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, 4);
    return ok;
}

static int fpv_arm(void) {
    if (fpv.patched) return 1;
    if (!fpv.stub) {
        fpv.stub = fpv_alloc_near(g_image_base + FP_CALL_SITE);
        if (!fpv.stub) return 0;
        static const uint8_t code[13] = {0x48, 0x89, 0x0d, 0x39, 0x00, 0x00, 0x00, 0xff, 0x25, 0x00, 0x00, 0x00, 0x00};
        memcpy(fpv.stub, code, sizeof code);
        uint64_t target = g_image_base + FP_SWITCH_RVA;
        memcpy(fpv.stub + sizeof code, &target, 8);
        memset(fpv.stub + 0x40, 0, 8);
        FlushInstructionCache(GetCurrentProcess(), fpv.stub, 0x48);
    }
    int64_t rel = (int64_t)(uintptr_t)fpv.stub - (int64_t)(g_image_base + FP_CALL_SITE + 5);
    if (rel < INT32_MIN || rel > INT32_MAX) return 0;
    *(volatile uint64_t *)(fpv.stub + 0x40) = 0;
    if (!fpv_write_rel((int32_t)rel)) return 0;
    fpv.patched = 1;
    return 1;
}

static void fpv_disarm(void) {
    if (!fpv.patched) return;
    if (fpv_write_rel(fpv.orig_rel)) fpv.patched = 0;
}

static int fpv_is_comp(uintptr_t c) {
    uint64_t vt = 0;
    return c > 0x10000 && mem_read(c, &vt, 8) && vt == g_image_base + FP_VTABLE_RVA;
}

static int fpv_write_int(uintptr_t a, int v) {
    SIZE_T w = 0;
    return WriteProcessMemory(GetCurrentProcess(), (void *)a, &v, 4, &w) && w == 4;
}

static void fpv_put_back(ULONGLONG now) {
    if (!fpv.applied || !fpv.comp) {
        fpv.applied = 0;
        return;
    }
    fpv.applied = 0;
    int cur = 0;
    if (!mem_read(fpv.comp + FP_REQ_OFF, &cur, 4) || cur != 2) return;
    int to = (fpv.saved_req >= 0 && fpv.saved_req != 2) ? fpv.saved_req : 0;
    fpv_write_int(fpv.comp + FP_REQ_OFF, to);
    fpv.restoring = (to != fpv.saved_req);
    fpv.restore_by = now + 2000;
}

static void fpv_tick(nat_ref ped, ULONGLONG now) {
    if (kr_p.fp_veh < 0) return;
    int want = menu_get(PG_VIEW, kr_p.fp_veh);
    if (fpv.restoring) {
        if (!fpv.comp || !fpv_is_comp(fpv.comp)) {
            fpv.restoring = 0;
        } else {
            int m = 0, req = 0;
            if (mem_read(fpv.comp + FP_MODE_OFF, &m, 4) && mem_read(fpv.comp + FP_REQ_OFF, &req, 4)) {
                if (m != 2 || now >= fpv.restore_by) {
                    if (req == 0) fpv_write_int(fpv.comp + FP_REQ_OFF, fpv.saved_req);
                    fpv.restoring = 0;
                }
            } else {
                fpv.restoring = 0;
            }
        }
    }
    if (!want) {
        if (fpv.applied) fpv_put_back(now);
        if (fpv.patched) fpv_disarm();
        return;
    }
    if (!fpv_check()) return;
    if (fpv.comp && !fpv_is_comp(fpv.comp)) {
        fpv.comp = 0;
        fpv.applied = 0;
        fpv.restoring = 0;
    }
    if (fpv.patched) {
        uint64_t c = *(volatile uint64_t *)(fpv.stub + 0x40);
        if (c && fpv_is_comp((uintptr_t)c)) {
            fpv_disarm();
            fpv.next_verify = now + 3000;
            if ((uintptr_t)c != fpv.comp) {
                fpv.comp = (uintptr_t)c;
                fpv.applied = 0;
                int req = -1;
                mem_read(fpv.comp + FP_REQ_OFF, &req, 4);
                fpv.saved_req = (req == 2) ? -1 : req;
            }
        }
    } else if (!fpv.comp || now >= fpv.next_verify) {
        if (!fpv_arm()) return;
    }
    if (!fpv.comp) return;
    /* Only force while in a vehicle (on-foot first person is handled by Self > First person). */
    if (!my_vehicle(ped).a) {
        if (fpv.applied) fpv_put_back(now);
        return;
    }
    fpv.restoring = 0;
    int req = 0;
    if (mem_read(fpv.comp + FP_REQ_OFF, &req, 4) && req != 2) {
        if (!fpv.applied) fpv.saved_req = req;
        fpv_write_int(fpv.comp + FP_REQ_OFF, 2);
        fpv.applied = 1;
    }
}

/* ---- Fight Like Your Character & Phone Guard ---- */
static const int kp_blockers[4] = {25, 131, 197, 724};
static const int kp_attr_ranks[16] = {0, 1, 2, 3, 19, 20, 24, 25, 26, 27, 29, 30, 31, 32, 33, 35};

static struct {
    nat_ref last_ped;
    uint32_t group, home, personality, brawl;
    int max_hp, hp, ranks[16], valid;
    ULONGLONG next_phone;
    int phone_was_open;
} kp_fight;

static void kp_capture_fighter(nat_ref p) {
    if (!exists(p)) return;
    kp_fight.valid = 1;
    kp_fight.group = (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){p.a, p.b}, 2, NULL);
    kp_fight.home = nat_ok(N_GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH)
                        ? (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH, (uint64_t[2]){p.a, p.b}, 2, NULL)
                        : 0;
    kp_fight.personality = nat_ok(N_GET_PED_INTERACTION_PERSONALITY)
                               ? (uint32_t)nat_call(N_GET_PED_INTERACTION_PERSONALITY, (uint64_t[2]){p.a, p.b}, 2, NULL)
                               : 0;
    kp_fight.brawl = nat_ok(N_GET_PED_BRAWLING_STYLE)
                         ? (uint32_t)nat_call(N_GET_PED_BRAWLING_STYLE, (uint64_t[2]){p.a, p.b}, 2, NULL)
                         : 0;
    kp_fight.max_hp = (int)nat_call(N_GET_ENTITY_MAX_HEALTH, (uint64_t[3]){p.a, p.b, 0}, 3, NULL);
    kp_fight.hp = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){p.a, p.b}, 2, NULL);
    for (int i = 0; i < 16; i++)
        kp_fight.ranks[i] = nat_ok(N_GET_ATTRIBUTE_RANK)
                                ? (int)nat_call(N_GET_ATTRIBUTE_RANK, (uint64_t[3]){p.a, p.b, (uint64_t)kp_attr_ranks[i]}, 3, NULL)
                                : 0;
}

static void kp_apply_fighter(nat_ref np) {
    if (kr_p.fight_like_me < 0 || !menu_get(PG_MODEL, kr_p.fight_like_me)) return;
    if (!kp_fight.valid || !exists(np)) return;
    int human = !nat_ok(N_IS_PED_HUMAN) || (nat_call(N_IS_PED_HUMAN, (uint64_t[2]){np.a, np.b}, 2, NULL) & 1);
    if (kp_fight.group)
        nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){np.a, np.b, kp_fight.group}, 3, NULL);
    if (kp_fight.home && nat_ok(N_SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH))
        nat_call(N_SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH, (uint64_t[3]){np.a, np.b, kp_fight.home}, 3, NULL);
    if (kp_fight.personality && nat_ok(N_SET_PED_INTERACTION_PERSONALITY))
        nat_call(N_SET_PED_INTERACTION_PERSONALITY, (uint64_t[3]){np.a, np.b, kp_fight.personality}, 3, NULL);
    if (human && kp_fight.brawl && nat_ok(N_SET_PED_BRAWLING_STYLE))
        nat_call(N_SET_PED_BRAWLING_STYLE, (uint64_t[3]){np.a, np.b, kp_fight.brawl}, 3, NULL);
    if (nat_ok(N_SET_ATTRIBUTE_BASE_RANK)) {
        for (int i = 0; i < 16; i++)
            if (kp_fight.ranks[i] > 0)
                nat_call(N_SET_ATTRIBUTE_BASE_RANK,
                         (uint64_t[4]){np.a, np.b, (uint64_t)kp_attr_ranks[i], (uint64_t)kp_fight.ranks[i]}, 4, NULL);
    }
    if (human && nat_ok(N_SET_PED_HEALTH_CONFIG))
        nat_call(N_SET_PED_HEALTH_CONFIG, (uint64_t[3]){np.a, np.b, 0xbaca8ef9u}, 3, NULL);
    for (int i = 0; i < 4; i++)
        nat_call(N_SET_PED_CONFIG_FLAG, (uint64_t[4]){np.a, np.b, (uint64_t)kp_blockers[i], 0}, 4, NULL);
    int cur_max = (int)nat_call(N_GET_ENTITY_MAX_HEALTH, (uint64_t[3]){np.a, np.b, 0}, 3, NULL);
    if (kp_fight.max_hp > cur_max && nat_ok(N_SET_ENTITY_MAX_HEALTH)) {
        nat_call(N_SET_ENTITY_MAX_HEALTH, (uint64_t[3]){np.a, np.b, (uint64_t)kp_fight.max_hp}, 3, NULL);
        cur_max = kp_fight.max_hp;
    }
    if (kp_fight.hp > 0) {
        int cur = (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){np.a, np.b}, 2, NULL);
        int target = kp_fight.hp > cur ? kp_fight.hp : cur;
        if (cur_max > 0 && target > cur_max) target = cur_max;
        nat_call(N_SET_ENTITY_HEALTH, (uint64_t[6]){np.a, np.b, (uint64_t)target, 0, 0, 0}, 6, NULL);
    }
}

static void kp_phone_and_fight_tick(nat_ref ped, ULONGLONG now) {
    /* Track protagonist stats before any model swap; apply fighter traits when swapped. */
    if (!mc.home.a) {
        if (ped.a && (ped.a != kp_fight.last_ped.a || ped.b != kp_fight.last_ped.b)) {
            kp_fight.last_ped = ped;
            kp_capture_fighter(ped);
        }
    } else if (ped.a && (ped.a != kp_fight.last_ped.a || ped.b != kp_fight.last_ped.b)) {
        kp_fight.last_ped = ped;
        kp_apply_fighter(ped);
    }

    /* Phone Guard: restore original character when phone opens while swapped to another model. */
    if (kr_p.phone_guard >= 0 && menu_get(PG_MODEL, kr_p.phone_guard) && mc.home.a && exists(mc.home) &&
        nat_ok(N_IS_PED_RUNNING_MOBILE_PHONE_TASK) && now >= kp_fight.next_phone) {
        kp_fight.next_phone = now + 250;
        int open = (int)(nat_call(N_IS_PED_RUNNING_MOBILE_PHONE_TASK, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1);
        if (open && !kp_fight.phone_was_open) {
            kp_fight.phone_was_open = 1;
            vec3 pos = coords_of(ped);
            float hd = entity_heading(ped);
            hide_body(mc.home, 0);
            nat_call(N_SET_ENTITY_COORDS_NO_OFFSET,
                     (uint64_t[8]){mc.home.a, mc.home.b, f2u(pos.x), f2u(pos.y), f2u(pos.z), 0, 0, 0}, 8, NULL);
            nat_call(N_SET_ENTITY_HEADING, (uint64_t[3]){mc.home.a, mc.home.b, f2u(hd)}, 3, NULL);
            nat_call(N_VI_CHANGE_PLAYER_PED, (uint64_t[6]){0, mc.home.a, mc.home.b, 0, 0, 0}, 6, NULL);
            if (mc.body.a && exists(mc.body)) delete_ped(mc.body);
            mc.home = (nat_ref){0, 0};
            mc.body = (nat_ref){0, 0};
            menu_note("Phone Guard: restored original character");
        } else if (!open) {
            kp_fight.phone_was_open = 0;
        }
    }
}

/* ---- Cash / Bank Locks & Readouts, Relationship & Profile Locks ---- */
static struct {
    int cash_locked_val, bank_locked_val;
    int rel_locked_val, prof_lucia_val, prof_jason_val;
    ULONGLONG next_lock;
} kp_locks;

static void kp_locks_tick(nat_ref ped, ULONGLONG now) {
    if (now < kp_locks.next_lock) return;
    kp_locks.next_lock = now + 750;

    int cash = (int)nat_call(N_GET_PED_MONEY, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    if (kr_p.cash_info >= 0) {
        char buf[32];
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "$%d", cash);
        menu_set_info(PG_STATS, kr_p.cash_info, buf);
    }
    if (kr_p.lock_cash >= 0 && menu_get(PG_STATS, kr_p.lock_cash)) {
        if (cash != kp_locks.cash_locked_val)
            nat_call(N_SET_PED_MONEY, (uint64_t[3]){ped.a, ped.b, (uint64_t)kp_locks.cash_locked_val}, 3, NULL);
    }
    if (kr_p.lock_rel >= 0 && menu_get(PG_STATS, kr_p.lock_rel) && r.st_rel >= 0) {
        int want = kp_locks.rel_locked_val;
        nat_call(N_VI_SET_REL_CAP, (uint64_t[1]){(uint64_t)want}, 1, NULL);
        nat_call(N_VI_SET_REL_LOW, (uint64_t[1]){(uint64_t)want}, 1, NULL);
    }
    if (kr_p.lock_prof >= 0 && menu_get(PG_STATS, kr_p.lock_prof)) {
        set_char_profile(0, kp_locks.prof_lucia_val);
        set_char_profile(1, kp_locks.prof_jason_val);
    }
}

/* ---- Jump Forward (45 deg) & Freeze Player ---- */
static struct {
    int was_jumping;
    int was_frozen;
} kp_move;

static void kp_move_tick(nat_ref ped) {
    if (kr_p.freeze_player >= 0) {
        int frz = menu_get(PG_MOVE, kr_p.freeze_player);
        if (frz || kp_move.was_frozen) {
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){ped.a, ped.b, (uint64_t)frz}, 3, NULL);
            kp_move.was_frozen = frz;
        }
    }
    if (kr_p.jump_fwd >= 0 && menu_get(PG_MOVE, kr_p.jump_fwd) && !my_vehicle(ped).a) {
        int j = (int)(nat_call(N_IS_PED_JUMPING, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1);
        if (j && !kp_move.was_jumping && nat_ok(N_GET_ENTITY_FORWARD_VECTOR)) {
            uint64_t ret[4] = {0};
            nat_call(N_GET_ENTITY_FORWARD_VECTOR, (uint64_t[2]){ped.a, ped.b}, 2, ret);
            vec3 fwd;
            memcpy(&fwd, ret, 12);
            float h = r.jump_height >= 0 ? (float)menu_get(PG_MOVE, r.jump_height) : 10.f;
            float spd = sqrtf(2.f * 9.81f * (h > 2.f ? h : 6.f)) * 0.65f;
            nat_call(N_SET_ENTITY_VELOCITY,
                     (uint64_t[5]){ped.a, ped.b, f2u(fwd.x * spd), f2u(fwd.y * spd), f2u(spd * 0.7f)}, 5, NULL);
        }
        kp_move.was_jumping = j;
    } else {
        kp_move.was_jumping = 0;
    }
}

/* ---- Copy Nearest NPC ---- */
static void kp_copy_nearest_npc(nat_ref ped, char *note, size_t n) {
    nat_ref list[64];
    int cnt = nearby(ped, 0, list, 64);
    vec3 me = coords_of(ped);
    nat_ref best = {0, 0};
    float best_d2 = 40.f * 40.f;
    for (int i = 0; i < cnt; i++) {
        if (!exists(list[i]) || list[i].a == ped.a) continue;
        if (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1) continue;
        vec3 p = coords_of(list[i]);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = list[i];
        }
    }
    if (!best.a) {
        strcpy(note, "No NPC within 40 m");
        return;
    }
    uint64_t m = model_of(best);
    for (int i = 0; i < MODEL_COUNT; i++) {
        if (models[i].hash == m) {
            model_change(ped, i, note, n);
            return;
        }
    }
    strcpy(note, "Nearest NPC model not in model list");
}

/* ---- Bring Other Protagonist ---- */
static void kp_bring_other_protagonist(nat_ref ped, char *note, size_t n) {
    if (!nat_ok(N_VI_GET_SECONDARY_PLAYER_PED)) {
        strcpy(note, "Secondary protagonist native unavailable");
        return;
    }
    uint64_t r2[4] = {0};
    nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, r2);
    nat_ref other = {r2[0], r2[1]};
    if (!exists(other) || other.a == ped.a) {
        strcpy(note, "Other protagonist not currently in world");
        return;
    }
    vec3 p = coords_of(ped);
    float hd = entity_heading(ped) * 0.0174533f;
    p.x -= sinf(hd) * 2.0f;
    p.y += cosf(hd) * 2.0f;
    nat_call(N_SET_ENTITY_COORDS_NO_OFFSET,
             (uint64_t[8]){other.a, other.b, f2u(p.x), f2u(p.y), f2u(p.z), 0, 0, 0}, 8, NULL);
    _snprintf_s(note, n, _TRUNCATE, "Brought other protagonist to you");
}

/* ---- Init / Event / Tick ---- */
static void kp_init(void) {
    kr_p.fast_regen = row_live(PG_HEALTH, "Fast health regeneration", nat_ok(N_SET_ENTITY_HEALTH));
    kr_p.refill_focus = row_live(PG_HEALTH, "Refill focus", nat_ok(N_VI_FILL_PLAYER_SPECIAL_ABILITY_PART));
    kr_p.armour_vest = row_live(PG_SELF, "Armour vest", nat_ok(N_VI_GET_PED_VITAL_MAX));
    kr_p.armour_info = row_live(PG_SELF, "Armour", nat_ok(N_VI_GET_PED_VITAL_MAX));
    kr_p.jump_fwd = row_live(PG_MOVE, "Jump forward (45 deg)", nat_ok(N_IS_PED_JUMPING));
    kr_p.freeze_player = row_live(PG_MOVE, "Freeze player", nat_ok(N_FREEZE_ENTITY_POSITION));
    kr_p.bring_other = row_live(PG_STATS, "Bring other protagonist", nat_ok(N_VI_GET_SECONDARY_PLAYER_PED));
    kr_p.lock_rel = row_live(PG_STATS, "Lock relationship", nat_ok(N_VI_SET_REL_CAP));
    kr_p.lock_prof = row_live(PG_STATS, "Lock criminal profile", nat_ok(N_VI_SET_PROFILE_LEVEL));
    kr_p.cash_info = row_live(PG_STATS, "Current cash", nat_ok(N_GET_PED_MONEY));
    kr_p.lock_cash = row_live(PG_STATS, "Lock cash", nat_ok(N_SET_PED_MONEY));
    kr_p.set_cash = row_live(PG_STATS, "Set cash (type)", nat_ok(N_SET_PED_MONEY));
    if (kr_p.set_cash >= 0) menu_set_text_row(PG_STATS, kr_p.set_cash);
    kr_p.fp_veh = row_live(PG_VIEW, "First person in vehicles", fpv_check());
    kr_p.phone_guard = row_live(PG_MODEL, "Phone guard (auto-restore)", nat_ok(N_IS_PED_RUNNING_MOBILE_PHONE_TASK));
    if (kr_p.phone_guard >= 0) menu_set(PG_MODEL, kr_p.phone_guard, 1);
    kr_p.fight_like_me = row_live(PG_MODEL, "Fight like your character", nat_ok(N_SET_PED_CONFIG_FLAG));
    if (kr_p.fight_like_me >= 0) menu_set(PG_MODEL, kr_p.fight_like_me, 1);
    kr_p.copy_nearest = row_live(PG_MODEL, "Copy nearest NPC", nat_ok(N_GET_PED_NEARBY_PEDS));

    /* Heat subpage */
    static const menu_rowdef heat_rows[] = {
        {"Heat level", ROW_INFO, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Clear heat", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Clear identification", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Clothing icon", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1, 0},
        {"Appearance icon", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1, 0},
        {"Vehicle icon", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1, 0},
    };
    menu_set_page_rows(PG_HEAT, "Heat", heat_rows, (int)(sizeof heat_rows / sizeof *heat_rows));
    menu_no_save(PG_HEAT, -1);
    kr_p.ht_level = 0;
    kr_p.ht_clear = 1;
    kr_p.ht_clear_id = 2;
    kr_p.ht_cloth = 3;
    kr_p.ht_appear = 4;
    kr_p.ht_veh = 5;
    menu_set(PG_HEAT, kr_p.ht_cloth, 1);
    menu_set(PG_HEAT, kr_p.ht_appear, 1);
    menu_set(PG_HEAT, kr_p.ht_veh, 1);
}

static int kp_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_SELF && e->row == kr_p.armour_vest) {
        kp_vest_start(ped, note, n);
        return 1;
    }
    if (e->page == PG_HEALTH && e->row == kr_p.refill_focus) {
        nat_call(N_VI_FILL_PLAYER_SPECIAL_ABILITY_PART, (uint64_t[2]){0, 0}, 2, NULL);
        nat_call(N_VI_CHARGE_SPECIAL_ABILITY, (uint64_t[3]){0, 1, 0}, 3, NULL);
        strcpy(note, "Focus refilled");
        return 1;
    }
    if (e->page == PG_STATS) {
        if (e->row == kr_p.bring_other) {
            kp_bring_other_protagonist(ped, note, n);
            return 1;
        }
        if (e->row == kr_p.lock_cash && e->value) {
            kp_locks.cash_locked_val = (int)nat_call(N_GET_PED_MONEY, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
            _snprintf_s(note, n, _TRUNCATE, "Cash locked at $%d", kp_locks.cash_locked_val);
            return 1;
        }
        if (e->row == kr_p.set_cash && e->text[0]) {
            int val = atoi(e->text);
            if (val < 0) val = 0;
            nat_call(N_SET_PED_MONEY, (uint64_t[3]){ped.a, ped.b, (uint64_t)val}, 3, NULL);
            kp_locks.cash_locked_val = val;
            _snprintf_s(note, n, _TRUNCATE, "Cash set to $%d", val);
            return 1;
        }
        if (e->row == kr_p.lock_rel && e->value) {
            kp_locks.rel_locked_val = r.st_rel_pts >= 0 ? menu_get(PG_STATS, r.st_rel_pts) : 50;
            strcpy(note, "Relationship locked");
            return 1;
        }
        if (e->row == kr_p.lock_prof && e->value) {
            kp_locks.prof_lucia_val = r.st_lucia0 >= 0 ? menu_get(PG_STATS, r.st_lucia0) : 3;
            kp_locks.prof_jason_val = r.st_jason0 >= 0 ? menu_get(PG_STATS, r.st_jason0) : 3;
            strcpy(note, "Criminal profile locked");
            return 1;
        }
    }
    if (e->page == PG_MODEL && e->row == kr_p.copy_nearest) {
        kp_copy_nearest_npc(ped, note, n);
        return 1;
    }
    if (e->page == PG_HEAT) {
        if (e->row == kr_p.ht_clear) {
            ht_clear_all(note, n);
            return 1;
        }
        if (e->row == kr_p.ht_clear_id) {
            ht_clear_id(note, n);
            return 1;
        }
        if (e->row == kr_p.ht_cloth || e->row == kr_p.ht_appear || e->row == kr_p.ht_veh) {
            if (e->row == kr_p.ht_cloth) ht.cloth_on = e->value;
            if (e->row == kr_p.ht_appear) ht.appear_on = e->value;
            if (e->row == kr_p.ht_veh) ht.veh_on = e->value;
            if (ht.nrecs == 0) ht_scan();
            if (ht.nrecs == 0) {
                strcpy(note, "No active heat records found");
            } else {
                ht_apply_icons();
                _snprintf_s(note, n, _TRUNCATE, "Heat icons updated (%d rec)", ht.nrecs);
            }
            return 1;
        }
    }
    return 0;
}

static void kp_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    kp_regen_tick(ped, now);
    kp_vest_tick(ped, now);
    kp_move_tick(ped);
    kp_locks_tick(ped, now);
    kp_phone_and_fight_tick(ped, now);
    fpv_tick(ped, now);
    ht_tick(now);
}
