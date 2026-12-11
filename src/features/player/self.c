/* Part of features.c, compiled only through it: No clip, Freecam, Super jump, Forcefield, armour, Stats, Possess, Consumables. */
static const float noclip_speeds[5] = {2.0f, 8.0f, 25.0f, 60.0f, 150.0f}; /* Slow .. Max (m/s, PS5 0x18b360) */
static int flying;                                                  /* No clip or Walk through walls is moving us */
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

/* Moves the player by the stick, camera-relative. `ground`: keep to the ground (Walk through walls). */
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
    /* forward is (-sin yaw, cos yaw) */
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

/* Freecam (R3 + Left): a script camera that starts where the gameplay camera
 * is and flies on its own while the player stays frozen. The PS5 menu has
 * its loader patch the game's own debug camera on (_g_ebc7e00); on Xbox it's
 * a scripted camera instead. Its rotation follows the gameplay camera, so
 * mouse and right stick look around as usual; the left stick / WASD fly it
 * along the view, LB / RB (Q / E) go down / up, L3 (Shift) is 4x faster.
 * The streaming focus follows it, so the world loads around it. */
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

/* The gameplay camera's rotation as the game gives it: radians (a level
 * camera reads pitch -0.0873, 5 degrees; the old degrees guess turned small
 * angles into big ones). Script cameras take the same units back: freecam
 * passing degrees spun the view ~57x faster than the mouse and away from the
 * direction it moved in. */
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
        /* units check: raw GET_GAMEPLAY_CAM_ROT vs the player's heading (degrees) */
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
    /* DESTROY_CAM(cam, 0) only asks the script handler running right now to
     * release it (handler vtable +0xa8, resource type 0x12): late in a run
     * that's not the handler that made it and the camera stayed. With 1
     * (handler 0x3cd00e0 -> 0xbd3130) every script handler is asked. */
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
        /* the game dropped it (cutscene, death): turn the row off */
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

/* Super jump: setting a ped's velocity does nothing on foot (animation
 * drives it), so for the first 0.3 s of each jump the player is lifted
 * directly, then falls back on the game's gravity. */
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

/* "Push" shoves peds and vehicles within 10 m away; "Destroy" kills peds and blows up vehicles. Returns how many it hit. */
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

/* Focus is one of the player's special abilities; FOCUS_TYPE picks which (see the vprobe/abilities test). */
#define FOCUS_TYPE 0

static const float run_rates[4] = {2.0f, 3.0f, 4.0f, 5.0f}; /* "x2" .. "x5" */
static const float slowmo_scales[4] = {1.0f, 0.75f, 0.5f, 0.25f}; /* "Off" .. "25%" (PS5 0x18aed0) */
static const float police_diffs[6] = {0.0f, 0.01f, 0.25f, 0.5f, 0.75f, 1.0f}; /* "Game", "Very easy" .. "Very hard" (PS5 0x18b0d0) */

/* PS5 (menu_main.c ~5151, state 5): armour is "refill only", every vital
 * slot 0..5 that has a max is set to it; no item is given. */
static int armour_refill_left; /* ticks left to retry the top-up */

/* The row: give one Body Armor (0xa4d3299c, like the PS5 consumable path),
 * then top up from the next tick on; vital slots read -1 (none) until the
 * armour is worn, so retry for up to 2 s. */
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

/* --- Stats Menu helpers (Lucia = 0, Jason = 1; stat 0..3) ----------------- */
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
    uint64_t a[2] = {st_char_hash[ch], (uint64_t)(uint32_t)level};
    nat_call(N_VI_SET_PROFILE_LEVEL, a, 2, NULL);
}

static void reset_char_profile(int ch) {
    if (ch < 0 || ch > 1) return;
    uint64_t a[2] = {st_char_hash[ch], 0};
    nat_call(N_VI_SET_PROFILE_LEVEL, a, 2, NULL);
    float f = -25.0f;
    memcpy(&a[1], &f, 4);
    nat_call(N_VI_SET_PROFILE_DELTA, a, 2, NULL);
}

static void set_relationship(int pts) {
    uint64_t cap[1] = {100}, low[1] = {0};
    nat_call(N_VI_SET_REL_CAP, cap, 1, NULL);
    nat_call(N_VI_SET_REL_LOW, low, 1, NULL);
    uint64_t v[1] = {(uint64_t)(uint32_t)pts};
    nat_call(N_VI_SET_REL_LOW, v, 1, NULL);
    nat_call(N_VI_SET_REL_CAP, v, 1, NULL);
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

/* ---- Consumables 0x63 "Spawn to" / "Hand" (cs_*; compile-checked only, untested in game) ----
 * PS5 menu_main.c ~5580-6010 (give path ~5850): after the give, by item:
 * - Spawn to = Ground (DAT_001c87b0): no give; the item's prop (registry
 *   entry +0x28, FUN_00142c6d) is spawned 1.2 m in front (0x16fc0c) into the
 *   spawn list, except menu items 50, 64, 65, 67, 68, 75 (bytes 0x18b0c0):
 *   "cons drop %x: model %x queued %d".
 * - kind 0 (most items): 10 frames later the use step. Not if the player
 *   already runs an item interaction (IS_PED_RUNNING_TASK_ITEM_INTERACTION
 *   (ped, 1)): then cleared (0x73B08EDD443F0130 (ped, 0, 0, 1, 1, 0)) and
 *   retried, 3 times. Else an info struct (DAT_001c87f0): +0 item, +4 info,
 *   +8 -1, +0xc tree, +0x28 / +0x2c -1.0f, +0x34 hand (the Hand row: 0 game
 *   picks, 1 right, 2 left), rest 0; info = game_619c9d0(cped, item), tree
 *   (when info is 0) = the item's tag 0xc76bc07d (registry entry +0x38 / u16
 *   count +0x40, 8-byte {value, key}), 0xee7a5967 for 0xeb2f2d22 and
 *   0x208050a0 for 0x9323dac4. CAN_START_ITEM_INTERACTION(ped, &info), then
 *   0xABA16E88DDC31078(ped, &info) if info or tree is set; "The game has no
 *   hand animation for this one" when it doesn't start.
 * - kind 1 (six-packs 0xa97b9828 0xaef4a2d2 0xe7db948f 0x5377ebc6 0x0c6e5db4
 *   0x1b91fbfb): the prop 0.6 m in front (0x16fbc4), unfrozen,
 *   _GET_OPTIMAL_CARRY_CONFIG, _REQUEST_CARRIABLE_CONFIG, then when loaded
 *   (or 60 frames) TASK_CARRIABLE(prop, config, ped, slot, 8), slot by Hand:
 *   right 0xe4b1cf68, left 0xc9843c43, else 0.
 * - kind 5 (0x98c9086d, 0xa73aaf14): only a note. Armour and the ammo
 *   boxes (kinds 2-4) stay as they were.
 * Xbox, read off code:
 * - Item registry: image+0x24b7330(u32 *out, item) is the tag lookup (= the
 *   PS5 menu's inline loop and the one in game_619c9d0): registry
 *   [[image+0x9df78e0]+0xc80], lookup image+0xb1ed80 (same 0x68-byte entries
 *   at +0x58, u16 count +0x60, key +0; returns entry + 8), tags at def +0x30
 *   / u16 count def +0x38 (= entry +0x38 / +0x40, as PS5), key 0xc76bc07d.
 *   The prop model: def +0x20 (= entry +0x28) is a model hash: image+0x4338722
 *   hands [def+0x20] to the model map lookup image+0xbf810.
 * - game_619c9d0 isn't called: both the PS5 (0x7134610 -> 0x619c8a0) and the
 *   Xbox CAN_START handler (0x44bcd60 -> 0x44f7e60 -> 0x24b7390 / 0x24b8940)
 *   work the info out themselves when +4 is 0 and +0xc is 0, and the Xbox one
 *   writes it back to +4 (0x44f7edc); the tree is passed as the PS5 does.
 * - The handlers read the struct at the same offsets on both: +0, +4, +0xc,
 *   +0x34, +0x3e..+0x42 (Xbox 0x44f7e91..0x44f7fff, PS5 0x71346b9..0x713482d).
 *   Cells: ped (2), struct pointer (CAN_START 0x44bcd60, start 0x44c40d0);
 *   IS_PED_RUNNING (0x44c08d0) ped, bool; TASK_CARRIABLE (0x44c45b0) prop
 *   (2), config, ped (2), slot, flags; GET_OPTIMAL (0x3c09480) prop (2), 0;
 *   REQUEST / HAS_LOADED (0x44c22e0 / 0x44bf900) config, prop (2). */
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

/* PS5 FUN_00142c6d + 8 (the Xbox lookup returns entry + 8). */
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
    uint32_t item; /* use step: item, 0 none */
    int tries;
    ULONGLONG at;
    __declspec(align(16)) uint8_t info[0x60];
    int last_start; /* self-test: -1 not tried, 0 / 1 */
    /* carry */
    int carry;      /* 1 waiting for the prop, 2 config requested */
    uint32_t citem;
    uint64_t cmodel;
    int cspawned;   /* n_spawned when queued */
    nat_ref prop;
    uint32_t config;
    ULONGLONG cat;
    int last_task; /* self-test */
} cs = {.last_start = -1};

static int cs_is_spawned(nat_ref e) {
    for (int i = 0; i < n_spawned; i++)
        if (same(spawned[i].ent, e)) return 1;
    return 0;
}

/* object_spawn at a distance in front (the PS5's 1.2 m / 0.6 m, not 3 m). */
static int cs_spawn(nat_ref ped, uint64_t model, const char *name, float dist, char *note, size_t n) {
    object_spawn(ped, model, name, note, n);
    if (os.stage != 1 || os.model != model) return 0;
    os.at = in_front(ped, dist);
    os.pre = closest_object(os.at, 5.0f, model);
    return 1;
}

/* The use step (PS5 ~5690). */
static void cs_use(nat_ref ped) {
    uint32_t item = cs.item;
    int busy = (int)(nat_call(N_IS_PED_RUNNING_TASK_ITEM_INTERACTION, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL) & 1);
    if (busy) {
        if (cs.tries < 3) {
            nat_call(N_VI_CLEAR_TASKS_REVIVE, (uint64_t[7]){ped.a, ped.b, 0, 0, 1, 1, 0}, 7, NULL);
            log_printf("features: cons use %x: busy, cleared (%d)", item, cs.tries);
            cs.tries++;
            cs.at = GetTickCount64() + 600; /* PS5: 20 frames */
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
    /* The PS5 sets the tree (+0xc) only when game_619c9d0 found no info
     * (menu_main.c ~5722-5760). The Xbox CAN_START handler works the info
     * out itself, but only with +0xc 0 (0x44f7e91: a tree set skips straight
     * to the tree path), so it is asked first with +4 and +0xc 0, and the
     * tree goes in only if no info came back. run11 set the tree at once:
     * "info 0 tree 208050a0 ... can 0" for 0x9323dac4. */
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

/* The carry (PS5 ~5585). */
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
        if (now - cs.cat > 23000) { /* PS5: 0x2bd frames */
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
    if (!loaded && now - cs.cat < 2000) return; /* PS5: 60 frames */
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

/* A row of Food / Drinks / Medical / Other: idx into cons_hashes (= the PS5
 * table 0x18af90). Gives (or drops) and queues the PS5's follow-up. */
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
    cs.item = h; /* kind 0: the use step in 10 frames */
    cs.tries = 0;
    cs.at = GetTickCount64() + 330;
}
/* ---- end of consumables Spawn to / Hand ---- */


/* SET_ENTITY_VISIBLE on a ped (handler 0x3c14f80 -> 0x3c259a0) doesn't set
 * a flag: it adds (false) or drops (true) a hide request (0x1171240 /
 * 0x1a33b30, key: script id + 0x48391b87, priority 3) that the game applies
 * later. Turning Invisible off right after on was seen to leave the player
 * hidden (still hidden 1.3 s later), and another SET_ENTITY_VISIBLE true
 * fixed it. So for 3 s after Invisible goes off, while the player should be
 * visible and reads hidden, visible is asked again (every 5th tick). */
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
