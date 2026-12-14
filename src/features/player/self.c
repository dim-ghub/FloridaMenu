static const float noclip_speeds[5] = {2.0f, 8.0f, 25.0f, 60.0f, 150.0f}; /* m/s (Slow .. Max) */
static int flying;
static ULONGLONG fly_last;

static void fly_start(nat_ref ped) {
    if (flying) return;
    flying = 1;
    fly_last = GetTickCount64();
    ped_bool(N_FREEZE_ENTITY_POSITION, ped, 1);
    collision(ped, 0);
    input_hold_move(1);
}

static void fly_stop(nat_ref ped) {
    if (!flying) return;
    flying = 0;
    ped_bool(N_FREEZE_ENTITY_POSITION, ped, 0);
    collision(ped, 1);
    input_hold_move(0);
}

/* Camera-relative movement; ground=1 snaps to terrain (walk through walls). */
static void fly_tick(nat_ref ped, int ground) {
    ULONGLONG now = GetTickCount64();
    float dt = (float)(now - fly_last) / 1000.0f;
    fly_last = now;
    if (dt > 0.1f) dt = 0.1f;
    game_pad g;
    input_game_pad(&g);
    int sp = menu_get(PG_MOVE, r.noclip_speed);
    float speed = ground ? 4.0f : noclip_speeds[sp >= 0 && sp < 5 ? sp : 1];
    if (g.buttons & GP_L3) speed *= 3;
    float yaw = cam_yaw();
    float fx = -sinf(yaw), fy = cosf(yaw), rx = cosf(yaw), ry = sinf(yaw);
    vec3 p = coords_of(ped);
    p.x += (fx * g.ly + rx * g.lx) * speed * dt;
    p.y += (fy * g.ly + ry * g.lx) * speed * dt;
    if (ground) {
        uint64_t a[3] = {ped.a, ped.b, 1};
        uint64_t raw = nat_call(N_GET_ENTITY_HEIGHT_ABOVE_GROUND, a, 3, NULL);
        float h;
        memcpy(&h, &raw, 4);
        if (h > 0.05f && h < 50.0f) p.z -= h - 1.0f;
    } else {
        if (g.buttons & GP_RB) p.z += speed * dt;
        if (g.buttons & GP_LB) p.z -= speed * dt;
    }
    put_at(ped, p);
}

/* Scripted freecam: tracks gameplay cam rotation, moves on stick/LB/RB, updates streaming focus. */
static struct {
    int on, cam;
    vec3 p;
    ULONGLONG last;
} fc;

static uint32_t joaat(const char *s);
static void cam_vec_cells(uint64_t *cells, vec3 v) {
    float f[4] = {v.x, v.y, v.z, 0.0f};
    memcpy(cells, f, 16);
}

/* Returns gameplay camera rotation in radians (script cameras expect radians too). */
static vec3 gameplay_cam_rot(void) {
    uint64_t a[1] = {2}, ret[4] = {0};
    nat_call(N_GET_GAMEPLAY_CAM_ROT, a, 1, ret);
    vec3 r;
    memcpy(&r, ret, 12);
    return r;
}

static void freecam_start(nat_ref ped) {
    if (fc.on) return;
    {
        uint64_t a2[1] = {2}, rr[4] = {0};
        nat_call(N_GET_GAMEPLAY_CAM_ROT, a2, 1, rr);
        float raw[3], hd, rel;
        memcpy(raw, rr, 12);
        uint64_t h = nat_call(N_GET_ENTITY_HEADING, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
        uint64_t rh = nat_call(N_GET_GAMEPLAY_CAM_RELATIVE_HEADING, NULL, 0, NULL);
        memcpy(&hd, &h, 4);
        memcpy(&rel, &rh, 4);
        log_printf("features: freecam: raw cam rot %.4f %.4f %.4f; player heading %.2f; cam relative heading %.4f", raw[0],
                   raw[1], raw[2], hd, rel);
    }
    uint64_t ret[4] = {0};
    nat_call(N_GET_GAMEPLAY_CAM_COORD, NULL, 0, ret);
    memcpy(&fc.p, ret, 12);
    vec3 rot = gameplay_cam_rot();
    uint64_t fr = nat_call(N_GET_GAMEPLAY_CAM_FOV, NULL, 0, NULL);
    float fov;
    memcpy(&fov, &fr, 4);
    if (!(fov > 10.0f && fov < 130.0f)) fov = 50.0f;
    uint64_t a[8] = {joaat("DEFAULT_SCRIPTED_CAMERA")};
    cam_vec_cells(&a[1], fc.p);
    cam_vec_cells(&a[3], rot);
    memcpy(&a[5], &fov, 4);
    a[6] = 0, a[7] = 2;
    fc.cam = (int)nat_call(N_CREATE_CAMERA_WITH_PARAMS, a, 8, NULL);
    if (!fc.cam || fc.cam == -1) {
        log_printf("features: freecam: no camera made (%d)", fc.cam);
        menu_set(PG_VIPATCH, r.vp_freecam, 0);
        menu_note("Freecam: couldn't make a camera");
        return;
    }
    nat_call(N_SET_CAM_ACTIVE, (uint64_t[2]){(uint64_t)fc.cam, 1}, 2, NULL);
    nat_call(N_RENDER_SCRIPT_CAMS, (uint64_t[6]){1, 0, 0, 1, 0, 0}, 6, NULL);
    ped_bool(N_FREEZE_ENTITY_POSITION, ped, 1);
    input_hold_move(1);
    fc.on = 1;
    fc.last = GetTickCount64();
    log_printf("features: freecam on, cam %d at %.1f %.1f %.1f fov %.0f", fc.cam, fc.p.x, fc.p.y, fc.p.z, fov);
}

static void freecam_stop(nat_ref ped) {
    if (!fc.on) return;
    fc.on = 0;
    nat_call(N_RENDER_SCRIPT_CAMS, (uint64_t[6]){0, 0, 0, 1, 0, 0}, 6, NULL);
    nat_call(N_SET_CAM_ACTIVE, (uint64_t[2]){(uint64_t)fc.cam, 0}, 2, NULL);
    /* Flag 1 asks all script handlers to release the cam, not just the active one. */
    nat_call(N_DESTROY_CAM, (uint64_t[2]){(uint64_t)fc.cam, 1}, 2, NULL);
    nat_call(N_CLEAR_FOCUS, NULL, 0, NULL);
    fc.cam = 0;
    if (!flying) ped_bool(N_FREEZE_ENTITY_POSITION, ped, 0);
    if (!flying) input_hold_move(0);
    log_printf("features: freecam off");
}

static void freecam_tick(nat_ref ped) {
    if (!fc.on) return;
    if (!(nat_call(N_DOES_CAM_EXIST, (uint64_t[1]){(uint64_t)fc.cam}, 1, NULL) & 1)) {
        /* Game destroyed the cam (cutscene/death); disable freecam. */
        log_printf("features: freecam: camera gone");
        fc.on = 0;
        menu_set(PG_VIPATCH, r.vp_freecam, 0);
        nat_call(N_RENDER_SCRIPT_CAMS, (uint64_t[6]){0, 0, 0, 1, 0, 0}, 6, NULL);
        nat_call(N_CLEAR_FOCUS, NULL, 0, NULL);
        ped_bool(N_FREEZE_ENTITY_POSITION, ped, 0);
        input_hold_move(0);
        return;
    }
    ULONGLONG now = GetTickCount64();
    float dt = (float)(now - fc.last) / 1000.0f;
    fc.last = now;
    if (dt > 0.1f) dt = 0.1f;
    game_pad g;
    input_game_pad(&g);
    vec3 rot = gameplay_cam_rot();
    float pitch = rot.x, yaw = rot.z;
    vec3 f = {-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
    float rx = cosf(yaw), ry = sinf(yaw);
    float speed = 12.0f * ((g.buttons & GP_L3) ? 4.0f : 1.0f);
    fc.p.x += (f.x * g.ly + rx * g.lx) * speed * dt;
    fc.p.y += (f.y * g.ly + ry * g.lx) * speed * dt;
    fc.p.z += f.z * g.ly * speed * dt;
    if (g.buttons & GP_RB) fc.p.z += speed * dt;
    if (g.buttons & GP_LB) fc.p.z -= speed * dt;
    uint64_t a[4] = {(uint64_t)fc.cam};
    cam_vec_cells(&a[1], fc.p);
    a[3] = 0;
    nat_call(N_SET_CAM_COORD, a, 4, NULL);
    uint64_t b[5] = {(uint64_t)fc.cam};
    cam_vec_cells(&b[1], rot);
    b[3] = 2, b[4] = 0;
    nat_call(N_SET_CAM_ROT, b, 5, NULL);
    {
        static ULONGLONG said;
        if (now - said > 500) {
            said = now;
            uint64_t r1[4] = {0}, r2[4] = {0};
            nat_call(N_GET_FINAL_RENDERED_CAM_ROT, (uint64_t[1]){2}, 1, r1);
            nat_call(N_GET_CAM_ROT, (uint64_t[2]){(uint64_t)fc.cam, 2}, 2, r2);
            float f1[3], f2[3];
            memcpy(f1, r1, 12);
            memcpy(f2, r2, 12);
            log_printf("features: freecam: set rot %.3f %.3f %.3f; cam rot %.4f %.4f %.4f; rendered %.4f %.4f %.4f", rot.x, rot.y,
                       rot.z, f2[0], f2[1], f2[2], f1[0], f1[1], f1[2]);
        }
    }
    uint64_t fo[4];
    cam_vec_cells(&fo[0], fc.p);
    cam_vec_cells(&fo[2], (vec3){0, 0, 0});
    nat_call(N_SET_FOCUS_POS_AND_VEL, fo, 4, NULL);
}

/* Ped velocity is overridden by locomotion anims on foot, so lift directly for the first 0.3s. */
static ULONGLONG jump_lift_until, jump_last_t;
static int jump_seen;

static void jump_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    float dt = (float)(now - jump_last_t) / 1000.0f;
    jump_last_t = now;
    if (dt > 0.05f) dt = 0.05f;
    uint64_t a[2] = {ped.a, ped.b};
    int jumping = (int)(nat_call(N_IS_PED_JUMPING, a, 2, NULL) & 0xff);
    if (jumping && !jump_seen) jump_lift_until = now + 300;
    jump_seen = jumping;
    if (now < jump_lift_until) {
        int h = menu_get(PG_MOVE, r.jump_height);
        if (h < 1) h = 1;
        vec3 p = coords_of(ped);
        p.z += (4.0f + 3.0f * (float)h) * dt;
        put_at(ped, p);
    }
}

static void undetectable(nat_ref ped, int on) {
    ped_bool(N_SET_EVERYONE_IGNORE_PLAYER, ped, on || menu_get(PG_STEALTH, r.ignore_me));
    ped_bool(N_SET_POLICE_IGNORE_PLAYER, ped, on || menu_get(PG_WANTED, r.police_ignore));
    if (on) ped_float(N_SET_WANTED_LEVEL_DIFFICULTY, ped, 0.0f);
    else ped_only(N_RESET_WANTED_LEVEL_DIFFICULTY, ped);
}

#define FORCEFIELD_RADIUS 10.0f

static int forcefield_tick(nat_ref ped, int mode) {
    nat_ref list[64];
    vec3 me = coords_of(ped);
    nat_ref mine = my_vehicle(ped);
    int hit = 0;
    for (int veh = 0; veh < 2; veh++) {
        int n = nearby(ped, veh, list, 64);
        for (int i = 0; i < n; i++) {
            nat_ref e = list[i];
            if ((e.a == ped.a && e.b == ped.b) || (e.a == mine.a && e.b == mine.b)) continue;
            vec3 p = coords_of(e);
            float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
            if (dx * dx + dy * dy + dz * dz > FORCEFIELD_RADIUS * FORCEFIELD_RADIUS) continue;
            uint64_t a[2] = {e.a, e.b};
            if (nat_call(N_IS_ENTITY_DEAD, a, 2, NULL) & 0xff) continue;
            if (!veh && (nat_call(N_IS_PED_A_PLAYER, a, 2, NULL) & 0xff)) continue;
            hit++;
            if (mode == 1) push_away(e, me, veh ? 15.0f : 12.0f, veh);
            else if (veh) explode(e);
            else set_health(e, 0);
        }
    }
    return hit;
}

#define FOCUS_TYPE 0

static const float run_rates[4] = {2.0f, 3.0f, 4.0f, 5.0f};
static const float slowmo_scales[4] = {1.0f, 0.75f, 0.5f, 0.25f};
static const float police_diffs[6] = {0.0f, 0.01f, 0.25f, 0.5f, 0.75f, 1.0f};

static int armour_refill_left;

/* Give Body Armor (0xa4d3299c); vital slots read -1 until equipped, so retry top-up for ~2s. */
static void armour_row(nat_ref p) {
    give_inventory_item(p, 0xa4d3299cu, 1);
    armour_refill_left = 60;
}

static int refill_armour(nat_ref p) {
    int n = 0;
    for (int s = 0; s < 6; s++) {
        float m = get_vital_max(p, s);
        if (m > 0.0f) {
            set_vital(p, s, m);
            n++;
        }
    }
    return n;
}

static void set_first_person(int on) {
    uint64_t a[1] = {(uint64_t)!!on};
    nat_call(N_VI_SET_FIRST_PERSON, a, 1, NULL);
}

static int is_first_person(void) {
    return (int)((nat_call(N_VI_IS_FIRST_PERSON, NULL, 0, NULL) & 1) ||
                 (nat_call(N_IS_FIRST_PERSON_CAMERA_ACTIVE, NULL, 0, NULL) & 1));
}

static int fp_prev = -1;

static void first_person_tick(nat_ref ped) {
    int want = menu_get(PG_SELF, r.first_person);
    if (!want) {
        if (fp_prev == 0) set_first_person(0);
        fp_prev = -1;
        return;
    }
    int cur = is_first_person();
    if (fp_prev < 0) fp_prev = cur;
    if (!cur && !my_vehicle(ped).a) set_first_person(1);
}

/* Stats helpers: ch 0 = Lucia, 1 = Jason; idx 0..3. */
static const uint32_t st_char_hash[2] = {0x2fe5af54u, 0x257e5bacu};
static const uint32_t st_stat_hash[4] = {0x9dcaff51u, 0xbce54899u, 0x5370ce85u, 0x3fcf821au};
static const uint32_t st_char_stat[2] = {0xb3634b85u, 0x25350e5cu};

static void set_char_stat(int ch, int idx, int val) {
    if (ch < 0 || ch > 1 || idx < 0 || idx > 3) return;
    uint64_t a[3] = {st_char_hash[ch], (uint64_t)idx, (uint64_t)(uint32_t)val};
    nat_call(N_VI_SET_CHAR_STAT, a, 3, NULL);
    a[1] = (uint64_t)(idx + 0x1e);
    nat_call(N_VI_SET_CHAR_STAT, a, 3, NULL);
    uint32_t sid[4] = {0xe118b47eu, st_stat_hash[idx], st_char_stat[ch], 0xffffffffu};
    uint64_t s[2] = {(uint64_t)(uintptr_t)sid, (uint64_t)(uint32_t)val};
    nat_call(N_STAT_ID_SET_INT, s, 2, NULL);
    sid[0] = 0x87f41b44u;
    nat_call(N_STAT_ID_SET_INT, s, 2, NULL);
}

static int get_char_stat(int ch, int idx) {
    uint32_t sid[4] = {0xe118b47eu, st_stat_hash[idx], st_char_stat[ch], 0xffffffffu};
    int out = -1;
    uint64_t s[2] = {(uint64_t)(uintptr_t)sid, (uint64_t)(uintptr_t)&out};
    if (!(nat_call(N_STAT_ID_GET_INT, s, 2, NULL) & 1)) return -1;
    return out;
}

static void set_char_profile(int ch, int level) {
    if (ch < 0 || ch > 1) return;
    /* 0xB99BA0E3611EFFBB sets condition (0 = normal, 3 = Irredeemable);
     * 0x4FA3A918D3A62600 sets temperament score (-85 Psycho, -56 Ruthless/Violent, -26 Hardened, 0 Professional). */
    if (level == 4) {
        uint64_t a[2] = {st_char_hash[ch], 3};
        nat_call(N_VI_SET_PROFILE_LEVEL, a, 2, NULL);
        return;
    }
    static const float scores[4] = {-85.0f, -56.0f, -26.0f, 0.0f};
    if (level < 0 || level > 3) level = 3;
    uint64_t c[2] = {st_char_hash[ch], 0};
    nat_call(N_VI_SET_PROFILE_LEVEL, c, 2, NULL);
    uint64_t s[2] = {st_char_hash[ch], 0};
    float f = scores[level];
    memcpy(&s[1], &f, 4);
    nat_call(N_VI_SET_PROFILE_DELTA, s, 2, NULL);
}

static void reset_char_profile(int ch) {
    if (ch < 0 || ch > 1) return;
    uint64_t a[2] = {st_char_hash[ch], 0};
    nat_call(N_VI_SET_PROFILE_LEVEL, a, 2, NULL);
    float f = -25.0f;
    memcpy(&a[1], &f, 4);
    nat_call(N_VI_SET_PROFILE_DELTA, a, 2, NULL);
}

/* 1.0.2.1 relationship object at *(uintptr_t*)(g_image_base + 0x0A94B7A8):
 * +0x188 float hi (story upper bound), +0x18C float lo (story lower bound), +0x191 uint8 blocked.
 * Setting value outside story bounds requires temporarily widening [lo..hi] & clearing blocked,
 * calling VI_SET_REL_VALUE(pts, 0), restoring bounds, then 250ms later calling VI_SET_REL_GRADE(grade). */
#define REL_OBJ_RVA 0x0a94b7a8u
static struct {
    int pending;
    int grade;
    ULONGLONG at;
} rel_st;

static uintptr_t rel_obj(void) {
    uintptr_t p = 0;
    if (!g_image_base || !mem_read(g_image_base + REL_OBJ_RVA, &p, 8) || p < 0x10000) return 0;
    float hi = 0.f, lo = 0.f;
    if (!mem_read(p + 0x188, &hi, 4) || !mem_read(p + 0x18c, &lo, 4)) return 0;
    if (!(lo >= 0.f && hi >= lo && hi <= 100.f)) return 0;
    return p;
}

static int rel_write_mem(uintptr_t at, const void *src, size_t n) {
    SIZE_T wr = 0;
    return at && WriteProcessMemory(GetCurrentProcess(), (void *)at, src, n, &wr) && wr == n;
}

static void set_relationship(int pts) {
    if (pts < 0) pts = 0;
    if (pts > 100) pts = 100;
    if (nat_ok(N_VI_SET_REL_VALUE)) {
        uintptr_t obj = rel_obj();
        float old_hi = 100.f, old_lo = 0.f;
        int widened = 0;
        if (obj) {
            mem_read(obj + 0x188, &old_hi, 4);
            mem_read(obj + 0x18c, &old_lo, 4);
            float f0 = 0.f, f100 = 100.f;
            uint8_t z = 0;
            widened = rel_write_mem(obj + 0x18c, &f0, 4) && rel_write_mem(obj + 0x188, &f100, 4);
            rel_write_mem(obj + 0x191, &z, 1);
        }
        uint64_t a[2] = {0, 0};
        float fp = (float)pts;
        memcpy(&a[0], &fp, 4);
        nat_call(N_VI_SET_REL_VALUE, a, 2, NULL);
        if (widened) {
            rel_write_mem(obj + 0x18c, &old_lo, 4);
            rel_write_mem(obj + 0x188, &old_hi, 4);
        }
        rel_st.grade = pts < 21 ? 0 : pts < 61 ? 1 : pts < 86 ? 2 : 3;
        rel_st.at = GetTickCount64() + 250;
        rel_st.pending = 1;
        return;
    }
    uint64_t cap[1] = {100}, low[1] = {0};
    nat_call(N_VI_SET_REL_CAP, cap, 1, NULL);
    nat_call(N_VI_SET_REL_LOW, low, 1, NULL);
    uint64_t v[1] = {(uint64_t)(uint32_t)pts};
    nat_call(N_VI_SET_REL_LOW, v, 1, NULL);
    nat_call(N_VI_SET_REL_CAP, v, 1, NULL);
}

static void rel_grade_tick(void) {
    if (!rel_st.pending || GetTickCount64() < rel_st.at) return;
    rel_st.pending = 0;
    uintptr_t obj = rel_obj();
    if (obj) {
        uint8_t z = 0;
        rel_write_mem(obj + 0x191, &z, 1);
    }
    if (nat_ok(N_VI_SET_REL_GRADE))
        nat_call(N_VI_SET_REL_GRADE, (uint64_t[1]){(uint64_t)(uint32_t)rel_st.grade}, 1, NULL);
}

/* ---- Focus helpers (slot 0; charge is capped per call, so Refill loops until full) ---- */
static int focus_is_enabled(nat_ref ped) {
    if (!nat_ok(N_IS_SPECIAL_ABILITY_ENABLED) || !nat_ok(N_VI_CHARGE_SPECIAL_ABILITY)) return 0;
    return (int)(nat_call(N_IS_SPECIAL_ABILITY_ENABLED, (uint64_t[3]){ped.a, ped.b, FOCUS_TYPE}, 3, NULL) & 1);
}

static float focus_amount(nat_ref ped) {
    uint64_t raw = nat_call(N_VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT, (uint64_t[3]){ped.a, ped.b, FOCUS_TYPE}, 3, NULL);
    float f = 0.f;
    memcpy(&f, &raw, 4);
    return f;
}

static void focus_charge_once(nat_ref ped) {
    uint64_t a[6] = {ped.a, ped.b, FOCUS_TYPE, 0, 1, 0};
    float amt = 100.0f;
    memcpy(&a[3], &amt, 4);
    nat_call(N_VI_CHARGE_SPECIAL_ABILITY, a, 6, NULL);
}

static int refill_focus_ped(nat_ref ped) {
    if (!focus_is_enabled(ped)) return 0;
    float was = focus_amount(ped);
    for (int i = 0; i < 12; i++) {
        focus_charge_once(ped);
        float now = focus_amount(ped);
        if (now <= was + 0.01f) break;
        was = now;
    }
    return 1;
}

/* ---- No Ragdoll (all blocking flags every frame + high-fall stuck recovery) ---- */
#define RAGDOLL_BLOCK_FLAGS (0x3ffff & ~(1 << 12))
static struct {
    nat_ref held;
    ULONGLONG high_land_at, air_stuck_since, fall_clear_until;
    float air_peak_z, air_anchor_z, prev_air_z, last_z;
    int was_in_air, have_last_z;
} nr_st;

static void nr_reset_fall(void) {
    nr_st.high_land_at = 0;
    nr_st.air_stuck_since = 0;
    nr_st.was_in_air = 0;
    nr_st.have_last_z = 0;
}

static void hold_up_ragdoll(nat_ref ped) {
    ped_bool(N_SET_PED_CAN_RAGDOLL, ped, 0);
    if (nat_ok(N_SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT))
        ped_bool(N_SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT, ped, 0);
    if (nat_ok(N_SET_RAGDOLL_BLOCKING_FLAGS))
        nat_call(N_SET_RAGDOLL_BLOCKING_FLAGS, (uint64_t[3]){ped.a, ped.b, (uint64_t)RAGDOLL_BLOCK_FLAGS}, 3, NULL);
}

static void let_go_ragdoll(nat_ref ped) {
    ped_bool(N_SET_PED_CAN_RAGDOLL, ped, 1);
    if (nat_ok(N_SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT))
        ped_bool(N_SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT, ped, 1);
    if (nat_ok(N_CLEAR_RAGDOLL_BLOCKING_FLAGS))
        nat_call(N_CLEAR_RAGDOLL_BLOCKING_FLAGS, (uint64_t[3]){ped.a, ped.b, (uint64_t)RAGDOLL_BLOCK_FLAGS}, 3, NULL);
}

static int ped_flag(enum nat_id id, nat_ref p) {
    return nat_ok(id) && (nat_call(id, (uint64_t[2]){p.a, p.b}, 2, NULL) & 1);
}

static void no_ragdoll_tick(nat_ref ped) {
    if (!menu_get(PG_HEALTH, r.no_ragdoll)) {
        if (nr_st.held.a) {
            if (exists(nr_st.held)) let_go_ragdoll(nr_st.held);
            nr_st.held = (nat_ref){0, 0};
            nr_reset_fall();
        }
        return;
    }
    if (!same(nr_st.held, ped)) {
        if (nr_st.held.a && exists(nr_st.held)) let_go_ragdoll(nr_st.held);
        nr_st.held = ped;
        nr_reset_fall();
    }
    hold_up_ragdoll(ped);
    if (flying || !ped_flag(N_IS_PED_ON_FOOT, ped) || ped_flag(N_IS_ENTITY_DEAD, ped) ||
        ped_flag(N_IS_ENTITY_IN_WATER, ped) || ped_flag(N_IS_PED_SWIMMING, ped) || ped_flag(N_IS_PED_DIVING, ped) ||
        ped_flag(N_IS_PED_CLIMBING, ped) || ped_flag(N_IS_PED_VAULTING, ped) ||
        ped_flag(N_IS_PED_IN_PARACHUTE_FREE_FALL, ped)) {
        nr_reset_fall();
        return;
    }
    ULONGLONG now = GetTickCount64();
    int in_air = ped_flag(N_IS_ENTITY_IN_AIR, ped);
    float z = coords_of(ped).z;
    if (nr_st.have_last_z && fabsf(z - nr_st.last_z) > 15.0f) nr_reset_fall();
    nr_st.last_z = z;
    nr_st.have_last_z = 1;
    int recover = 0;
    if (in_air) {
        if (!nr_st.was_in_air) {
            if (!nr_st.high_land_at || z > nr_st.air_peak_z) nr_st.air_peak_z = z;
            nr_st.was_in_air = 1;
            nr_st.high_land_at = 0;
            nr_st.air_stuck_since = 0;
            nr_st.prev_air_z = z;
            nr_st.air_anchor_z = z;
        } else {
            if (z > nr_st.air_peak_z) nr_st.air_peak_z = z;
            float step_dz = fabsf(z - nr_st.prev_air_z);
            nr_st.prev_air_z = z;
            if (nr_st.air_peak_z - z >= 3.5f) {
                if (!nr_st.air_stuck_since) {
                    if (step_dz < 0.03f) {
                        nr_st.air_stuck_since = now;
                        nr_st.air_anchor_z = z;
                    }
                } else if (fabsf(z - nr_st.air_anchor_z) > 0.25f) {
                    nr_st.air_stuck_since = 0;
                } else if (now >= nr_st.fall_clear_until && now - nr_st.air_stuck_since >= 250) {
                    recover = 1;
                }
            }
        }
    } else if (nr_st.was_in_air) {
        nr_st.was_in_air = 0;
        nr_st.air_stuck_since = 0;
        if (nr_st.air_peak_z - z >= 3.5f) nr_st.high_land_at = now;
    }
    if (!recover && nr_st.high_land_at && !in_air && now >= nr_st.fall_clear_until && now - nr_st.high_land_at >= 100)
        recover = 1;
    if (recover) {
        nat_call(N_CLEAR_PED_TASKS_IMMEDIATELY, (uint64_t[4]){ped.a, ped.b, 0, 0}, 4, NULL);
        set_velocity(ped, (vec3){0.f, 0.f, 0.f});
        nr_reset_fall();
        nr_st.fall_clear_until = now + 350;
    }
}

/* ---- Super Run (ground-only relative force controller; SET_PED_MOVE_RATE_OVERRIDE caps at 1.15) ---- */
static struct {
    nat_ref ped;
    ULONGLONG last_ms;
    float integ, ramp, ground_spd, since_push;
} sr_st;

static void super_run_tick(nat_ref ped, float mult) {
    ULONGLONG now = GetTickCount64();
    float dt = sr_st.last_ms ? (float)(now - sr_st.last_ms) / 1000.0f : 0.016f;
    sr_st.last_ms = now;
    if (dt < 0.f) dt = 0.f;
    if (dt > 0.1f) dt = 0.1f;
    if (!same(sr_st.ped, ped)) {
        memset(&sr_st, 0, sizeof sr_st);
        sr_st.ped = ped;
        sr_st.last_ms = now;
        sr_st.since_push = 99.f;
    }
    sr_st.since_push += dt;
    ped_float(N_SET_PED_MOVE_RATE_OVERRIDE, ped, mult > 1.15f ? 1.15f : mult);
    if (!nat_ok(N_GET_ENTITY_SPEED_VECTOR) || !nat_ok(N_GET_ENTITY_FORWARD_VECTOR)) return;
    uint64_t r2[4] = {0};
    nat_call(N_GET_ENTITY_SPEED_VECTOR, (uint64_t[3]){ped.a, ped.b, 0}, 3, r2);
    vec3 v;
    memcpy(&v, r2, 12);
    float hs = sqrtf(v.x * v.x + v.y * v.y);
    int air = ped_flag(N_IS_ENTITY_IN_AIR, ped) || ped_flag(N_IS_PED_FALLING, ped) || ped_flag(N_IS_PED_JUMPING, ped);
    if (air || flying || !ped_flag(N_IS_PED_ON_FOOT, ped) || ped_flag(N_IS_PED_RAGDOLL, ped) ||
        ped_flag(N_IS_PED_SWIMMING, ped) || ped_flag(N_IS_PED_CLIMBING, ped) || ped_flag(N_IS_PED_VAULTING, ped) ||
        ped_flag(N_IS_PED_DIVING, ped) || ped_flag(N_IS_PED_GETTING_UP, ped)) {
        sr_st.integ = 0.f;
        sr_st.ramp = 0.f;
        if (air && sr_st.since_push < 0.6f && hs > sr_st.ground_spd + 0.5f && hs > 0.1f) {
            float k = sr_st.ground_spd / hs;
            set_velocity(ped, (vec3){v.x * k, v.y * k, v.z});
        }
        return;
    }
    sr_st.ground_spd = hs;
    float base = ped_flag(N_IS_PED_SPRINTING, ped) ? 7.0f
                 : ped_flag(N_IS_PED_RUNNING, ped) ? 4.5f
                 : ped_flag(N_IS_PED_WALKING, ped) ? 1.6f
                                                   : 0.f;
    if (mult <= 1.001f || base <= 0.f || hs < 0.5f * base) {
        sr_st.integ = 0.f;
        sr_st.ramp = 0.f;
        return;
    }
    float target = base * mult;
    sr_st.ground_spd = hs < target ? hs : target;
    float ff = (target - base) / 0.8f;
    sr_st.integ += 2.5f * (target - hs) * dt / 0.8f;
    if (sr_st.integ < -ff) sr_st.integ = -ff;
    if (sr_st.integ > 70.f) sr_st.integ = 70.f;
    sr_st.ramp += dt / 0.3f;
    if (sr_st.ramp > 1.f) sr_st.ramp = 1.f;
    float force = (ff + sr_st.integ) * sr_st.ramp;
    if (force <= 0.f) return;
    if (force > 70.f) force = 70.f;
    uint64_t rf[4] = {0};
    nat_call(N_GET_ENTITY_FORWARD_VECTOR, (uint64_t[2]){ped.a, ped.b}, 2, rf);
    vec3 fw;
    memcpy(&fw, rf, 12);
    float lx = (v.x * fw.y - v.y * fw.x) / hs;
    float ly = (v.x * fw.x + v.y * fw.y) / hs;
    float fv[4] = {lx * force, ly * force, 0.f, 0.f}, off[4] = {0.f, 0.f, 0.f, 0.f};
    uint64_t a[13] = {ped.a, ped.b, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1};
    memcpy(&a[3], fv, 16);
    memcpy(&a[5], off, 16);
    nat_call(N_APPLY_FORCE_TO_ENTITY, a, 13, NULL);
    sr_st.since_push = 0.f;
}

static nat_ref orig_ped;
static ULONGLONG hold_x_since;
static int hold_x_fired;

static int change_player_ped(nat_ref target) {
    uint64_t a[6] = {0, target.a, target.b, 0, 0, 0};
    return (int)(nat_call(N_VI_CHANGE_PLAYER_PED, a, 6, NULL) & 1);
}

static int possess_nearest(nat_ref ped, float radius) {
    nat_ref list[64];
    int n = nearby(ped, 0, list, 64);
    vec3 me = coords_of(ped);
    uint64_t sec_ret[4] = {0};
    nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, sec_ret);
    nat_ref sec = {sec_ret[0], sec_ret[1]};
    nat_ref best = {0, 0};
    float best_d2 = radius * radius;
    for (int i = 0; i < n; i++) {
        nat_ref e = list[i];
        if ((e.a == ped.a && e.b == ped.b) || (e.a == sec.a && e.b == sec.b)) continue;
        uint64_t qa[2] = {e.a, e.b};
        if (nat_call(N_IS_ENTITY_DEAD, qa, 2, NULL) & 0xff) continue;
        if (nat_call(N_IS_PED_A_PLAYER, qa, 2, NULL) & 0xff) continue;
        vec3 p = coords_of(e);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = e;
        }
    }
    if (!best.a) return 0;
    if (!orig_ped.a) orig_ped = ped;
    return change_player_ped(best);
}

static int possess_return(nat_ref ped) {
    if (!orig_ped.a || (orig_ped.a == ped.a && orig_ped.b == ped.b)) return 0;
    uint64_t qa[2] = {orig_ped.a, orig_ped.b};
    if (!(nat_call(N_DOES_ENTITY_EXIST, qa, 2, NULL) & 0xff)) {
        orig_ped.a = orig_ped.b = 0;
        return 0;
    }
    int ok = change_player_ped(orig_ped);
    if (ok) orig_ped.a = orig_ped.b = 0;
    return ok;
}

#define CS_TAG_RVA 0x24b7330u
#define CS_LOOKUP_RVA 0xb1ed80u
#define CS_REG_RVA 0x9df78e0u
static int cs_code_ok(void) {
    static int ok = -1;
    static const uint8_t tag[0x51] = {
        0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x05, 0xa4, 0x05, 0x94, 0x07, 0x48, 0x89, 0xce, 0x48, 0x8b,
        0x88, 0x80, 0x0c, 0x00, 0x00, 0xe8, 0x35, 0x7a, 0x66, 0xfe, 0x31, 0xc9, 0x48, 0x85, 0xc0, 0x74, 0x27,
        0x0f, 0xb7, 0x50, 0x38, 0x48, 0x85, 0xd2, 0x74, 0x1e, 0x48, 0x8b, 0x40, 0x30, 0xc1, 0xe2, 0x03, 0x81,
        0x78, 0x04, 0x7d, 0xc0, 0x6b, 0xc7, 0x74, 0x0c, 0x48, 0x83, 0xc0, 0x08, 0x48, 0x83, 0xc2, 0xf8, 0x75,
        0xed, 0xeb, 0x02, 0x8b, 0x08, 0x89, 0x0e, 0x48, 0x83, 0xc4, 0x20, 0x5e, 0xc3};
    static const uint8_t look[0x2c] = {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x89, 0xd6, 0x48, 0x89, 0xcf,
                                        0xe8, 0x80, 0xfb, 0xe1, 0xff, 0x84, 0xc0, 0x74, 0x13, 0x89, 0xf1,
                                        0xe8, 0x35, 0xaa, 0x81, 0x02, 0x48, 0x85, 0xff, 0x0f, 0x94, 0xc1,
                                        0x08, 0xc1, 0x74, 0x07, 0xeb, 0x51, 0x48, 0x85, 0xff, 0x74, 0x4c};
    if (ok < 0) {
        uint8_t c[0x51];
        ok = g_image_base && mem_read(g_image_base + CS_TAG_RVA, c, sizeof tag) && !memcmp(c, tag, sizeof tag) &&
             mem_read(g_image_base + CS_LOOKUP_RVA, c, sizeof look) && !memcmp(c, look, sizeof look);
        log_printf("features: consumables: item registry code %s", ok ? "as expected" : "differs, Spawn to / Hand off");
    }
    return ok;
}

static const uint8_t *cs_item_def(uint32_t item) {
    uintptr_t reg = 0, db = 0;
    if (!cs_code_ok() || !mem_read(g_image_base + CS_REG_RVA, &reg, 8) || !reg || !mem_read(reg + 0xc80, &db, 8) || !db)
        return NULL;
    const uint8_t *def = ((const uint8_t *(*)(void *, uint32_t))(g_image_base + CS_LOOKUP_RVA))((void *)db, item);
    return def && ptr_ok(def + 0x40) ? def : NULL;
}

static uint64_t cs_prop_model(uint32_t item) {
    const uint8_t *d = cs_item_def(item);
    uint64_t m = 0;
    if (d) mem_read((uintptr_t)d + 0x20, &m, 8);
    return m;
}

static uint32_t cs_tree(uint32_t item) {
    if (item == 0xeb2f2d22u) return 0xee7a5967u;
    if (item == 0x9323dac4u) return 0x208050a0u;
    uint32_t t = 0;
    if (cs_code_ok()) ((void (*)(uint32_t *, uint32_t))(g_image_base + CS_TAG_RVA))(&t, item);
    return t;
}

static int cs_hand(void) { return r.cons_hand >= 0 ? menu_get(PG_CONS, r.cons_hand) : 0; }

static struct {
    uint32_t item;
    int tries;
    ULONGLONG at;
    __declspec(align(16)) uint8_t info[0x60];
    int last_start; /* -1 untried, 0/1 result */
    int carry;      /* 1 waiting for prop, 2 config requested */
    uint32_t citem;
    uint64_t cmodel;
    int cspawned;
    nat_ref prop;
    uint32_t config;
    ULONGLONG cat;
    int last_task;
} cs = {.last_start = -1};

static int cs_is_spawned(nat_ref e) {
    for (int i = 0; i < n_spawned; i++)
        if (same(spawned[i].ent, e)) return 1;
    return 0;
}

/* Override object_spawn's default 3m distance. */
static int cs_spawn(nat_ref ped, uint64_t model, const char *name, float dist, char *note, size_t n) {
    object_spawn(ped, model, name, note, n);
    if (os.stage != 1 || os.model != model) return 0;
    os.at = in_front(ped, dist);
    os.pre = closest_object(os.at, 5.0f, model);
    return 1;
}

static void cs_use(nat_ref ped) {
    uint32_t item = cs.item;
    int busy = (int)(nat_call(N_IS_PED_RUNNING_TASK_ITEM_INTERACTION, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL) & 1);
    if (busy) {
        if (cs.tries < 3) {
            nat_call(N_VI_CLEAR_TASKS_REVIVE, (uint64_t[7]){ped.a, ped.b, 0, 0, 1, 1, 0}, 7, NULL);
            log_printf("features: cons use %x: busy, cleared (%d)", item, cs.tries);
            cs.tries++;
            cs.at = GetTickCount64() + 600;
            return;
        }
        log_printf("features: cons use %x: busy, cleared (%d)", item, cs.tries);
        cs.item = 0;
        return;
    }
    cs.item = 0;
    uint8_t *f = cs.info;
    memset(f, 0, sizeof cs.info);
    float m1 = -1.0f;
    *(uint32_t *)f = item;
    *(uint32_t *)(f + 8) = 0xffffffffu;
    memcpy(f + 0x28, &m1, 4);
    memcpy(f + 0x2c, &m1, 4);
    *(uint32_t *)(f + 0x34) = (uint32_t)cs_hand();
    uint64_t a[3] = {ped.a, ped.b, (uint64_t)(uintptr_t)f};
    /* Query with +0xc=0 first so CAN_START fills +4; setting tree (+0xc) upfront skips that lookup. */
    int can = (int)(nat_call(N_CAN_START_ITEM_INTERACTION, a, 3, NULL) & 1);
    if (!*(uint32_t *)(f + 4)) {
        *(uint32_t *)(f + 0xc) = cs_tree(item);
        if (*(uint32_t *)(f + 0xc)) can = (int)(nat_call(N_CAN_START_ITEM_INTERACTION, a, 3, NULL) & 1);
    }
    uint32_t info = *(uint32_t *)(f + 4), tree = *(uint32_t *)(f + 0xc);
    int start = 0;
    if (can && (info || tree)) start = (int)(nat_call(N_ITEM_INTERACTION_START, a, 3, NULL) & 1);
    uintptr_t own = 0, inv = inv_of(ped, &own);
    int have = inv ? inv_have(inv, item) : -1;
    log_printf("features: cons use %x: have %d can %d info %x tree %x hand %d start %d", item, have, can, info, tree,
               *(int32_t *)(f + 0x34), start);
    cs.last_start = start;
    if (!start)
        menu_note(have > 0 ? "The game has no hand animation for this one: it is in your inventory"
                           : "The game has no hand animation for this one");
}

static void cs_carry_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    if (cs.carry == 1) {
        for (int i = cs.cspawned < n_spawned ? cs.cspawned : 0; i < n_spawned; i++) {
            if (spawned[i].model != cs.cmodel || !exists(spawned[i].ent)) continue;
            cs.prop = spawned[i].ent;
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){cs.prop.a, cs.prop.b, 0}, 3, NULL);
            cs.config = (uint32_t)nat_call(N_GET_OPTIMAL_CARRY_CONFIG, (uint64_t[3]){cs.prop.a, cs.prop.b, 0}, 3, NULL);
            log_printf("features: cons carry %x: prop %llx config %x", cs.citem, (unsigned long long)cs.prop.a, cs.config);
            if (!cs.config) {
                menu_note("The game has no carry for this prop: it is in front of you");
                cs.carry = 0;
            } else {
                nat_call(N_REQUEST_CARRIABLE_CONFIG, (uint64_t[3]){cs.config, cs.prop.a, cs.prop.b}, 3, NULL);
                cs.cat = now;
                cs.carry = 2;
            }
            return;
        }
        if (now - cs.cat > 23000) {
            log_printf("features: cons carry %x: the prop never appeared", cs.citem);
            cs.carry = 0;
        }
        return;
    }
    if (!exists(cs.prop) || !ped.a) {
        log_printf("features: cons carry %x: prop or player gone", cs.citem);
        cs.carry = 0;
        return;
    }
    int loaded = (int)(nat_call(N_HAS_REQUESTED_CARRIABLE_CONFIG_LOADED, (uint64_t[3]){cs.config, cs.prop.a, cs.prop.b},
                                3, NULL) & 1);
    if (!loaded && now - cs.cat < 2000) return;
    int h = cs_hand();
    uint32_t slot = h == 2 ? 0xc9843c43u : h == 1 ? 0xe4b1cf68u : 0;
    nat_call(N_TASK_CARRIABLE, (uint64_t[7]){cs.prop.a, cs.prop.b, cs.config, ped.a, ped.b, slot, 8}, 7, NULL);
    log_printf("features: cons carry %x: task config %x loaded %d slot %x flags %x", cs.citem, cs.config, loaded, slot, 8);
    cs.last_task = 1;
    cs.carry = 0;
}

static void cs_tick(nat_ref ped) {
    if (cs.carry) cs_carry_tick(ped);
    if (cs.item && GetTickCount64() >= cs.at) {
        if (!ped.a) cs.item = 0;
        else cs_use(ped);
    }
}

static void cs_give(nat_ref ped, int idx, int amt, char *note, size_t n) {
    uint32_t h = cons_hashes[idx];
    if (r.cons_spawn >= 0 && menu_get(PG_CONS, r.cons_spawn)) { /* Ground */
        static const uint8_t no_prop[6] = {50, 64, 65, 67, 68, 75};
        uint64_t m = cs_prop_model(h);
        for (int i = 0; i < 6; i++)
            if (idx == no_prop[i]) m = 0;
        int q = 0;
        if (m && (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){m}, 1, NULL) & 1)) q = cs_spawn(ped, m, "Consumable", 1.2f, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "The game has no prop to pick up for this one");
        log_printf("features: cons drop %x: model %016llx queued %d", h, (unsigned long long)m, q);
        return;
    }
    int ok = give_inventory_item(ped, h, amt);
    if (h == 0xa4d3299cu) refill_armour(ped);
    _snprintf_s(note, n, _TRUNCATE, ok ? "Added x%d to inventory" : "Refused by game", amt);
    if (!cs_code_ok() || h == 0xa4d3299cu || h == 0xbfd0c5c4u || h == 0x083e46a4u) return;
    if (h == 0x98c9086du || h == 0xa73aaf14u) {
        _snprintf_s(note, n, _TRUNCATE, !ok ? "The game refused it"
                                       : idx == 0x4a ? "In your inventory: fed to your pet from its own prompt"
                                                     : "In your inventory: the game never holds this one");
        return;
    }
    if (h == 0xa97b9828u || h == 0xaef4a2d2u || h == 0xe7db948fu || h == 0x5377ebc6u || h == 0x0c6e5db4u ||
        h == 0x1b91fbfbu) {
        if (cs.carry) return;
        if (exists(cs.prop) && cs_is_spawned(cs.prop)) {
            for (int i = 0; i < n_spawned; i++)
                if (same(spawned[i].ent, cs.prop)) spawned_remove(i);
        }
        uint64_t m = cs_prop_model(h);
        int known = m && (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){m}, 1, NULL) & 1);
        int cnt = n_spawned;
        int q = known && cs_spawn(ped, m, "Six-pack", 0.6f, note, n);
        log_printf("features: cons carry %x: model %016llx known %d queued %d", h, (unsigned long long)m, known, q);
        if (!q) {
            _snprintf_s(note, n, _TRUNCATE, "The six-pack prop is not available here");
            return;
        }
        cs.carry = 1;
        cs.citem = h;
        cs.cmodel = m;
        cs.cspawned = cnt;
        cs.cat = GetTickCount64();
        cs.prop = (nat_ref){0, 0};
        return;
    }
    cs.item = h; /* defer hand interaction ~10 frames after giving */
    cs.tries = 0;
    cs.at = GetTickCount64() + 330;
}

/* SET_ENTITY_VISIBLE queues an async hide request; re-assert visibility for 3s after disabling Invisible if it sticks. */
static ULONGLONG vis_fix_until;
static void visible_fix_tick(nat_ref ped, unsigned tick_n) {
    if (!vis_fix_until) return;
    if (GetTickCount64() > vis_fix_until) {
        vis_fix_until = 0;
        return;
    }
    if (menu_get(PG_STEALTH, r.invisible) && menu_get(PG_STEALTH, r.alpha) <= 0) {
        vis_fix_until = 0;
        return;
    }
    if (tick_n % 5 || is_visible(ped)) return;
    log_printf("features: invisible off but the player reads hidden: visible asked again");
    ped_bool(N_SET_ENTITY_VISIBLE, ped, 1);
}
