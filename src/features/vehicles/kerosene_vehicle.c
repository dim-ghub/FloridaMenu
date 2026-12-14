/* Kerosene-ported Vehicle features: Auto Drive, Police Siren, No Key Needed, Auto Repair,
 * Fix Tyres, Brake Power & Instant Stop, Grip (downforce), Vehicle Jump Height, Delete Current Vehicle,
 * Saved Vehicles (1:1 model + parts to florida_vehicles.ini), and Speedometer Peak Speed. */

static struct {
    int police_siren;
    int no_key, unlock_nokey;
    int auto_repair, fix_tyres;
    int brake_power, instant_stop;
    int grip_downforce;
    int vjump_height, vjump_now;
    int del_current;
    int peak_info, peak_reset;
    /* Auto Drive page (PG_AUTODRIVE) */
    int ad_wp, ad_cruise, ad_stop, ad_speed, ad_style, ad_status;
    /* Saved Vehicles page (PG_VEHSAVED) */
    int sv_slot, sv_info, sv_save, sv_spawn, sv_apply, sv_delete;
} kr_v = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

/* ---- Shared vehicle helpers ---- */
static int kv_is_driver(nat_ref ped, nat_ref v) {
    if (!exists(v)) return 0;
    if (!nat_ok(N_GET_PED_IN_VEHICLE_SEAT)) return 1;
    uint64_t r2[4] = {0};
    nat_call(N_GET_PED_IN_VEHICLE_SEAT, (uint64_t[3]){v.a, v.b, (uint64_t)(int64_t)-1}, 3, r2);
    return r2[0] == ped.a && r2[1] == ped.b;
}

static int kv_in_air(nat_ref e) {
    return nat_ok(N_IS_ENTITY_IN_AIR) && (nat_call(N_IS_ENTITY_IN_AIR, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1);
}

static int kv_in_water(nat_ref e) {
    return nat_ok(N_IS_ENTITY_IN_WATER) && (nat_call(N_IS_ENTITY_IN_WATER, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1);
}

static float kv_upright(nat_ref e) {
    if (!nat_ok(N_GET_ENTITY_UPRIGHT_VALUE)) return 1.0f;
    uint64_t r2[4] = {0};
    nat_call(N_GET_ENTITY_UPRIGHT_VALUE, (uint64_t[2]){e.a, e.b}, 2, r2);
    return u2f(r2[0]);
}

static vec3 kv_speed_vec(nat_ref e) {
    vec3 out = {0, 0, 0};
    if (!nat_ok(N_GET_ENTITY_SPEED_VECTOR)) return out;
    uint64_t r2[4] = {0};
    nat_call(N_GET_ENTITY_SPEED_VECTOR, (uint64_t[3]){e.a, e.b, 0}, 3, r2);
    memcpy(&out, r2, 12);
    return out;
}

static vec3 kv_forward(nat_ref e) {
    vec3 out = {0, 1, 0};
    if (!nat_ok(N_GET_ENTITY_FORWARD_VECTOR)) return out;
    uint64_t r2[4] = {0};
    nat_call(N_GET_ENTITY_FORWARD_VECTOR, (uint64_t[2]){e.a, e.b}, 2, r2);
    memcpy(&out, r2, 12);
    return out;
}

static void kv_force_com(nat_ref e, float fx, float fy, float fz, int is_rel) {
    if (!nat_ok(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS)) return;
    float f[4] = {fx, fy, fz, 0.f};
    uint64_t a[9] = {e.a, e.b, 1, 0, 0, 0, (uint64_t)is_rel, 1, 0};
    memcpy(&a[3], f, 16);
    nat_call(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS, a, 9, NULL);
}

static int kv_is_road_vehicle(nat_ref v) {
    uint64_t m = model_of(v);
    if (!m) return 0;
    if (nat_ok(N_IS_THIS_MODEL_A_BOAT) && (nat_call(N_IS_THIS_MODEL_A_BOAT, (uint64_t[1]){m}, 1, NULL) & 1)) return 0;
    for (int i = 0; i < VEHICLE_COUNT; i++) {
        if (vehicles[i].model == m) {
            /* Check category via vehicle_cats[] */
            for (int c = 0; c < VEHICLE_CATS; c++) {
                if (i >= vehicle_cats[c].first && i < vehicle_cats[c].first + vehicle_cats[c].count) {
                    const char *cn = vehicle_cats[c].name;
                    if (cn && (strstr(cn, "Boat") || strstr(cn, "Heli") || strstr(cn, "Plane") || strstr(cn, "Train")))
                        return 0;
                    break;
                }
            }
            break;
        }
    }
    return 1;
}

/* ---- Police Siren (adds the 4 shared police siren parts to any vehicle) ---- */
static const uint32_t kv_siren_parts[4] = {0x4fd248b1u, 0xe98f6ca0u, 0xeceabcd5u, 0x8b99f1d5u};

static void kv_add_siren(nat_ref ped, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) {
        strcpy(note, "Get in a vehicle first");
        return;
    }
    if (!nat_ok(N_VI_ADD_VEHICLE_PART)) {
        strcpy(note, "Vehicle part native unavailable");
        return;
    }
    for (int i = 0; i < 4; i++) vp_part(N_VI_ADD_VEHICLE_PART, v, kv_siren_parts[i]);
    _snprintf_s(note, n, _TRUNCATE, "Police siren added (press horn to toggle)");
}

/* ---- No Key Needed & Unlock (No Key) ---- */
static struct {
    nat_ref v;
    ULONGLONG born;
    int stage;
} kv_nokey[8];

static int kv_unlock_nokey(nat_ref v) {
    if (!exists(v)) return 0;
    nat_call(N_SET_VEHICLE_DOORS_LOCKED, (uint64_t[3]){v.a, v.b, 1}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_A)) nat_call(N_VI_VEH_IMMOBILIZER_A, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_B)) nat_call(N_VI_VEH_IMMOBILIZER_B, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    return 1;
}

static void kv_nokey_watch(nat_ref v) {
    if (kr_v.no_key < 0 || !menu_get(PG_SPAWN_OPT, kr_v.no_key) || !exists(v)) return;
    int slot = 0;
    for (int i = 0; i < 8; i++) {
        if (!kv_nokey[i].v.a || kv_nokey[i].v.a == v.a) {
            slot = i;
            break;
        }
    }
    kv_nokey[slot].v = v;
    kv_nokey[slot].born = GetTickCount64();
    kv_nokey[slot].stage = 0;
}

static void kv_nokey_tick(ULONGLONG now) {
    static nat_ref last_seen;
    if (vs.made.a && vs.made.a != last_seen.a && exists(vs.made)) {
        last_seen = vs.made;
        kv_nokey_watch(vs.made);
    }
    static const ULONGLONG delays[3] = {0, 1000, 4000};
    for (int i = 0; i < 8; i++) {
        if (!kv_nokey[i].v.a) continue;
        if (!exists(kv_nokey[i].v)) {
            kv_nokey[i].v = (nat_ref){0, 0};
            continue;
        }
        if (now >= kv_nokey[i].born + delays[kv_nokey[i].stage]) {
            kv_unlock_nokey(kv_nokey[i].v);
            kv_nokey[i].stage++;
            if (kv_nokey[i].stage >= 3) kv_nokey[i].v = (nat_ref){0, 0};
        }
    }
}

/* ---- Auto Repair (only when damaged, preserves turrets) & Fix Tyres ---- */
static void kv_fix_tyres(nat_ref v) {
    if (!exists(v) || !nat_ok(N_SET_VEHICLE_TYRE_FIXED)) return;
    for (int t = 0; t < 8; t++) nat_call(N_SET_VEHICLE_TYRE_FIXED, (uint64_t[3]){v.a, v.b, (uint64_t)t}, 3, NULL);
}

static int kv_is_damaged(nat_ref v) {
    uint64_t r2[4] = {0};
    nat_call(N_GET_VEHICLE_ENGINE_HEALTH, (uint64_t[2]){v.a, v.b}, 2, r2);
    if (u2f(r2[0]) < 0.99f) return 1;
    nat_call(N_GET_VEHICLE_BODY_HEALTH, (uint64_t[2]){v.a, v.b}, 2, r2);
    if (u2f(r2[0]) < 0.99f) return 1;
    nat_call(N_GET_VEHICLE_PETROL_TANK_HEALTH, (uint64_t[2]){v.a, v.b}, 2, r2);
    if (u2f(r2[0]) < 0.99f) return 1;
    for (int t = 0; t < 8; t++)
        if (nat_call(N_IS_VEHICLE_TYRE_BURST, (uint64_t[4]){v.a, v.b, (uint64_t)t, 0}, 4, NULL) & 1) return 1;
    return 0;
}

static void kv_autorepair_tick(nat_ref ped, ULONGLONG now) {
    static ULONGLONG next_ar;
    if (kr_v.auto_repair < 0 || !menu_get(PG_VEHICLE, kr_v.auto_repair) || now < next_ar) return;
    next_ar = now + 500;
    nat_ref v = my_vehicle(ped);
    if (!exists(v) || !kv_is_damaged(v)) return;
    nat_call(N_SET_VEHICLE_FIXED, (uint64_t[2]){v.a, v.b}, 2, NULL);
    nat_call(N_SET_VEHICLE_ENGINE_HEALTH, (uint64_t[3]){v.a, v.b, f2u(1000.f)}, 3, NULL);
    nat_call(N_SET_VEHICLE_BODY_HEALTH, (uint64_t[3]){v.a, v.b, f2u(1000.f)}, 3, NULL);
    kv_fix_tyres(v);
}

/* ---- Grip (Downforce) & Brake Power ---- */
static struct {
    int grip_ms, brake_ms;
} kv_phys = {-1, -1};

static void kv_grip_and_brake_tick(nat_ref ped) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v) || !kv_is_driver(ped, v) || !kv_is_road_vehicle(v)) {
        kv_phys.grip_ms = kv_phys.brake_ms = -1;
        return;
    }
    int ms = nat_ok(N_GET_GAME_TIMER) ? (int)nat_call(N_GET_GAME_TIMER, NULL, 0, NULL) : (int)GetTickCount64();

    /* Grip downforce (slider 1..5, 1 = stock) */
    if (kr_v.grip_downforce >= 0) {
        int grip = menu_get(PG_VEHICLE, kr_v.grip_downforce);
        if (grip > 1) {
            int step = kv_phys.grip_ms < 0 ? 0 : ms - kv_phys.grip_ms;
            kv_phys.grip_ms = ms;
            if (step > 0 && step <= 250 && !kv_in_air(v) && !kv_in_water(v) && kv_upright(v) >= 0.35f) {
                uint64_t r2[4] = {0};
                nat_call(N_GET_ENTITY_SPEED, (uint64_t[2]){v.a, v.b}, 2, r2);
                float spd = u2f(r2[0]);
                if (spd >= 1.0f) {
                    float k = spd / 20.0f;
                    if (k > 1.0f) k = 1.0f;
                    float dt = (float)step / 1000.f;
                    if (dt > 0.1f) dt = 0.1f;
                    float dv = (float)(grip - 1) * 9.81f * k * k * dt;
                    kv_force_com(v, 0.f, 0.f, -dv, 1);
                }
            }
        } else {
            kv_phys.grip_ms = -1;
        }
    }

    /* Brake power (0=Stock, 1=2x, 2=3x, 3=5x, 4=10x, 5=Instant) */
    if (kr_v.brake_power >= 0) {
        static const float mults[6] = {1.f, 2.f, 3.f, 5.f, 10.f, 0.f};
        int bi = menu_get(PG_VEHICLE, kr_v.brake_power);
        if (bi > 0 && bi < 6) {
            int step = kv_phys.brake_ms < 0 ? 0 : ms - kv_phys.brake_ms;
            kv_phys.brake_ms = ms;
            if (step > 0 && step <= 250 && !menu_typing() && !kv_in_air(v) && !kv_in_water(v)) {
                game_pad pad = {0};
                input_game_pad(&pad);
                int braking = (pad.lt > 0.25f || (GetAsyncKeyState('S') & 0x8000));
                if (braking) {
                    vec3 vel = kv_speed_vec(v);
                    vec3 fwd = kv_forward(v);
                    float ahead = vel.x * fwd.x + vel.y * fwd.y;
                    float ground = sqrtf(vel.x * vel.x + vel.y * vel.y);
                    if (ahead >= 1.f && ground >= 1.f) {
                        float keep = 0.f;
                        if (mults[bi] > 0.f) {
                            float dt = (float)step / 1000.f;
                            if (dt > 0.1f) dt = 0.1f;
                            float dv = (mults[bi] - 1.f) * 8.f * dt;
                            keep = ground > dv ? (ground - dv) / ground : 0.f;
                        }
                        nat_call(N_SET_ENTITY_VELOCITY,
                                 (uint64_t[5]){v.a, v.b, f2u(vel.x * keep), f2u(vel.y * keep), f2u(vel.z)}, 5, NULL);
                    }
                }
            }
        } else {
            kv_phys.brake_ms = -1;
        }
    }
}

/* ---- Vehicle Jump (mass-relative impulse + climb compensation) ---- */
static struct {
    int on, rose;
    nat_ref v;
    ULONGLONG t0, next;
    float want, added;
} kv_jump;

static void kv_vjump_trigger(nat_ref ped, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) {
        if (note) strcpy(note, "Get in a vehicle first");
        return;
    }
    if (!kv_is_driver(ped, v) || !kv_is_road_vehicle(v)) {
        if (note) strcpy(note, "Driver of a road vehicle only");
        return;
    }
    ULONGLONG now = GetTickCount64();
    if (now < kv_jump.next || kv_in_air(v) || kv_in_water(v)) return;
    int h = kr_v.vjump_height >= 0 ? menu_get(PG_VEHICLE, kr_v.vjump_height) : 3;
    if (h < 1) h = 1;
    if (h > 10) h = 10;
    kv_jump.on = 1;
    kv_jump.rose = 0;
    kv_jump.v = v;
    kv_jump.t0 = now;
    kv_jump.next = now + 1000;
    kv_jump.want = sqrtf(2.f * 9.81f * (float)h);
    kv_jump.added = 0.f;
    kv_force_com(v, 0.f, 0.f, kv_jump.want, 0);
    if (note) _snprintf_s(note, n, _TRUNCATE, "Vehicle jump (%d m)", h);
}

static void kv_vjump_tick(nat_ref ped, ULONGLONG now) {
    if (!kv_jump.on) return;
    if (!exists(kv_jump.v) || my_vehicle(ped).a != kv_jump.v.a) {
        kv_jump.on = 0;
        return;
    }
    float t = (float)(now - kv_jump.t0) / 1000.f;
    vec3 vel = kv_speed_vec(kv_jump.v);
    if (vel.z > 0.2f * kv_jump.want) kv_jump.rose = 1;
    if (t <= 0.25f && kv_jump.rose) {
        float missing = (kv_jump.want - 9.81f * t) - vel.z;
        float room = 0.5f * kv_jump.want - kv_jump.added;
        if (missing > 0.25f && room > 0.f) {
            float add = missing < room ? missing : room;
            kv_force_com(kv_jump.v, 0.f, 0.f, add, 0);
            kv_jump.added += add;
        }
    }
    if (t > 0.25f && (!kv_jump.rose || vel.z < 0.f)) kv_jump.on = 0;
    if (t > 4.0f) kv_jump.on = 0;
}

/* ---- Auto Drive (PG_AUTODRIVE) ---- */
static const struct {
    const char *name;
    int flags;
    float aggr;
    int road;
} ad_styles[4] = {
    {"Calm (obeys traffic)", 786603, 0.0f, 1},
    {"Fast (avoids traffic)", 786468, 0.5f, 1},
    {"Aggressive (rushed)", 1074528293 | 256 | 512 | 2097152, 1.0f, 1},
    {"Off-Road (shortest)", 786468 | 256 | 512 | 2097152 | 4194304, 1.0f, 0},
};
static const char *const ad_style_opts[] = {"Calm (obeys traffic)", "Fast (avoids traffic)", "Aggressive (rushed)",
                                            "Off-Road (shortest)", NULL};

static struct {
    int phase; /* 0 off, 1 driving, 2 reversing */
    int wander;
    int slow;
    nat_ref car;
    vec3 wp, dest;
    ULONGLONG next_check, since, still_since, phase_until;
} ad;

static float ad_flat_dist(vec3 a, vec3 b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}

static vec3 ad_road_near(vec3 wp, float car_z) {
    if (!nat_ok(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING)) return wp;
    vec3 best = wp;
    float best_d = 120.f;
    float zs[2] = {wp.z, car_z};
    for (int i = 0; i < 2; i++) {
        float probe[4] = {wp.x, wp.y, zs[i], 0.f};
        float pos[8] = {0}, hdg[4] = {0};
        uint64_t a[7] = {0};
        memcpy(&a[0], probe, 16);
        a[2] = (uint64_t)(uintptr_t)pos;
        a[3] = (uint64_t)(uintptr_t)hdg;
        a[4] = 1;
        a[5] = f2u(3.0f);
        a[6] = 0;
        if (!(nat_call(N_GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, a, 7, NULL) & 1)) continue;
        vec3 node = {pos[0], pos[1], pos[2]};
        float d = ad_flat_dist(node, wp);
        if (d < best_d) {
            best_d = d;
            best = node;
        }
    }
    return best;
}

static void ad_give_task(nat_ref ped, nat_ref v) {
    int kmh = kr_v.ad_speed >= 0 ? menu_get(PG_AUTODRIVE, kr_v.ad_speed) : 90;
    if (ad.slow && kmh > 40) kmh = 40;
    float spd = (float)kmh / 3.6f;
    int si = kr_v.ad_style >= 0 ? menu_get(PG_AUTODRIVE, kr_v.ad_style) : 0;
    if (si < 0 || si >= 4) si = 0;
    if (nat_ok(N_SET_DRIVER_ABILITY)) nat_call(N_SET_DRIVER_ABILITY, (uint64_t[3]){ped.a, ped.b, f2u(1.0f)}, 3, NULL);
    if (nat_ok(N_SET_DRIVER_AGGRESSIVENESS))
        nat_call(N_SET_DRIVER_AGGRESSIVENESS, (uint64_t[3]){ped.a, ped.b, f2u(ad_styles[si].aggr)}, 3, NULL);
    if (ad.wander) {
        if (nat_ok(N_TASK_VEHICLE_DRIVE_WANDER))
            nat_call(N_TASK_VEHICLE_DRIVE_WANDER,
                     (uint64_t[7]){ped.a, ped.b, v.a, v.b, f2u(spd), (uint64_t)(uint32_t)ad_styles[si].flags, 0}, 7,
                     NULL);
    } else if (nat_ok(N_TASK_VEHICLE_DRIVE_TO_COORD)) {
        float dest[4] = {ad.dest.x, ad.dest.y, ad.dest.z, 0.f};
        uint64_t a[12] = {ped.a, ped.b, v.a, v.b, 0, 0, f2u(spd), 1, 0, (uint64_t)(uint32_t)ad_styles[si].flags,
                          f2u(7.5f), f2u(-1.f)};
        memcpy(&a[4], dest, 16);
        nat_call(N_TASK_VEHICLE_DRIVE_TO_COORD, a, 12, NULL);
    }
    if (nat_ok(N_SET_DRIVE_TASK_DRIVING_STYLE))
        nat_call(N_SET_DRIVE_TASK_DRIVING_STYLE, (uint64_t[3]){ped.a, ped.b, (uint64_t)(uint32_t)ad_styles[si].flags}, 3,
                 NULL);
    if (nat_ok(N_SET_DRIVE_TASK_CRUISE_SPEED))
        nat_call(N_SET_DRIVE_TASK_CRUISE_SPEED, (uint64_t[3]){ped.a, ped.b, f2u(spd)}, 3, NULL);
}

static void ad_stop(nat_ref ped, const char *why) {
    if (!ad.phase) return;
    ad.phase = 0;
    ad.car = (nat_ref){0, 0};
    if (exists(ped)) nat_call(N_CLEAR_PED_TASKS, (uint64_t[4]){ped.a, ped.b, 0, 0}, 4, NULL);
    if (kr_v.ad_status >= 0) menu_set_info(PG_AUTODRIVE, kr_v.ad_status, "Idle");
    if (why && *why) menu_note(why);
}

static void ad_start(nat_ref ped, int wander, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v) || !kv_is_driver(ped, v)) {
        strcpy(note, "Get in the driver seat first");
        return;
    }
    ad.wander = wander;
    ad.slow = 0;
    ad.car = v;
    if (!wander) {
        if (!(nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1)) {
            strcpy(note, "Set a waypoint on the map first");
            return;
        }
        uint64_t r2[4] = {0};
        nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, r2);
        memcpy(&ad.wp, r2, 12);
        int si = kr_v.ad_style >= 0 ? menu_get(PG_AUTODRIVE, kr_v.ad_style) : 0;
        ad.dest = (si >= 0 && si < 4 && ad_styles[si].road) ? ad_road_near(ad.wp, coords_of(v).z) : ad.wp;
    }
    ad.phase = 1;
    ad.since = GetTickCount64();
    ad.still_since = 0;
    ad.next_check = 0;
    ad_give_task(ped, v);
    if (kr_v.ad_status >= 0) menu_set_info(PG_AUTODRIVE, kr_v.ad_status, wander ? "Cruising" : "To waypoint");
    _snprintf_s(note, n, _TRUNCATE, wander ? "Auto Drive: cruising around" : "Auto Drive: heading to waypoint");
}

static int ad_player_steering(void) {
    if (menu_typing()) return 0;
    if ((GetAsyncKeyState('W') & 0x8000) || (GetAsyncKeyState('A') & 0x8000) || (GetAsyncKeyState('S') & 0x8000) ||
        (GetAsyncKeyState('D') & 0x8000))
        return 1;
    game_pad pad = {0};
    input_game_pad(&pad);
    if (fabsf(pad.lx) > 0.5f || fabsf(pad.ly) > 0.5f || pad.lt > 0.25f || pad.rt > 0.25f) return 1;
    return 0;
}

static void ad_tick(nat_ref ped, ULONGLONG now) {
    if (!ad.phase) return;
    if (!exists(ad.car) || my_vehicle(ped).a != ad.car.a || !kv_is_driver(ped, ad.car)) {
        ad_stop(ped, "Auto Drive stopped");
        return;
    }
    if (now > ad.since + 1000 && ad_player_steering()) {
        ad_stop(ped, "Auto Drive: you took control");
        return;
    }
    if (now < ad.next_check) return;
    ad.next_check = now + 250;
    if (ad.wander) return;

    vec3 pos = coords_of(ad.car);
    float dist = ad_flat_dist(pos, ad.dest);
    if (dist < 15.f) {
        nat_call(N_SET_VEHICLE_FORWARD_SPEED, (uint64_t[3]){ad.car.a, ad.car.b, f2u(0.f)}, 3, NULL);
        ad_stop(ped, "Auto Drive: arrived");
        return;
    }
    /* Follow waypoint if moved */
    if (nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1) {
        uint64_t r2[4] = {0};
        nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, r2);
        vec3 nwp;
        memcpy(&nwp, r2, 12);
        if (ad_flat_dist(nwp, ad.wp) > 25.f) {
            ad.wp = nwp;
            int si = kr_v.ad_style >= 0 ? menu_get(PG_AUTODRIVE, kr_v.ad_style) : 0;
            ad.dest = (si >= 0 && si < 4 && ad_styles[si].road) ? ad_road_near(ad.wp, pos.z) : ad.wp;
            ad.slow = 0;
            ad_give_task(ped, ad.car);
        }
    }
    /* Slow down on final 80 m */
    if (!ad.slow && dist < 80.f) {
        ad.slow = 1;
        ad_give_task(ped, ad.car);
    }
    /* Stuck detection: if stationary > 10 s, give a short reverse nudge */
    uint64_t r2[4] = {0};
    nat_call(N_GET_ENTITY_SPEED, (uint64_t[2]){ad.car.a, ad.car.b}, 2, r2);
    float spd = u2f(r2[0]);
    if (ad.phase == 2) {
        if (now >= ad.phase_until) {
            ad.phase = 1;
            ad.still_since = 0;
            ad_give_task(ped, ad.car);
        }
    } else if (spd < 0.8f) {
        if (!ad.still_since) ad.still_since = now;
        else if (now - ad.still_since > 10000) {
            ad.phase = 2;
            ad.phase_until = now + 1500;
            nat_call(N_SET_VEHICLE_FORWARD_SPEED, (uint64_t[3]){ad.car.a, ad.car.b, f2u(-4.0f)}, 3, NULL);
        }
    } else {
        ad.still_since = 0;
    }
}

/* ---- Saved Vehicles (1:1 model + installed parts in florida_vehicles.ini) ---- */
#define SV_SLOTS 10
#define SV_MAX_PARTS 128

typedef struct sv_slot_data {
    int used;
    uint64_t model;
    char name[40];
    int nparts;
    uint32_t parts[SV_MAX_PARTS];
} sv_slot_data;

static struct {
    sv_slot_data slots[SV_SLOTS];
    int loaded;
    int pending_slot;
    nat_ref pending_prev;
    ULONGLONG pending_until;
} ksv = {.pending_slot = -1};

static void sv_path(wchar_t *out, size_t n) { _snwprintf_s(out, n, _TRUNCATE, L"%sflorida_vehicles.ini", log_dir()); }

static void sv_save_file(void) {
    wchar_t path[MAX_PATH];
    sv_path(path, MAX_PATH);
    FILE *f = _wfopen(path, L"wb");
    if (!f) return;
    fprintf(f, "# Florida saved vehicles (slot|model_hex|name|part_hex,...)\n");
    for (int i = 0; i < SV_SLOTS; i++) {
        if (!ksv.slots[i].used) continue;
        fprintf(f, "%d|%016llx|%s|", i, (unsigned long long)ksv.slots[i].model, ksv.slots[i].name);
        for (int j = 0; j < ksv.slots[i].nparts; j++)
            fprintf(f, "%s%08x", j ? "," : "", ksv.slots[i].parts[j]);
        fprintf(f, "\n");
    }
    fclose(f);
}

static void sv_load_file(void) {
    if (ksv.loaded) return;
    ksv.loaded = 1;
    wchar_t path[MAX_PATH];
    sv_path(path, MAX_PATH);
    FILE *f = _wfopen(path, L"rb");
    if (!f) return;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;
        int idx = -1;
        unsigned long long model = 0;
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1++ = 0;
        idx = atoi(line);
        if (idx < 0 || idx >= SV_SLOTS) continue;
        char *p2 = strchr(p1, '|');
        if (!p2) continue;
        *p2++ = 0;
        model = _strtoui64(p1, NULL, 16);
        char *p3 = strchr(p2, '|');
        if (!p3) continue;
        *p3++ = 0;
        sv_slot_data *s = &ksv.slots[idx];
        s->used = 1;
        s->model = model;
        strncpy_s(s->name, sizeof s->name, p2, _TRUNCATE);
        s->nparts = 0;
        char *tok = p3;
        while (*tok && s->nparts < SV_MAX_PARTS) {
            char *comma = strchr(tok, ',');
            if (comma) *comma++ = 0;
            uint32_t h = (uint32_t)strtoul(tok, NULL, 16);
            if (h) s->parts[s->nparts++] = h;
            if (!comma) break;
            tok = comma;
        }
    }
    fclose(f);
}

static void sv_update_info(void) {
    if (kr_v.sv_slot < 0 || kr_v.sv_info < 0) return;
    sv_load_file();
    int idx = menu_get(PG_VEHSAVED, kr_v.sv_slot) - 1;
    if (idx < 0 || idx >= SV_SLOTS) idx = 0;
    char buf[48];
    if (ksv.slots[idx].used)
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "%s (%d parts)", ksv.slots[idx].name, ksv.slots[idx].nparts);
    else
        strcpy(buf, "Empty");
    menu_set_info(PG_VEHSAVED, kr_v.sv_info, buf);
}

static void sv_capture(nat_ref ped, int idx, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) {
        strcpy(note, "Get in a vehicle first");
        return;
    }
    sv_load_file();
    sv_slot_data *s = &ksv.slots[idx];
    s->used = 1;
    s->model = model_of(v);
    char mbuf[40];
    strncpy_s(s->name, sizeof s->name, vehicle_model_name(s->model, mbuf, sizeof mbuf), _TRUNCATE);
    s->nparts = 0;
    uintptr_t rec = vp_record(v), arr = 0;
    uint32_t cnt = 0;
    if (rec && mem_read(rec + 0x304, &cnt, 4) && cnt < 0x400 && mem_read(rec + 0x308, &arr, 8) && arr) {
        for (uint32_t i = 0; i < cnt && s->nparts < SV_MAX_PARTS; i++) {
            uintptr_t ptr = 0;
            uint32_t h = 0;
            if (mem_read(arr + 8ull * i, &ptr, 8) && ptr && mem_read(ptr + 0x20, &h, 4) && h) s->parts[s->nparts++] = h;
        }
    }
    sv_save_file();
    sv_update_info();
    _snprintf_s(note, n, _TRUNCATE, "Saved %s (%d parts) to slot %d", s->name, s->nparts, idx + 1);
}

static void sv_apply_parts(nat_ref v, const sv_slot_data *s) {
    if (!exists(v) || !nat_ok(N_VI_ADD_VEHICLE_PART)) return;
    for (int i = 0; i < s->nparts; i++) vp_part(N_VI_ADD_VEHICLE_PART, v, s->parts[i]);
}

static void sv_tick(ULONGLONG now) {
    if (ksv.pending_slot < 0) return;
    if (now > ksv.pending_until) {
        ksv.pending_slot = -1;
        return;
    }
    if (vs.made.a && vs.made.a != ksv.pending_prev.a && exists(vs.made)) {
        sv_apply_parts(vs.made, &ksv.slots[ksv.pending_slot]);
        menu_note("Applied saved vehicle parts");
        ksv.pending_slot = -1;
    }
}

/* ---- Speedometer Peak Speed ---- */
static struct {
    float peak_ms;
    ULONGLONG next_info;
} kv_peak;

static void kv_peak_tick(nat_ref ped, ULONGLONG now) {
    if (kr_v.peak_info < 0) return;
    nat_ref v = my_vehicle(ped);
    if (exists(v)) {
        uint64_t r2[4] = {0};
        nat_call(N_GET_ENTITY_SPEED, (uint64_t[2]){v.a, v.b}, 2, r2);
        float spd = u2f(r2[0]);
        if (spd > kv_peak.peak_ms) kv_peak.peak_ms = spd;
    }
    if (now >= kv_peak.next_info) {
        kv_peak.next_info = now + 500;
        char buf[40];
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "%.0f km/h (%.0f mph)", kv_peak.peak_ms * 3.6f,
                    kv_peak.peak_ms * 2.23694f);
        menu_set_info(PG_VEHICLE, kr_v.peak_info, buf);
    }
}

/* ---- Init / Event / Tick ---- */
static void kv_init(void) {
    kr_v.police_siren = row_live(PG_VEHICLE, "Police siren (any vehicle)", nat_ok(N_VI_ADD_VEHICLE_PART));
    kr_v.auto_repair = row_live(PG_VEHICLE, "Auto repair (when damaged)", nat_ok(N_SET_VEHICLE_FIXED));
    kr_v.fix_tyres = row_live(PG_VEHICLE, "Fix tyres", nat_ok(N_SET_VEHICLE_TYRE_FIXED));
    kr_v.unlock_nokey = row_live(PG_VEHICLE, "Unlock (no key needed)", nat_ok(N_SET_VEHICLE_DOORS_LOCKED));
    kr_v.brake_power = row_live(PG_VEHICLE, "Brake power", nat_ok(N_SET_ENTITY_VELOCITY));
    kr_v.instant_stop = row_live(PG_VEHICLE, "Instant stop", nat_ok(N_SET_VEHICLE_FORWARD_SPEED));
    kr_v.grip_downforce = row_live(PG_VEHICLE, "Grip downforce (1-5x)", nat_ok(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS));
    kr_v.vjump_height = row_live(PG_VEHICLE, "Vehicle jump height (m)", nat_ok(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS));
    if (kr_v.vjump_height >= 0) menu_set_default(PG_VEHICLE, kr_v.vjump_height, 3);
    kr_v.vjump_now = row_live(PG_VEHICLE, "Vehicle jump now", nat_ok(N_APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS));
    kr_v.del_current = row_live(PG_VEHICLE, "Delete current vehicle", nat_ok(N_DELETE_ENTITY));
    kr_v.peak_info = row_live(PG_VEHICLE, "Peak speed", nat_ok(N_GET_ENTITY_SPEED));
    kr_v.peak_reset = row_live(PG_VEHICLE, "Reset peak speed", nat_ok(N_GET_ENTITY_SPEED));
    kr_v.no_key = row_live(PG_SPAWN_OPT, "No key needed (auto-unlock)", nat_ok(N_SET_VEHICLE_DOORS_LOCKED));
    if (kr_v.no_key >= 0) menu_set(PG_SPAWN_OPT, kr_v.no_key, 1);

    /* Auto Drive subpage */
    static const menu_rowdef ad_rows[] = {
        {"Drive to waypoint", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Cruise around", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Stop auto drive", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Cruise speed (km/h)", ROW_SLIDER, 1, 0, NULL, 30, 200, 10, 90, 0},
        {"Driving style", ROW_LIST, 1, 0, ad_style_opts, 0, 0, 0, 0, 0},
        {"Status", ROW_INFO, 1, 0, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_AUTODRIVE, "Auto Drive", ad_rows, (int)(sizeof ad_rows / sizeof *ad_rows));
    kr_v.ad_wp = 0;
    kr_v.ad_cruise = 1;
    kr_v.ad_stop = 2;
    kr_v.ad_speed = 3;
    kr_v.ad_style = 4;
    kr_v.ad_status = 5;
    menu_set_info(PG_AUTODRIVE, kr_v.ad_status, "Idle");

    /* Saved Vehicles subpage */
    static const menu_rowdef sv_rows[] = {
        {"Slot", ROW_SLIDER, 1, 0, NULL, 1, SV_SLOTS, 1, 1, 0},
        {"In this slot", ROW_INFO, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Save current vehicle here", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Spawn saved vehicle", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Apply parts to current vehicle", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Delete this slot", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_VEHSAVED, "Saved Vehicles", sv_rows, (int)(sizeof sv_rows / sizeof *sv_rows));
    kr_v.sv_slot = 0;
    kr_v.sv_info = 1;
    kr_v.sv_save = 2;
    kr_v.sv_spawn = 3;
    kr_v.sv_apply = 4;
    kr_v.sv_delete = 5;
    sv_update_info();
}

static int kv_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_VEHICLE) {
        if (e->row == kr_v.police_siren) {
            kv_add_siren(ped, note, n);
            return 1;
        }
        if (e->row == kr_v.fix_tyres) {
            nat_ref v = my_vehicle(ped);
            if (!exists(v)) strcpy(note, "Get in a vehicle first");
            else {
                kv_fix_tyres(v);
                strcpy(note, "Tyres fixed");
            }
            return 1;
        }
        if (e->row == kr_v.unlock_nokey) {
            nat_ref v = my_vehicle(ped);
            if (!exists(v)) strcpy(note, "Get in a vehicle first");
            else {
                kv_unlock_nokey(v);
                strcpy(note, "Vehicle unlocked (immobilizer cleared)");
            }
            return 1;
        }
        if (e->row == kr_v.instant_stop) {
            nat_ref v = my_vehicle(ped);
            if (!exists(v)) strcpy(note, "Get in a vehicle first");
            else {
                nat_call(N_SET_VEHICLE_FORWARD_SPEED, (uint64_t[3]){v.a, v.b, f2u(0.f)}, 3, NULL);
                nat_call(N_SET_ENTITY_VELOCITY, (uint64_t[5]){v.a, v.b, f2u(0.f), f2u(0.f), f2u(0.f)}, 5, NULL);
                strcpy(note, "Vehicle stopped");
            }
            return 1;
        }
        if (e->row == kr_v.vjump_now) {
            kv_vjump_trigger(ped, note, n);
            return 1;
        }
        if (e->row == kr_v.del_current) {
            nat_ref v = my_vehicle(ped);
            if (!exists(v)) strcpy(note, "Get in a vehicle first");
            else {
                delete_ped(v);
                strcpy(note, "Deleted current vehicle");
            }
            return 1;
        }
        if (e->row == kr_v.peak_reset) {
            kv_peak.peak_ms = 0.f;
            strcpy(note, "Peak speed reset");
            return 1;
        }
    }
    if (e->page == PG_AUTODRIVE) {
        if (e->row == kr_v.ad_wp) {
            ad_start(ped, 0, note, n);
            return 1;
        }
        if (e->row == kr_v.ad_cruise) {
            ad_start(ped, 1, note, n);
            return 1;
        }
        if (e->row == kr_v.ad_stop) {
            ad_stop(ped, "Auto Drive stopped");
            strcpy(note, "Auto Drive stopped");
            return 1;
        }
        if ((e->row == kr_v.ad_speed || e->row == kr_v.ad_style) && ad.phase == 1) {
            ad_give_task(ped, ad.car);
            return 1;
        }
    }
    if (e->page == PG_VEHSAVED) {
        sv_load_file();
        int idx = menu_get(PG_VEHSAVED, kr_v.sv_slot) - 1;
        if (idx < 0 || idx >= SV_SLOTS) idx = 0;
        if (e->row == kr_v.sv_slot) {
            sv_update_info();
            return 1;
        }
        if (e->row == kr_v.sv_save) {
            sv_capture(ped, idx, note, n);
            return 1;
        }
        if (e->row == kr_v.sv_spawn) {
            if (!ksv.slots[idx].used) {
                strcpy(note, "Slot is empty");
                return 1;
            }
            int vi = -1;
            for (int i = 0; i < VEHICLE_COUNT; i++)
                if (vehicles[i].model == ksv.slots[idx].model) {
                    vi = i;
                    break;
                }
            if (vi < 0) {
                strcpy(note, "Saved model not in vehicle list");
                return 1;
            }
            ksv.pending_prev = vs.made;
            ksv.pending_slot = idx;
            ksv.pending_until = GetTickCount64() + 12000;
            vehicle_spawn(vi, note, n);
            return 1;
        }
        if (e->row == kr_v.sv_apply) {
            nat_ref v = my_vehicle(ped);
            if (!ksv.slots[idx].used) strcpy(note, "Slot is empty");
            else if (!exists(v)) strcpy(note, "Get in a vehicle first");
            else {
                sv_apply_parts(v, &ksv.slots[idx]);
                _snprintf_s(note, n, _TRUNCATE, "Applied %d parts to current vehicle", ksv.slots[idx].nparts);
            }
            return 1;
        }
        if (e->row == kr_v.sv_delete) {
            ksv.slots[idx].used = 0;
            ksv.slots[idx].nparts = 0;
            sv_save_file();
            sv_update_info();
            _snprintf_s(note, n, _TRUNCATE, "Cleared slot %d", idx + 1);
            return 1;
        }
    }
    return 0;
}

/* ---- Infinite Fuel (CFuelTank min fraction 1.0 on active vehicle, 0.0 on leave/off) ---- */
static struct {
    nat_ref held;
    ULONGLONG next_check, next_reassert;
} kv_fuel;

static void kv_fuel_tick(nat_ref ped, ULONGLONG now) {
    int on = r.v_fuel_inf >= 0 && menu_get(PG_VEHICLE, r.v_fuel_inf);
    if ((!on && !kv_fuel.held.a) || now < kv_fuel.next_check) return;
    kv_fuel.next_check = now + 500;
    nat_ref v = my_vehicle(ped);
    if (kv_fuel.held.a && (!on || kv_fuel.held.a != v.a)) {
        if (exists(kv_fuel.held) && nat_ok(N_SET_MIN_PETROL_LEVEL_FRACTION))
            veh_float(N_SET_MIN_PETROL_LEVEL_FRACTION, kv_fuel.held, 0.0f);
        kv_fuel.held = (nat_ref){0, 0};
    }
    if (!on || !exists(v)) return;
    if (kv_fuel.held.a != v.a || now >= kv_fuel.next_reassert) {
        veh_bool(N_SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE, v, 1);
        veh_float(N_SET_VEHICLE_PETROL_TANK_HEALTH, v, VEH_FULL);
        if (nat_ok(N_SET_PETROL_LEVEL_FRACTION)) veh_float(N_SET_PETROL_LEVEL_FRACTION, v, 1.0f);
        if (nat_ok(N_SET_MIN_PETROL_LEVEL_FRACTION)) veh_float(N_SET_MIN_PETROL_LEVEL_FRACTION, v, 1.0f);
        kv_fuel.held = v;
        kv_fuel.next_reassert = now + 3000;
    }
}

static void kv_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    kv_fuel_tick(ped, now);
    kv_nokey_tick(now);
    kv_autorepair_tick(ped, now);
    kv_grip_and_brake_tick(ped);
    kv_vjump_tick(ped, now);
    ad_tick(ped, now);
    sv_tick(now);
    kv_peak_tick(ped, now);
}
