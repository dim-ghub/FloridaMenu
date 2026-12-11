/* Part of features.c, compiled only through it: the self-test enum, names, harness and selftest_tick. */
/* --- self-test -------------------------------------------------------------
 * Writing test names into leonida_test.txt next to the DLL runs them on the
 * script thread, each through the same code as its menu row, and checks the
 * result with the game's own getters. Results go to the log as
 * "selftest: NAME PASS|FAIL detail". Names: heal god clear never max stars clock
 * freeze slider all (= every one of those), gunstore (teleports into the gun
 * store where a crash happened and waits 60 s). */

static int health(nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    return (int)nat_call(N_GET_ENTITY_HEALTH, a, 2, NULL);
}

static int max_health(nat_ref p) {
    uint64_t a[3] = {p.a, p.b, 0};
    return (int)nat_call(N_GET_ENTITY_MAX_HEALTH, a, 3, NULL);
}

static void set_health(nat_ref p, int h) {
    uint64_t s[7] = {p.a, p.b, (uint64_t)(uint32_t)h, 0, 0, 0, 0};
    nat_call(N_SET_ENTITY_HEALTH, s, 7, NULL);
}

static void raise_wanted(nat_ref p, int n) {
    uint64_t a[3] = {p.a, p.b, (uint64_t)(uint32_t)n};
    nat_call(N_VI_RAISE_PLAYER_WANTED_LEVEL, a, 3, NULL);
}

static void teleport(nat_ref p, float x, float y, float z) {
    float v[4] = {x, y, z, 0};
    uint64_t a[9] = {p.a, p.b, 0, 0, 0, 0, 0, 0, 0};
    memcpy(&a[2], v, 16);
    nat_call(N_SET_ENTITY_COORDS, a, 9, NULL);
}

static int clock_minutes(void) {
    return (int)nat_call(N_GET_CLOCK_HOURS, NULL, 0, NULL) * 60 + (int)nat_call(N_GET_CLOCK_MINUTES, NULL, 0, NULL);
}

enum {
    T_HEAL, T_GOD, T_CLEAR, T_NEVER, T_MAX, T_STARS, T_CLOCK, T_FREEZE, T_SLIDER,
    T_INVISIBLE, T_ALPHA, T_STAMINA, T_WEATHER, T_NATURAL, T_WEAPON, T_BODY, T_MOVE,
    T_POLICE, T_VEHICLE, T_AUTOFLIP, T_DESTROY, T_INFHEALTH, T_NOCLIP, T_WALLS, T_JUMP, T_UNDETECT, T_FORCEFIELD,
    T_ARMOUR, T_FIRSTPERSON, T_POSSESS, T_WANTED_MORE, T_TIME_SYNC, T_TELEPORT, T_TP_VEH, T_WORLD, T_FUN_NEARBY,
    T_CONSUMABLES, T_STATS, T_V_DRIVE, T_PREVIEW,
    T_DRUNK, T_FUN_WORLD, T_WEAPON_MORE, T_MISC_VIEW, T_NOTIFY,
    T_BATCH7_TP, T_BATCH7_UI, T_BATCH7_MISC, T_BATCH8, T_MONEY, T_SPAWN,
    T_V_FUEL, T_STANCE, T_WEAP_INV, T_WARDROBE_PATCHES, T_MODEL, T_VSPAWN, T_GIVEW, T_PLACES, T_EFFECTS, T_OBJECTS, T_SPAWNPED, T_HANDLING, T_MAPLOC, T_CLEARAREA, T_EXTRAS, T_GUARDS, T_MELEE, T_SHOOTGUNS, T_ANYWHERE, T_HOTKEYS, T_RAPID, T_AIMBOT, T_GIVETYPES, T_GUARDATK, T_MAPBLIPS, T_STRIP, T_NAKED,
    T_READYOUT, T_BODYSHAPE, T_OPRESETS,
    T_OBJCLEAR, T_OBJESP, T_WATER, T_GORE, T_UFO,
    T_VFX, T_VIEWCAM,
    T_MEDIA, T_LANG,
    T_WEAP_PUTBACK, T_NORECOIL, T_PVLIST,
    T_CASHBAG,
    T_CONS_HAND,
    T_SOFTSWAP, T_LOCKOUT, T_ANIMATK, T_OPR_NEAR, T_OPR_THEM,
    T_VCUST, T_VCUSTOMIZE, T_VMAXNB,
    T_HDMEM, T_MAKEPV,
    T_NOTIFY_GAME, T_MENU_SOUND, T_CLOUDS,
    T_ENTPLACE, T_ENTATTACH, T_ENTANIM, T_ENTOUTFIT, T_ANIMSYNC, T_SETTINGS34, T_TITLEFONT,
    T_VPAINT, T_VSTYLE, T_VSTANCE,
    T_ALLOBJ, T_CATTLE, T_HIDDENW, T_LAYOUT,
    T_ESP, T_ENTEDIT, T_MENUTIME, T_WED, T_OUTFIT, T_FREECAM,
    T_GUNSTORE, T_VPROBE, T_SUICIDE, T_ABILITIES, T_NEARBY, /* not in "all" from here */
    T_MODEL_KEEP, T_MODEL_BACK, T_REPRO, T_PEDCHAOS, T_CHAOS, T_BLIPSWEEP, T_ZOMBIES, T_BHAIM, T_VEXIT, T_TYPED, T_KEEPW, T_ANIMS, T_QUICK,
    T_COUNT
};
static const char *const test_names[T_COUNT] = {
    "heal", "god", "clear", "never", "max", "stars", "clock", "freeze", "slider",
    "invisible", "alpha", "stamina", "weather", "natural", "weapon", "body", "move",
    "police", "vehicle", "autoflip", "destroy", "infhealth", "noclip", "walls", "jump", "undetect", "forcefield",
    "armour", "firstperson", "possess", "wanted_more", "time_sync", "teleport", "tp_veh", "world", "fun_nearby",
    "consumables", "stats", "v_drive", "preview",
    "drunk", "fun_world", "weapon_more", "misc_view", "notify",
    "batch7_tp", "batch7_ui", "batch7_misc", "batch8", "money", "spawn",
    "v_fuel", "stance", "weap_inv", "wardrobe_patches", "model", "vspawn", "givew", "places", "effects", "objects", "spawnped", "handling", "maploc", "cleararea", "extras", "guards", "melee", "shootguns", "anywhere", "hotkeys", "rapid", "aimbot", "givetypes", "guardatk", "mapblips", "strip", "naked",
    "ready_outfit", "body_shape", "outfit_presets",
    "clear_objects", "esp_objects", "water", "gore", "fly_ufo",
    "vfx_patches", "view_cam",
    "media", "lang",
    "weap_putback", "norecoil", "pv_list",
    "cashbag",
    "cons_hand",
    "softswap", "lock_outfit", "animal_attack", "opresets_nearest", "opresets_them",
    "vcust", "vcustomize", "vmaxnb",
    "handling_mem", "make_pv",
    "notify_game", "menu_sound", "clouds",
    "entplace", "entattach", "entanim", "entoutfit", "animsync", "settings34", "titlefont",
    "vpaint", "vstyle", "vstance",
    "allobj", "cattle", "hiddenw", "layout",
    "esp", "entedit", "menutime", "wed", "outfit", "freecam",
    "gunstore", "vprobe", "suicide", "abilities", "nearby", "model_keep", "model_back", "repro", "pedchaos", "chaos", "blipsweep", "zombies", "bhaim", "vexit", "typed", "keepw", "anims", "quick"
};

static struct {
    int queue[256], count, at; /* tests to run */
    int step;                 /* within the current test */
    ULONGLONG wake;           /* next step not before */
    int a, b;                 /* scratch */
    int passed, failed;
} st;

static void result(const char *name, int ok, const char *fmt, ...) {
    char d[160];
    va_list v;
    va_start(v, fmt);
    _vsnprintf_s(d, sizeof d, _TRUNCATE, fmt, v);
    va_end(v);
    log_printf("selftest: %s %s %s", name, ok ? "PASS" : "FAIL", d);
    if (ok) st.passed++;
    else st.failed++;
}

static void read_test_file(void) {
    wchar_t path[MAX_PATH];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_test.txt", log_dir());
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    char buf[4096];
    DWORD n = 0;
    ReadFile(f, buf, sizeof buf - 1, &n, NULL);
    CloseHandle(f);
    DeleteFileW(path);
    buf[n] = 0;
    st.count = st.at = st.step = st.passed = st.failed = 0;
    char *ctx = NULL;
    for (char *w = strtok_s(buf, " \t\r\n,", &ctx); w; w = strtok_s(NULL, " \t\r\n,", &ctx)) {
        if (!strcmp(w, "all")) {
            for (int t = 0; t < T_GUNSTORE && st.count < 256; t++) st.queue[st.count++] = t;
            continue;
        }
        for (int t = 0; t < T_COUNT; t++)
            if (!strcmp(w, test_names[t]) && st.count < 256) st.queue[st.count++] = t;
    }
    log_printf("selftest: %d test(s) queued", st.count);
}

static int vcheck(const char *what, int ok, const char *fmt, ...) {
    char d[120];
    va_list v;
    va_start(v, fmt);
    _vsnprintf_s(d, sizeof d, _TRUNCATE, fmt, v);
    va_end(v);
    result(what, ok, "%s", d);
    return ok;
}

/* Self-test diagnostics (vpaint, vmaxnb): a part that isn't in its slot:
 * its mount (entry +0x6c), whether the record's bitset +0x3d0 holds that
 * mount, whether the part queue +0x288 is still pending, and the installed
 * parts on the same mount (offsets checked by cu_code). */
static void vp_why(nat_ref v, uint32_t part, const char *tag) {
    uintptr_t rec = vp_record(v), q = 0, arr = 0;
    uint32_t bits[0x21] = {0}, n = 0;
    int ok = rec && cu_code_ok() && vp_cache();
    int have_bits = ok && mem_read(rec + 0x3d0, bits, sizeof bits);
    if (ok) mem_read(rec + 0x288, &q, 8);
    const vp_pent *p = ok ? vp_lookup(part) : NULL;
    uint16_t m = 0xffff;
    if (p && !mem_read(cu.store + p->off + 0x6c, &m, 2)) m = 0xffff;
    char who[200] = "";
    if (ok && m != 0xffff && mem_read(rec + 0x304, &n, 4) && n < 0x400 && mem_read(rec + 0x308, &arr, 8) && arr)
        for (uint32_t i = 0; i < n; i++) {
            uintptr_t e = 0;
            uint32_t h = 0;
            uint16_t m2 = 0xffff;
            if (!mem_read(arr + 8ull * i, &e, 8) || !e || !mem_read(e + 0x20, &h, 4)) continue;
            const vp_pent *p2 = vp_lookup(h);
            if (!p2 || !mem_read(cu.store + p2->off + 0x6c, &m2, 2) || m2 != m) continue;
            size_t l = strlen(who);
            if (l < sizeof who - 24) _snprintf_s(who + l, sizeof who - l, _TRUNCATE, " %08x (slot %08x)", h, p2->slot);
        }
    log_printf("selftest: %s: part %08x (slot %08x, known %d) mount %d held %d, queue %s, %u parts on the car; on that mount:%s",
               tag, part, p ? p->slot : 0, p != NULL, m, have_bits && m <= 0x41f && (bits[m >> 5] >> (m & 31) & 1),
               q ? "pending" : "empty", n, who[0] ? who : " none");
}

/* No car close by (some saves start by the water): spawn the first Super
 * vehicle through the menu's own spawn row, with Spawn inside, and give it
 * time to stream in and seat the player. */
static vec3 noclip_home;

/* A new stock car (the first Super) with the player seated in it, for the
 * tests that read the car's parts (vpaint, vstance): run12's vpaint ran in
 * the car vmaxnb maxed out (body paint slot empty: Colour 20 and Rainbow
 * read 00000000) and vstance in one Spawn inside left off (Disable all
 * mods) never seated. Call on step 0 until it returns 0 (ready) or -1
 * (no car in 20 s); a wait > 0 keeps the caller on step 0. */
static int fresh_car(nat_ref ped) {
    static int ph, tries, was_in;
    static nat_ref before;
    if (ph == 0) {
        before = vs.made, tries = 0, ph = 1;
        was_in = menu_get(PG_SPAWN_OPT, r.so_in);
        menu_set(PG_SPAWN_OPT, r.so_in, 1);
        menu_set(PG_SPAWN_OPT, r.so_delprev, 0); /* starts on (PS5): t_keep puts it back */
        char note[64];
        vehicle_spawn(vehicle_cats[0].first, note, sizeof note);
        return 500;
    }
    nat_ref v = my_vehicle(ped);
    int ready = !same(vs.made, before) && same(v, vs.made);
    if (!ready && ++tries < 40) return 500;
    menu_set(PG_SPAWN_OPT, r.so_in, was_in);
    ph = 0;
    return ready ? 0 : -1;
}

static int test_spawn_car(nat_ref ped) {
    press(ped, PG_SPAWN_OPT, r.so_in, 1);
    press(ped, PG_SPAWN_OPT, r.so_delprev, 0);
    press(ped, PG_SPAWN_LIST, 0, vehicle_cats[0].first);
    log_printf("selftest: no car close by, spawned one to test with");
    return 9000;
}

/* Gets the player into the closest vehicle, then checks the Vehicle rows one
 * by one. Vehicle setters land a frame later, so each check reads on the step
 * after the change. */
static int test_vehicle(nat_ref ped) {
    static nat_ref v;
    static float f0;
    static int reseats;
    float rot[3];
    if (st.step == 0) reseats = 0;
    if (st.step >= 2 && st.step <= 12 && v.a && exists(v)) {
        /* VI puts the player out of a car whose engine was at 0 a moment
         * ago: seat them again before the next check. */
        nat_ref in = my_vehicle(ped);
        if (!same(in, v) && reseats < 4) {
            log_printf("selftest: vehicle: player out of the car before step %d, seating again", st.step);
            reseats++;
            warp_into_veh(ped, v);
            st.step--;
            return 1500;
        }
    }
    switch (st.step) {
    case 0: {
        v = my_vehicle(ped);
        if (v.a) return 100;
        nat_ref nv = find_nearest_veh_kind(ped, 0.0f, 5);
        uint64_t out[2] = {nv.a, nv.b};
        v.a = out[0], v.b = out[1];
        if (!v.a) return test_spawn_car(ped);
        if (!warp_into_veh(ped, v)) return test_spawn_car(ped);
        return 1500;
    }
    case 1:
        v = my_vehicle(ped);
        if (!vcheck("v_enter", v.a != 0, "player in a vehicle after SET_PED_INTO_VEHICLE: %d", v.a != 0)) return -1;
        veh_float(N_SET_VEHICLE_BODY_HEALTH, v, 0.0f);
        veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, 0.0f);
        return 300;
    case 2:
        f0 = veh_get_float(N_GET_VEHICLE_BODY_HEALTH, v);
        st.b = (int)(veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v) * 100);
        press(ped, PG_VEHICLE, r.v_repair, 0);
        return 300;
    case 3: {
        float b = veh_get_float(N_GET_VEHICLE_BODY_HEALTH, v), en = veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v);
        /* some models top out below 1.0 body health (0.82 seen) */
        vcheck("v_repair", f0 < 0.5f && st.b < 5 && b >= 0.8f && en >= 0.99f,
               "damaged: body %.2f engine %.2f; after Repair body %.2f engine %.2f", f0, st.b / 100.0, b, en);
        veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, 0.0f);
        return 300;
    }
    case 4:
        st.a = (int)(veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v) * 100);
        press(ped, PG_VEHICLE, r.v_engine, 0);
        return 300;
    case 5: {
        float en = veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v);
        vcheck("v_engine", st.a < 5 && en >= 0.99f, "engine killed %d%%, Fix engine -> %.2f", st.a, en);
        press(ped, PG_VEHICLE, r.v_tyres, 1);
        return 300;
    }
    case 6: {
        int can = veh_get_int(N_GET_VEHICLE_TYRES_CAN_BURST, v) & 0xff;
        press(ped, PG_VEHICLE, r.v_tyres, 0);
        int can2 = veh_get_int(N_GET_VEHICLE_TYRES_CAN_BURST, v) & 0xff;
        vcheck("v_tyres", can == 0 && can2 == 1, "tyres can burst with Bulletproof on %d, off %d", can, can2);
        press(ped, PG_VEHICLE, r.v_lock, 1);
        return 300;
    }
    case 7: {
        int l = veh_get_int(N_GET_VEHICLE_DOOR_LOCK_STATUS, v);
        press(ped, PG_VEHICLE, r.v_lock, 0);
        int l2 = veh_get_int(N_GET_VEHICLE_DOOR_LOCK_STATUS, v);
        vcheck("v_lock", l == 2 && l2 == 1, "lock status with Lock doors on %d, off %d", l, l2);
        press(ped, PG_VEHICLE, r.v_alarm, 1);
        press(ped, PG_VEHICLE, r.v_doors, 1);
        press(ped, PG_VEHICLE, r.v_dirt, 80);
        press(ped, PG_VEHICLE, r.v_lights, 1);
        press(ped, PG_VEHICLE, r.v_god, 1);
        press(ped, PG_VEHICLE, r.v_nodamage, 1);
        press(ped, PG_VEHICLE, r.v_boost, 0);
        return 1500;
    }
    case 8:
        press(ped, PG_VEHICLE, r.v_alarm, 0);
        press(ped, PG_VEHICLE, r.v_doors, 0);
        press(ped, PG_VEHICLE, r.v_wash, 0);
        press(ped, PG_VEHICLE, r.v_lights, 0);
        press(ped, PG_VEHICLE, r.v_nodamage, 0);
        press(ped, PG_VEHICLE, r.v_god, 0);
        vcheck("v_misc", health(ped) > 0, "Alarm, Open doors, Dirt, Lights, God mode, No visual damage, Boost, Wash ran");
        get_rotation(v, rot);
        set_rotation(v, 3.14159f, 0, rot[2]);
        return 300;
    case 9:
        get_rotation(v, rot);
        f0 = fabsf(rot[0]) > fabsf(rot[1]) ? rot[0] : rot[1];
        press(ped, PG_VEHICLE, r.v_flip, 0);
        return 1000;
    case 10:
        get_rotation(v, rot);
        vcheck("v_flip", fabsf(f0) > 2.5f && fabsf(rot[0]) < 0.5f && fabsf(rot[1]) < 0.5f,
               "upside down %.2f rad, after Flip upright %.2f %.2f", f0, rot[0], rot[1]);
        press(ped, PG_VEHICLE, r.v_god, 1); /* Burst tyres has to switch it off */
        press(ped, PG_VEHICLE, r.v_burst, 0);
        return 1000;
    case 11: {
        int b = 0;
        char t[16] = "";
        for (int i = 0; i < 8; i++) {
            int x = tyre_burst(v, i);
            b += x;
            t[i] = (char)('0' + x);
        }
        vcheck("v_burst", b > 0 && !menu_get(PG_VEHICLE, r.v_god), "tyres burst after Burst tyres (0..7): %s", t);
        press(ped, PG_VEHICLE, r.v_kill, 0);
        return 500;
    }
    case 12: {
        float en = veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v);
        vcheck("v_kill", en < 0.05f, "engine after Kill engine %.2f", en);
        press(ped, PG_SELF, r.god, 1); /* keep the player alive for the explosion */
        press(ped, PG_VEHICLE, r.v_explode, 0);
        return 2000;
    }
    default: {
        int d = driveable(v);
        vcheck("v_explode", !d, "driveable after Explode vehicle %d", d);
        press(ped, PG_SELF, r.god, 0);
        full_heal(ped);
        return -1;
    }
    }
}

/* Not a pass/fail test: logs how vehicle setters read back over time. */
static int test_vprobe(nat_ref ped) {
    static nat_ref v;
    static const float engine_vals[] = {0.5f, 500.0f, 0.0f, 1000.0f, 0.25f, 1.0f};
    if (st.step == 0) {
        v = my_vehicle(ped);
        if (!v.a) {
            nat_ref nv = find_nearest_veh_kind(ped, 0.0f, 5);
            uint64_t out[2] = {nv.a, nv.b};
            if (out[0]) warp_into_veh(ped, (nat_ref){out[0], out[1]});
        }
        st.step = 99; /* the next step is 100 */
        return 1500;
    }
    if (st.step == 100) {
        v = my_vehicle(ped);
        if (!v.a) {
            result("vprobe", 0, "couldn't get into a vehicle");
            return -1;
        }
    }
    int i = (st.step - 100) / 3, k = (st.step - 100) % 3;
    if (i < 6) {
        if (k == 0) {
            veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, engine_vals[i]);
            veh_float(N_SET_VEHICLE_BODY_HEALTH, v, engine_vals[i]);
        }
        float e = veh_get_float(N_GET_VEHICLE_ENGINE_HEALTH, v), b = veh_get_float(N_GET_VEHICLE_BODY_HEALTH, v);
        uint64_t a[2] = {v.a, v.b};
        uint64_t raw = nat_call(N_GET_VEHICLE_ENGINE_HEALTH, a, 2, NULL);
        log_printf("selftest: vprobe set %.2f, %s: engine %.3f body %.3f (raw %016llx)", engine_vals[i],
                   k == 0 ? "at once" : k == 1 ? "100 ms" : "600 ms", e, b, (unsigned long long)raw);
        return k == 0 ? 100 : 500;
    }
    i -= 6;
    if (i == 0 && k == 0) {
        veh_bool(N_SET_VEHICLE_TYRES_CAN_BURST, v, 1);
        uint64_t a[5] = {v.a, v.b, 0, 0, 0};
        float dmg = 1000.0f;
        memcpy(&a[4], &dmg, 4);
        nat_call(N_SET_VEHICLE_TYRE_BURST, a, 5, NULL); /* wheel 0, not on rim */
        a[2] = 1, a[3] = 1;
        nat_call(N_SET_VEHICLE_TYRE_BURST, a, 5, NULL); /* wheel 1, on rim */
        return 100;
    }
    if (i == 0) {
        char t[3][12] = {{0}};
        for (int c = 0; c < 2; c++)
            for (int w = 0; w < 8; w++) {
                uint64_t a[4] = {v.a, v.b, (uint64_t)w, (uint64_t)c};
                t[c][w] = (char)('0' + (nat_call(N_IS_VEHICLE_TYRE_BURST, a, 4, NULL) & 0xff));
            }
        log_printf("selftest: vprobe tyres burst (completely=0) %s (completely=1) %s", t[0], t[1]);
        return 500;
    }
    if (i == 1 && k == 0) {
        float rot[3];
        get_rotation(v, rot);
        log_printf("selftest: vprobe rotation now %.3f %.3f %.3f", rot[0], rot[1], rot[2]);
        set_rotation(v, 3.14159f, 0, rot[2]);
        return 200;
    }
    if (i == 1) {
        float rot[3];
        get_rotation(v, rot);
        log_printf("selftest: vprobe rotation after setting (pi, 0, yaw): %.3f %.3f %.3f", rot[0], rot[1], rot[2]);
        if (k == 2) {
            result("vprobe", 1, "logged");
            return -1;
        }
        return 500;
    }
    return -1;
}

/* Gun tests (shootguns, anywhere, rapid, aimbot): a handgun for the player.
 * VI_GIVE_ITEM_TO_PED_ASYNC lands only the first give of a session (see
 * XBOX_NOTES), so when the player has no pistol or revolver, the give is
 * backed by the weapon collection "Give all weapons" uses. test_gun() is
 * the one to draw: the Girardi ES9 if owned, else the first owned handgun
 * (weapons[] 0..12: Pistols, Revolvers), 0 for none. */
static uint32_t test_gun(nat_ref me) {
    if (has_weapon(me, 0x362c337eu)) return 0x362c337eu;
    for (int i = 0; i < 13 && i < WEAPON_COUNT; i++)
        if (has_weapon(me, weapons[i].hash)) return weapons[i].hash;
    return 0;
}
static void test_arm(nat_ref me) {
    if (test_gun(me)) return;
    item_give(me, 0x362c337eu, 1);
    nat_call(N_GIVE_WEAPON_COLLECTION_TO_PED, (uint64_t[4]){me.a, me.b, 0x05fc3c11u, 0xbc9403c8u}, 4, NULL);
    log_printf("selftest: no handgun: gave the Girardi ES9 and the weapon collection");
}
static void test_draw(nat_ref me) {
    uint32_t g = test_gun(me);
    if (g) nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){me.a, me.b, g, 1, 0, 0, 0, 0}, 8, NULL);
}
/* Shooting tests (rapid, anywhere): turn the camera to a heading with
 * nothing in the way for 14 m at chest height (the camera's own first, then
 * 45-degree steps either side). run8 shot from where the camera ray met the
 * map 5 m out: 28 rapid-fire bullets and every Shoot anywhere ray stopped
 * there (entity 0), short of the ped placed 8 m out; run7, elsewhere,
 * passed rapid. */
static void test_face_clear(nat_ref me, const char *nm) {
    vec3 p = coords_of(me);
    float y0 = cam_yaw();
    for (int k = 0; k < 8; k++) {
        float yaw = y0 + (float)((k + 1) / 2) * (k % 2 ? 0.785398f : -0.785398f);
        vec3 d = {-sinf(yaw), cosf(yaw), 0}, hp;
        if (ray_hit((vec3){p.x + d.x * 0.6f, p.y + d.y * 0.6f, p.z + 0.4f},
                    (vec3){p.x + d.x * 14.0f, p.y + d.y * 14.0f, p.z + 0.4f}, 0x1f, me, &hp)) {
            log_printf("selftest: %s: heading %.2f blocked %.1f m out", nm, yaw,
                       sqrtf((hp.x - p.x) * (hp.x - p.x) + (hp.y - p.y) * (hp.y - p.y)));
            continue;
        }
        if (k) log_printf("selftest: %s: turned the camera to heading %.2f (clear for 14 m)", nm, yaw);
        aim_turn_to(me, (vec3){p.x + d.x * 10.0f, p.y + d.y * 10.0f, p.z + 0.4f});
        return;
    }
    log_printf("selftest: %s: no clear heading within 14 m", nm);
}

static int test_step(nat_ref ped, int t);

static int prep_restore_in, prep_restore_del;
/* Rows the PS5 starts on (ps5_start_values) that tests switch: taken as
 * they are when each test starts and put back when it ends, so a test that
 * needs one off sets it itself and the next test sees the start state. */
static const struct {
    int pg;
    const int *row;
} t_keep[] = {{PG_MODEL, &r.md_anim},     {PG_WEATHER, &r.hold_weather}, {PG_VEHICLE, &r.v_notracker},
              {PG_SPAWN_OPT, &r.so_delprev}, {PG_ENT_SET, &r.es_map},     {PG_BODYGUARD, &r.bg_inv},
              {PG_BODYGUARD, &r.bg_follow}, {PG_BODYGUARD, &r.bg_attack}, {PG_BODYGUARD, &r.bg_weap},
              {PG_AIMBOT, &r.ab_anim},      {PG_AIMBOT, &r.ab_pol},       {PG_AIMBOT, &r.ab_veh}};
static int t_keep_v[sizeof t_keep / sizeof t_keep[0]], t_keep_have;

/* once per test: a test that goes back to step 0 (cleararea) keeps the first */
static void t_keep_take(void) {
    if (t_keep_have) return;
    t_keep_have = 1;
    for (int i = 0; i < (int)(sizeof t_keep / sizeof t_keep[0]); i++)
        t_keep_v[i] = *t_keep[i].row >= 0 ? menu_get(t_keep[i].pg, *t_keep[i].row) : 0;
}

static void t_keep_put_back(nat_ref ped, const char *test) {
    t_keep_have = 0;
    for (int i = 0; i < (int)(sizeof t_keep / sizeof t_keep[0]); i++) {
        int row = *t_keep[i].row;
        if (row < 0 || menu_get(t_keep[i].pg, row) == t_keep_v[i]) continue;
        log_printf("selftest: %s left page 0x%x row %d at %d: put back to %d", test, t_keep[i].pg, row,
                   menu_get(t_keep[i].pg, row), t_keep_v[i]);
        press(ped, t_keep[i].pg, row, t_keep_v[i]);
    }
}

static void selftest_tick(nat_ref ped) {
    if (ticks % 64 == 0) read_test_file();
    if (st.at >= st.count) return;
    ULONGLONG now = GetTickCount64();
    if (now < st.wake) return;
    int t = st.queue[st.at];
    /* Tests that need a car near: when there's none (a quiet spawn point),
     * spawn the first Super next to the player first (not seated), up to 15 s. */
    static int prep, prep_tries;
    int needs_car = t == T_VEHICLE || t == T_AUTOFLIP || t == T_DESTROY || t == T_V_DRIVE || t == T_TP_VEH ||
                    t == T_HANDLING || t == T_HDMEM || t == T_MAKEPV || t == T_V_FUEL || t == T_ESP || t == T_VPAINT || t == T_VSTANCE;
    if (st.step == 0 && needs_car && !my_vehicle(ped).a) {
        /* a seatable car, not just any vehicle: the one Explode vehicle left
         * close by counted as "a car near" and the warp then failed on it */
        if (!find_nearest_veh_kind(ped, 0.0f, 5).a) {
            if (!prep) {
                int was_in = menu_get(PG_SPAWN_OPT, r.so_in);
                menu_set(PG_SPAWN_OPT, r.so_in, 0);
                prep_restore_del = menu_get(PG_SPAWN_OPT, r.so_delprev);
                menu_set(PG_SPAWN_OPT, r.so_delprev, 0); /* starts on (PS5): not the car the player is in */
                char note[64];
                vehicle_spawn(vehicle_cats[0].first, note, sizeof note);
                prep_restore_in = was_in;
                prep = 1, prep_tries = 0;
                log_printf("selftest: no car near for %s, spawning one", test_names[t]);
            }
            if (++prep_tries < 30) {
                st.wake = now + 500;
                return;
            }
        }
    }
    if (prep) {
        prep = 0;
        menu_set(PG_SPAWN_OPT, r.so_in, prep_restore_in);
        menu_set(PG_SPAWN_OPT, r.so_delprev, prep_restore_del);
    }
    /* Tests that need a human ped near (the spawn point can be empty, and
     * Clear area deletes everyone within 60 m): when none is within 30 m (on
     * foot, alive, not a guard), spawn the first valid "Pedestrians: Men"
     * model through Peds & animals and wait for one, up to 15 s. Melee needs
     * a fresh one each round (its rounds start at step 100). */
    static int pprep_tries;
    int needs_ped = (st.step == 0 && (t == T_MELEE || t == T_ANYWHERE || t == T_RAPID || t == T_AIMBOT ||
                                      t == T_GUARDATK || t == T_STRIP || t == T_POSSESS || t == T_ANIMSYNC ||
                                      t == T_ANIMATK || t == T_OPR_NEAR)) ||
                    (t == T_MELEE && st.step == 100);
    if (needs_ped) {
        nat_ref list[32];
        int n = nearby(ped, 0, list, 32), have = 0;
        vec3 p = coords_of(ped);
        for (int i = 0; i < n && !have; i++) {
            if (same(list[i], ped) || health(list[i]) <= 0 || !is_human(list[i]) || guard_is(list[i])) continue;
            if (nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){list[i].a, list[i].b, 0}, 3, NULL) & 1) continue;
            vec3 q = coords_of(list[i]);
            have = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y) < 30.0f * 30.0f;
        }
        if (!have && pprep_tries < 30) {
            if (pprep_tries % 10 == 0) { /* again every 5 s: a busy spawn pipeline refuses */
                const model_cat *c = &model_cats[15];
                for (int i = c->first; i < c->first + c->count; i++)
                    if (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1) {
                        press(ped, 0x4b, i - c->first, i);
                        log_printf("selftest: no ped near for %s, spawning %s", test_names[t], models[i].name);
                        break;
                    }
            }
            pprep_tries++;
            st.wake = now + 500;
            return;
        }
    }
    pprep_tries = 0;
    /* Tests that move the player on foot (No clip, Walk through walls, Super
     * jump) start on foot and on the ground: the car tests before them left
     * the player seated in a wreck, and once under the map (z -150 and
     * falling), so the jump "rose 0.0 m" while falling. Where the run started
     * (on foot) is the way back. */
    static vec3 test_home;
    static int home_ok, foot_prep;
    if (st.at == 0 && st.step == 0) {
        home_ok = 0;
        if (!my_vehicle(ped).a) test_home = coords_of(ped), home_ok = 1;
    }
    if (st.step == 0 && (t == T_NOCLIP || t == T_WALLS || t == T_JUMP)) {
        vec3 p = coords_of(ped);
        int in = my_vehicle(ped).a != 0, lost = home_ok && p.z < test_home.z - 20.0f;
        if (!foot_prep && (in || lost)) {
            log_printf("selftest: %s: player %s, putting them back on foot where the run started", test_names[t],
                       in ? "in a vehicle" : "under the map");
            if (in) ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, ped);
            if (home_ok) put_at(ped, test_home);
            foot_prep = 1;
            st.wake = now + 2000;
            return;
        }
        foot_prep = 0;
    }
    if (st.step == 0) log_printf("selftest: running %s", test_names[t]);
    /* -2 from a test: wait 1.3 s more, then end it (No clip: switch off after the way down) */
    static int finishing;
    if (st.step == 0 && !finishing) t_keep_take(); /* PS5 "on" rows, put back after the test */
    int wait;
    if (finishing) {
        finishing = 0;
        press(ped, PG_MOVE, r.noclip, 0);
        put_at(ped, noclip_home); /* back where the test started, on the ground */
        wait = -1;
    } else {
        wait = test_step(ped, t);
        if (wait == -2) {
            finishing = 1;
            st.wake = now + 1300;
            return;
        }
    }
    if (wait < 0) {
        t_keep_put_back(ped, test_names[t]);
        st.at++;
        st.step = 0;
        st.wake = now + 500;
        if (st.at == st.count) {
            char note[64];
            _snprintf_s(note, sizeof note, _TRUNCATE, "Self-test: %d passed, %d failed", st.passed, st.failed);
            log_printf("selftest: done, %d passed, %d failed", st.passed, st.failed);
            menu_note(note);
        }
    } else {
        st.step++;
        st.wake = now + wait;
    }
}
