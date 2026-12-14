/* Kerosene-ported Weapon, Teleport, and World features:
 * - Weapons: Delete Gun, Force Gun, Drop Current Weapon, Remove All Ammo, Weapon Loadouts (PG_LOADOUTS)
 * - Teleport: Undo Last Teleport (10-deep), Go to Coordinates (X Y [Z]), Current Position readout,
 *   Saved Bookmarks (PG_BOOKMARKS -> florida_bookmarks.txt)
 * - World: Keep Area Clear, Spare Story Missions, Freeze Traffic & Peds, Traffic & Ped Density (with true None),
 *   No Random Police, World Gravity, Snow Day (1.0.2.1 snow override + hail timecycle), Force Mission Fail. */

static struct {
    /* Weapons */
    int del_gun, force_gun, drop_weap, rem_ammo;
    /* Teleport */
    int tp_undo, tp_coords, tp_pos_info;
    int bm_slot, bm_info, bm_save, bm_save_cam, bm_tp, bm_del;
    /* World & Weather */
    int w_freeze_all, w_traffic, w_peds, w_no_cops, w_gravity, w_fail;
    int clr_keep, clr_spare;
    int snow_day;
} kr_w = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

/* ---- Shared raycast helper for Delete Gun & Force Gun ---- */
static int kw_aim_raycast(nat_ref ped, float dist, vec3 *hit_pos, nat_ref *hit_ent) {
    if (!nat_ok(N_START_SHAPE_TEST_LOS_PROBE) || !nat_ok(N_GET_SHAPE_TEST_RESULT)) return 0;
    uint64_t r2[4] = {0};
    nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, r2);
    vec3 cam;
    memcpy(&cam, r2, 12);
    nat_call(N_GET_FINAL_RENDERED_CAM_ROT, (uint64_t[1]){2}, 1, r2);
    vec3 rot;
    memcpy(&rot, r2, 12);
    float rx = rot.x, rz = rot.z;
    /* GTA VI cam rot is in radians if abs <= 6.3, else degrees */
    if (fabsf(rx) > 6.3f || fabsf(rz) > 6.3f) {
        rx *= 0.0174532925f;
        rz *= 0.0174532925f;
    }
    vec3 dir = {-sinf(rz) * cosf(rx), cosf(rz) * cosf(rx), sinf(rx)};
    vec3 from = {cam.x + dir.x * 1.0f, cam.y + dir.y * 1.0f, cam.z + dir.z * 1.0f};
    vec3 to = {cam.x + dir.x * dist, cam.y + dir.y * dist, cam.z + dir.z * dist};
    float p1[4] = {from.x, from.y, from.z, 0.f};
    float p2[4] = {to.x, to.y, to.z, 0.f};
    uint64_t a[9] = {0};
    memcpy(&a[0], p1, 16);
    memcpy(&a[2], p2, 16);
    a[4] = 0x1f; /* world + vehicles + peds + objects */
    a[5] = ped.a;
    a[6] = ped.b;
    a[7] = 7;
    int handle = (int)nat_call(N_START_SHAPE_TEST_LOS_PROBE, a, 8, NULL);
    if (!handle) return 0;
    int hit = 0;
    float end_p[4] = {0}, surf[4] = {0};
    nat_ref ent = {0, 0};
    uint64_t ga[5] = {(uint64_t)handle, (uint64_t)(uintptr_t)&hit, (uint64_t)(uintptr_t)end_p,
                      (uint64_t)(uintptr_t)surf, (uint64_t)(uintptr_t)&ent};
    int st = (int)nat_call(N_GET_SHAPE_TEST_RESULT, ga, 5, NULL);
    if (st == 2 && hit) {
        if (hit_pos) {
            hit_pos->x = end_p[0];
            hit_pos->y = end_p[1];
            hit_pos->z = end_p[2];
        }
        if (hit_ent) *hit_ent = ent;
        return 1;
    }
    return 0;
}

static void kw_gun_tick(nat_ref ped, ULONGLONG now) {
    static ULONGLONG next_shot;
    int del_on = kr_w.del_gun >= 0 && menu_get(PG_FUNGUNS, kr_w.del_gun);
    int frc_on = kr_w.force_gun >= 0 && menu_get(PG_FUNGUNS, kr_w.force_gun);
    if (!del_on && !frc_on) return;
    if (now < next_shot) return;
    if (!(nat_call(N_IS_PED_SHOOTING, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1)) return;
    next_shot = now + 120;
    vec3 hit_pos = {0};
    nat_ref hit_ent = {0, 0};
    if (!kw_aim_raycast(ped, 200.f, &hit_pos, &hit_ent) || !exists(hit_ent) || hit_ent.a == ped.a) return;
    if (nat_ok(N_IS_PED_A_PLAYER) && (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){hit_ent.a, hit_ent.b}, 2, NULL) & 1))
        return;
    if (del_on) {
        delete_ped(hit_ent);
    } else if (frc_on) {
        vec3 me = coords_of(ped);
        float dx = hit_pos.x - me.x, dy = hit_pos.y - me.y, dz = hit_pos.z - me.z;
        float len = sqrtf(dx * dx + dy * dy + dz * dz);
        if (len < 0.1f) len = 0.1f;
        float pwr = 45.f;
        kv_force_com(hit_ent, (dx / len) * pwr, (dy / len) * pwr, 12.f, 0);
    }
}

/* ---- Weapon Loadouts (PG_LOADOUTS) ---- */
static const struct {
    const char *name;
    uint32_t w[4];
} kw_loadouts[5] = {
    {"Street (Pistol + SMG + Bat)", {0x5875b5dcu, 0x2be6766bu, 0x958a4a8fu, 0}},
    {"Tactical (Carbine + Pistol + Grenade)", {0x83bf0278u, 0x5875b5dcu, 0x93e220bdu, 0}},
    {"Heavy (Shotgun + MG + RPG)", {0x1d073a89u, 0x9d07f764u, 0xb1ca77b1u, 0}},
    {"Marksman (Sniper + Pistol + Knife)", {0x05fc3c11u, 0x5875b5dcu, 0x99b507eau, 0}},
    {"Stealth (Pistol + Knife + Molotov)", {0x5875b5dcu, 0x99b507eau, 0x24b17070u, 0}},
};

static void kw_give_weapon_hash(nat_ref ped, uint32_t h) {
    if (!h) return;
    if (nat_ok(N_VI_GIVE_ITEM_TO_PED_ASYNC)) {
        uint64_t a[10] = {ped.a, ped.b, 0, 0, h, 1ull | (0xffffffffull << 32), 0xe4df46d5ull << 32, 1ull | (2ull << 32),
                          0, ASYNC_RESULT_TYPE};
        nat_call(N_VI_GIVE_ITEM_TO_PED_ASYNC, a, 10, NULL);
    }
    if (nat_ok(N_GET_PED_AMMO_TYPE_FROM_WEAPON) && nat_ok(N_SET_PED_AMMO_BY_TYPE)) {
        uint32_t ammo = (uint32_t)nat_call(N_GET_PED_AMMO_TYPE_FROM_WEAPON, (uint64_t[3]){ped.a, ped.b, h}, 3, NULL);
        if (ammo) nat_call(N_SET_PED_AMMO_BY_TYPE, (uint64_t[5]){ped.a, ped.b, ammo, 999, 0}, 5, NULL);
    }
}

/* ---- Teleport Undo Stack & Named Bookmarks (florida_bookmarks.txt) ---- */
#define KW_UNDO_MAX 10
#define KW_BM_MAX 20

typedef struct kw_spot {
    vec3 pos;
    float heading;
} kw_spot;

typedef struct kw_bookmark {
    int used;
    char name[40];
    vec3 pos;
    float heading;
} kw_bookmark;

static struct {
    kw_spot undo[KW_UNDO_MAX];
    int nundo;
    kw_bookmark bm[KW_BM_MAX];
    int nbm, bm_loaded;
    ULONGLONG next_pos_info;
} kw_tp;

static void kw_tp_push_undo(nat_ref ped) {
    nat_ref ent = my_vehicle(ped);
    if (!exists(ent)) ent = ped;
    if (!exists(ent)) return;
    if (kw_tp.nundo >= KW_UNDO_MAX) {
        memmove(&kw_tp.undo[0], &kw_tp.undo[1], (KW_UNDO_MAX - 1) * sizeof kw_tp.undo[0]);
        kw_tp.nundo = KW_UNDO_MAX - 1;
    }
    kw_tp.undo[kw_tp.nundo].pos = coords_of(ent);
    kw_tp.undo[kw_tp.nundo].heading = entity_heading(ent);
    kw_tp.nundo++;
}

static void kw_tp_exact(nat_ref ped, vec3 pos, float heading, int set_hdg, int record_undo) {
    if (record_undo) kw_tp_push_undo(ped);
    nat_ref ent = my_vehicle(ped);
    if (!exists(ent)) ent = ped;
    nat_call(N_SET_ENTITY_COORDS_NO_OFFSET, (uint64_t[8]){ent.a, ent.b, f2u(pos.x), f2u(pos.y), f2u(pos.z), 0, 0, 0}, 8,
             NULL);
    if (set_hdg && nat_ok(N_SET_ENTITY_HEADING))
        nat_call(N_SET_ENTITY_HEADING, (uint64_t[3]){ent.a, ent.b, f2u(heading)}, 3, NULL);
}

static void kw_bm_path(wchar_t *out, size_t n) { _snwprintf_s(out, n, _TRUNCATE, L"%sflorida_bookmarks.txt", log_dir()); }

static void kw_bm_save_file(void) {
    wchar_t path[MAX_PATH];
    kw_bm_path(path, MAX_PATH);
    FILE *f = _wfopen(path, L"wb");
    if (!f) return;
    fprintf(f, "# Florida bookmarks: name|x|y|z|heading\n");
    for (int i = 0; i < kw_tp.nbm; i++) {
        if (!kw_tp.bm[i].used) continue;
        fprintf(f, "%s|%.3f|%.3f|%.3f|%.3f\n", kw_tp.bm[i].name, kw_tp.bm[i].pos.x, kw_tp.bm[i].pos.y,
                kw_tp.bm[i].pos.z, kw_tp.bm[i].heading);
    }
    fclose(f);
}

static void kw_bm_load_file(void) {
    if (kw_tp.bm_loaded) return;
    kw_tp.bm_loaded = 1;
    wchar_t path[MAX_PATH];
    kw_bm_path(path, MAX_PATH);
    FILE *f = _wfopen(path, L"rb");
    if (!f) return;
    char line[256];
    kw_tp.nbm = 0;
    while (fgets(line, sizeof line, f) && kw_tp.nbm < KW_BM_MAX) {
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1++ = 0;
        float x = 0, y = 0, z = 0, h = 0;
        if (sscanf(p1, "%f|%f|%f|%f", &x, &y, &z, &h) >= 3) {
            kw_bookmark *b = &kw_tp.bm[kw_tp.nbm++];
            b->used = 1;
            strncpy_s(b->name, sizeof b->name, line, _TRUNCATE);
            b->pos.x = x;
            b->pos.y = y;
            b->pos.z = z;
            b->heading = h;
        }
    }
    fclose(f);
}

static void kw_bm_update_info(void) {
    if (kr_w.bm_slot < 0 || kr_w.bm_info < 0) return;
    kw_bm_load_file();
    int idx = menu_get(PG_BOOKMARKS, kr_w.bm_slot) - 1;
    if (idx < 0 || idx >= KW_BM_MAX) idx = 0;
    char buf[48];
    if (idx < kw_tp.nbm && kw_tp.bm[idx].used)
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "%s (%.0f, %.0f)", kw_tp.bm[idx].name, kw_tp.bm[idx].pos.x,
                    kw_tp.bm[idx].pos.y);
    else
        strcpy(buf, "Empty");
    menu_set_info(PG_BOOKMARKS, kr_w.bm_info, buf);
}

/* ---- World: Freeze Traffic & Peds, Densities, Keep Clear, No Cops, Gravity, Snow, Mission Fail ---- */
static const float kw_dens_vals[7] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
static const char *const kw_dens_opts[] = {"None", "x0.25", "x0.5", "x0.75", "Normal", "x1.5", "x2", NULL};
static const char *const kw_grav_opts[] = {"Normal", "Low", "Very low", "None", NULL};
static const char *const kw_snow_opts[] = {"Off", "Flurries", "Light", "Medium", "Heavy", "Blizzard", NULL};

#define KW_FROZEN_MAX 128
static struct {
    nat_ref frozen[KW_FROZEN_MAX];
    int nfrozen;
    int no_trains;
    ULONGLONG next_freeze, next_keep, next_sweep, next_cops, fail_armed;
    /* Snow override (1.0.2.1: reader 0x01F6D020, float override 0x0AB46408) */
    int snow_state; /* 0 unchecked, 1 ok, -1 bad */
    int snow_idx;
} kw_world;

static int kw_is_mission_ped_or_veh(nat_ref e) {
    if (kr_w.clr_spare < 0 || !menu_get(PG_CLEAR, kr_w.clr_spare)) return 0;
    if (!nat_ok(N_GET_ENTITY_POPULATION_TYPE)) return 0;
    return (uint32_t)nat_call(N_GET_ENTITY_POPULATION_TYPE, (uint64_t[2]){e.a, e.b}, 2, NULL) == 7u;
}

static void kw_unfreeze_all(void) {
    for (int i = 0; i < kw_world.nfrozen; i++)
        if (exists(kw_world.frozen[i]))
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){kw_world.frozen[i].a, kw_world.frozen[i].b, 0}, 3, NULL);
    kw_world.nfrozen = 0;
}

static void kw_sweep_area(nat_ref ped, float rad, int do_peds, int do_vehs) {
    nat_ref mine = my_vehicle(ped);
    vec3 me = coords_of(ped);
    nat_ref list[64];
    if (do_peds) {
        int n = nearby(ped, 0, list, 64);
        for (int i = 0; i < n; i++) {
            if (!exists(list[i]) || list[i].a == ped.a) continue;
            if (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1) continue;
            if (kw_is_mission_ped_or_veh(list[i])) continue;
            vec3 p = coords_of(list[i]);
            float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
            if (dx * dx + dy * dy + dz * dz <= rad * rad) delete_ped(list[i]);
        }
    }
    if (do_vehs) {
        int n = nearby(ped, 1, list, 64);
        for (int i = 0; i < n; i++) {
            if (!exists(list[i]) || list[i].a == mine.a) continue;
            if (kw_is_mission_ped_or_veh(list[i])) continue;
            vec3 p = coords_of(list[i]);
            float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
            if (dx * dx + dy * dy + dz * dz <= rad * rad) delete_ped(list[i]);
        }
    }
}

static int kw_snow_ok(void) {
    if (kw_world.snow_state) return kw_world.snow_state > 0;
    kw_world.snow_state = -1;
    if (!g_image_base) return 0;
    static const uint8_t sig[12] = {0x48, 0x83, 0xec, 0x28, 0xc5, 0xfa, 0x10, 0x05, 0xdc, 0x93, 0xbd, 0x08};
    uint8_t buf[12];
    if (!mem_read(g_image_base + 0x01f6d020u, buf, 12) || memcmp(buf, sig, 12) != 0) return 0;
    kw_world.snow_state = 1;
    return 1;
}

static void kw_apply_snow(int idx, char *note, size_t n) {
    static const struct {
        const char *w;
        float hail, level, wind;
    } levels[6] = {
        {NULL, 0.f, -0.01f, -1.f},        {"am_drizzle", 0.6f, 0.4f, -1.f},
        {"am_drizzle", 1.0f, 0.6f, -1.f}, {"am_rain", 1.0f, 0.8f, -1.f},
        {"am_heavyrain", 1.0f, 1.0f, -1.f}, {"am_heavyrain", 1.0f, 1.0f, 12.f},
    };
    if (idx < 0 || idx >= 6) idx = 0;
    kw_world.snow_idx = idx;
    if (kw_snow_ok()) {
        float lv = levels[idx].level;
        SIZE_T wr = 0;
        WriteProcessMemory(GetCurrentProcess(), (void *)(g_image_base + 0x0ab46408u), &lv, 4, &wr);
    }
    if (idx == 0) {
        if (nat_ok(N_CLEAR_TIMECYCLE_MODIFIER)) nat_call(N_CLEAR_TIMECYCLE_MODIFIER, NULL, 0, NULL);
        if (nat_ok(N_CLEAR_WEATHER_TYPE_PERSIST)) nat_call(N_CLEAR_WEATHER_TYPE_PERSIST, NULL, 0, NULL);
        if (nat_ok(N_SET_WIND_SPEED)) nat_call(N_SET_WIND_SPEED, (uint64_t[1]){f2u(-1.f)}, 1, NULL);
        strcpy(note, "Snow Day off");
        return;
    }
    uint32_t wh = joaat(levels[idx].w);
    if (nat_ok(N_SET_WEATHER_TYPE))
        nat_call(N_SET_WEATHER_TYPE, (uint64_t[7]){wh, 1, 1, 0, f2u(0.f), 2, 0}, 7, NULL);
    if (nat_ok(N_SET_TRANSITION_TIMECYCLE_MODIFIER)) {
        uint32_t hh = joaat("w_mod_misc_Hail");
        nat_call(N_SET_TRANSITION_TIMECYCLE_MODIFIER, (uint64_t[2]){hh, f2u(1.0f)}, 2, NULL);
        if (nat_ok(N_SET_TIMECYCLE_MODIFIER_STRENGTH))
            nat_call(N_SET_TIMECYCLE_MODIFIER_STRENGTH, (uint64_t[1]){f2u(levels[idx].hail)}, 1, NULL);
    }
    if (nat_ok(N_SET_WIND_SPEED)) nat_call(N_SET_WIND_SPEED, (uint64_t[1]){f2u(levels[idx].wind)}, 1, NULL);
    _snprintf_s(note, n, _TRUNCATE, "Snow Day: %s", kw_snow_opts[idx]);
}

/* ---- Init / Event / Tick ---- */
static void kw_init(void) {
    /* Weapons */
    kr_w.del_gun = row_live(PG_FUNGUNS, "Delete gun", nat_ok(N_START_SHAPE_TEST_LOS_PROBE) && nat_ok(N_DELETE_ENTITY));
    kr_w.force_gun = row_live(PG_FUNGUNS, "Force gun",
                              nat_ok(N_START_SHAPE_TEST_LOS_PROBE) && nat_ok(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS));
    kr_w.drop_weap = row_live(PG_WEAPON, "Drop current weapon", nat_ok(N_MAKE_PED_DROP_WEAPON));
    kr_w.rem_ammo = row_live(PG_WEAPON, "Remove all ammo", nat_ok(N_SET_PED_AMMO_BY_TYPE));

    static menu_rowdef lo_rows[5];
    for (int i = 0; i < 5; i++) {
        lo_rows[i] = (menu_rowdef){kw_loadouts[i].name, ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0};
    }
    menu_set_page_rows(PG_LOADOUTS, "Weapon Loadouts", lo_rows, 5);

    /* Teleport */
    kr_w.tp_undo = row_live(PG_TELEPORT, "Undo last teleport", nat_ok(N_SET_ENTITY_COORDS_NO_OFFSET));
    kr_w.tp_coords = row_live(PG_TELEPORT, "Go to coordinates (X Y Z)", nat_ok(N_SET_ENTITY_COORDS_NO_OFFSET));
    if (kr_w.tp_coords >= 0) menu_set_text_row(PG_TELEPORT, kr_w.tp_coords);
    kr_w.tp_pos_info = row_live(PG_TELEPORT, "Current position", nat_ok(N_GET_ENTITY_COORDS));

    static const menu_rowdef bm_rows[] = {
        {"Slot", ROW_SLIDER, 1, 0, NULL, 1, KW_BM_MAX, 1, 1, 0},
        {"Bookmark", ROW_INFO, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Save current location (type name)", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Save camera location", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Teleport to bookmark", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Delete bookmark", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_BOOKMARKS, "Saved Bookmarks", bm_rows, (int)(sizeof bm_rows / sizeof *bm_rows));
    kr_w.bm_slot = 0;
    kr_w.bm_info = 1;
    kr_w.bm_save = 2;
    kr_w.bm_save_cam = 3;
    kr_w.bm_tp = 4;
    kr_w.bm_del = 5;
    menu_set_text_row(PG_BOOKMARKS, kr_w.bm_save);
    kw_bm_update_info();

    /* World & Weather */
    kr_w.w_freeze_all = row_live(PG_WORLD, "Freeze traffic & peds", nat_ok(N_FREEZE_ENTITY_POSITION));
    kr_w.w_traffic = row_live(PG_WORLD, "Traffic density", nat_ok(N_SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME));
    if (kr_w.w_traffic >= 0) menu_set(PG_WORLD, kr_w.w_traffic, 4); /* Normal */
    kr_w.w_peds = row_live(PG_WORLD, "Pedestrian density", nat_ok(N_SET_PED_DENSITY_MULTIPLIER_THIS_FRAME));
    if (kr_w.w_peds >= 0) menu_set(PG_WORLD, kr_w.w_peds, 4); /* Normal */
    kr_w.w_no_cops = row_live(PG_WORLD, "No random police", nat_ok(N_SET_CREATE_RANDOM_COPS));
    kr_w.w_gravity = row_live(PG_WORLD, "World gravity", nat_ok(N_SET_GRAVITY_LEVEL));
    kr_w.w_fail = row_live(PG_WORLD, "Force mission fail (Wasted)", nat_ok(N_SET_ENTITY_HEALTH));
    kr_w.clr_keep = row_live(PG_CLEAR, "Keep area clear", nat_ok(N_DELETE_ENTITY));
    kr_w.clr_spare = row_live(PG_CLEAR, "Spare story missions", nat_ok(N_GET_ENTITY_POPULATION_TYPE));
    if (kr_w.clr_spare >= 0) menu_set(PG_CLEAR, kr_w.clr_spare, 1);
    kr_w.snow_day = row_live(PG_WEATHER, "Snow day", nat_ok(N_SET_WEATHER_TYPE));
}

static int kw_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_WEAPON) {
        if (e->row == kr_w.drop_weap) {
            nat_call(N_MAKE_PED_DROP_WEAPON, (uint64_t[6]){ped.a, ped.b, 1, 0, 1, 1}, 6, NULL);
            strcpy(note, "Dropped current weapon");
            return 1;
        }
        if (e->row == kr_w.rem_ammo) {
            uint64_t out[2] = {0};
            nat_call(N_GET_CURRENT_PED_WEAPON, (uint64_t[5]){ped.a, ped.b, (uint64_t)(uintptr_t)out, 0, 0}, 5, NULL);
            uint32_t w = (uint32_t)out[0];
            if (w && nat_ok(N_GET_PED_AMMO_TYPE_FROM_WEAPON)) {
                uint32_t ammo =
                    (uint32_t)nat_call(N_GET_PED_AMMO_TYPE_FROM_WEAPON, (uint64_t[3]){ped.a, ped.b, w}, 3, NULL);
                if (ammo) nat_call(N_SET_PED_AMMO_BY_TYPE, (uint64_t[5]){ped.a, ped.b, ammo, 0, 0}, 5, NULL);
            }
            strcpy(note, "Removed ammo for held weapon");
            return 1;
        }
    }
    if (e->page == PG_LOADOUTS && e->row >= 0 && e->row < 5) {
        for (int i = 0; i < 4; i++)
            if (kw_loadouts[e->row].w[i]) kw_give_weapon_hash(ped, kw_loadouts[e->row].w[i]);
        _snprintf_s(note, n, _TRUNCATE, "Equipped %s", kw_loadouts[e->row].name);
        return 1;
    }
    if (e->page == PG_TELEPORT) {
        if (e->row == kr_w.tp_undo) {
            if (kw_tp.nundo <= 0) {
                strcpy(note, "No teleport to undo");
            } else {
                kw_spot s = kw_tp.undo[--kw_tp.nundo];
                kw_tp_exact(ped, s.pos, s.heading, 1, 0);
                _snprintf_s(note, n, _TRUNCATE, "Restored previous spot (%d left)", kw_tp.nundo);
            }
            return 1;
        }
        if (e->row == kr_w.tp_coords && e->text[0]) {
            char buf[64];
            strncpy_s(buf, sizeof buf, e->text, _TRUNCATE);
            for (int i = 0; buf[i]; i++)
                if (buf[i] == ',' || buf[i] == ';') buf[i] = ' ';
            float x = 0, y = 0, z = 0;
            int cnt = sscanf(buf, "%f %f %f", &x, &y, &z);
            if (cnt < 2) {
                strcpy(note, "Enter X Y Z or X Y");
            } else {
                if (cnt == 2) z = coords_of(ped).z + 2.0f;
                kw_tp_exact(ped, (vec3){x, y, z}, 0.f, 0, 1);
                _snprintf_s(note, n, _TRUNCATE, "Teleported to %.1f, %.1f, %.1f", x, y, z);
            }
            return 1;
        }
    }
    if (e->page == PG_BOOKMARKS) {
        kw_bm_load_file();
        int idx = menu_get(PG_BOOKMARKS, kr_w.bm_slot) - 1;
        if (idx < 0 || idx >= KW_BM_MAX) idx = 0;
        if (e->row == kr_w.bm_slot) {
            kw_bm_update_info();
            return 1;
        }
        if (e->row == kr_w.bm_save && e->text[0]) {
            if (idx >= kw_tp.nbm) kw_tp.nbm = idx + 1;
            nat_ref ent = my_vehicle(ped);
            if (!exists(ent)) ent = ped;
            kw_tp.bm[idx].used = 1;
            strncpy_s(kw_tp.bm[idx].name, sizeof kw_tp.bm[idx].name, e->text, _TRUNCATE);
            kw_tp.bm[idx].pos = coords_of(ent);
            kw_tp.bm[idx].heading = entity_heading(ent);
            kw_bm_save_file();
            kw_bm_update_info();
            _snprintf_s(note, n, _TRUNCATE, "Saved bookmark \"%s\"", kw_tp.bm[idx].name);
            return 1;
        }
        if (e->row == kr_w.bm_save_cam) {
            uint64_t r2[4] = {0};
            nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, r2);
            vec3 cp;
            memcpy(&cp, r2, 12);
            if (idx >= kw_tp.nbm) kw_tp.nbm = idx + 1;
            kw_tp.bm[idx].used = 1;
            _snprintf_s(kw_tp.bm[idx].name, sizeof kw_tp.bm[idx].name, _TRUNCATE, "Cam %d", idx + 1);
            kw_tp.bm[idx].pos = cp;
            kw_tp.bm[idx].heading = 0.f;
            kw_bm_save_file();
            kw_bm_update_info();
            _snprintf_s(note, n, _TRUNCATE, "Saved camera spot to slot %d", idx + 1);
            return 1;
        }
        if (e->row == kr_w.bm_tp) {
            if (idx >= kw_tp.nbm || !kw_tp.bm[idx].used) {
                strcpy(note, "Bookmark slot is empty");
            } else {
                kw_tp_exact(ped, kw_tp.bm[idx].pos, kw_tp.bm[idx].heading, 1, 1);
                _snprintf_s(note, n, _TRUNCATE, "Teleported to %s", kw_tp.bm[idx].name);
            }
            return 1;
        }
        if (e->row == kr_w.bm_del) {
            if (idx < kw_tp.nbm) kw_tp.bm[idx].used = 0;
            kw_bm_save_file();
            kw_bm_update_info();
            _snprintf_s(note, n, _TRUNCATE, "Deleted bookmark slot %d", idx + 1);
            return 1;
        }
    }
    if (e->page == PG_WORLD) {
        if (e->row == kr_w.w_freeze_all && !e->value) {
            kw_unfreeze_all();
            strcpy(note, "Unfroze traffic & peds");
            return 1;
        }
        if (e->row == kr_w.w_no_cops) {
            nat_call(N_SET_CREATE_RANDOM_COPS, (uint64_t[1]){(uint64_t)(!e->value)}, 1, NULL);
            strcpy(note, e->value ? "Random police disabled" : "Random police enabled");
            return 1;
        }
        if (e->row == kr_w.w_gravity) {
            nat_call(N_SET_GRAVITY_LEVEL, (uint64_t[1]){(uint64_t)e->value}, 1, NULL);
            _snprintf_s(note, n, _TRUNCATE, "World gravity: %s", kw_grav_opts[e->value % 4]);
            return 1;
        }
        if (e->row == kr_w.w_fail) {
            ULONGLONG now = GetTickCount64();
            if (now > kw_world.fail_armed) {
                kw_world.fail_armed = now + 3000;
                strcpy(note, "Press again within 3 s to confirm mission fail");
            } else {
                kw_world.fail_armed = 0;
                if (r.god >= 0) menu_set(PG_SELF, r.god, 0);
                ped_bool(N_SET_ENTITY_INVINCIBLE, ped, 0);
                nat_call(N_SET_ENTITY_HEALTH, (uint64_t[6]){ped.a, ped.b, 0, 0, 0, 0}, 6, NULL);
                strcpy(note, "Mission failed (Wasted)");
            }
            return 1;
        }
    }
    if (e->page == PG_WEATHER && e->row == kr_w.snow_day) {
        kw_apply_snow(e->value, note, n);
        return 1;
    }
    return 0;
}

static void kw_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    kw_gun_tick(ped, now);

    /* Current position readout */
    if (kr_w.tp_pos_info >= 0 && menu_is_open() && menu_current_page() == PG_TELEPORT && now >= kw_tp.next_pos_info) {
        kw_tp.next_pos_info = now + 500;
        vec3 p = coords_of(ped);
        char buf[48];
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "%.1f, %.1f, %.1f", p.x, p.y, p.z);
        menu_set_info(PG_TELEPORT, kr_w.tp_pos_info, buf);
    }

    /* Traffic & Ped Density */
    int td = kr_w.w_traffic >= 0 ? menu_get(PG_WORLD, kr_w.w_traffic) : 4;
    int pd = kr_w.w_peds >= 0 ? menu_get(PG_WORLD, kr_w.w_peds) : 4;
    if (td >= 0 && td < 7 && td != 4) {
        uint64_t d = f2u(kw_dens_vals[td]);
        nat_call(N_SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
        if (nat_ok(N_SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME))
            nat_call(N_SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
        if (nat_ok(N_SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME))
            nat_call(N_SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
    }
    if (pd >= 0 && pd < 7 && pd != 4) {
        uint64_t d = f2u(kw_dens_vals[pd]);
        nat_call(N_SET_PED_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
        if (nat_ok(N_SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME))
            nat_call(N_SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
        if (nat_ok(N_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME))
            nat_call(N_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME, &d, 1, NULL);
    }
    int no_tr = (td == 0);
    if (no_tr != kw_world.no_trains) {
        kw_world.no_trains = no_tr;
        if (nat_ok(N_SET_RANDOM_TRAINS)) nat_call(N_SET_RANDOM_TRAINS, (uint64_t[1]){(uint64_t)(!no_tr)}, 1, NULL);
        if (nat_ok(N_SET_RANDOM_BOATS)) nat_call(N_SET_RANDOM_BOATS, (uint64_t[1]){(uint64_t)(!no_tr)}, 1, NULL);
    }
    if (no_tr && nat_ok(N_SET_AMBIENT_VEHICLE_RANGE_MULTIPLIER_THIS_FRAME))
        nat_call(N_SET_AMBIENT_VEHICLE_RANGE_MULTIPLIER_THIS_FRAME, (uint64_t[1]){f2u(0.f)}, 1, NULL);

    if ((td == 0 || pd == 0) && now >= kw_world.next_sweep) {
        kw_world.next_sweep = now + 1000;
        kw_sweep_area(ped, 100.f, pd == 0, td == 0);
    }

    /* Keep Area Clear */
    if (kr_w.clr_keep >= 0 && menu_get(PG_CLEAR, kr_w.clr_keep) && now >= kw_world.next_keep) {
        kw_world.next_keep = now + 1500;
        float rad = r.clr_radius >= 0 ? (float)menu_get(PG_CLEAR, r.clr_radius) : 50.f;
        int dp = r.clr_peds >= 0 ? menu_get(PG_CLEAR, r.clr_peds) : 1;
        int dv = r.clr_veh >= 0 ? menu_get(PG_CLEAR, r.clr_veh) : 1;
        kw_sweep_area(ped, rad, dp, dv);
    }

    /* No Random Police */
    if (kr_w.w_no_cops >= 0 && menu_get(PG_WORLD, kr_w.w_no_cops) && now >= kw_world.next_cops) {
        kw_world.next_cops = now + 750;
        nat_call(N_SET_CREATE_RANDOM_COPS, (uint64_t[1]){0}, 1, NULL);
    }

    /* Freeze Traffic & Peds */
    if (kr_w.w_freeze_all >= 0 && menu_get(PG_WORLD, kr_w.w_freeze_all) && now >= kw_world.next_freeze) {
        kw_world.next_freeze = now + 1000;
        nat_ref mine = my_vehicle(ped);
        nat_ref list[64];
        for (int pass = 0; pass < 2; pass++) {
            int n = nearby(ped, pass, list, 64);
            for (int i = 0; i < n && kw_world.nfrozen < KW_FROZEN_MAX; i++) {
                if (!exists(list[i]) || list[i].a == ped.a || list[i].a == mine.a) continue;
                if (pass == 0 && (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1))
                    continue;
                int dup = 0;
                for (int j = 0; j < kw_world.nfrozen; j++)
                    if (kw_world.frozen[j].a == list[i].a) {
                        dup = 1;
                        break;
                    }
                if (!dup) {
                    nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){list[i].a, list[i].b, 1}, 3, NULL);
                    kw_world.frozen[kw_world.nfrozen++] = list[i];
                }
            }
        }
    }
}
