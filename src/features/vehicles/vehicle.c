static void on_vehicle_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!v.a) {
        /* Toggles stay set and apply once you're in a vehicle. */
        int is_toggle = e->row == r.v_god || e->row == r.v_nodamage || e->row == r.v_tyres || e->row == r.v_autoflip ||
                        e->row == r.v_lock || e->row == r.v_doors || e->row == r.v_alarm || e->row == r.v_dirt ||
                        e->row == r.v_lights;
        if (!is_toggle) _snprintf_s(note, n, _TRUNCATE, "Not in a vehicle");
        return;
    }
    const int row = e->row;
    if (row == r.v_repair) {
        repair(v);
        _snprintf_s(note, n, _TRUNCATE, "Vehicle repaired");
    } else if (row == r.v_engine) {
        veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, VEH_FULL);
        engine_on(v, 1);
        _snprintf_s(note, n, _TRUNCATE, "Engine fixed");
    } else if (row == r.v_flip) {
        flip_upright(v);
    } else if (row == r.v_wash) {
        veh_float(N_SET_VEHICLE_DIRT_LEVEL, v, 0.0f);
        menu_set(PG_VEHICLE, r.v_dirt, 0);
    } else if (row == r.v_god) {
        set_invincible(v, e->value);
    } else if (row == r.v_nodamage) {
        veh_bool(N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, v, !e->value);
        if (nat_ok(N_SET_VEHICLE_STRONG)) veh_bool(N_SET_VEHICLE_STRONG, v, e->value);
        if (nat_ok(N_SET_VEHICLE_CAN_BREAK)) veh_bool(N_SET_VEHICLE_CAN_BREAK, v, !e->value);
        if (e->value) veh_float(N_SET_VEHICLE_BODY_HEALTH, v, VEH_FULL);
    } else if (row == r.v_tyres) {
        veh_bool(N_SET_VEHICLE_TYRES_CAN_BURST, v, !e->value);
    } else if (row == r.v_lock) {
        veh_int(N_SET_VEHICLE_DOORS_LOCKED, v, e->value ? 2 : 1);
    } else if (row == r.v_boost) {
        boost(v);
    } else if (row == r.v_dirt) {
        veh_float(N_SET_VEHICLE_DIRT_LEVEL, v, e->value * 15.0f / 100.0f);
    } else if (row == r.v_lights) {
        veh_int(N_SET_VEHICLE_LIGHTS, v, e->value == 1 ? 1 : 0); /* "Auto", "Off" */
    } else if (row == r.v_doors) {
        doors(v, e->value);
    } else if (row == r.v_alarm) {
        veh_bool(N_SET_VEHICLE_ALARM, v, e->value);
    }
    if ((row == r.v_kill || row == r.v_burst || row == r.v_destroy) && menu_get(PG_VEHICLE, r.v_god)) {
        /* God mode would stop these */
        menu_set(PG_VEHICLE, r.v_god, 0);
        set_invincible(v, 0);
    }
    if (row == r.v_kill) {
        veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, 0.0f);
        engine_on(v, 0);
    } else if (row == r.v_burst) {
        menu_set(PG_VEHICLE, r.v_tyres, 0);
        burst_tyres(v);
    } else if (row == r.v_destroy) {
        veh_float(N_SET_VEHICLE_BODY_HEALTH, v, 0.0f);
    } else if (row == r.v_explode) {
        menu_set(PG_VEHICLE, r.v_god, 0);
        set_invincible(v, 0);
        explode(v);
    }
}

static void veh_drive_tick(nat_ref ped, nat_ref v, unsigned tick_n) {
    game_pad pad;
    input_game_pad(&pad);
    if (menu_get(PG_VEHICLE, r.v_nocontact) && tick_n % 5 == 0) {
        nat_ref list[32];
        int n = nearby(ped, 1, list, 32);
        for (int i = 0; i < n; i++) {
            if (list[i].a == v.a && list[i].b == v.b) continue;
            collision(list[i], 0);
        }
    }
    if (menu_get(PG_VEHICLE, r.v_nospeedcap)) {
        veh_float(N_SET_VEHICLE_MAX_SPEED, v, 500.0f);
        veh_float(N_MODIFY_VEHICLE_TOP_SPEED, v, 100.0f);
    }
    if (menu_get(PG_VEHICLE, r.v_maxperf)) {
        veh_float(N_SET_VEHICLE_CHEAT_POWER_INCREASE, v, 1.8f);
        veh_float(N_MODIFY_VEHICLE_TOP_SPEED, v, 50.0f);
    }
    if ((menu_get(PG_VEHICLE, r.v_nitro) || menu_get(PG_VEHICLE, r.v_infnitro)) && (pad.buttons & GP_L3))
        boost(v);
    static int jump_was;
    int l3 = (pad.buttons & GP_L3) != 0;
    if (menu_get(PG_VEHICLE, r.v_jump) && l3 && !jump_was) {
        vec3 up = {0, 0, 14.0f};
        set_velocity(v, up);
    }
    jump_was = l3;
    int r2_target = menu_get(PG_VEHICLE, r.v_r2boost);
    if (r2_target > 0 && pad.ly > 0.25f) {
        float cur_ms = veh_get_float(N_GET_ENTITY_SPEED, v);
        float tgt_ms = r2_target / 3.6f;
        if (cur_ms < tgt_ms) {
            float nxt = cur_ms + 3.0f;
            if (nxt > tgt_ms) nxt = tgt_ms;
            uint64_t a[4] = {v.a, v.b, 0, 0};
            memcpy(&a[2], &nxt, 4);
            nat_call(N_SET_VEHICLE_FORWARD_SPEED, a, 4, NULL);
        }
    }
    if (menu_get(PG_VEHICLE, r.v_fly)) {
        float top = (float)menu_get(PG_VEHICLE, r.v_flyspeed);
        if (top < 50.0f) top = 100.0f;
        float sp = top / 3.6f;
        float yaw = cam_yaw();
        float fx = -sinf(yaw), fy = cosf(yaw);
        float vx = 0, vy = 0, vz = 0;
        if (pad.ly > 0.2f) { vx = fx * sp * pad.ly; vy = fy * sp * pad.ly; }
        if (pad.buttons & GP_RB) vz = 18.0f;
        if (pad.buttons & GP_LB) vz = -12.0f;
        if (vx != 0 || vy != 0 || vz != 0) {
            vec3 vel = {vx, vy, vz};
            set_velocity(v, vel);
        }
    }
    if (menu_get(PG_VEHICLE, r.v_stick) && tick_n % 4 == 0) {
        uint64_t a[5] = {v.a, v.b, 0, 0, 0};
        nat_call(N_SET_VEHICLE_ON_GROUND_PROPERLY, a, 5, NULL);
    }
    if (menu_get(PG_VEHICLE, r.v_air)) veh_bool(N_SET_VEHICLE_GRAVITY, v, 0);
    if (menu_get(PG_VEHICLE, r.v_water)) {
        vec3 p = coords_of(v);
        float wh[4] = {0};
        float pv[4] = {p.x, p.y, p.z + 2.0f, 0};
        uint64_t a[3] = {0, 0, (uint64_t)(uintptr_t)wh};
        memcpy(&a[0], pv, 16);
        if ((nat_call(N_GET_WATER_HEIGHT, a, 3, NULL) & 1) && p.z < wh[0] + 0.3f) {
            p.z = wh[0] + 0.4f;
            put_at(v, p);
        }
    }
    int spd_mode = menu_get(PG_VEHICLE, r.v_speedo);
    if (spd_mode > 0 && tick_n % 15 == 0) {
        float ms = veh_get_float(N_GET_ENTITY_SPEED, v);
        char sbuf[32];
        if (spd_mode == 1) _snprintf_s(sbuf, sizeof sbuf, _TRUNCATE, "%.0f km/h", ms * 3.6f);
        else _snprintf_s(sbuf, sizeof sbuf, _TRUNCATE, "%.0f mph", ms * 2.23694f);
        menu_note(sbuf);
    }
}

static nat_ref last_vehicle(void) {
    uint64_t ret[4] = {0};
    nat_call(N_VI_GET_PLAYERS_LAST_VEHICLE_B, NULL, 0, ret);
    nat_ref v = {ret[0], ret[1]};
    return v;
}

static int exists(nat_ref e);
/* 1 car, 2 bike, 3 aircraft, 4 boat, -1 trailer; unknown models default to car unless strict (0). */
static int veh_kind_s(uint64_t model, int strict) {
    for (int c = 0; c < VEHICLE_CATS; c++)
        for (int i = vehicle_cats[c].first; i < vehicle_cats[c].first + vehicle_cats[c].count; i++)
            if (vehicles[i].model == model) {
                if (!strcmp(vehicle_cats[c].name, "Trailers")) return -1; /* no seat */
                /* Strict mode restricts cars to Super..Vans (some Service models can't be entered). */
                if (strict && c > 10 && !(c >= 11 && c <= 15)) return 0;
                return c == 11 || c == 12 ? 2 : c == 14 || c == 15 ? 3 : c == 13 ? 4 : 1;
            }
    return strict ? 0 : 1;
}
static int veh_kind(uint64_t model) { return veh_kind_s(model, 0); }

static nat_ref find_nearest_veh_kind(nat_ref ped, float min_dist, int kind);
static nat_ref find_nearest_veh(nat_ref ped, float min_dist) { return find_nearest_veh_kind(ped, min_dist, 0); }

static nat_ref find_nearest_veh_kind(nat_ref ped, float min_dist, int kind) {
    nat_ref list[64];
    int n = nearby(ped, 1, list, 64);
    vec3 me = coords_of(ped);
    nat_ref mine = my_vehicle(ped);
    nat_ref best = {0, 0};
    float best_d2 = 1e9f, min_d2 = min_dist * min_dist;
    /* kind 5: unoccupied cars only (driver seat must be free). */
    nat_ref used[32];
    int nused = 0;
    if (kind == 5) {
        nat_ref peds[32];
        int np = nearby(ped, 0, peds, 32);
        for (int i = 0; i < np; i++) {
            if (peds[i].a == ped.a && peds[i].b == ped.b) continue;
            nat_ref pv = my_vehicle(peds[i]);
            if (pv.a) used[nused++] = pv;
        }
    }
    for (int i = 0; i < n; i++) {
        nat_ref e = list[i];
        if (e.a == mine.a && e.b == mine.b) continue;
        int taken = 0;
        for (int j = 0; j < nused && !taken; j++) taken = used[j].a == e.a && used[j].b == e.b;
        if (taken) continue;
        /* SET_PED_INTO_VEHICLE fails on wrecked vehicles. */
        if (!driveable(e)) continue;
        /* Skip trailers (-1); kind 5 requires a strict list car. */
        int vk = veh_kind_s(nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){e.a, e.b}, 2, NULL), kind == 5);
        if (vk < 0 || (kind && vk != (kind == 5 ? 1 : kind))) continue;
        vec3 p = coords_of(e);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= min_d2 && d2 < best_d2) {
            best_d2 = d2;
            best = e;
        }
    }
    /* No GET_CLOSEST_VEHICLE fallback: it can crash on vehicles with missing model info. */
    return best;
}

/* Guard against SET_PED_INTO_VEHICLE crashing on unloaded or invalid models. */
static int veh_seatable(nat_ref v) {
    if (!v.a || !exists(v)) return 0;
    uint64_t mdl = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){v.a, v.b}, 2, NULL);
    if (!mdl || !(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){mdl}, 1, NULL) & 1)) return 0;
    return (int)(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){mdl}, 1, NULL) & 1);
}

/* Retries SET_PED_INTO_VEHICLE for up to 30 ticks; config flag 51 = 0 selects driver seat. */
static struct {
    nat_ref ped, v;
    int tries;
} warp;

static void warp_issue(void) {
    uint64_t s[5] = {warp.ped.a, warp.ped.b, warp.v.a, warp.v.b, (uint64_t)(int64_t)-1};
    nat_call(N_SET_PED_INTO_VEHICLE, s, 5, NULL);
}

static int warp_into_veh(nat_ref ped, nat_ref v) {
    if (!veh_seatable(v)) {
        log_printf("features: not seating into %016llx:%016llx (model not valid or loaded)",
                   (unsigned long long)v.a, (unsigned long long)v.b);
        return 0;
    }
    /* Eject from a wrecked vehicle first; otherwise SET_PED_INTO_VEHICLE fails. */
    nat_ref cur = my_vehicle(ped);
    if (cur.a && !(cur.a == v.a && cur.b == v.b) && !driveable(cur)) {
        log_printf("features: warp: leaving a wrecked vehicle first");
        ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, ped);
    }
    nat_call(N_SET_PED_CONFIG_FLAG, (uint64_t[4]){ped.a, ped.b, 51, 0}, 4, NULL);
    vec3 me = coords_of(ped), at = coords_of(v);
    float dx = at.x - me.x, dy = at.y - me.y, dz = at.z - me.z;
    if (dx * dx + dy * dy + dz * dz > 36.0f) {
        float h = entity_heading(v) * 0.0174533f;
        put_at(ped, (vec3){at.x - cosf(h) * 2.5f, at.y - sinf(h) * 2.5f, at.z + 0.5f});
    }
    log_printf("features: warp into model %016llx", (unsigned long long)nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){v.a, v.b}, 2, NULL));
    warp.ped = ped, warp.v = v, warp.tries = 30;
    warp_issue();
    return 1;
}

static void warp_tick(void) {
    if (warp.tries <= 0) return;
    nat_ref in = my_vehicle(warp.ped);
    if (in.a == warp.v.a && in.b == warp.v.b) {
        if (warp.tries < 30) log_printf("features: warp: in the vehicle after %d more tries", 30 - warp.tries);
        warp.tries = 0;
        return;
    }
    if (--warp.tries == 0 || !exists(warp.v)) {
        log_printf("features: warp: not in the vehicle after 30 tries (in %llx, ragdoll %d, door lock %d)",
                   (unsigned long long)in.a,
                   (int)(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){warp.ped.a, warp.ped.b}, 2, NULL) & 1),
                   exists(warp.v) ? veh_get_int(N_GET_VEHICLE_DOOR_LOCK_STATUS, warp.v) : -1);
        warp.tries = 0;
        return;
    }
    /* Clear blocking tasks (e.g. ragdoll or exit anim) once at halfway. */
    if (warp.tries == 15) {
        log_printf("features: warp: not seated after 15 tries (in %llx, ragdoll %d), clearing the player's tasks",
                   (unsigned long long)in.a,
                   (int)(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){warp.ped.a, warp.ped.b}, 2, NULL) & 1));
        ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, warp.ped);
    }
    warp_issue();
}

/* Look up game text by label hash; returns NULL if exe prologue mismatches. */
static const char *text_label(uint32_t hash) {
    static const uint8_t head[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x4c, 0x8d, 0x35};
    if (!game_base || memcmp((const void *)(game_base + 0xb85cf0), head, sizeof head)) return NULL;
    typedef const char *(*text_fn)(uint64_t *ctx, uint32_t hash, uint8_t fallback);
    uint64_t ctx = 0xffffffff00000000ull;
    return ((text_fn)(game_base + 0xb85cf0))(&ctx, hash, 1);
}

static char veh_text[VEHICLE_COUNT][48];
static const char *veh_name[VEHICLE_COUNT];

static void name_vehicles_fallback(void) {
    for (int i = 0; i < VEHICLE_COUNT; i++) {
        if (vehicles[i].name) {
            veh_name[i] = vehicles[i].name;
        } else {
            _snprintf_s(veh_text[i], sizeof veh_text[i], _TRUNCATE, "Vehicle %08x", vehicles[i].label);
            veh_name[i] = veh_text[i];
        }
    }
}

/* Populate unnamed vehicles from game text (must run on script thread). */
static void resolve_vehicle_names(void) {
    int got = 0;
    for (int i = 0; i < VEHICLE_COUNT; i++) {
        if (vehicles[i].name) continue;
        const char *t = text_label(vehicles[i].label);
        if (t && t[0]) {
            strncpy_s(veh_text[i], sizeof veh_text[i], t, _TRUNCATE);
            got++;
        }
    }
    log_printf("features: vehicle names from game text: %d of %d (e.g. \"%s\", \"%s\")", got,
               VEHICLE_COUNT - 41, veh_name[0], veh_name[1]);
}

static const char *list_labels[400];

static int fill_vehicles(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= VEHICLE_CATS) return 0;
    const list_cat *c = &vehicle_cats[arg];
    for (int i = 0; i < c->count; i++) list_labels[i] = veh_name[c->first + i];
    *title = c->name;
    *labels = list_labels;
    *base = c->first;
    return c->count;
}

static struct {
    int idx;       /* vehicles[] index, -1 if idle */
    int requested; /* async create queued, searching for vehicle */
    ULONGLONG deadline;
    nat_ref made;
} vs = {-1};

static void vehicle_spawn(int idx, char *note, size_t n) {
    if (idx < 0 || idx >= VEHICLE_COUNT) return;
    uint64_t h = vehicles[idx].model;
    if (!(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){h}, 1, NULL) & 1)) {
        _snprintf_s(note, n, _TRUNCATE, "%s: not a model in this build", veh_name[idx]);
        return;
    }
    model_request(h);
    vs.idx = idx;
    vs.requested = 0;
    vs.deadline = GetTickCount64() + 12000;
    _snprintf_s(note, n, _TRUNCATE, "Spawning %s...", veh_name[idx]);
}

/* 12-cell create struct (model +0x00, -1 +0x1c, pos +0x20, heading +0x30, flags, float +0x54) + token + type. */
static void vehicle_create(uint64_t model, vec3 p, float heading) {
    uint64_t a[14] = {0};
    uint8_t *b = (uint8_t *)a;
    float pos[3] = {p.x, p.y, p.z}, f3 = 3.0f;
    int32_t m1 = -1;
    memcpy(b, &model, 8);
    memcpy(b + 0x1c, &m1, 4);
    memcpy(b + 0x20, pos, 12);
    memcpy(b + 0x30, &heading, 4);
    b[0x3a] = 1;
    b[0x45] = 1;
    memcpy(b + 0x54, &f3, 4);
    a[13] = ASYNC_RESULT_TYPE;
    uint64_t r = nat_call(N_VI_CREATE_VEHICLE_ASYNC, a, 14, NULL);
    log_printf("features: vehicle create %016llx -> %llx", (unsigned long long)model, (unsigned long long)r);
}

static void vehicle_tick(nat_ref ped) {
    if (vs.idx < 0) return;
    uint64_t h = vehicles[vs.idx].model;
    char note[64];
    if (GetTickCount64() > vs.deadline) {
        _snprintf_s(note, sizeof note, _TRUNCATE, "%s did not %s", veh_name[vs.idx], vs.requested ? "spawn" : "load");
        menu_note(note);
        log_printf("features: %s", note);
        vs.idx = -1;
        return;
    }
    if (!vs.requested) {
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){h}, 1, NULL) & 1)) {
            model_request(h);
            return;
        }
        vec3 p = coords_of(ped);
        float hd = entity_heading(ped);
        p.x -= sinf(hd * 0.0174533f) * 6.0f;
        p.y += cosf(hd * 0.0174533f) * 6.0f;
        vehicle_create(h, p, hd * 0.0174533f);
        vs.requested = 1;
        return;
    }
    nat_ref list[64];
    int cnt = nearby(ped, 1, list, 64);
    for (int i = 0; i < cnt; i++) {
        if (model_of(list[i]) != h || same(list[i], vs.made)) continue;
        nat_ref prev = vs.made;
        vs.made = list[i];
        if (menu_get(PG_SPAWN_OPT, r.so_in)) warp_into_veh(ped, list[i]);
        if (menu_get(PG_SPAWN_OPT, r.so_delprev) && exists(prev)) delete_ped(prev);
        _snprintf_s(note, sizeof note, _TRUNCATE, "Spawned %s", veh_name[vs.idx]);
        menu_note(note);
        log_printf("features: %s", note);
        vs.idx = -1;
        return;
    }
}

#define PG_HANDLING 0x2d
static const menu_rowdef handling_rows[] = {
    {"Engine power", ROW_SLIDER, 1, 0, NULL, 10, 500, 10, 100},
    {"Brake force", ROW_SLIDER, 1, 0, NULL, 10, 500, 10, 100},
    {"Handbrake", ROW_SLIDER, 1, 0, NULL, 10, 500, 10, 100},
    {"Grip", ROW_SLIDER, 1, 0, NULL, 30, 300, 10, 100},
    {"Slide grip", ROW_SLIDER, 1, 0, NULL, 30, 300, 10, 100},
    {"Mass", ROW_SLIDER, 1, 0, NULL, 25, 500, 25, 100},
    {"Ride height", ROW_SLIDER, 1, 0, NULL, -10, 40, 1, 0},
    {"Steering lock", ROW_SLIDER, 1, 0, NULL, 20, 150, 10, 100},
    {"Top speed (%)", ROW_SLIDER, 1, 0, NULL, -99, 100, 5, 0},
    {"Reset handling", ROW_ACTION, 1},
};
enum { HD_TOP = 8, HD_RESET };
static struct { int pct; nat_ref veh; } topspeed;

static void topspeed_tick(nat_ref ped) {
    nat_ref v = my_vehicle(ped);
    if (!v.a || (v.a == topspeed.veh.a && v.b == topspeed.veh.b)) return;
    topspeed.veh = v;
    if (topspeed.pct) veh_float(N_MODIFY_VEHICLE_TOP_SPEED, v, (float)topspeed.pct);
}

/* Read MODIFY_VEHICLE_TOP_SPEED value from model info +0x460 (NAN on build mismatch). */
static float topspeed_read(nat_ref v) {
    static const uint8_t h1[] = {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8}, h2[] = {0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00};
    uint8_t *f1 = (uint8_t *)(g_image_base + 0xd35050), *f2 = (uint8_t *)(g_image_base + 0x4db7a10);
    if (!g_image_base || memcmp(f1, h1, sizeof h1) || memcmp(f2, h2, sizeof h2)) return NAN;
    uint64_t ref[2] = {v.a, v.b};
    uint8_t *veh = ((uint8_t * (*)(uint64_t *))(void *)f1)(ref);
    if (!veh) return NAN;
    uint8_t *mi = ((uint8_t * (*)(uint32_t))(void *)f2)(*(uint32_t *)(veh + 0x9c));
    if (!mi) return NAN;
    float f;
    memcpy(&f, mi + 0x460, 4);
    return f;
}

/* Handling sliders modify model handling records in memory (shared by all vehicles
 * of that model); originals are restored on reset or vehicle change. */
static int mem_read(uintptr_t at, void *out, size_t n);
#define HD_N 8
static const struct {
    uint32_t vt, dtor;
    uint16_t arr, stride, off;
} hd_field[HD_N] = {
    {0x6559500, 0x16a9a80, 0, 0, 0x20},       /* Engine power */
    {0x65594c0, 0x54cdce0, 0, 0, 0xb4},       /* Brake force */
    {0x65594c0, 0x54cdce0, 0, 0, 0xcc},       /* Handbrake */
    {0x65594c0, 0x54cdce0, 0x1f8, 0x34, 0x24}, /* Grip */
    {0x65594c0, 0x54cdce0, 0x1f8, 0x34, 0x28}, /* Slide grip */
    {0x6559480, 0xee1a90, 0, 0, 0x8},         /* Mass */
    {0x65594e0, 0xee1ac0, 0x8, 0xf0, 0x9c},   /* Ride height (added) */
    {0x65594c0, 0x54cdce0, 0, 0, 0x8},        /* Steering lock, +0xc = 1 / lock */
};
static const struct {
    uint32_t rva;
    uint8_t n, b[20];
} hd_code[] = {
    {0xd35050, 6, {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8}},
    {0x1943a10, 14, {0x89, 0xc8, 0x25, 0x00, 0x00, 0x3e, 0x00, 0x3d, 0x00, 0x00, 0x04, 0x00, 0x75, 0x3a}},
    {0x1943a32, 3, {0x83, 0xc1, 0x17}},
    {0x1943a48, 15, {0x48, 0x0f, 0xaf, 0x81, 0x78, 0x01, 0x00, 0x00, 0x48, 0x03, 0x81, 0x70, 0x01, 0x00, 0x00}},
    {0x3d3b6a9, 11, {0x48, 0x8d, 0x4e, 0x10, 0x48, 0x89, 0xc2, 0x48, 0x89, 0x46, 0x58}},
    {0x54d0869, 16, {0x48, 0x8b, 0x57, 0x18, 0x4c, 0x8b, 0x46, 0x18, 0x48, 0x8b, 0x14, 0xca, 0x49, 0x89, 0x14, 0xc8}},
    {0x54df0e5, 20, {0x0f, 0xb7, 0x86, 0x00, 0x02, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x0f, 0x84, 0x88, 0x00, 0x00, 0x00, 0x48,
                     0x6b, 0xd8, 0x34}},
    {0x54df1f5, 16, {0x0f, 0xb7, 0x46, 0x10, 0x48, 0x85, 0xc0, 0x74, 0x63, 0x4c, 0x69, 0xf0, 0xf0, 0x00, 0x00, 0x00}},
};
static struct {
    int ok; /* 0 unchecked, 1 matches, -1 off */
    nat_ref veh;
    int val[HD_N], init;
    struct {
        uintptr_t rec;
        int n;
        float orig[4], inv;
    } f[HD_N];
} hd;

static int hd_code_ok(void) {
    if (!hd.ok) {
        int ok = g_image_base != 0;
        for (size_t i = 0; ok && i < sizeof hd_code / sizeof *hd_code; i++) {
            uint8_t b[20];
            ok = mem_read(g_image_base + hd_code[i].rva, b, hd_code[i].n) && !memcmp(b, hd_code[i].b, hd_code[i].n);
            if (!ok) log_printf("handling: code at 0x%x doesn't match, handling sliders off", hd_code[i].rva);
        }
        for (int f = 0; ok && f < HD_N; f++) {
            uint64_t q = 0;
            ok = mem_read(g_image_base + hd_field[f].vt, &q, 8) && q == g_image_base + hd_field[f].dtor;
            if (!ok) log_printf("handling: vtable 0x%x doesn't match, handling sliders off", hd_field[f].vt);
        }
        hd.ok = ok ? 1 : -1;
    }
    return hd.ok > 0;
}

/* Look up vehicle handling container from model index at entity +0x9c. */
static uintptr_t hd_ext(nat_ref v) {
    uint32_t mi = 0;
    if (!v.a || !hd_code_ok()) return 0;
    uint64_t ref[2] = {v.a, v.b};
    uintptr_t e = (uintptr_t)((uint8_t * (*)(uint64_t *))(void *)(g_image_base + 0xd35050))(ref);
    if (!e || !mem_read(e + 0x9c, &mi, 4)) return 0;
    return (uintptr_t)((uint8_t * (*)(uint32_t))(void *)(g_image_base + 0x1943a10))(mi);
}

/* Find handling record matching field f's vtable. */
static uintptr_t hd_rec(uintptr_t ext, int f) {
    uint32_t n = 0;
    uintptr_t arr = 0;
    if (!ext || !mem_read(ext + 0x24, &n, 4) || !mem_read(ext + 0x28, &arr, 8) || !arr || n > 0x40) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uintptr_t r = 0, vt = 0;
        if (mem_read(arr + 8 * i, &r, 8) && r && mem_read(r, &vt, 8) && vt == g_image_base + hd_field[f].vt) return r;
    }
    return 0;
}

/* Resolve up to 4 readable float pointers for field f in record r. */
static int hd_ptrs(uintptr_t r, int f, float *p[4]) {
    float t;
    if (!hd_field[f].stride) {
        p[0] = (float *)(r + hd_field[f].off);
        return mem_read((uintptr_t)p[0], &t, 4) && (f != 7 || mem_read((uintptr_t)(p[0] + 1), &t, 4));
    }
    uintptr_t a = 0;
    uint16_t n = 0;
    if (!mem_read(r + hd_field[f].arr, &a, 8) || !a || !mem_read(r + hd_field[f].arr + 8, &n, 2)) return 0;
    if (n > 4) n = 4;
    for (int i = 0; i < n; i++) {
        p[i] = (float *)(a + (uintptr_t)i * hd_field[f].stride + hd_field[f].off);
        if (!mem_read((uintptr_t)p[i], &t, 4)) return 0;
    }
    return n;
}

/* Restore originals only if the record is still live on the old or current vehicle. */
static void hd_restore(int f, nat_ref v) {
    uintptr_t r = hd.f[f].rec;
    float *p[4];
    hd.f[f].rec = 0;
    if (!r) return;
    if (hd_rec(hd_ext(hd.veh), f) != r && hd_rec(hd_ext(v), f) != r) {
        log_printf("handling: %s record %p gone, originals dropped", handling_rows[f].label, (void *)r);
        return;
    }
    if (hd_ptrs(r, f, p) != hd.f[f].n) return;
    for (int i = 0; i < hd.f[f].n; i++) *p[i] = hd.f[f].orig[i];
    if (f == 7) p[0][1] = hd.f[f].inv;
    log_printf("handling: %s restored on %p (%.3f)", handling_rows[f].label, (void *)r, hd.f[f].orig[0]);
}

static int hd_apply(nat_ref v, int f) {
    float *p[4];
    if (hd.val[f] == handling_rows[f].value) {
        hd_restore(f, v);
        return 1;
    }
    uintptr_t r = hd_rec(hd_ext(v), f);
    if (!r) return 0;
    if (hd.f[f].rec != r) {
        hd_restore(f, v);
        int n = hd_ptrs(r, f, p);
        if (n <= 0) return 0;
        for (int i = 0; i < n; i++) hd.f[f].orig[i] = *p[i];
        hd.f[f].inv = f == 7 ? p[0][1] : 0.0f;
        hd.f[f].n = n;
        hd.f[f].rec = r;
    } else if (hd_ptrs(r, f, p) != hd.f[f].n) {
        return 0;
    }
    float s = (float)hd.val[f] * 0.01f, nv = 0.0f;
    for (int i = 0; i < hd.f[f].n; i++) {
        nv = f == 6 ? hd.f[f].orig[i] + s : hd.f[f].orig[i] * s;
        *p[i] = nv;
        if (f == 7 && nv > 0.001f) p[i][1] = 1.0f / nv;
    }
    log_printf("handling: %s %d on %p (%d values, %.3f -> %.3f)", handling_rows[f].label, hd.val[f], (void *)r, hd.f[f].n,
               hd.f[f].orig[0], nv);
    return hd.f[f].n;
}

static void hd_defaults(void) {
    if (hd.init) return;
    for (int f = 0; f < HD_N; f++) hd.val[f] = handling_rows[f].value;
    hd.init = 1;
}

/* Restore old vehicle's handling and re-apply sliders when switching vehicles. */
static void hd_tick(nat_ref ped) {
    hd_defaults();
    nat_ref v = my_vehicle(ped);
    if (v.a == hd.veh.a && v.b == hd.veh.b) return;
    int any = 0;
    for (int f = 0; f < HD_N; f++) any |= hd.f[f].rec != 0 || hd.val[f] != handling_rows[f].value;
    if (any)
        for (int f = 0; f < HD_N; f++) hd_restore(f, v);
    hd.veh = v;
    if (any && v.a)
        for (int f = 0; f < HD_N; f++)
            if (hd.val[f] != handling_rows[f].value) hd_apply(v, f);
}

static float hd_read(nat_ref v, int f) {
    float *p[4];
    uintptr_t r = hd_rec(hd_ext(v), f);
    return r && hd_ptrs(r, f, p) > 0 ? *p[0] : NAN;
}

static void handling_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    hd_tick(ped);
    if (e->row >= 0 && e->row < HD_N) {
        hd.val[e->row] = e->value;
        if (!hd.veh.a) {
            _snprintf_s(note, n, _TRUNCATE, "Applies when you get in a vehicle");
        } else if (!hd_apply(hd.veh, e->row)) {
            _snprintf_s(note, n, _TRUNCATE, hd_code_ok() ? "This vehicle has no such handling data" : "Not available in this game version");
        }
        return;
    }
    if (e->row == HD_RESET)
        for (int f = 0; f < HD_N; f++) {
            hd.val[f] = handling_rows[f].value;
            menu_set(PG_HANDLING, f, hd.val[f]);
            hd_restore(f, hd.veh);
        }
    if (e->row != HD_TOP && e->row != HD_RESET) return;
    topspeed.pct = e->row == HD_TOP ? e->value : 0;
    if (e->row == HD_RESET) menu_set(PG_HANDLING, HD_TOP, 0);
    nat_ref v = my_vehicle(ped);
    topspeed.veh = v;
    if (v.a) veh_float(N_MODIFY_VEHICLE_TOP_SPEED, v, (float)topspeed.pct);
    else _snprintf_s(note, n, _TRUNCATE, "Applies when you get in a vehicle");
}

/* Native Personal Vehicle registration via GTA VI 1.0.2.1 RAGE 9 script GC heap (old_heap @ base+0x0abce1e8).
 * Locates the player's PV owner record [char_hash, 0, old_pv_ref, player_ped_ref] dynamically, swaps old_pv_ref
 * across all PV-manager slots (and the saved model record) to the current vehicle, clears tracker/immobilizer,
 * and marks the vehicle owned & non-stolen. */
#define PV_SLOTS 8
static struct {
    nat_ref veh;
    uint32_t blip;
} pvs[PV_SLOTS];

static void pv_drop(int i, const char *why) {
    log_printf("pv removed (%s): blip %x", why, pvs[i].blip);
    blip_release(pvs[i].blip);
    pvs[i].blip = 0;
    pvs[i].veh.a = pvs[i].veh.b = 0;
}

static void pv_tick(void) {}

static int pv_write_mem(uintptr_t at, const void *src, size_t n) {
    SIZE_T wr = 0;
    return at && WriteProcessMemory(GetCurrentProcess(), (void *)at, src, n, &wr) && wr == n;
}

static void pv_make(nat_ref ped, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) v = last_vehicle();
    if (!exists(v)) {
        _snprintf_s(note, n, _TRUNCATE, "Get in a vehicle first");
        return;
    }
    uintptr_t old_heap = 0;
    if (!g_image_base || !mem_read(g_image_base + 0x0abce1e8u, &old_heap, 8) || old_heap < 0x10000) {
        _snprintf_s(note, n, _TRUNCATE, "Script heap unavailable");
        return;
    }
    /* Pass 1: locate the PV owner record [char_hash (Lucia 0x2fe5af54 / Jason 0x257e5bac), 0, old_pv, ...].
     * Check that old_pv is a valid vehicle entity (don't require ped at +0x10, which can be 0 when outside old_pv). */
    static uint64_t buf[8192]; /* 64 KB */
    const size_t heap_sz = 0x1000000u;
    uint32_t want_char = (nat_ok(N_IS_PED_MALE) && (nat_call(N_IS_PED_MALE, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1))
                             ? 0x257e5bacu
                             : 0x2fe5af54u;
    nat_ref old_pv = {0, 0}, fallback_pv = {0, 0};
    uint32_t owner_char = 0, fallback_char = 0;
    for (size_t off = 0; off < heap_sz; off += sizeof buf) {
        size_t chunk = heap_sz - off < sizeof buf ? heap_sz - off : sizeof buf;
        if (!mem_read(old_heap + off, buf, chunk)) continue;
        size_t nw = chunk / 8;
        for (size_t i = 0; i + 5 < nw; i++) {
            uint32_t ch = (uint32_t)buf[i];
            if ((ch != 0x2fe5af54u && ch != 0x257e5bacu) || buf[i + 1] != 0 || buf[i + 2] == 0) continue;
            nat_ref cand = {buf[i + 2], buf[i + 3]};
            if (!exists(cand)) continue;
            if (nat_ok(N_IS_ENTITY_A_VEHICLE) && !(nat_call(N_IS_ENTITY_A_VEHICLE, (uint64_t[2]){cand.a, cand.b}, 2, NULL) & 1))
                continue;
            log_printf("pv_reg: candidate owner %08x at old_heap+0x%zx: veh=%016llx:%016llx next=%016llx:%016llx",
                       ch, off + (i + 2) * 8, (unsigned long long)cand.a, (unsigned long long)cand.b,
                       (unsigned long long)buf[i + 4], (unsigned long long)buf[i + 5]);
            if (ch == want_char) {
                old_pv = cand;
                owner_char = ch;
                break;
            } else if (!fallback_pv.a) {
                fallback_pv = cand;
                fallback_char = ch;
            }
        }
        if (old_pv.a) break;
    }
    if (!old_pv.a && fallback_pv.a) {
        old_pv = fallback_pv;
        owner_char = fallback_char;
    }
    if (!old_pv.a) {
        log_printf("pv_reg: no owner record found in old_heap @ 0x%llx (want_char=%08x, ped=%016llx:%016llx)",
                   (unsigned long long)old_heap, want_char, (unsigned long long)ped.a, (unsigned long long)ped.b);
        _snprintf_s(note, n, _TRUNCATE, "No active personal vehicle record found");
        return;
    }
    if (same(old_pv, v)) {
        _snprintf_s(note, n, _TRUNCATE, "Already your personal vehicle");
        return;
    }
    uint64_t old_mdl = exists(old_pv) ? model_of(old_pv) : 0;
    uint64_t new_mdl = model_of(v);
    int swapped_refs = 0, swapped_mdls = 0;
    /* Pass 2: swap all PV-manager references from old_pv -> v, and saved PV model hash from old_mdl -> new_mdl. */
    for (size_t off = 0; off < heap_sz; off += sizeof buf) {
        size_t chunk = heap_sz - off < sizeof buf ? heap_sz - off : sizeof buf;
        if (!mem_read(old_heap + off, buf, chunk)) continue;
        size_t nw = chunk / 8;
        for (size_t i = 0; i < nw; i++) {
            if (i + 1 < nw && buf[i] == old_pv.a && buf[i + 1] == old_pv.b) {
                /* Skip the vehicle's own instance descriptor struct (has 0x0000000100000001 at +0x10 and old_mdl at +0x48). */
                uint64_t peek[10] = {0};
                mem_read(old_heap + off + i * 8, peek, sizeof peek);
                if (peek[2] == 0x0000000100000001ull && old_mdl && peek[9] == old_mdl) continue;
                uint64_t nv[2] = {v.a, v.b};
                if (pv_write_mem(old_heap + off + i * 8, nv, 16)) {
                    swapped_refs++;
                    log_printf("pv_reg: swapped REF at old_heap+0x%zx", off + i * 8);
                }
                i++;
                continue;
            }
            if (old_mdl && new_mdl && buf[i] == old_mdl && i + 1 < nw && (buf[i + 1] & 0xffffffffull) == 0xd058819full) {
                uint64_t hdr[4] = {0};
                if (off + i * 8 >= 32 && mem_read(old_heap + off + i * 8 - 32, hdr, sizeof hdr) && hdr[0] == 0x18) {
                    if (pv_write_mem(old_heap + off + i * 8, &new_mdl, 8)) {
                        swapped_mdls++;
                        log_printf("pv_reg: swapped saved MDL at old_heap+0x%zx (%016llx -> %016llx)",
                                   off + i * 8, (unsigned long long)old_mdl, (unsigned long long)new_mdl);
                    }
                }
            }
        }
    }
    nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){v.a, v.b, 1, 1}, 4, NULL);
    nat_call(N_PV_OWNED_12C6, (uint64_t[3]){v.a, v.b, 1}, 3, NULL);
    nat_call(N_PV_FLAG_200D, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_REMOVE_TRACKER)) nat_call(N_VI_REMOVE_TRACKER, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_A)) nat_call(N_VI_VEH_IMMOBILIZER_A, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_B)) nat_call(N_VI_VEH_IMMOBILIZER_B, (uint64_t[3]){v.a, v.b, 1}, 3, NULL);
    log_printf("pv_reg: registered %016llx:%016llx for %s (%d refs, %d model slots updated)",
               (unsigned long long)v.a, (unsigned long long)v.b, owner_char == 0x2fe5af54u ? "Lucia" : "Jason",
               swapped_refs, swapped_mdls);
    _snprintf_s(note, n, _TRUNCATE, "Registered as %s's personal vehicle (%d slots)",
                owner_char == 0x2fe5af54u ? "Lucia" : "Jason", swapped_refs);
}
