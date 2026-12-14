/* Kerosene-ported NPC Inspector, Bodyguard enhancements, Creator/Ghost Observer/Clean Recording,
 * and Visuals (Crosshair, Info Panel, Waypoint Marker, Game Minimap Blips). */

static struct {
    /* NPC Inspector (PG_NPC / PG_NPC_ACT / PG_NPC_TASK) */
    int npc_scan, npc_rad, npc_next, npc_prev, npc_aim, npc_marker, npc_info;
    int na_freeze, na_unfreeze, na_clone, na_del, na_bring, na_goto, na_playas, na_weap;
    int nt_lock, nt_flee, nt_atk_me, nt_atk_near, nt_hands, nt_cower, nt_jump, nt_wander, nt_stand, nt_clear;
    /* Bodyguards */
    int bg_recruit, bg_hold, bg_bring, bg_ride, bg_defend;
    /* Creator / Freecam / Clean Recording */
    int ghost_obs, move_to_cam, clean_rec;
    /* Visuals (PG_ESP) */
    int vis_crosshair, vis_infopanel, vis_wp_marker, vis_minimap;
} kr_d = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
          -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

/* ---- NPC Inspector state ---- */
static struct {
    nat_ref list[64];
    int nlist;
    nat_ref sel;
    nat_ref recent_aim;
    ULONGLONG recent_aim_at;
    ULONGLONG next_scan;
} knpc;

static int knpc_sel_idx(void) {
    for (int i = 0; i < knpc.nlist; i++)
        if (knpc.list[i].a == knpc.sel.a && knpc.list[i].b == knpc.sel.b) return i;
    return -1;
}

static void knpc_rescan(nat_ref ped) {
    float rad = kr_d.npc_rad >= 0 ? (float)menu_get(PG_NPC, kr_d.npc_rad) : 40.f;
    nat_ref raw[64];
    int cnt = nearby(ped, 0, raw, 64);
    vec3 me = coords_of(ped);
    knpc.nlist = 0;
    for (int i = 0; i < cnt && knpc.nlist < 64; i++) {
        if (!exists(raw[i]) || raw[i].a == ped.a) continue;
        if (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){raw[i].a, raw[i].b}, 2, NULL) & 1) continue;
        vec3 p = coords_of(raw[i]);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        if (dx * dx + dy * dy + dz * dz <= rad * rad) knpc.list[knpc.nlist++] = raw[i];
    }
    if (exists(knpc.sel) && knpc_sel_idx() < 0 && knpc.nlist < 64) {
        memmove(&knpc.list[1], &knpc.list[0], (size_t)knpc.nlist * sizeof knpc.list[0]);
        knpc.list[0] = knpc.sel;
        knpc.nlist++;
    }
}

static void knpc_update_info(void) {
    if (kr_d.npc_info < 0) return;
    if (!exists(knpc.sel)) {
        knpc.sel = (nat_ref){0, 0};
        menu_set_info(PG_NPC, kr_d.npc_info, "None");
        return;
    }
    char mbuf[40], out[48];
    const char *nm = ped_model_name(model_of(knpc.sel), mbuf, sizeof mbuf);
    int idx = knpc_sel_idx();
    if (idx >= 0) _snprintf_s(out, sizeof out, _TRUNCATE, "%s (%d/%d)", nm, idx + 1, knpc.nlist);
    else _snprintf_s(out, sizeof out, _TRUNCATE, "%s", nm);
    menu_set_info(PG_NPC, kr_d.npc_info, out);
}

static void knpc_hold_task(nat_ref p) {
    if (kr_d.nt_lock >= 0 && menu_get(PG_NPC_TASK, kr_d.nt_lock)) {
        nat_call(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, (uint64_t[3]){p.a, p.b, 1}, 3, NULL);
        if (nat_ok(N_SET_PED_KEEP_TASK)) nat_call(N_SET_PED_KEEP_TASK, (uint64_t[3]){p.a, p.b, 1}, 3, NULL);
    }
}

/* ---- Ghost Observer state ---- */
static struct {
    int on;
    int prev_invisible, prev_ignore, prev_police, prev_freecam, prev_freeze;
} kghost;

static void kghost_set(nat_ref ped, int on, char *note, size_t n) {
    if (on == kghost.on) return;
    kghost.on = on;
    if (on) {
        kghost.prev_invisible = r.invisible >= 0 ? menu_get(PG_STEALTH, r.invisible) : 0;
        kghost.prev_ignore = r.ignore_me >= 0 ? menu_get(PG_STEALTH, r.ignore_me) : 0;
        kghost.prev_police = r.police_ignore >= 0 ? menu_get(PG_WANTED, r.police_ignore) : 0;
        kghost.prev_freeze = kr_p.freeze_player >= 0 ? menu_get(PG_MOVE, kr_p.freeze_player) : 0;
        kghost.prev_freecam = r.vp_freecam >= 0 ? menu_get(PG_VIPATCH, r.vp_freecam) : 0;
        if (r.invisible >= 0) menu_set(PG_STEALTH, r.invisible, 1);
        if (r.ignore_me >= 0) menu_set(PG_STEALTH, r.ignore_me, 1);
        if (r.police_ignore >= 0) menu_set(PG_WANTED, r.police_ignore, 1);
        if (kr_p.freeze_player >= 0) menu_set(PG_MOVE, kr_p.freeze_player, 1);
        if (r.vp_freecam >= 0) menu_set(PG_VIPATCH, r.vp_freecam, 1);
        ped_bool(N_SET_ENTITY_VISIBLE, ped, 0);
        nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL);
        nat_call(N_SET_EVERYONE_IGNORE_PLAYER, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL);
        nat_call(N_SET_POLICE_IGNORE_PLAYER, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL);
        _snprintf_s(note, n, _TRUNCATE, "Ghost Observer on (frozen, invisible, ignored, freecam)");
    } else {
        if (r.invisible >= 0) menu_set(PG_STEALTH, r.invisible, kghost.prev_invisible);
        if (r.ignore_me >= 0) menu_set(PG_STEALTH, r.ignore_me, kghost.prev_ignore);
        if (r.police_ignore >= 0) menu_set(PG_WANTED, r.police_ignore, kghost.prev_police);
        if (kr_p.freeze_player >= 0) menu_set(PG_MOVE, kr_p.freeze_player, kghost.prev_freeze);
        if (r.vp_freecam >= 0) menu_set(PG_VIPATCH, r.vp_freecam, kghost.prev_freecam);
        if (!kghost.prev_invisible) ped_bool(N_SET_ENTITY_VISIBLE, ped, 1);
        if (!kghost.prev_freeze) nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){ped.a, ped.b, 0}, 3, NULL);
        if (!kghost.prev_ignore) nat_call(N_SET_EVERYONE_IGNORE_PLAYER, (uint64_t[3]){ped.a, ped.b, 0}, 3, NULL);
        if (!kghost.prev_police) nat_call(N_SET_POLICE_IGNORE_PLAYER, (uint64_t[3]){ped.a, ped.b, 0}, 3, NULL);
        _snprintf_s(note, n, _TRUNCATE, "Ghost Observer off");
    }
}

/* ---- Bodyguards: Hold Position, Ride With You, Defend You ---- */
static struct {
    ULONGLONG next_bg;
} kbg;

static void kbg_tick(nat_ref ped, ULONGLONG now) {
    if (bg.n <= 0 || now < kbg.next_bg) return;
    kbg.next_bg = now + 1000;

    int hold = kr_d.bg_hold >= 0 && menu_get(PG_BODYGUARD, kr_d.bg_hold);
    int ride = kr_d.bg_ride >= 0 && menu_get(PG_BODYGUARD, kr_d.bg_ride);
    int defend = kr_d.bg_defend >= 0 && menu_get(PG_BODYGUARD, kr_d.bg_defend);

    if (hold) {
        for (int i = 0; i < bg.n; i++)
            if (exists(bg.ped[i])) nat_call(N_TASK_STAND_STILL, (uint64_t[3]){bg.ped[i].a, bg.ped[i].b, 3000}, 3, NULL);
        return;
    }

    if (ride && nat_ok(N_TASK_ENTER_VEHICLE) && nat_ok(N_IS_VEHICLE_SEAT_FREE)) {
        nat_ref v = my_vehicle(ped);
        if (exists(v)) {
            int max_pass = nat_ok(N_GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS)
                               ? (int)nat_call(N_GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS, (uint64_t[2]){v.a, v.b}, 2, NULL)
                               : 3;
            int seat = 0;
            for (int i = 0; i < bg.n && seat < max_pass; i++) {
                if (!exists(bg.ped[i])) continue;
                if (nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[4]){bg.ped[i].a, bg.ped[i].b, 0, 0}, 4, NULL) & 1)
                    continue;
                while (seat < max_pass &&
                       !(nat_call(N_IS_VEHICLE_SEAT_FREE, (uint64_t[3]){v.a, v.b, (uint64_t)seat}, 3, NULL) & 1))
                    seat++;
                if (seat < max_pass) {
                    nat_call(N_TASK_ENTER_VEHICLE,
                             (uint64_t[8]){bg.ped[i].a, bg.ped[i].b, v.a, v.b, 10000, (uint64_t)seat, f2u(2.0f), 1}, 8,
                             NULL);
                    seat++;
                }
            }
        }
    }

    if (defend && nat_ok(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY) && nat_ok(N_TASK_COMBAT_PED)) {
        nat_ref list[32];
        int cnt = nearby(ped, 0, list, 32);
        nat_ref attacker = {0, 0};
        for (int i = 0; i < cnt; i++) {
            if (!exists(list[i]) || list[i].a == ped.a) continue;
            if (nat_call(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY,
                         (uint64_t[6]){ped.a, ped.b, list[i].a, list[i].b, 1, 0}, 6, NULL) &
                1) {
                attacker = list[i];
                break;
            }
        }
        if (attacker.a) {
            for (int i = 0; i < bg.n; i++) {
                if (exists(bg.ped[i]) && bg.ped[i].a != attacker.a &&
                    !(nat_call(N_IS_PED_IN_COMBAT, (uint64_t[4]){bg.ped[i].a, bg.ped[i].b, attacker.a, attacker.b}, 4,
                               NULL) &
                      1))
                    nat_call(N_TASK_COMBAT_PED,
                             (uint64_t[8]){bg.ped[i].a, bg.ped[i].b, attacker.a, attacker.b, 0, 16, 0, 0}, 8, NULL);
            }
            if (nat_ok(N_CLEAR_ENTITY_LAST_DAMAGE_ENTITY))
                nat_call(N_CLEAR_ENTITY_LAST_DAMAGE_ENTITY, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
        }
    }
}

/* ---- Game Minimap Blips ---- */
#define KD_MAX_BLIPS 32
static struct {
    int blips[KD_MAX_BLIPS];
    nat_ref ents[KD_MAX_BLIPS];
    int n;
    ULONGLONG next_refresh;
} kblips;

static void kblips_clear(void) {
    for (int i = 0; i < kblips.n; i++) {
        int b = kblips.blips[i];
        if (b && nat_ok(N_DOES_BLIP_EXIST) && (nat_call(N_DOES_BLIP_EXIST, (uint64_t[1]){(uint64_t)b}, 1, NULL) & 1))
            nat_call(N_REMOVE_BLIP, (uint64_t[1]){(uint64_t)(uintptr_t)&b}, 1, NULL);
    }
    kblips.n = 0;
}

static void kblips_tick(nat_ref ped, ULONGLONG now) {
    int on = kr_d.vis_minimap >= 0 && menu_get(PG_ESP, kr_d.vis_minimap);
    if (!on) {
        if (kblips.n > 0) kblips_clear();
        return;
    }
    if (now < kblips.next_refresh || !nat_ok(N_BLIP_ADD_FOR_ENTITY)) return;
    kblips.next_refresh = now + 1500;
    kblips_clear();
    nat_ref list[32];
    int cnt = nearby(ped, 0, list, 32);
    for (int i = 0; i < cnt && kblips.n < KD_MAX_BLIPS; i++) {
        if (!exists(list[i]) || list[i].a == ped.a) continue;
        if (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1) continue;
        int b = (int)nat_call(N_BLIP_ADD_FOR_ENTITY, (uint64_t[8]){0x815a8e18u, list[i].a, list[i].b, 0, 0, 0, 0, 0}, 8,
                              NULL);
        if (b) {
            kblips.blips[kblips.n] = b;
            kblips.ents[kblips.n] = list[i];
            kblips.n++;
        }
    }
}

/* ---- Visuals Overlay Extras (Crosshair, Info Panel, Waypoint Marker, NPC 3D Marker, Clean Recording) ---- */
static void kd_visuals_tick(nat_ref ped) {
    /* Clean Recording Mode hides all overlays while menu is closed. */
    if (kr_d.clean_rec >= 0 && menu_get(PG_MISC, kr_d.clean_rec) && !menu_is_open()) {
        if (esp.was_on) {
            ui_esp_set(NULL);
            esp.was_on = 0;
        }
        return;
    }
    int xhair = kr_d.vis_crosshair >= 0 && menu_get(PG_ESP, kr_d.vis_crosshair);
    int info = kr_d.vis_infopanel >= 0 && menu_get(PG_ESP, kr_d.vis_infopanel);
    int wp_m = kr_d.vis_wp_marker >= 0 && menu_get(PG_ESP, kr_d.vis_wp_marker);
    int npc_m = kr_d.npc_marker >= 0 && menu_get(PG_NPC, kr_d.npc_marker) && exists(knpc.sel);
    if (!xhair && !info && !wp_m && !npc_m) return;

    if (!esp.was_on) {
        esp_out.lines = esp_out.circles = esp_out.labels = 0;
        esp_out.thickness = 2.0f;
        esp.was_on = 1;
    }

    if (xhair) {
        float g = 0.004f, len = 0.011f, ar = 16.0f / 9.0f;
        esp_line(0.5f - (g + len) / ar, 0.5f, 0.5f - g / ar, 0.5f, 0xffffff);
        esp_line(0.5f + g / ar, 0.5f, 0.5f + (g + len) / ar, 0.5f, 0xffffff);
        esp_line(0.5f, 0.5f - g - len, 0.5f, 0.5f - g, 0xffffff);
        esp_line(0.5f, 0.5f + g, 0.5f, 0.5f + g + len, 0xffffff);
    }

    if (wp_m && (nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1)) {
        uint64_t r2[4] = {0};
        nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, r2);
        vec3 wp;
        memcpy(&wp, r2, 12);
        vec3 me = coords_of(ped);
        float dx = wp.x - me.x, dy = wp.y - me.y;
        float dist = sqrtf(dx * dx + dy * dy);
        wp.z = me.z + 2.0f;
        char buf[32];
        _snprintf_s(buf, sizeof buf, _TRUNCATE, "WP %.0fm", dist);
        esp_label(wp, buf);
    }

    if (npc_m) {
        vec3 hp = coords_of(knpc.sel);
        hp.z += 1.15f;
        float sx, sy;
        if (w2s(hp, &sx, &sy) && esp_out.circles < UI_ESP_CIRCLES) {
            esp_out.circle[esp_out.circles].x = sx;
            esp_out.circle[esp_out.circles].y = sy;
            esp_out.circle[esp_out.circles].r = 0.014f;
            esp_out.circle[esp_out.circles++].rgb = 0x20ffff;
            char buf[32];
            vec3 me = coords_of(ped);
            float dx = hp.x - me.x, dy = hp.y - me.y, dz = hp.z - me.z;
            _snprintf_s(buf, sizeof buf, _TRUNCATE, "[NPC] %.0fm", sqrtf(dx * dx + dy * dy + dz * dz));
            esp_label(hp, buf);
        }
    }

    if (info && esp_out.labels + 3 <= UI_ESP_LABELS) {
        vec3 me = coords_of(ped);
        float hd = entity_heading(ped);
        nat_ref ent = my_vehicle(ped);
        if (!exists(ent)) ent = ped;
        uint64_t r2[4] = {0};
        nat_call(N_GET_ENTITY_SPEED, (uint64_t[2]){ent.a, ent.b}, 2, r2);
        float kmh = u2f(r2[0]) * 3.6f;
        int hr = (int)nat_call(N_GET_CLOCK_HOURS, NULL, 0, NULL);
        int mn = (int)nat_call(N_GET_CLOCK_MINUTES, NULL, 0, NULL);
        int stars = (int)nat_call(N_GET_PLAYER_WANTED_LEVEL, (uint64_t[2]){ped.a, ped.b}, 2, NULL);

        esp_out.label[esp_out.labels].x = 0.015f;
        esp_out.label[esp_out.labels].y = 0.04f;
        _snprintf_s(esp_out.label[esp_out.labels++].text, 40, _TRUNCATE, "XYZ: %.0f, %.0f, %.0f (%.0f deg)", me.x, me.y,
                    me.z, hd);

        esp_out.label[esp_out.labels].x = 0.015f;
        esp_out.label[esp_out.labels].y = 0.065f;
        _snprintf_s(esp_out.label[esp_out.labels++].text, 40, _TRUNCATE, "SPD: %.0f km/h | %02d:%02d | %d*", kmh, hr,
                    mn, stars);
    }

    ui_esp_set(&esp_out);
}

/* ---- Init / Event / Tick ---- */
static void kd_init(void) {
    /* NPC Inspector main page */
    static const menu_rowdef npc_rows[] = {
        {"Scan nearby peds", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Scan radius (m)", ROW_SLIDER, 1, 0, NULL, 5, 150, 5, 40, 0},
        {"Next ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Previous ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Select aimed ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"3D selection marker", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1, 0},
        {"Selected", ROW_INFO, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Actions", ROW_SUB, 1, PG_NPC_ACT, NULL, 0, 0, 0, 0, 0},
        {"Tasks", ROW_SUB, 1, PG_NPC_TASK, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_NPC, "NPC Inspector", npc_rows, (int)(sizeof npc_rows / sizeof *npc_rows));
    kr_d.npc_scan = 0;
    kr_d.npc_rad = 1;
    kr_d.npc_next = 2;
    kr_d.npc_prev = 3;
    kr_d.npc_aim = 4;
    kr_d.npc_marker = 5;
    kr_d.npc_info = 6;
    menu_set(PG_NPC, kr_d.npc_marker, 1);
    menu_set_info(PG_NPC, kr_d.npc_info, "None");

    static const menu_rowdef na_rows[] = {
        {"Freeze", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Unfreeze", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Clone", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Delete", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Bring to me", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Go to ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Play as selected ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Give weapon", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_NPC_ACT, "NPC Actions", na_rows, (int)(sizeof na_rows / sizeof *na_rows));
    kr_d.na_freeze = 0;
    kr_d.na_unfreeze = 1;
    kr_d.na_clone = 2;
    kr_d.na_del = 3;
    kr_d.na_bring = 4;
    kr_d.na_goto = 5;
    kr_d.na_playas = 6;
    kr_d.na_weap = 7;

    static const menu_rowdef nt_rows[] = {
        {"Lock tasks", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1, 0},
        {"Flee from you", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Attack you", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Attack nearest ped", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Hands up", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Cower", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Jump", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Wander", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Stand still", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
        {"Clear tasks", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0},
    };
    menu_set_page_rows(PG_NPC_TASK, "NPC Tasks", nt_rows, (int)(sizeof nt_rows / sizeof *nt_rows));
    kr_d.nt_lock = 0;
    kr_d.nt_flee = 1;
    kr_d.nt_atk_me = 2;
    kr_d.nt_atk_near = 3;
    kr_d.nt_hands = 4;
    kr_d.nt_cower = 5;
    kr_d.nt_jump = 6;
    kr_d.nt_wander = 7;
    kr_d.nt_stand = 8;
    kr_d.nt_clear = 9;
    menu_set(PG_NPC_TASK, kr_d.nt_lock, 1);

    /* Bodyguard additions */
    kr_d.bg_recruit = row_live(PG_BODYGUARD, "Recruit aimed ped", nat_ok(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT));
    kr_d.bg_hold = row_live(PG_BODYGUARD, "Hold position", nat_ok(N_TASK_STAND_STILL));
    kr_d.bg_bring = row_live(PG_BODYGUARD, "Bring guards to me", nat_ok(N_SET_ENTITY_COORDS_NO_OFFSET));
    kr_d.bg_ride = row_live(PG_BODYGUARD, "Ride with you", nat_ok(N_TASK_ENTER_VEHICLE));
    kr_d.bg_defend = row_live(PG_BODYGUARD, "Defend you", nat_ok(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY));

    /* Creator / Freecam / Clean Recording */
    kr_d.ghost_obs = row_live(PG_VIPATCH, "Ghost observer mode", nat_ok(N_SET_ENTITY_VISIBLE));
    kr_d.move_to_cam = row_live(PG_VIPATCH, "Move player to camera", nat_ok(N_GET_FINAL_RENDERED_CAM_COORD));
    kr_d.clean_rec = row_live(PG_MISC, "Clean recording mode (hide HUD overlays)", 1);

    /* Visuals additions on ESP page */
    kr_d.vis_crosshair = row_live(PG_ESP, "Crosshair", 1);
    kr_d.vis_infopanel = row_live(PG_ESP, "Info panel (coords, speed, time)", 1);
    kr_d.vis_wp_marker = row_live(PG_ESP, "Waypoint 3D marker", nat_ok(N_IS_WAYPOINT_ACTIVE));
    kr_d.vis_minimap = row_live(PG_ESP, "Game minimap blips (nearby NPCs)", nat_ok(N_BLIP_ADD_FOR_ENTITY));
}

static int kd_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_NPC) {
        if (e->row == kr_d.npc_next || e->row == kr_d.npc_prev) {
            knpc_rescan(ped);
            if (knpc.nlist == 0) {
                strcpy(note, "No peds nearby");
                return 1;
            }
            int i = knpc_sel_idx();
            int dir = e->row == kr_d.npc_next ? 1 : -1;
            i = i < 0 ? 0 : (i + dir + knpc.nlist) % knpc.nlist;
            knpc.sel = knpc.list[i];
            knpc_update_info();
            _snprintf_s(note, n, _TRUNCATE, "Selected ped %d / %d", i + 1, knpc.nlist);
            return 1;
        }
        if (e->row == kr_d.npc_aim) {
            if (exists(knpc.recent_aim) && GetTickCount64() < knpc.recent_aim_at + 20000) {
                knpc.sel = knpc.recent_aim;
                knpc_update_info();
                strcpy(note, "Selected aimed ped");
            } else {
                strcpy(note, "Aim at a ped first (within 20 s)");
            }
            return 1;
        }
    }
    if (e->page == PG_NPC_ACT) {
        if (!exists(knpc.sel)) {
            strcpy(note, "Select a ped first");
            return 1;
        }
        if (e->row == kr_d.na_freeze) {
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){knpc.sel.a, knpc.sel.b, 1}, 3, NULL);
            strcpy(note, "Ped frozen");
            return 1;
        }
        if (e->row == kr_d.na_unfreeze) {
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){knpc.sel.a, knpc.sel.b, 0}, 3, NULL);
            strcpy(note, "Ped unfrozen");
            return 1;
        }
        if (e->row == kr_d.na_clone) {
            uint64_t m = model_of(knpc.sel);
            vec3 p = coords_of(knpc.sel);
            p.x += 1.5f;
            model_request(m);
            spawn_ped_async(m, p, entity_heading(knpc.sel) * 0.0174533f);
            strcpy(note, "Cloned selected ped");
            return 1;
        }
        if (e->row == kr_d.na_del) {
            delete_ped(knpc.sel);
            knpc.sel = (nat_ref){0, 0};
            knpc_update_info();
            strcpy(note, "Deleted selected ped");
            return 1;
        }
        if (e->row == kr_d.na_bring) {
            vec3 p = coords_of(ped);
            float hd = entity_heading(ped) * 0.0174533f;
            p.x -= sinf(hd) * 2.0f;
            p.y += cosf(hd) * 2.0f;
            nat_call(N_SET_ENTITY_COORDS_NO_OFFSET,
                     (uint64_t[8]){knpc.sel.a, knpc.sel.b, f2u(p.x), f2u(p.y), f2u(p.z), 0, 0, 0}, 8, NULL);
            strcpy(note, "Brought ped to you");
            return 1;
        }
        if (e->row == kr_d.na_goto) {
            vec3 p = coords_of(knpc.sel);
            p.x += 1.5f;
            kw_tp_exact(ped, p, 0.f, 0, 1);
            strcpy(note, "Teleported to ped");
            return 1;
        }
        if (e->row == kr_d.na_playas) {
            if (!mc.home.a) {
                mc.home = ped;
                hide_body(mc.home, 1);
            }
            nat_call(N_VI_CHANGE_PLAYER_PED, (uint64_t[6]){0, knpc.sel.a, knpc.sel.b, 0, 0, 0}, 6, NULL);
            strcpy(note, "Playing as selected ped");
            return 1;
        }
        if (e->row == kr_d.na_weap) {
            kw_give_weapon_hash(knpc.sel, 0x5875b5dcu);
            strcpy(note, "Gave weapon to ped");
            return 1;
        }
    }
    if (e->page == PG_NPC_TASK) {
        if (e->row == kr_d.nt_lock) return 1;
        if (!exists(knpc.sel)) {
            strcpy(note, "Select a ped first");
            return 1;
        }
        if (e->row == kr_d.nt_flee && nat_ok(N_TASK_FLEE_PED)) {
            knpc_hold_task(knpc.sel);
            nat_call(N_TASK_FLEE_PED, (uint64_t[6]){knpc.sel.a, knpc.sel.b, ped.a, ped.b, 0, 0}, 6, NULL);
            strcpy(note, "Ped fleeing");
            return 1;
        }
        if (e->row == kr_d.nt_atk_me && nat_ok(N_TASK_COMBAT_PED)) {
            knpc_hold_task(knpc.sel);
            nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){knpc.sel.a, knpc.sel.b, ped.a, ped.b, 0, 16, 0, 0}, 8, NULL);
            strcpy(note, "Ped attacking you");
            return 1;
        }
        if (e->row == kr_d.nt_atk_near && nat_ok(N_TASK_COMBAT_PED)) {
            knpc_rescan(ped);
            nat_ref tgt = {0, 0};
            for (int i = 0; i < knpc.nlist; i++)
                if (knpc.list[i].a != knpc.sel.a) {
                    tgt = knpc.list[i];
                    break;
                }
            if (!tgt.a) strcpy(note, "No other ped nearby");
            else {
                knpc_hold_task(knpc.sel);
                nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){knpc.sel.a, knpc.sel.b, tgt.a, tgt.b, 0, 16, 0, 0}, 8, NULL);
                strcpy(note, "Ped attacking nearest ped");
            }
            return 1;
        }
        if (e->row == kr_d.nt_hands && nat_ok(N_TASK_HANDS_UP)) {
            knpc_hold_task(knpc.sel);
            nat_call(N_TASK_HANDS_UP, (uint64_t[7]){knpc.sel.a, knpc.sel.b, 10000, ped.a, ped.b, (uint64_t)(int64_t)-1, 0},
                     7, NULL);
            strcpy(note, "Hands up");
            return 1;
        }
        if (e->row == kr_d.nt_cower && nat_ok(N_TASK_COWER)) {
            knpc_hold_task(knpc.sel);
            nat_call(N_TASK_COWER, (uint64_t[6]){knpc.sel.a, knpc.sel.b, 10000, ped.a, ped.b, 0}, 6, NULL);
            strcpy(note, "Ped cowering");
            return 1;
        }
        if (e->row == kr_d.nt_jump && nat_ok(N_TASK_JUMP)) {
            nat_call(N_TASK_JUMP, (uint64_t[3]){knpc.sel.a, knpc.sel.b, 1}, 3, NULL);
            strcpy(note, "Ped jumped");
            return 1;
        }
        if (e->row == kr_d.nt_wander && nat_ok(N_TASK_WANDER_STANDARD)) {
            nat_call(N_TASK_WANDER_STANDARD, (uint64_t[4]){knpc.sel.a, knpc.sel.b, f2u(10.f), 10}, 4, NULL);
            strcpy(note, "Ped wandering");
            return 1;
        }
        if (e->row == kr_d.nt_stand && nat_ok(N_TASK_STAND_STILL)) {
            nat_call(N_TASK_STAND_STILL, (uint64_t[3]){knpc.sel.a, knpc.sel.b, 15000}, 3, NULL);
            strcpy(note, "Ped standing still");
            return 1;
        }
        if (e->row == kr_d.nt_clear) {
            nat_call(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, (uint64_t[3]){knpc.sel.a, knpc.sel.b, 0}, 3, NULL);
            nat_call(N_CLEAR_PED_TASKS, (uint64_t[4]){knpc.sel.a, knpc.sel.b, 0, 0}, 4, NULL);
            strcpy(note, "Cleared ped tasks");
            return 1;
        }
    }
    if (e->page == PG_BODYGUARD) {
        if (e->row == kr_d.bg_recruit) {
            if (!exists(knpc.recent_aim) || GetTickCount64() >= knpc.recent_aim_at + 20000) {
                strcpy(note, "Aim at a ped first (within 20 s)");
            } else if (bg.n >= MAX_GUARDS) {
                strcpy(note, "Bodyguard squad is full (8 max)");
            } else {
                bg.ped[bg.n++] = knpc.recent_aim;
                guard_setup(knpc.recent_aim);
                _snprintf_s(note, n, _TRUNCATE, "Recruited ped (%d guards)", bg.n);
            }
            return 1;
        }
        if (e->row == kr_d.bg_bring) {
            if (bg.n <= 0) {
                strcpy(note, "No bodyguards active");
            } else {
                vec3 me = coords_of(ped);
                int moved = 0;
                for (int i = 0; i < bg.n; i++) {
                    if (!exists(bg.ped[i])) continue;
                    float ang = (float)i * 0.9f;
                    nat_call(N_SET_ENTITY_COORDS_NO_OFFSET,
                             (uint64_t[8]){bg.ped[i].a, bg.ped[i].b, f2u(me.x + cosf(ang) * 2.f),
                                           f2u(me.y + sinf(ang) * 2.f), f2u(me.z), 0, 0, 0},
                             8, NULL);
                    moved++;
                }
                _snprintf_s(note, n, _TRUNCATE, "Brought %d guard%s to you", moved, moved == 1 ? "" : "s");
            }
            return 1;
        }
    }
    if (e->page == PG_VIPATCH) {
        if (e->row == kr_d.ghost_obs) {
            kghost_set(ped, e->value, note, n);
            return 1;
        }
        if (e->row == kr_d.move_to_cam) {
            uint64_t r2[4] = {0};
            nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, r2);
            vec3 cp;
            memcpy(&cp, r2, 12);
            kw_tp_exact(ped, cp, 0.f, 0, 1);
            strcpy(note, "Moved player to camera");
            return 1;
        }
    }
    return 0;
}

static void kd_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    /* Continuously track free-aimed ped for Select Aimed Ped & Recruit Aimed Ped */
    if (nat_ok(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT)) {
        nat_ref aimed = {0, 0};
        if ((nat_call(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, (uint64_t[3]){ped.a, ped.b, (uint64_t)(uintptr_t)&aimed}, 3,
                      NULL) &
             1) &&
            exists(aimed) && aimed.a != ped.a &&
            (!nat_ok(N_IS_ENTITY_A_PED) || (nat_call(N_IS_ENTITY_A_PED, (uint64_t[2]){aimed.a, aimed.b}, 2, NULL) & 1)) &&
            !(nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){aimed.a, aimed.b}, 2, NULL) & 1)) {
            knpc.recent_aim = aimed;
            knpc.recent_aim_at = now;
        }
    }
    if (kr_d.npc_scan >= 0 && menu_get(PG_NPC, kr_d.npc_scan) && menu_is_open() && menu_current_page() == PG_NPC &&
        now >= knpc.next_scan) {
        knpc.next_scan = now + 1000;
        knpc_rescan(ped);
        knpc_update_info();
    }
    kbg_tick(ped, now);
    kblips_tick(ped, now);
    kd_visuals_tick(ped);
}
