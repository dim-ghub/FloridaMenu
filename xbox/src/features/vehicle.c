/* Part of features.c, compiled only through it: vehicle rows and tick, warp, Spawn Vehicle, Handling, personal vehicles. */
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

/* --- Vehicle driving tick (Nitro, Jump, Flying car, R2 boost, Stick, Air, Water, Speedo) --- */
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
/* "Nearest: type" (PS5: the engine's vehicle class, FUN_0013b7a1): 1 cars,
 * 2 bikes, 3 aircraft, 4 boats, from the Spawn Vehicle lists' categories
 * (Motorcycles and Cycles; Helicopters and Planes; Boats); a model not in
 * those lists counts as a car. */
/* 1 car, 2 bike, 3 aircraft, 4 boat; models not in the list count as cars
 * unless `strict` (then 0), which the self-tests use to get a real car. */
static int veh_kind_s(uint64_t model, int strict) {
    for (int c = 0; c < VEHICLE_CATS; c++)
        for (int i = vehicle_cats[c].first; i < vehicle_cats[c].first + vehicle_cats[c].count; i++)
            if (vehicles[i].model == model) {
                if (!strcmp(vehicle_cats[c].name, "Trailers")) return -1; /* no seat */
                /* strict (self-tests): a car only from Super .. Vans. Run6's
                 * v_enter / autoflip warps never seated the player in Service
                 * entry 265 (090032e09079f6fe, next to "Bus (wreck)"), 30
                 * tries twice, while the Super spawned next seated at once. */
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
    /* kind 5 (self-tests): not a car someone sits in. Run12's v_enter and
     * v_fuel warps into the nearest world car (6d2e53bd.., 3907b800..) gave
     * up after 30 tries each, as in runs 5, 6 and 8, while spawned cars
     * seated at once: traffic with a driver in the seat the warp asks for. */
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
        /* skip wrecks: SET_PED_INTO_VEHICLE never seats the player in a blown-up
         * car (the warp gave up after 30 tries on one left by Explode vehicle) */
        if (!driveable(e)) continue;
        /* kind 5: a car from the vehicle list (self-tests). Trailers (-1)
         * never: SET_PED_INTO_VEHICLE can't seat anyone in one (the v_enter
         * warp gave up after 30 tries on a parked trailer). */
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
    /* (No GET_CLOSEST_VEHICLE fallback: under larp it can meet a vehicle with
     * no model info and crash the game, game 0x4aad563.) */
    return best;
}

/* SET_PED_INTO_VEHICLE reads the vehicle's model info without checking it
 * (game 0x4beba70 -> 0x4da10f0, then +0x650): a vehicle whose model isn't
 * valid and loaded (one GET_CLOSEST_VEHICLE can return) crashes the game. */
static int veh_seatable(nat_ref v) {
    if (!v.a || !exists(v)) return 0;
    uint64_t mdl = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){v.a, v.b}, 2, NULL);
    if (!mdl || !(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){mdl}, 1, NULL) & 1)) return 0;
    return (int)(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){mdl}, 1, NULL) & 1);
}

/* As the PS5's warp (FUN_00139289 / FUN_0013b49d): config flag 51 (on for a
 * passenger seat, off for the driver), the player put beside the vehicle
 * when it's further than 6 m, then SET_PED_INTO_VEHICLE, issued again every
 * tick (warp_tick) until the player is in it, for at most 30 ticks. */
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
    /* Seated in a wreck (Explode vehicle with God mode on leaves the player
     * in it), SET_PED_INTO_VEHICLE never moved the player to the other car
     * (30 tries): pulled out first. */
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
    /* Halfway and still out: whatever holds the player (a ragdoll or a
     * wreck after an explosion, an exit animation) is cleared once. */
    if (warp.tries == 15) {
        log_printf("features: warp: not seated after 15 tries (in %llx, ragdoll %d), clearing the player's tasks",
                   (unsigned long long)in.a,
                   (int)(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){warp.ped.a, warp.ped.b}, 2, NULL) & 1));
        ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, warp.ped);
    }
    warp_issue();
}

/* --- Spawn Vehicle (0x26 -> 0x27) and Give weapon (0x2f -> 0x30) ------------ */

/* The game's text for a label hash: the Xbox counterpart (0xb85cf0) of the PS5
 * function the menu reads labels with (0x3d1dc90). It takes the text lock
 * itself; the context the PS5 menu passes is {0, -1}. NULL when the function
 * isn't the one expected (another exe build). */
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

/* On the script thread, once: game text for the vehicles the menu didn't name. */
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
    int idx;            /* vehicles[] index being spawned, -1 none */
    int requested;      /* the create was queued; now looking for it */
    ULONGLONG deadline;
    nat_ref made;       /* the last vehicle spawned */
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

/* VI_CREATE_VEHICLE_ASYNC's 12-cell block (nativedb: model +0x00, -1 +0x1C,
 * position +0x20, heading +0x30, flags +0x38..+0x4D, float +0x54), filled
 * as the PS5 menu fills it; then a cancellation token and a task type, 0. */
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

/* 0x2d Handling. The PS5's eight sliders scale fields of the vehicle's
 * handling data in game memory (menu_00145864.c FUN_00146560 / FUN_0014649b,
 * offsets from the 0x160f80 table into the records from game_a5a6c0); on Xbox
 * that's the hd_* block below. "Top speed (%)" is the
 * native MODIFY_VEHICLE_TOP_SPEED (PS5 menu_main.c, DAT_001cf4d8), -99..100
 * step 5, re-applied when the player changes vehicle; "Reset handling" puts
 * it and the eight sliders back. */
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

/* For the self-test: MODIFY_VEHICLE_TOP_SPEED (handler 0x4a8be20 -> 0x310fa10)
 * clamps to -99..100 and stores it at +0x460 of the vehicle's model info
 * (0x4db7a10 on the u32 at vehicle +0x9c; the vehicle from its ref by 0xd35050).
 * Reads it back through those functions; NAN when the build doesn't match. */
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

/* The eight handling sliders (PS5 FUN_00146434 / FUN_00146560 / FUN_0014649b,
 * menu_main.c ~9500). Xbox, all read off the exe:
 * - 0x1943a10(u32 at vehicle +0x9c) is PS5 game_a5a6c0: the same body
 *   (column 0x17 of the model-index table, pool +0x170 / +0x178).
 * - Its result: 0x3d3b670 puts the model's handling at +0x58 and
 *   0x54d0800(+0x10, handling) copies the handling's record pointers
 *   (array +0x18, count +0x14) into +0x10, so the records are at [+0x28],
 *   count +0x24, as the PS5 reads them.
 * - A record is told by its vtable (the PS5 compares *rec with the 0x160f80
 *   table's +8). PS5 0xa6b2630 / 25b0 / 2530 / 25f0 are Xbox 0x6559500 /
 *   65594c0 / 6559480 / 65594e0: same sizes and layouts (dtors 0x16a9a80 /
 *   0x54cdce0 / 0xee1a90 / 0xee1ac0, clones 0x1f7fb90 / 0x54dee80 / 0xfaf1b0 /
 *   0x54df1b0; ctors 0x5a2faf0 / 0x5b1afc0 store the PS5's defaults at the
 *   same offsets). Sub-arrays: 0x65594c0 +0x1f8, u16 count +0x200, stride
 *   0x34 (clone 0x54df0e5); 0x65594e0 +0x8, u16 count +0x10, stride 0xf0
 *   (clone 0x54df1f5). Up to four entries, as on the PS5.
 * As on the PS5 the slider is value / 100 times the original (Ride height
 * adds value / 100 m), Steering lock also sets +0xc to 1 / lock, and the
 * originals go back when a slider returns to its default, on Reset, or when
 * the player changes vehicle. The records are the model's handling, so other
 * vehicles of that model get it too (also as on the PS5). */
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
    /* 0x3d3b670: lea rcx,[rsi+0x10]; mov rdx,rax; mov [rsi+0x58],rax */
    {0x3d3b6a9, 11, {0x48, 0x8d, 0x4e, 0x10, 0x48, 0x89, 0xc2, 0x48, 0x89, 0x46, 0x58}},
    /* 0x54d0800: the pointer copy, [+0x18] */
    {0x54d0869, 16, {0x48, 0x8b, 0x57, 0x18, 0x4c, 0x8b, 0x46, 0x18, 0x48, 0x8b, 0x14, 0xca, 0x49, 0x89, 0x14, 0xc8}},
    {0x54df0e5, 20, {0x0f, 0xb7, 0x86, 0x00, 0x02, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x0f, 0x84, 0x88, 0x00, 0x00, 0x00, 0x48,
                     0x6b, 0xd8, 0x34}},
    {0x54df1f5, 16, {0x0f, 0xb7, 0x46, 0x10, 0x48, 0x85, 0xc0, 0x74, 0x63, 0x4c, 0x69, 0xf0, 0xf0, 0x00, 0x00, 0x00}},
};
static struct {
    int ok;      /* 0 unchecked, 1 matches, -1 off */
    nat_ref veh; /* the vehicle the stored records came from */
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

/* The vehicle's handling-record holder (PS5 game_a5a6c0 on vehicle +0x9c). */
static uintptr_t hd_ext(nat_ref v) {
    uint32_t mi = 0;
    if (!v.a || !hd_code_ok()) return 0;
    uint64_t ref[2] = {v.a, v.b};
    uintptr_t e = (uintptr_t)((uint8_t * (*)(uint64_t *))(void *)(g_image_base + 0xd35050))(ref);
    if (!e || !mem_read(e + 0x9c, &mi, 4)) return 0;
    return (uintptr_t)((uint8_t * (*)(uint32_t))(void *)(g_image_base + 0x1943a10))(mi);
}

/* The record of field f's class (PS5 FUN_00146434). */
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

/* Field f's floats in record r (PS5 FUN_00146560): one, or up to four of a
 * sub-array; each checked readable. */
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

/* Puts field f's originals back, if its record is still the handling of the
 * stored vehicle or of v; otherwise forgets them without writing. */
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

/* Applies slider f to vehicle v (PS5 FUN_0014649b). Returns the number of
 * floats written, 0 when v has no such record. */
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

/* Vehicle changes: the old vehicle's originals back, the sliders onto the new one. */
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

/* For the self-test: field f's first float on v, NAN when there's none. */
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

/* Vehicle Menu "Make personal vehicle" (PS5 command 0x33 -> DAT_001dab40,
 * handled in menu_00100000.c ~9706-9840; slot upkeep ~9112; removal
 * FUN_0014ca29). It doesn't touch the save: the PS5 keeps up to eight
 * {vehicle ref, blip} slots in its own memory (DAT_001dae40, stride 0x18).
 * The player's last vehicle (VI_GET_PLAYERS_LAST_VEHICLE_B) gets a blip of
 * style 0xd5287ecc at its coordinates (BLIP_ADD_FOR_COORDS; failing that
 * BLIP_ADD_FOR_ENTITY with key 0xd5287ecc), named with _0xDDBB343E2839E45E,
 * then SET_ENTITY_AS_MISSION_ENTITY(v, 1, 1), native 0x12C6863A44A5C057(v, 1)
 * and 0x200DA36593CD037E(v, 0) (unnamed; the PS5's FUN_00145f75 calls).
 * The same vehicle again removes its blip. Every ~0.5 s a slot's blip follows
 * its car, and goes when the car is gone. The PS5 names the blip after one of
 * the game's own PV blips (pool entry +0x88 == 0xd5287ecc, +0xc0 == 0, name at
 * +0xc8) when there is one; +0xc0 / +0xc8 aren't confirmed on Xbox, so the
 * blip always gets the PS5's fallback name 0xd5287ecc ("default Personal
 * Vehicle"). */
#define PV_SLOTS 8
static struct {
    nat_ref veh;
    uint32_t blip;
} pvs[PV_SLOTS];
static ULONGLONG pv_next;

static void pv_drop(int i, const char *why) {
    log_printf("pv removed (%s): blip %x", why, pvs[i].blip);
    blip_release(pvs[i].blip);
    pvs[i].blip = 0;
    pvs[i].veh.a = pvs[i].veh.b = 0;
}

static void pv_make(char *note, size_t n) {
    nat_ref v = last_vehicle();
    int free_ = -1;
    if (!exists(v)) {
        _snprintf_s(note, n, _TRUNCATE, "No last vehicle");
        return;
    }
    for (int i = 0; i < PV_SLOTS; i++) {
        if (pvs[i].blip && same(pvs[i].veh, v)) {
            pv_drop(i, "again");
            _snprintf_s(note, n, _TRUNCATE, "No longer a personal vehicle");
            return;
        }
        if (!pvs[i].blip && free_ < 0) free_ = i;
    }
    if (free_ < 0) {
        _snprintf_s(note, n, _TRUNCATE, "Already %d personal vehicles", PV_SLOTS);
        return;
    }
    vec3 p = coords_of(v);
    float c[4] = {p.x, p.y, p.z, 0};
    uint64_t a[3] = {0xd5287eccu};
    memcpy(&a[1], c, 16);
    uint32_t id = (uint32_t)nat_call(N_BLIP_ADD_FOR_COORDS, a, 3, NULL);
    log_printf("pv coords blip %x at %d,%d", id, (int)p.x, (int)p.y);
    if (!id) {
        id = (uint32_t)nat_call(N_BLIP_ADD_FOR_ENTITY, (uint64_t[8]){0xd5287eccu, v.a, v.b, 0xd5287eccu, 0, 0, 0, 0}, 8, NULL);
        log_printf("pv entity blip (key = style) %x", id);
    }
    if (!id) {
        _snprintf_s(note, n, _TRUNCATE, "The game refused the map icon");
        return;
    }
    nat_call(N_SET_BLIP_NAME_HASH, (uint64_t[2]){id, 0xd5287eccu}, 2, NULL);
    nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){v.a, v.b, 1, 1}, 4, NULL);
    nat_call(N_PV_OWNED_12C6, (uint64_t[3]){v.a, v.b, 1}, 3, NULL);
    nat_call(N_PV_FLAG_200D, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    pvs[free_].veh = v;
    pvs[free_].blip = id;
    log_printf("pv slot %d: vehicle %llx blip %x", free_, (unsigned long long)v.a, id);
}

static void pv_tick(void) {
    ULONGLONG now = GetTickCount64();
    if (now < pv_next) return;
    pv_next = now + 500;
    for (int i = 0; i < PV_SLOTS; i++) {
        if (!pvs[i].blip) continue;
        if (!exists(pvs[i].veh)) {
            pv_drop(i, "car gone");
            continue;
        }
        vec3 p = coords_of(pvs[i].veh);
        float c[4] = {p.x, p.y, p.z, 0};
        uint64_t a[3] = {pvs[i].blip};
        memcpy(&a[1], c, 16);
        nat_call(N_SET_BLIP_COORDS, a, 3, NULL);
    }
}
