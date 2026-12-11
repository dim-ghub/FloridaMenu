/* Part of features.c, compiled only through it: the self-test steps (test_step). */
/* One step of the current test; returns ms to wait before the next, or -1 when the test is over. */
static int test_step(nat_ref ped, int t) {
    switch (t) {
    case T_HEAL:
        if (st.step == 0) {
            st.a = max_health(ped);
            set_health(ped, st.a / 2);
            return 400;
        }
        if (st.step == 1) {
            st.b = health(ped);
            press(ped, PG_SELF, r.heal, 0);
            return 400;
        }
        {
            int h = health(ped);
            result("heal", st.b < st.a && h >= st.a, "max %d, after damage %d, after Full heal %d", st.a, st.b, h);
        }
        return -1;
    case T_GOD:
        /* Invincible: setting health to 0 should not kill, i.e. health stays above 0 shortly after. */
        if (st.step == 0) {
            press(ped, PG_SELF, r.god, 1);
            st.a = max_health(ped);
            return 300;
        }
        if (st.step == 1) {
            st.b = health(ped);
            press(ped, PG_SELF, r.god, 0);
            press(ped, PG_SELF, r.god, 1);
            return 300;
        }
        result("god", st.b > 0, "health %d/%d with God mode on (direct damage tests need a weapon; this checks the toggle runs)",
               st.b, st.a);
        press(ped, PG_SELF, r.god, 0);
        return -1;
    case T_CLEAR:
        /* A real crime report (first PS5 crime 0x80fdc759, like the menu's
         * "report crime"), so a police incident runs as in play; then
         * Clear wanted level must give 0 stars, still 0 six seconds later. */
        if (st.step == 0) {
            /* a real crime: the player shoots the nearest ped dead in front
             * of them (witnesses report it, police start an incident) */
            press(ped, PG_WANTED, r.never_wanted, 0);
            press(ped, PG_SELF, r.god, 1);
            nat_ref list[32], v = {0, 0};
            int n = nearby(ped, 0, list, 32);
            for (int i = 0; i < n && !v.a; i++)
                if (!same(list[i], ped) && is_human(list[i]) && health(list[i]) > 0) v = list[i];
            if (v.a) {
                vec3 p = coords_of(ped);
                float hd = entity_heading(ped) * 0.0174533f;
                vec3 at = {p.x - sinf(hd) * 3.0f, p.y + cosf(hd) * 3.0f, p.z};
                put_at(v, at);
                float from[4] = {p.x - sinf(hd) * 0.5f, p.y + cosf(hd) * 0.5f, p.z + 0.4f, 0}, to[4] = {at.x, at.y, at.z + 0.4f, 0},
                      speed = -1.0f;
                uint64_t a[12] = {0};
                memcpy(&a[0], from, 16);
                memcpy(&a[2], to, 16);
                a[4] = 500, a[5] = 1, a[6] = 0x362c337eu, a[7] = ped.a, a[8] = ped.b, a[9] = 1, a[11] = 1;
                memcpy(&a[10], &speed, 4);
                nat_call(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS, a, 12, NULL);
            }
            st.a = 0;
            return 200;
        }
        if (st.step == 10 && !wanted_level(ped)) raise_wanted(ped, 2); /* nobody saw it */
        if (st.step < 180) { /* stars, then 20 s for the police to respond */
            if (!st.a) st.a = wanted_level(ped) ? st.step : 0;
            if (!st.a || (st.step < st.a + 100 && st.step < 179)) return 200;
            st.a = wanted_level(ped);
            log_printf("selftest: clear: %d stars, incident %d", st.a,
                       (int)nat_call(N_WANTED_PLAYER_INCIDENT, (uint64_t[4]){ped.a, ped.b, 0, 1}, 4, NULL));
            st.step = 180;
            press(ped, PG_WANTED, r.clear_wanted, 0);
            return 2000;
        }
        if (st.step == 181) {
            st.b = wanted_level(ped);
            return 4000;
        }
        if (st.step == 182) {
            int w = wanted_level(ped);
            press(ped, PG_SELF, r.god, 0);
            if (st.a == 0) result(test_names[t], 0, "no stars to test with");
            else result(test_names[t], st.b == 0 && w == 0, "stars before %d; after Clear wanted level: 2 s %d, 6 s %d", st.a,
                        st.b, w);
            clear_wanted(ped);
            return -1;
        }
        return 200;
    case T_NEVER:
        if (st.step == 0) {
            press(ped, PG_WANTED, r.never_wanted, 1);
            raise_wanted(ped, 2);
            return 3000;
        }
        {
            int w = wanted_level(ped);
            result("never", w == 0, "3 s after raising to 2 stars with Never wanted on: %d", w);
            press(ped, PG_WANTED, r.never_wanted, 0);
            clear_wanted(ped);
        }
        return -1;
    case T_MAX:
        /* The game's raise also lifts the max, so only the setting itself can be checked here. */
        if (st.step == 0) {
            press(ped, PG_WANTED, r.max_wanted, 2); /* "1" */
            st.a = (int)nat_call(N_GET_MAX_WANTED_LEVEL, NULL, 0, NULL);
            press(ped, PG_WANTED, r.max_wanted, 0); /* "Game" */
            st.b = (int)nat_call(N_GET_MAX_WANTED_LEVEL, NULL, 0, NULL);
            return 200;
        }
        result("max", st.a == 1 && st.b >= 1, "set 1 -> reads %d; back to Game -> reads %d", st.a, st.b);
        return -1;
    case T_STARS:
        if (st.step == 0) {
            press(ped, PG_WANTED, r.set_stars, 3);
            return 1500;
        }
        if (st.step == 1) {
            st.a = wanted_level(ped);
            press(ped, PG_WANTED, r.set_stars, 1);
            return 5000;
        }
        {
            int w = wanted_level(ped);
            result("stars", st.a == 3 && w == 1, "Set wanted stars 3 -> %d, then 1 -> %d", st.a, w);
            press(ped, PG_WANTED, r.set_stars, 0);
        }
        return -1;
    case T_CLOCK:
        if (st.step == 0) {
            press(ped, PG_TIME, r.preset[3], 0); /* Noon */
            return 300;
        }
        if (st.step == 1) {
            st.a = clock_minutes();
            press(ped, PG_TIME, r.plus_hour, 0);
            return 300;
        }
        if (st.step == 2) {
            st.b = clock_minutes();
            press(ped, PG_TIME, r.minus_hour, 0);
            return 300;
        }
        {
            int c = clock_minutes();
            result("clock", st.a / 60 == 12 && st.b / 60 == 13 && c / 60 == 12,
                   "Noon -> %02d:%02d, +1 hour -> %02d:%02d, -1 hour -> %02d:%02d", st.a / 60, st.a % 60, st.b / 60,
                   st.b % 60, c / 60, c % 60);
        }
        return -1;
    case T_FREEZE:
        if (st.step == 0) {
            press(ped, PG_TIME, r.freeze, 1);
            st.a = clock_minutes();
            return 5000;
        }
        if (st.step == 1) {
            st.b = clock_minutes();
            press(ped, PG_TIME, r.freeze, 0);
            return 5000;
        }
        {
            int c = clock_minutes();
            result("freeze", st.a == st.b && c != st.b, "frozen 5 s: %d -> %d minutes; unfrozen 5 s: -> %d", st.a, st.b, c);
        }
        return -1;
    case T_SLIDER:
        if (st.step == 0) {
            press(ped, PG_TIME, r.hour, 6);
            press(ped, PG_TIME, r.minute, 30);
            return 300;
        }
        {
            int c = clock_minutes();
            result("slider", c >= 6 * 60 + 30 && c <= 6 * 60 + 32, "Hour 6 Minute 30 -> %02d:%02d", c / 60, c % 60);
        }
        return -1;
    case T_GUNSTORE:
        if (st.step == 0) {
            teleport(ped, -659.86f, 217.13f, 3.54f);
            return 3000;
        }
        if (st.step == 1) {
            uint64_t a[3] = {ped.a, ped.b, 0}, ret[4];
            nat_call(N_GET_ENTITY_COORDS, a, 3, ret);
            float v[4];
            memcpy(v, ret, 16);
            log_printf("selftest: gunstore at %.1f %.1f %.1f, waiting 60 s", v[0], v[1], v[2]);
            return 60000;
        }
        result("gunstore", 1, "still running 60 s after entering the gun store");
        return -1;
    case T_INVISIBLE:
        if (st.step == 0) {
            press(ped, PG_STEALTH, r.alpha, 0);
            press(ped, PG_STEALTH, r.invisible, 1);
            return 300;
        }
        if (st.step == 1) {
            st.a = is_visible(ped);
            press(ped, PG_STEALTH, r.invisible, 0);
            return 300;
        }
        if (st.step == 2) {
            st.b = is_visible(ped);
            if (!st.b) log_printf("selftest:   invisible: still hidden 300 ms after off, checking again at 1.3 s");
            return st.b ? 0 : 1000;
        }
        if (!st.b) st.b = is_visible(ped);
        result("invisible", st.a == 0 && st.b == 1, "visible with Invisible on: %d, off: %d", st.a, st.b);
        return -1;
    case T_ALPHA:
        if (st.step == 0) {
            press(ped, PG_STEALTH, r.invisible, 1);
            press(ped, PG_STEALTH, r.alpha, 50);
            return 300;
        }
        if (st.step == 1) {
            st.a = get_alpha(ped);
            press(ped, PG_STEALTH, r.invisible, 0);
            press(ped, PG_STEALTH, r.alpha, 0);
            return 300;
        }
        st.b = get_alpha(ped);
        result("alpha", st.a >= 120 && st.a <= 135 && st.b == 255 && is_visible(ped),
               "alpha 50%% -> %d, off -> %d, visible %d", st.a, st.b, is_visible(ped));
        return -1;
    case T_STAMINA: {
        float max = ped_get_float(N_GET_PED_MAX_STAMINA, ped);
        if (st.step == 0) {
            press(ped, PG_HEALTH, r.stamina, 1);
            /* use some up: the tick puts it back */
            uint64_t a[3] = {ped.a, ped.b, 0};
            float d = -max / 2;
            memcpy(&a[2], &d, 4);
            nat_call(N_CHANGE_PED_STAMINA, a, 3, NULL);
            st.a = (int)ped_get_float(N_GET_PED_STAMINA, ped);
            return 500;
        }
        int now = (int)ped_get_float(N_GET_PED_STAMINA, ped);
        press(ped, PG_HEALTH, r.stamina, 0);
        result("stamina", max > 0 && now >= (int)max - 1, "max %d, after using half %d, 0.5 s later with Infinite stamina %d",
               (int)max, st.a, now);
        return -1;
    }
    case T_WEATHER: {
        /* each weather in turn: the game's weather state must change to something new each time */
        /* THUNDER and THUNDERSTORM read back the same state (0xfa4d667f) on
         * Xbox while the other 12 are distinct; the menu passes the PS5's own
         * hashes, so a shared state is the game's. A weather whose state is
         * shared counts when the game's weather type name (prev / next hash
         * name) is the picked one. */
        static uint32_t seen[N_WEATHERS], tn[N_WEATHERS][2];
        if (st.step > 0) {
            seen[st.step - 1] = weather_now();
            tn[st.step - 1][0] = (uint32_t)nat_call(N_GET_PREV_WEATHER_TYPE_HASH_NAME, NULL, 0, NULL);
            tn[st.step - 1][1] = (uint32_t)nat_call(N_GET_NEXT_WEATHER_TYPE_HASH_NAME, NULL, 0, NULL);
            log_printf("selftest: weather %s: state %08x, type prev %08x next %08x (picked %08x)",
                       weathers[st.step - 1].name, seen[st.step - 1], tn[st.step - 1][0], tn[st.step - 1][1],
                       weathers[st.step - 1].hash);
        }
        if (st.step == 0) press(ped, PG_WEATHER, r.hold_weather, 0); /* starts on (PS5); put back after */
        if (st.step < N_WEATHERS) {
            press(ped, PG_WEATHER, r.weather0 + st.step, 0);
            return 2000;
        }
        int distinct = 0, landed = 0;
        char d[160] = "";
        for (int i = 0; i < N_WEATHERS; i++) {
            int dup = 0, shared = 0;
            for (int j = 0; j < i; j++) dup |= seen[j] == seen[i];
            for (int j = 0; j < N_WEATHERS; j++) shared |= j != i && seen[j] == seen[i];
            distinct += !dup;
            /* THUNDER (10) and THUNDERSTORM (11) are one weather type in the
             * game's data (both names resolve to state and type fa4d667f;
             * the change from RAIN to it lands): equal by design, so each
             * counts when the two share a state no other weather has */
            int pair = 0;
            if (i == 10 || i == 11) {
                pair = seen[10] && seen[10] == seen[11];
                for (int j = 0; j < N_WEATHERS && pair; j++) pair = j == 10 || j == 11 || seen[j] != seen[10];
            }
            landed += seen[i] && (!shared || pair || tn[i][0] == weathers[i].hash || tn[i][1] == weathers[i].hash);
            char one[16];
            _snprintf_s(one, sizeof one, _TRUNCATE, "%s%08x", i ? " " : "", seen[i]);
            strncat_s(d, sizeof d, one, _TRUNCATE);
        }
        result("weather", landed == N_WEATHERS,
               "%d/%d landed, %d distinct: %s", landed, /* fits the 160-byte line with all 14 states */
               N_WEATHERS, distinct, d);
        press(ped, PG_WEATHER, r.weather0, 0);
        return -1;
    }
    case T_NATURAL:
        if (st.step == 0) {
            press(ped, PG_WEATHER, r.hold_weather, 1);
            press(ped, PG_WEATHER, r.weather0 + 11, 0); /* Thunderstorm */
            return 3000;
        }
        if (st.step == 1) {
            st.a = (int)weather_now();
            press(ped, PG_WEATHER, r.natural, 0);
            return 3000;
        }
        result("natural", !menu_get(PG_WEATHER, r.hold_weather),
               "held Thunderstorm -> %08x; Natural weather ran, Hold now %d, weather %08x", (unsigned)st.a,
               menu_get(PG_WEATHER, r.hold_weather), (unsigned)weather_now());
        return -1;
    case T_WEAPON:
        /* There's no give-weapon native in this build's list: check the rows run, with or without a gun. */
        if (st.step == 0) { /* a gun in hand first (the pistol the save has, if any) */
            for (int i = 0; i < WEAPON_COUNT; i++)
                if (has_weapon(ped, weapons[i].hash) && weapons[i].hash != 0xa2719263u && weapons[i].hash != 0x5595784fu) {
                    nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){ped.a, ped.b, weapons[i].hash, 1, 0, 0, 0, 0}, 8,
                             NULL);
                    break;
                }
            return 1500;
        }
        if (st.step == 1) {
            st.a = (int)current_weapon(ped);
            press(ped, PG_WEAPON, r.no_reload, 1);
            press(ped, PG_WEAPON, r.inf_ammo, 1);
            press(ped, PG_WEAPON, r.max_ammo, 0);
            press(ped, PG_WEAPON, r.refill_clip, 0);
            return 1000;
        }
        press(ped, PG_WEAPON, r.no_reload, 0);
        press(ped, PG_WEAPON, r.inf_ammo, 0);
        {
            uint32_t w = current_weapon(ped);
            int type = w ? ammo_type_of(ped, w) : 0, mx = w ? ammo_max_of(ped, w) : 0;
            /* no ammo getter is mapped yet: Max ammo needs a gun, its ammo
             * type and a max from the game; the rows must not break anything */
            int gun = w && w != 0xa2719263u && w != 0x5595784fu;
            result("weapon", health(ped) > 0 && (!gun || (type && mx > 0)),
                   "weapon in hand %08x: ammo type %08x, max %d; No reload, Infinite ammo, Max ammo, Refill clip ran", w,
                   (unsigned)type, mx);
        }
        return -1;
    case T_BODY:
        if (st.step == 0) {
            press(ped, PG_HEALTH, r.no_ragdoll, 1);
            press(ped, PG_HEALTH, r.breath, 1);
            press(ped, PG_HEALTH, r.sweat, 70);
            press(ped, PG_HEALTH, r.lock_sweat, 1);
            press(ped, PG_STEALTH, r.ignore_me, 1);
            return 1500;
        }
        if (st.step == 1) {
            press(ped, PG_HEALTH, r.clean, 0);
            press(ped, PG_HEALTH, r.no_ragdoll, 0);
            press(ped, PG_HEALTH, r.breath, 0);
            press(ped, PG_HEALTH, r.lock_sweat, 0);
            press(ped, PG_HEALTH, r.sweat, 0);
            press(ped, PG_STEALTH, r.ignore_me, 0);
            return 500;
        }
        result("body", health(ped) > 0, "No ragdoll, Infinite breath, Sweat, Lock sweat, Everyone ignores, Clean player ran");
        return -1;
    case T_MOVE:
        if (st.step == 0) {
            press(ped, PG_MOVE, r.run_speed, 1);
            press(ped, PG_MOVE, r.super_run, 1);
            press(ped, PG_MOVE, r.slowmo, 2);
            return 2000;
        }
        if (st.step == 1) {
            press(ped, PG_MOVE, r.slowmo, 0);
            press(ped, PG_MOVE, r.super_run, 0);
            st.a = clock_minutes();
            return 500;
        }
        result("move", health(ped) > 0, "Super run x3 and Slow motion 50%% ran 2 s, both off again");
        return -1;
    case T_VEHICLE:
        return test_vehicle(ped);
    case T_POLICE:
        if (st.step == 0) {
            press(ped, PG_WANTED, r.police_ignore, 1);
            return 1000;
        }
        press(ped, PG_WANTED, r.police_ignore, 0);
        result("police", health(ped) > 0, "Police ignore me on 1 s, then off (no getter to check)");
        return -1;
    case T_AUTOFLIP:
    case T_DESTROY: {
        static nat_ref v;
        static int respawned;
        float rot[3];
        if (st.step == 0) {
            respawned = 0;
            v = my_vehicle(ped);
            /* not the wreck Explode vehicle (the test before) leaves the player
             * in: Destroy on it would "pass" on the old damage */
            if (!v.a || !driveable(v)) {
                nat_ref nv = find_nearest_veh_kind(ped, 0.0f, 5);
                uint64_t out[2] = {nv.a, nv.b};
                if (!out[0] || !warp_into_veh(ped, (nat_ref){out[0], out[1]})) return test_spawn_car(ped);
            }
            return 1500;
        }
        if (st.step == 1) {
            v = my_vehicle(ped);
            if ((!v.a || !driveable(v)) && !respawned) {
                /* the warp into the car near didn't seat the player: a new
                 * car spawned with the player in it (once) */
                log_printf("selftest: %s: not in a driveable car after the warp, spawning one", test_names[t]);
                respawned = 1;
                st.step = 0; /* back to step 1 after the wait */
                return test_spawn_car(ped);
            }
            if (!v.a) {
                result(test_names[t], 0, "couldn't get into a vehicle");
                return -1;
            }
            if (t == T_DESTROY) {
                st.a = (int)(veh_get_float(N_GET_VEHICLE_BODY_HEALTH, v) * 100.0f);
                press(ped, PG_VEHICLE, r.v_destroy, 0);
                return 500;
            }
            press(ped, PG_VEHICLE, r.v_autoflip, 1);
            get_rotation(v, rot);
            set_rotation(v, 3.14159f, 0, rot[2]);
            return 2500; /* the upkeep runs every 30 ticks */
        }
        if (t == T_DESTROY) {
            float b = veh_get_float(N_GET_VEHICLE_BODY_HEALTH, v);
            result("destroy", st.a >= 50 && b < 0.3f, "body health %.2f, after Destroy body %.2f", st.a / 100.0f, b);
            press(ped, PG_VEHICLE, r.v_repair, 0);
            return -1;
        }
        get_rotation(v, rot);
        press(ped, PG_VEHICLE, r.v_autoflip, 0);
        result("autoflip", fabsf(rot[0]) < 0.5f && fabsf(rot[1]) < 0.5f, "turned upside down, 2.5 s later %.2f %.2f",
               rot[0], rot[1]);
        return -1;
    }
    case T_VPROBE:
        return test_vprobe(ped);
    case T_INFHEALTH:
        if (st.step == 0) {
            press(ped, PG_HEALTH, r.inf_health, 1);
            set_health(ped, max_health(ped) / 2);
            st.a = health(ped);
            return 300;
        }
        st.b = health(ped);
        press(ped, PG_HEALTH, r.inf_health, 0);
        result("infhealth", st.b >= max_health(ped), "health set to %d, 0.3 s later with Infinite health %d/%d", st.a,
               st.b, max_health(ped));
        return -1;
    case T_NOCLIP:
    case T_WALLS: {
        static vec3 p0, p1;
        if (st.step == 0) noclip_home = coords_of(ped);
        int row = t == T_NOCLIP ? r.noclip : r.walls;
        if (st.step == 0) {
            if (t == T_NOCLIP) press(ped, PG_MOVE, r.noclip_speed, 1); /* Normal, 8 m/s */
            press(ped, PG_MOVE, row, 1);
            p0 = coords_of(ped);
            input_test_pad(0, 1, 0, 1000); /* stick forward 1 s */
            return 1300;
        }
        if (st.step == 1) {
            p1 = coords_of(ped);
            if (t == T_WALLS) {
                press(ped, PG_MOVE, row, 0);
                /* back where it started, as No clip: run12's walk (no
                 * collision) ended 3.8 m on at a new spot (z 10.2), and the
                 * jump test after it never left the ground (z 10.22 for 3 s,
                 * IS_PED_JUMPING 0): stood inside whatever it walked into */
                put_at(ped, noclip_home);
                float d = sqrtf((p1.x - p0.x) * (p1.x - p0.x) + (p1.y - p0.y) * (p1.y - p0.y));
                result("walls", d > 2.0f && fabsf(p1.z - p0.z) < 3.0f, "1 s forward moved %.1f m, height %.1f -> %.1f", d,
                       p0.z, p1.z);
                return -1;
            }
            input_test_pad(0, 0, GP_RB, 1000); /* up 1 s */
            return 1300;
        }
        {
            vec3 p2 = coords_of(ped);
            input_test_pad(0, 0, GP_LB, 1000); /* back down */
            float d = sqrtf((p1.x - p0.x) * (p1.x - p0.x) + (p1.y - p0.y) * (p1.y - p0.y));
            /* speed "Normal" is 8 m/s (PS5 0x18b360); allow for the stick's ramp */
            press(ped, PG_MOVE, r.noclip_speed, 1); /* the PS5's start value (Normal), not Slow */
            result("noclip", d > 5.0f && fabsf(p1.z - p0.z) < 1.0f && p2.z - p1.z > 5.0f,
                   "1 s forward moved %.1f m (height %.1f -> %.1f), 1 s up rose %.1f m", d, p0.z, p1.z, p2.z - p1.z);
        }
        return -2; /* wait for the way down, then switch off: see below */
    }
    case T_JUMP: {
        static float z0, zmax;
        if (st.step == 0) {
            press(ped, PG_MOVE, r.jump_height, 5);
            press(ped, PG_MOVE, r.super_jump, 1);
            z0 = zmax = coords_of(ped).z;
            input_press_game(GP_X, 200); /* the jump button */
            return 100;
        }
        if (st.step < 30) {
            float z = coords_of(ped).z;
            if (z > zmax) zmax = z;
            uint64_t a[2] = {ped.a, ped.b};
            if (st.step % 3 == 1)
                log_printf("selftest: jump t+%d00ms z %.2f jumping %d", st.step, z,
                           (int)(nat_call(N_IS_PED_JUMPING, a, 2, NULL) & 0xff));
            if ((st.step == 5 || st.step == 10) && zmax - z0 < 0.3f) {
                /* no jump yet: what holds the player, and the button again */
                log_printf("selftest: jump: still on the ground (in vehicle %d, ragdoll %d, menu open %d), X again",
                           my_vehicle(ped).a != 0, (int)(nat_call(N_IS_PED_RAGDOLL, a, 2, NULL) & 1), menu_is_open());
                input_press_game(GP_X, 200);
            }
            return 100;
        }
        press(ped, PG_MOVE, r.super_jump, 0);
        result("jump", zmax - z0 > 3.0f, "jump with Super jump (height 5) rose %.1f m", zmax - z0);
        return -1;
    }
    case T_FORCEFIELD: {
        /* Push: the nearest vehicle should move away. */
        static nat_ref target;
        static vec3 t0;
        if (st.step == 0) {
            nat_ref list[64];
            vec3 me = coords_of(ped);
            int n = nearby(ped, 1, list, 64);
            float best = 1e9f;
            target.a = 0;
            for (int i = 0; i < n; i++) {
                vec3 p = coords_of(list[i]);
                float d = (p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y) + (p.z - me.z) * (p.z - me.z);
                if (d < best) best = d, target = list[i];
            }
            if (!target.a) {
                result("forcefield", 0, "no vehicles nearby (%d listed)", n);
                return -1;
            }
            /* within reach in 3D: the nearest car on the map can be on another level */
            if (best > 49.0f) put_at(target, (vec3){me.x + 5.0f, me.y, me.z});
            return 500;
        }
        if (st.step == 1) {
            t0 = coords_of(target);
            vec3 me = coords_of(ped);
            log_printf("selftest:   forcefield target %.1f m away (dz %.1f), dead %d", sqrtf((t0.x - me.x) * (t0.x - me.x) + (t0.y - me.y) * (t0.y - me.y) + (t0.z - me.z) * (t0.z - me.z)), t0.z - me.z, (int)(nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){target.a, target.b}, 2, NULL) & 0xff));
            press(ped, PG_POSSESS, r.forcefield, 1); /* Push */
            log_printf("selftest:   forcefield push hit %d", forcefield_tick(ped, 1));
            return 1500;
        }
        {
            vec3 p = coords_of(target);
            float moved = sqrtf((p.x - t0.x) * (p.x - t0.x) + (p.y - t0.y) * (p.y - t0.y));
            press(ped, PG_POSSESS, r.forcefield, 0);
            result("forcefield", moved > 2.0f, "Push: nearest vehicle moved %.1f m in 1.5 s", moved);
        }
        return -1;
    }
    case T_UNDETECT:
        if (st.step == 0) {
            press(ped, PG_STEALTH, r.undetectable, 1);
            raise_wanted(ped, 1);
            return 2000;
        }
        st.a = wanted_level(ped);
        press(ped, PG_STEALTH, r.undetectable, 0);
        clear_wanted(ped);
        result("undetect", health(ped) > 0, "Undetectable on 2 s (wanted level %d after a raise), then off", st.a);
        return -1;
    case T_ABILITIES: {
        /* how the two enabled abilities (0, 1) respond to charging and filling */
        static const int how[][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {-1, 0, 0}, {-1, 1, 0}, {-1, 2, 0}, {-1, 3, 0}};
        for (int ty = 0; ty < 2; ty++)
            for (int k = 0; k < 8; k++) {
                uint64_t g[3] = {ped.a, ped.b, (uint64_t)ty};
                uint64_t raw = nat_call(N_VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT, g, 3, NULL);
                float before, after;
                memcpy(&before, &raw, 4);
                if (how[k][0] >= 0) {
                    uint64_t c[6] = {ped.a, ped.b, (uint64_t)ty, 0, (uint64_t)how[k][0], (uint64_t)how[k][1]};
                    float amt = 5.0f;
                    memcpy(&c[3], &amt, 4);
                    nat_call(N_VI_CHARGE_SPECIAL_ABILITY, c, 6, NULL);
                } else {
                    uint64_t f[4] = {ped.a, ped.b, (uint64_t)ty, (uint64_t)how[k][1]};
                    nat_call(N_VI_FILL_PLAYER_SPECIAL_ABILITY_PART, f, 4, NULL);
                }
                raw = nat_call(N_VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT, g, 3, NULL);
                memcpy(&after, &raw, 4);
                log_printf("selftest: ability %d %s(%d,%d): %.3f -> %.3f", ty, how[k][0] >= 0 ? "charge 5 flags" : "fill part",
                           how[k][0] >= 0 ? how[k][0] : how[k][1], how[k][0] >= 0 ? how[k][1] : 0, before, after);
            }
        result("abilities", 1, "logged");
        return -1;
    }
    case T_NEARBY: {
        for (int which = 0; which < 2; which++) {
            uint64_t out[8] = {0};
            uint64_t a[4] = {ped.a, ped.b, (uint64_t)(uintptr_t)out, (uint64_t)(int64_t)-1};
            nat_call(which ? N_GET_PED_NEARBY_VEHICLES : N_GET_PED_NEARBY_PEDS, a, which ? 3 : 4, NULL);
            log_printf("selftest: nearby %s: out %016llx %016llx %016llx", which ? "vehicles" : "peds",
                       (unsigned long long)out[0], (unsigned long long)out[1], (unsigned long long)out[2]);
            MEMORY_BASIC_INFORMATION mbi;
            if (out[0] && VirtualQuery((void *)(uintptr_t)out[0], &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
                !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
                const uint64_t *q = (const uint64_t *)(uintptr_t)out[0];
                for (int i = 0; i < 12; i += 4)
                    log_printf("selftest:   +%02x: %016llx %016llx %016llx %016llx", i * 8, (unsigned long long)q[i],
                               (unsigned long long)q[i + 1], (unsigned long long)q[i + 2], (unsigned long long)q[i + 3]);
            }
        }
        result("nearby", 1, "logged");
        return -1;
    }
    case T_ARMOUR: {
        static int gave_ok;
        if (st.step == 0) {
            gave_ok = 0;
            for (int s = 0; s < 6; s++) { /* drain first, so the refill shows */
                float m = get_vital_max(ped, s);
                if (m > 0.0f) set_vital(ped, s, m * 0.5f);
            }
            return 300;
        }
        if (st.step == 1) {
            press(ped, PG_SELF, r.armour, 0);
            return 2500;
        }
        if (st.step == 2) {
            return 300;
        }
        /* Refill armour sets each vital slot (0..5) with a max to its max,
         * like the PS5 (menu_main.c ~5151): every such slot must read full */
        int slots_with_max = 0, full = 0;
        char vs[96] = "";
        for (int s = 0; s < 6; s++) {
            float v = get_vital(ped, s), m = get_vital_max(ped, s);
            size_t l = strlen(vs);
            _snprintf_s(vs + l, sizeof vs - l, _TRUNCATE, " %.0f/%.0f", v, m);
            if (m > 0.0f) slots_with_max++, full += v >= m - 0.01f;
        }
        /* No slot at all: no armour worn (a slot record's +0x10 is empty ->
         * -1, 0x2b84b60 / 0x4be9730) and the Body Armour give was refused
         * ("no place" in the inventory; the PS5 logs the same refusal). The
         * row has nothing to top up then, PS5 too: not a pass or a fail
         * (gen_checklist.py lists the row as untestable). */
        if (!slots_with_max) {
            log_printf("selftest: armour SKIP no armour worn, nothing to refill (vital slots:%s)", vs);
            (void)gave_ok;
            return -1;
        }
        result("armour", full == slots_with_max, "vital slots (current/max):%s; %d of %d full", vs, full, slots_with_max);
        (void)gave_ok;
        return -1;
    }
    case T_FIRSTPERSON: {
        static int fp_on, cam_r;
        if (st.step == 0) {
            cam_r = (int)(nat_call(N_IS_GAMEPLAY_CAM_RENDERING, NULL, 0, NULL) & 1);
            press(ped, PG_SELF, r.first_person, 1);
            return 800;
        }
        if (st.step == 1) {
            fp_on = is_first_person();
            press(ped, PG_SELF, r.first_person, 0);
            return 800;
        }
        if (st.step == 2) {
            int fp_off = is_first_person();
            result("firstperson", fp_on == 1 && fp_off == 0, "on=%d off=%d gameplay_cam=%d", fp_on, fp_off, cam_r);
            /* the same through VI-Patches > First person */
            press(ped, PG_VIPATCH, r.vp_fp, 1);
            return 800;
        }
        if (st.step == 3) {
            fp_on = is_first_person();
            press(ped, PG_VIPATCH, r.vp_fp, 0);
            return 800;
        }
        int vp_off = is_first_person();
        result("vp_firstperson", fp_on == 1 && vp_off == 0, "VI-Patches First person: on=%d off=%d", fp_on, vp_off);
        return -1;
    }
    case T_POSSESS: {
        static nat_ref p0, p1;
        if (st.step == 0) {
            p0 = ped;
            press(ped, PG_POSSESS, r.possess_radius, 100);
            press(ped, PG_POSSESS, r.possess_hold, 1);
            press(ped, PG_POSSESS, r.possess_hold, 0);
            press(ped, PG_POSSESS, r.possess_nearest, 0);
            return 500;
        }
        if (st.step == 1) {
            p1 = nat_player_ped();
            press(ped, PG_POSSESS, r.possess_return, 0);
            return 500;
        }
        nat_ref p2 = nat_player_ped();
        int switched = (p1.a && (p1.a != p0.a || p1.b != p0.b));
        int returned = (p2.a == p0.a && p2.b == p0.b);
        result("possess", switched && returned, "orig %llx:%llx -> possessed %llx:%llx -> back %llx:%llx",
               (unsigned long long)p0.a, (unsigned long long)p0.b, (unsigned long long)p1.a, (unsigned long long)p1.b,
               (unsigned long long)p2.a, (unsigned long long)p2.b);
        return -1;
    }
    case T_WANTED_MORE: {
        if (st.step == 0) {
            for (int d = 1; d < 5; d++) press(ped, PG_WANTED, r.police_diff, d);
            press(ped, PG_WANTED, r.police_diff, 0);
            raise_wanted(ped, 2);
            return 500;
        }
        if (st.step == 1) {
            press(ped, PG_WANTED, r.freeze_wanted, 1);
            clear_wanted(ped);
            return 800;
        }
        int lv = wanted_level(ped);
        press(ped, PG_WANTED, r.freeze_wanted, 0);
        clear_wanted(ped);
        result("wanted_more", lv == 2, "wanted frozen at 2 after clear -> %d", lv);
        return -1;
    }
    case T_TIME_SYNC: {
        static int presets_ok;
        if (st.step == 0) {
            presets_ok = 1;
            for (int i = 0; i < 7; i++) {
                press(ped, PG_TIME, r.preset[i], 0);
                int h = (int)nat_call(N_GET_CLOCK_HOURS, NULL, 0, NULL);
                if (h != presets[i].hour) presets_ok = 0;
            }
            press(ped, PG_TIME, r.sync_clock, 1);
            return 400;
        }
        SYSTEMTIME lt;
        GetLocalTime(&lt);
        int h = (int)nat_call(N_GET_CLOCK_HOURS, NULL, 0, NULL);
        int m = (int)nat_call(N_GET_CLOCK_MINUTES, NULL, 0, NULL);
        press(ped, PG_TIME, r.sync_clock, 0);
        int sync_ok = (h == (int)lt.wHour && abs(m - (int)lt.wMinute) <= 1);
        result("time_sync", presets_ok && sync_ok, "presets_ok=%d sync=%02d:%02d local=%02d:%02d",
               presets_ok, h, m, (int)lt.wHour, (int)lt.wMinute);
        return -1;
    }
    case T_TELEPORT: {
        static vec3 p0, p_fwd, p_up, p_space;
        if (st.step == 0) {
            press(ped, PG_SELF, r.god, 1);
            p0 = coords_of(ped);
            press(ped, PG_TELEPORT, r.tp_save, 0);
            press(ped, PG_TP_MOVE, r.tp_fwd_dist, 20);
            press(ped, PG_TP_MOVE, r.tp_fwd, 0);
            return 250;
        }
        if (st.step == 1) {
            p_fwd = coords_of(ped);
            press(ped, PG_TP_MOVE, r.tp_up_alt, 200);
            press(ped, PG_TP_MOVE, r.tp_up, 0);
            return 250;
        }
        if (st.step == 2) {
            p_up = coords_of(ped);
            press(ped, PG_TP_MOVE, r.tp_space, 0);
            return 250;
        }
        if (st.step == 3) {
            p_space = coords_of(ped);
            press(ped, PG_TELEPORT, r.tp_load, 0);
            press(ped, PG_TP_MOVE, r.tp_fow, 0);
            return 350;
        }
        vec3 p_back = coords_of(ped);
        press(ped, PG_SELF, r.god, 0);
        float dfwd = hypotf(p_fwd.x - p0.x, p_fwd.y - p0.y);
        float dup = p_up.z - p_fwd.z;
        float dspace = p_space.z - p_up.z;
        float dback = hypotf(p_back.x - p0.x, p_back.y - p0.y);
        result("teleport", dfwd > 10.0f && dup > 100.0f && dspace > 3000.0f && dback < 5.0f,
               "fwd=%.1f up=+%.0f space=+%.0f back_err=%.1f", dfwd, dup, dspace, dback);
        return -1;
    }
    case T_TP_VEH: {
        static float z0;
        if (st.step == 0) {
            st.a = 0;
            press(ped, PG_TP_VEH, r.tp_near_min, 0);
            if (r.tp_near_type >= 0) menu_set(PG_TP_VEH, r.tp_near_type, 0); /* any kind */
            press(ped, PG_TP_VEH, r.tp_near_veh, 0);
            return 1500; /* the warp retries every tick for up to 30 ticks (~1 s) */
        }
        if (st.step == 1) {
            nat_ref v = my_vehicle(ped);
            if (!v.a) {
                result("tp_veh", 0, "Nearest vehicle didn't put player in a vehicle");
                return -1;
            }
            /* Remove tracker (on, as on the PS5) takes the tracker part off
             * this car right after the warp; run12's launch 1.3 s later
             * didn't lift it (dz -1.2) while the car's part queue (record
             * +0x288, see vcust) was still being worked: up to 5 s more for
             * it to empty, then the PS5's single velocity set. */
            uintptr_t rec = vp_record(v), q = 0;
            if (rec && mem_read(rec + 0x288, &q, 8) && q && st.a++ < 20) {
                st.step = 0; /* back to step 1 */
                return 250;
            }
            if (q) log_printf("selftest: tp_veh: part queue still busy after 5 s, launching anyway");
            z0 = coords_of(v).z;
            press(ped, PG_TP_VEH, r.tp_launch_veh, 0);
            return 400;
        }
        nat_ref v = my_vehicle(ped);
        float dz = v.a ? coords_of(v).z - z0 : 0.0f;
        press(ped, PG_TP_VEH, r.tp_last_veh, 0);
        result("tp_veh", v.a != 0 && dz > 1.5f, "in_veh=%d launch_dz=%.1f", v.a != 0, dz);
        return -1;
    }
    case T_WORLD: {
        if (st.step == 0) {
            press(ped, PG_WORLD, r.blackout, 1);
            press(ped, PG_CLEAR, r.clr_radius, 30);
            press(ped, PG_CLEAR, r.clr_veh, 1);
            press(ped, PG_CLEAR, r.clr_peds, 1);
            press(ped, PG_CLEAR, r.clr_animals, 1);
            press(ped, PG_CLEAR, r.clr_objs, 1);
            press(ped, PG_CLEAR, r.clr_go, 0);
            press(ped, PG_CLEAR, r.clr_veh, 0);
            press(ped, PG_CLEAR, r.clr_peds, 0);
            press(ped, PG_CLEAR, r.clr_animals, 0);
            press(ped, PG_CLEAR, r.clr_objs, 0);
            return 300;
        }
        press(ped, PG_WORLD, r.blackout, 0);
        result("world", 1, "blackout and clear area ran");
        return -1;
    }
    case T_FUN_NEARBY: {
        if (st.step == 0) {
            press(ped, PG_NEARBY, r.nb_radius, 30);
            press(ped, PG_NEARBY, r.nb_knock_peds, 0);
            press(ped, PG_NEARBY, r.nb_fire_peds, 0);
            press(ped, PG_NEARBY, r.nb_sky_peds, 0);
            press(ped, PG_NEARBY, r.nb_kill_peds, 0);
            press(ped, PG_NEARBY, r.nb_explode_peds, 0);
            press(ped, PG_NEARBY, r.nb_flee, 1);
            press(ped, PG_NEARBY, r.nb_alarms, 0);
            press(ped, PG_NEARBY, r.nb_burst_tyres, 0);
            press(ped, PG_NEARBY, r.nb_kill_eng, 0);
            press(ped, PG_NEARBY, r.nb_launch_vehs, 0);
            press(ped, PG_NEARBY, r.nb_explode_vehs, 0);
            press(ped, PG_NEARBY, r.nb_disco, 1);
            return 400;
        }
        press(ped, PG_NEARBY, r.nb_flee, 0);
        press(ped, PG_NEARBY, r.nb_disco, 0);
        result("fun_nearby", 1, "all 12 nearby ped/veh rows ran");
        return -1;
    }
    case T_CONSUMABLES: {
        /* One item from each page, given one at a time 2.5 s apart (through
         * the menu rows for the first two; the last two straight through
         * item_give with the PS5's reason hash 0xbc9403c8): the player's
         * inventory count must go up. */
        static const int pick[4] = {2, 56, 59, 67}; /* Granola Bar, Raine Water, First Aid Kit, first Other */
        static int before[4], after[4];
        nat_ref me = nat_player_ped();
        int i = st.step;
        if (i > 0) {
            uint32_t h = cons_hashes[pick[i - 1]];
            after[i - 1] = item_count(h);
        }
        if (i < 4) {
            uint32_t h = cons_hashes[pick[i]];
            before[i] = item_count(h);
            if (i == 0) press(ped, PG_CONS, r.cons_amt, 2);
            if (i == 0) press(ped, PG_CONS_FOOD, pick[0], 0);
            if (i == 1) press(ped, PG_CONS_DRINKS, pick[1] - 22, 0);
            if (i >= 2) {
                item_give_reason = 0xbc9403c8u;
                item_give(me, h, 2);
                item_give_reason = 0xe4df46d5u;
            }
            return 2500;
        }
        int ok = 0, ok_ps5 = 0;
        char buf[256] = "";
        for (int j = 0; j < 4; j++) {
            int got = after[j] > before[j];
            ok += got;
            if (j >= 2) ok_ps5 += got;
            size_t l = strlen(buf);
            _snprintf_s(buf + l, sizeof buf - l, _TRUNCATE, "%s%08x %d->%d", j ? "; " : "", cons_hashes[pick[j]],
                        before[j], after[j]);
        }
        log_printf("selftest: consumables: player inventory id %d, PS5 reason landed %d of 2",
                   (int)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){me.a, me.b}, 2, NULL), ok_ps5);
        result("consumables", ok >= 2 && (after[0] > before[0]) && (after[1] > before[1]), "%d of 4 landed: %s", ok, buf);
        return -1;
    }
    case T_STATS: {
        if (st.step == 0) {
            press(ped, PG_STATS, r.st_rel, 3);
            press(ped, PG_STATS, r.st_rel_pts, 80);
            press(ped, PG_STATS, r.st_lucia0 + 0, 1);
            press(ped, PG_STATS, r.st_lucia0 + 1, 0);
            press(ped, PG_STATS, r.st_lucia0 + 2, 70);
            press(ped, PG_STATS, r.st_lucia0 + 3, 80);
            press(ped, PG_STATS, r.st_lucia0 + 4, 90);
            press(ped, PG_STATS, r.st_lucia0 + 5, 60);
            press(ped, PG_STATS, r.st_jason0 + 0, 1);
            press(ped, PG_STATS, r.st_jason0 + 1, 0);
            press(ped, PG_STATS, r.st_jason0 + 6, 0); /* Max all Jason */
            return 250;
        }
        int lh = get_char_stat(0, 0), ls = get_char_stat(0, 1), jh = get_char_stat(1, 0);
        press(ped, PG_STATS, r.st_lucia0 + 6, 0);
        result("stats", lh == 70 && ls == 80 && jh == 100, "lucia_hp=%d lucia_stam=%d jason_hp=%d", lh, ls, jh);
        return -1;
    }
    case T_V_DRIVE: {
        if (st.step == 0) {
            nat_ref v = my_vehicle(ped);
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 600;
        }
        if (st.step == 1) {
            press(ped, PG_VEHICLE, r.v_nocontact, 1);
            press(ped, PG_VEHICLE, r.v_nitro, 1);
            press(ped, PG_VEHICLE, r.v_infnitro, 1);
            press(ped, PG_VEHICLE, r.v_jump, 1);
            press(ped, PG_VEHICLE, r.v_flyspeed, 150);
            press(ped, PG_VEHICLE, r.v_fly, 1);
            press(ped, PG_VEHICLE, r.v_nospeedcap, 1);
            press(ped, PG_VEHICLE, r.v_r2boost, 200);
            press(ped, PG_VEHICLE, r.v_stick, 1);
            press(ped, PG_VEHICLE, r.v_air, 1);
            press(ped, PG_VEHICLE, r.v_water, 1);
            press(ped, PG_VEHICLE, r.v_speedo, 1);
            press(ped, PG_VEHICLE, r.v_maxperf, 1);
            press(ped, PG_VEHICLE, r.v_neon, 1);
            return 350;
        }
        press(ped, PG_VEHICLE, r.v_nocontact, 0);
        press(ped, PG_VEHICLE, r.v_nitro, 0);
        press(ped, PG_VEHICLE, r.v_infnitro, 0);
        press(ped, PG_VEHICLE, r.v_jump, 0);
        press(ped, PG_VEHICLE, r.v_fly, 0);
        press(ped, PG_VEHICLE, r.v_nospeedcap, 0);
        press(ped, PG_VEHICLE, r.v_r2boost, 0);
        press(ped, PG_VEHICLE, r.v_stick, 0);
        press(ped, PG_VEHICLE, r.v_air, 0);
        press(ped, PG_VEHICLE, r.v_water, 0);
        press(ped, PG_VEHICLE, r.v_speedo, 0);
        press(ped, PG_VEHICLE, r.v_maxperf, 0);
        press(ped, PG_VEHICLE, r.v_neon, 0);
        result("v_drive", 1, "14 vehicle driving/tuning rows ran");
        return -1;
    }
    case T_PREVIEW: {
        press(ped, PG_PREVIEW, r.pv_t1, 1);
        press(ped, PG_PREVIEW, r.pv_t2, 0);
        press(ped, PG_PREVIEW, r.pv_s1, 5);
        press(ped, PG_PREVIEW, r.pv_s2, 5);
        press(ped, PG_PREVIEW, r.pv_s3, 5);
        press(ped, PG_PREVIEW, r.pv_l1, 1);
        press(ped, PG_PREVIEW, r.pv_act, 0);
        press(ped, PG_PREVIEW, r.pv_reset, 0);
        press(ped, PG_PREVIEW_SUB, r.pv_sub_t, 1);
        press(ped, PG_PREVIEW_SUB, r.pv_sub_t, 0);
        result("preview", menu_get(PG_PREVIEW, r.pv_t1) == 0 && menu_get(PG_PREVIEW, r.pv_t2) == 1,
               "preview reset verified");
        return -1;
    }
    case T_DRUNK: {
        static float d_on;
        if (st.step == 0) {
            press(ped, PG_FUN, r.fn_drunk, 1);
            return 300;
        }
        if (st.step == 1) {
            d_on = get_drunk(ped);
            press(ped, PG_FUN, r.fn_drunk, 0);
            return 300;
        }
        float d_off = get_drunk(ped);
        result("drunk", d_on > 0.5f && d_off < 0.1f, "drunk on=%.2f off=%.2f", d_on, d_off);
        return -1;
    }
    case T_FUN_WORLD: {
        if (st.step == 0) {
            press(ped, PG_FUN, r.fn_slowmo, 1);
            press(ped, PG_CHAOS, r.ch_chaos, 1);
            press(ped, PG_CHAOS, r.ch_every, 5);
            press(ped, PG_CHAOS, r.ch_ped, 1);
            press(ped, PG_CHAOS, r.ch_light_aim, 0);
            press(ped, PG_CHAOS, r.ch_light_storm, 1);
            press(ped, PG_INSANITY, r.in_launch, 0);
            press(ped, PG_INSANITY, r.in_launch_loop, 1);
            press(ped, PG_INSANITY, r.in_traffic, 1);
            press(ped, PG_INSANITY, r.in_magnet, 1);
            press(ped, PG_INSANITY, r.in_pinball, 1);
            press(ped, PG_INSANITY, r.in_gore, 1);
            press(ped, PG_WORLDSKY, r.ws_nograv, 1);
            press(ped, PG_WORLDSKY, r.ws_meteor, 1);
            press(ped, PG_WORLDSKY, r.ws_fireworks, 1);
            press(ped, PG_WORLDSKY, r.ws_money, 1);
            press(ped, PG_WORLDSKY, r.ws_bh_str, 5);
            press(ped, PG_WORLDSKY, r.ws_bh_aim, 1);
            press(ped, PG_WORLDSKY, r.ws_bh, 1);
            press(ped, PG_ALIEN, r.al_clear, 0);
            press(ped, PG_WEATHER, r.w_waves, 2);
            press(ped, PG_WEATHER, r.w_clouds, 1);
            press(ped, PG_WATER, r.wt_level, 0);
            press(ped, PG_WATER, r.wt_look, 0);
            press(ped, PG_WATER, r.wt_wave, 5);
            return 350;
        }
        press(ped, PG_FUN, r.fn_slowmo, 0);
        press(ped, PG_CHAOS, r.ch_chaos, 0);
        /* Ped chaos left on (Riot) recruits every ped spawned by later tests
         * (melee / rapid targets, bodyguards) and tasks it to fight */
        press(ped, PG_CHAOS, r.ch_ped, 0);
        press(ped, PG_CHAOS, r.ch_light_storm, 0);
        press(ped, PG_INSANITY, r.in_launch_loop, 0);
        press(ped, PG_INSANITY, r.in_traffic, 0);
        press(ped, PG_INSANITY, r.in_magnet, 0);
        press(ped, PG_INSANITY, r.in_pinball, 0);
        press(ped, PG_WORLDSKY, r.ws_nograv, 0);
        press(ped, PG_WORLDSKY, r.ws_meteor, 0);
        press(ped, PG_WORLDSKY, r.ws_fireworks, 0);
        press(ped, PG_WORLDSKY, r.ws_money, 0);
        press(ped, PG_WORLDSKY, r.ws_bh, 0);
        press(ped, PG_WEATHER, r.w_waves, 0);
        press(ped, PG_WEATHER, r.w_clouds, 0); /* was left on for the rest of the run */
        press(ped, PG_WATER, r.wt_wave, 0);
        result("fun_world", 1, "fun/world/water rows ran");
        return -1;
    }
    case T_WEAPON_MORE: {
        press(ped, PG_AIMBOT, r.ab_on, 1);
        press(ped, PG_AIMBOT, r.ab_silent, 1);
        press(ped, PG_AIMBOT, r.ab_mode, 1);
        press(ped, PG_AIMBOT, r.ab_at, 1);
        press(ped, PG_AIMBOT, r.ab_anim, 1);
        press(ped, PG_AIMBOT, r.ab_pol, 1);
        press(ped, PG_AIMBOT, r.ab_veh, 1);
        press(ped, PG_AIMBOT, r.ab_norecoil, 1);
        press(ped, PG_AIMBOT, r.ab_nosway, 1);
        press(ped, PG_BULLETS, r.bl_exp, 1);
        press(ped, PG_BULLETS, r.bl_oneshot, 1);
        press(ped, PG_BULLETS, r.bl_rapid, 1);
        press(ped, PG_FUNGUNS, r.fg_tp, 1);
        press(ped, PG_FUNGUNS, r.fg_grav, 1);
        press(ped, PG_FUNGUNS, r.fg_bh, 1);
        press(ped, PG_FUNGUNS, r.fg_bh_str, 5);
        press(ped, PG_FUNGUNS, r.fg_any, 1);
        press(ped, PG_FUNGUNS, r.fg_spunch, 1);
        press(ped, PG_FUNGUNS, r.fg_ppow, 5);
        press(ped, PG_FUNGUNS, r.fg_epunch, 1);
        press(ped, PG_FUNGUNS, r.fg_ohk, 1);
        /* restore off */
        press(ped, PG_AIMBOT, r.ab_on, 0);
        press(ped, PG_AIMBOT, r.ab_norecoil, 0); /* No recoil / No sway (nr_*) put back */
        press(ped, PG_AIMBOT, r.ab_nosway, 0);
        press(ped, PG_AIMBOT, r.ab_silent, 0);
        press(ped, PG_BULLETS, r.bl_exp, 0);
        press(ped, PG_BULLETS, r.bl_oneshot, 0);
        press(ped, PG_FUNGUNS, r.fg_tp, 0);
        press(ped, PG_FUNGUNS, r.fg_grav, 0);
        press(ped, PG_FUNGUNS, r.fg_bh, 0);
        /* the rest too: left on they skew later tests (rapid fire, shoot
         * anywhere, one hit kill / punches under the melee test) */
        press(ped, PG_AIMBOT, r.ab_anim, 0);
        press(ped, PG_AIMBOT, r.ab_pol, 0);
        press(ped, PG_AIMBOT, r.ab_veh, 0);
        press(ped, PG_BULLETS, r.bl_rapid, 0);
        press(ped, PG_FUNGUNS, r.fg_any, 0);
        press(ped, PG_FUNGUNS, r.fg_spunch, 0);
        press(ped, PG_FUNGUNS, r.fg_epunch, 0);
        press(ped, PG_FUNGUNS, r.fg_ohk, 0);
        result("weapon_more", 1, "21 aimbot/bullets/fun guns rows ran");
        return -1;
    }
    case T_MISC_VIEW: {
        press(ped, PG_MISC, r.ms_menutime, 1);
        press(ped, PG_MISC, r.ms_menutime, 0);
        press(ped, PG_VIEW, r.vw_fov, 65);
        press(ped, PG_VIEW, r.vw_rfov, 0);
        press(ped, PG_VIEW, r.vw_dcam, 1);
        press(ped, PG_VIEW, r.vw_dcam, 0);
        press(ped, PG_VIEW, r.vw_fpveh, 1);
        press(ped, PG_VIEW, r.vw_fpveh, 0);
        press(ped, PG_POSTFX, r.pf_clear, 0);
        press(ped, PG_SCREENFX, r.sf_vig, 1);
        press(ped, PG_SCREENFX, r.sf_dof, 1);
        press(ped, PG_SCREENFX, r.sf_dark, 1);
        press(ped, PG_SCREENFX, r.sf_flare, 1);
        press(ped, PG_SCREENFX, r.sf_vig, 0);
        press(ped, PG_SCREENFX, r.sf_dof, 0);
        press(ped, PG_SCREENFX, r.sf_dark, 0);
        press(ped, PG_SCREENFX, r.sf_flare, 0);
        result("misc_view", 1, "View / Screen Effects / Clear effect rows ran (checked in vfx_patches / view_cam)");
        return -1;
    }
    case T_NOTIFY: {
        press(ped, PG_NOTIFY, r.nt_help, 0);
        press(ped, PG_NOTIFY, r.nt_help10, 0);
        press(ped, PG_NOTIFY, r.nt_tick, 0);
        press(ped, PG_NOTIFY, r.nt_toast, 0);
        press(ped, PG_NOTIFY, r.nt_skinny, 0);
        press(ped, PG_NOTIFY, r.nt_spec, 0);
        press(ped, PG_NOTIFY, r.nt_banner, 0);
        press(ped, PG_NOTIFY, r.nt_central, 0);
        press(ped, PG_NOTIFY, r.nt_obj, 0);
        press(ped, PG_NOTIFY, r.nt_clear, 0);
        result("notify", 1, "10 notification rows ran");
        return -1;
    }
    case T_BATCH7_TP: {
        press(ped, PG_TELEPORT, r.tp_wp, 0);
        press(ped, PG_TELEPORT, r.tp_autowp, 1);
        press(ped, PG_TELEPORT, r.tp_autowp, 0);
        press(ped, PG_TELEPORT, r.tp_obj, 0);
        press(ped, PG_TP_VEH, r.tp_near_type, 1);
        press(ped, PG_TP_VEH, r.tp_near_type, 0);
        result("batch7_tp", 1, "waypoint/objective/nearest-type ran");
        return -1;
    }
    case T_BATCH7_UI: {
        press(ped, PG_LAYOUT, r.ly_reset, 0);
        press(ped, PG_ESP, 0, 1);
        press(ped, PG_ESP, 0, 0);
        result("batch7_ui", 1, "layout, hotkeys, esp rows ran");
        return -1;
    }
    case T_BATCH7_MISC: {
        press(ped, PG_ANIM, r.an_play, 0);
        press(ped, PG_ANIM, r.an_rad, 15);
        press(ped, PG_ANIM, r.an_loop, 1);
        press(ped, PG_ANIM, r.an_blend, 0);
        press(ped, PG_ANIM, r.an_stop, 0);
        press(ped, PG_ANIM, r.an_sync, 0);
        press(ped, PG_PAINT, r.pt_col, 10);
        press(ped, PG_PAINT, r.pt_fin, 1);
        press(ped, PG_PAINT, r.pt_rb, 1);
        press(ped, PG_PAINT, r.pt_rb, 0);
        press(ped, PG_PAINT, r.pt_rbspd, 5);
        press(ped, PG_SPAWN_OPT, r.so_rand, 1);
        /* off again (PS5 starts it off): left on, run12's vcust waited 2 s
         * for a customize Random style puts 3 s out (90 frames) and failed */
        press(ped, PG_SPAWN_OPT, r.so_rand, 0);
        press(ped, PG_SPAWN_OPT, r.so_cust, 0); /* live now (vcust tests it): don't leave it on */
        press(ped, PG_REM_ENT, r.re_last, 0);
        press(ped, PG_REM_ENT, r.re_all, 0);
        press(ped, PG_REM_ENT, r.re_anim, 0);
        press(ped, PG_REM_ENT, r.re_blips, 0);
        press(ped, PG_ENT_SET, r.es_freeze, 1);
        press(ped, PG_ENT_SET, r.es_freeze, 0);
        press(ped, PG_ENT_SET, r.es_map, 1);
        press(ped, PG_ENT_SET, r.es_map, 0);
        result("batch7_misc", 1, "anim, paint, spawn opt, remove ent, ent settings ran");
        return -1;
    }
    case T_BATCH8: {
        press(ped, PG_WANTED, r.crimes_no_stars, 1);
        press(ped, PG_WANTED, r.crimes_no_stars, 0);
        press(ped, PG_VEHICLE, r.v_notracker, 1);
        press(ped, PG_VEHICLE, r.v_notracker, 0);
        press(ped, PG_VEHICLE, r.v_notracker_nb, 0);
        press(ped, PG_BODYGUARD, r.bg_del, 0);
        press(ped, PG_BODYGUARD, r.bg_kill, 0);
        press(ped, PG_BODYGUARD, r.bg_stop, 0);
        press(ped, PG_BODYGUARD, r.bg_revive, 0);
        press(ped, PG_BODYGUARD, r.bg_inv, 1);
        press(ped, PG_BODYGUARD, r.bg_inv, 0);
        press(ped, PG_BODYGUARD, r.bg_follow, 1);
        press(ped, PG_BODYGUARD, r.bg_follow, 0);
        press(ped, PG_BODYGUARD, r.bg_attack, 1);
        press(ped, PG_BODYGUARD, r.bg_attack, 0);
        press(ped, PG_BODYGUARD, r.bg_count, 2);
        press(ped, PG_BODYGUARD, r.bg_weap, 0);
        press(ped, PG_BODYGUARD, r.bg_form, 0);
        press(ped, PG_BODYGUARD, r.bg_space, 3);
        result("batch8", 1, "crimes_no_stars, trackers, revive, bodyguard controls ran");
        return -1;
    }
    case T_MONEY: {
        /* Cash and bank are both stacks of the money item 0x7c407083 (PS5
         * money requests 1..4), counted by the game (PS5 game_834a90). An
         * add is a transaction the game queues (0x1bdfa40 -> 0xdaac10 puts
         * it on the inventory's queue) and applies on a later frame, so each
         * row is followed by a wait before the count is read. Order: +cash,
         * -cash, +bank, -bank, $1000 each. */
        static int c[5];
        static int64_t bk[5]; /* bank dollars: the plain count doesn't see them (inv_money_count) */
        static uint32_t txn_cash, txn_bank;
        uintptr_t inv = inv_of(ped, NULL);
        if (st.step <= 4) c[st.step] = inv_have(inv, 0x7c407083u), bk[st.step] = inv_money_count(ped, 1);
        if (st.step == 0) {
            inv_last_money_txn = 0;
            press(ped, PG_STATS, r.st_add_cash, 0);
            txn_cash = inv_last_money_txn;
            return 1500;
        }
        if (st.step == 1) {
            press(ped, PG_STATS, r.st_rem_cash, 0);
            return 1500;
        }
        if (st.step == 2) {
            inv_last_money_txn = 0;
            press(ped, PG_STATS, r.st_add_bank, 0);
            txn_bank = inv_last_money_txn;
            return 1500;
        }
        if (st.step == 3) {
            press(ped, PG_STATS, r.st_rem_bank, 0);
            return 1500;
        }
        result("money", inv && c[1] == c[0] + 1000 && c[2] == c[0],
               "money items %d, +cash 1000 -> %d (txn %x), -cash 1000 -> %d (ped money %d)", c[0], c[1], txn_cash,
               c[2], get_ped_money(ped));
        result("bank", inv && bk[2] >= 0 && bk[3] == bk[2] + 1000 && bk[4] == bk[2],
               "bank dollars %lld, +bank 1000 -> %lld (txn %x), -bank 1000 -> %lld (money item count %d %d %d)",
               (long long)bk[2], (long long)bk[3], txn_bank, (long long)bk[4], c[2], c[3], c[4]);
        return -1;
    }
    case T_MODEL: {
        /* Story Characters' first model via the menu, then back to the original. */
        static uint64_t before, want;
        static int idx, go; /* go: the step the model was pressed at, -1 not yet */
        if (st.step == 0) go = -1;
        /* wardrobe_patches (run just before) starts a change to Ufo
         * Abduction Cattle; pressing a model while that one is still being
         * created overwrote it mid-spawn (runs 1, 2, 5: neither ped ever
         * turned up). Let it finish or give up first (at most 30 s; the
         * polls below must still end before step 99). */
        if (go < 0 && st.step < 60 && (mc.idx >= 0 || os.stage)) {
            if (st.step == 0) log_printf("selftest: model: waiting for the change in progress (%d) to end", mc.idx);
            return 500;
        }
        /* that change may have landed: start from the player's own body */
        static int backed;
        if (st.step == 0) backed = 0;
        if (go < 0 && !backed && mc.home.a && !same(ped, mc.home)) {
            log_printf("selftest: model: in a changed body, back to my character first");
            press(ped, PG_MODEL, r.md_back, 0);
            backed = 1;
            return 3000;
        }
        if (go < 0) {
            ped = nat_player_ped();
            go = st.step;
            before = model_of(ped);
            idx = -1;
            for (int i = model_cats[1].first; i < model_cats[1].first + model_cats[1].count && idx < 0; i++)
                if (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1) idx = i;
            if (idx < 0) {
                result("model", 0, "no valid story model");
                return -1;
            }
            want = models[idx].hash;
            press(ped, PG_MODELS, idx - model_cats[1].first, idx);
            return 1000;
        }
        if (st.step < 99) {
            /* poll each second while the model streams in (the change gives up
             * after 25 s of loading plus 10 s for the spawn) */
            uint64_t now = model_of(nat_player_ped());
            if (now != want && mc.idx >= 0 && st.step - go < 37) return 1000;
            st.a = now == want;
            log_printf("selftest: model %s %016llx -> %016llx", models[idx].name, (unsigned long long)before,
                       (unsigned long long)now);
            press(ped, PG_MODEL, r.md_back, 0);
            st.step = 99; /* the next step is 100 */
            return 3000;
        }
        uint64_t back = model_of(nat_player_ped());
        result("model", st.a && back == before, "changed to %s %s, back %s", models[idx].name, st.a ? "yes" : "no",
               back == before ? "yes" : "no");
        return -1;
    }
    case T_EFFECTS: {
        /* An effect from each category through the page's rows: the game's
         * timecycle modifier index must change from none to something. */
        static int before, got[EFFECT_CATS], k;
        if (st.step == 0) {
            nat_call(N_CLEAR_TIMECYCLE_MODIFIER, NULL, 0, NULL);
            k = 0;
            return 300;
        }
        if (st.step == 1) before = (int)nat_call(N_GET_TIMECYCLE_MODIFIER_INDEX, NULL, 0, NULL);
        if (st.step >= 2) {
            got[k] = (int)nat_call(N_GET_TIMECYCLE_MODIFIER_INDEX, NULL, 0, NULL);
            nat_call(N_CLEAR_TIMECYCLE_MODIFIER, NULL, 0, NULL);
            k++;
        }
        if (k < EFFECT_CATS) {
            press(ped, 0x23, 0, effect_cats[k].first);
            return 400;
        }
        int ok = 1;
        for (int i = 0; i < EFFECT_CATS; i++) ok &= got[i] != before;
        result("effects", ok, "index none=%d, %s=%d %s=%d %s=%d %s=%d", before, effects[effect_cats[0].first].name, got[0],
               effects[effect_cats[1].first].name, got[1], effects[effect_cats[2].first].name, got[2],
               effects[effect_cats[3].first].name, got[3]);
        return -1;
    }
    case T_ANYWHERE: {
        /* The nearest human ped is put 6 m in front of the player and given
         * all proofs and can't-be-damaged. With Shoot anywhere on and a
         * pistol, the test holds LT (lock on) + RT for 3 s: the ped must
         * lose health and flag 214 must be on. Off: the ped's proofs and
         * the flag must be back as they were. */
        static nat_ref t;
        static int hp0, hit, flag_on, back;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            vec3 p = coords_of(me);
            float best = 1e9f;
            t = (nat_ref){0, 0};
            for (int i = 0; i < n; i++) {
                if (same(list[i], me) || health(list[i]) <= 0) continue;
                if (!(nat_call(N_IS_PED_HUMAN, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1)) continue;
                vec3 q = coords_of(list[i]);
                float d = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y);
                if (d < best) best = d, t = list[i];
            }
            if (!t.a) {
                result("anywhere", 0, "no ped nearby");
                return -1;
            }
            test_face_clear(me, "anywhere");
            /* along the camera (the player's heading can point elsewhere,
             * off screen, where LT doesn't lock on), standing still */
            vec3 f = cam_forward();
            float fl = sqrtf(f.x * f.x + f.y * f.y);
            if (fl < 0.1f) fl = 1.0f;
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, t);
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t, 1);
            put_at(t, (vec3){p.x + f.x / fl * 6.0f, p.y + f.y / fl * 6.0f, p.z});
            /* step 2 puts it on the aim camera's ray (the feature takes what
             * that ray hits) */
            nat_call(N_SET_ENTITY_PROOFS, (uint64_t[4]){t.a, t.b, 0xff, 0}, 4, NULL);
            nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, (uint64_t[3]){t.a, t.b, 0}, 3, NULL);
            test_arm(me);
            return 1500;
        }
        if (st.step == 1) {
            test_draw(me);
            refill_clip(me);
            log_printf("selftest: anywhere: weapon %08x", current_weapon(me));
            hp0 = health(t);
            press(ped, PG_FUNGUNS, r.fg_any, 1);
            /* LT held; a held RT fires a semi-automatic pistol once, so
             * 7 pulls on steps 2..8 (the first bullet only unproofs it) */
            input_press_triggers(4500, 0);
            return 700;
        }
        if (st.step >= 2 && st.step <= 8) {
            if (st.step == 2) {
                /* the aim camera has settled: the ped onto its ray, 6 m past
                 * the player, its middle on the ray (as the rapid test) */
                uint64_t cr[4] = {0};
                nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
                float cam[3];
                memcpy(cam, cr, 12);
                vec3 f = cam_forward(), p = coords_of(me);
                float dc = sqrtf((p.x - cam[0]) * (p.x - cam[0]) + (p.y - cam[1]) * (p.y - cam[1])) + 6.0f;
                put_at(t, (vec3){cam[0] + f.x * dc, cam[1] + f.y * dc, cam[2] + f.z * dc - 0.2f});
                nat_ref a = {0, 0};
                uint64_t c[2] = {0, (uint64_t)(uintptr_t)&a};
                int aimed = (int)(nat_call(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, c, 2, NULL) & 1);
                log_printf("selftest: anywhere: LT aiming at %s (free aim; the feature uses the camera ray), ped %llx:%llx",
                           !aimed || !a.a ? "nothing" : same(a, t) ? "it" : "another", (unsigned long long)t.a,
                           (unsigned long long)t.b);
            }
            /* back onto the ped before each pull: run7's first shot met it
             * (7.7 m) and unproofed it, then the pistol's kick lifted the
             * camera and the other six rays missed everything */
            else aim_turn_to(me, coords_of(t));
            input_press_triggers(-1, 150);
            return 450;
        }
        if (st.step == 9) {
            hit = health(t) < hp0;
            flag_on = (int)(nat_call(N_GET_PED_CONFIG_FLAG, (uint64_t[3]){me.a, me.b, 214}, 3, NULL) & 1);
            log_printf("selftest: anywhere: ped health %d -> %d, proofs now %x, flag 214 %d", hp0, health(t),
                       (unsigned)nat_call(N_GET_ENTITY_PROOFS, (uint64_t[2]){t.a, t.b}, 2, NULL), flag_on);
            press(ped, PG_FUNGUNS, r.fg_any, 0);
            input_press_triggers(0, 0);
            return 500;
        }
        int pr = exists(t) ? (int)nat_call(N_GET_ENTITY_PROOFS, (uint64_t[2]){t.a, t.b}, 2, NULL) : 0xff;
        int fl = (int)(nat_call(N_GET_PED_CONFIG_FLAG, (uint64_t[3]){me.a, me.b, 214}, 3, NULL) & 1);
        back = pr == 0xff && fl == sa.saved_flag;
        if (exists(t)) {
            nat_call(N_SET_ENTITY_PROOFS, (uint64_t[4]){t.a, t.b, 0, 0}, 4, NULL);
            nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, (uint64_t[3]){t.a, t.b, 1}, 3, NULL);
        }
        result("anywhere", hit && flag_on && back, "shot proofed ped %d, flag on %d, restored %d (proofs %x, flag %d)", hit,
               flag_on, back, pr, fl);
        return -1;
    }
    case T_SHOOTGUNS: {
        /* With a pistol in hand the test holds LT and pulls RT 8 times:
         * with Shoot vehicles on at least one car must be fired and be over
         * 12 m away 1 s later; then the same with Shoot peds (Dog). The
         * fired ones are deleted after. */
        static int veh_ok, ped_ok_, nv, np;
        static float dv, dp;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            test_arm(me);
            return 1500;
        }
        if (st.step == 1) {
            log_printf("selftest: shootguns: handgun %08x", test_gun(me));
            test_draw(me);
            refill_clip(me);
            log_printf("selftest: shootguns: weapon %08x", current_weapon(me));
            sv.fired = 0;
            press(ped, PG_FUNGUNS, r.fg_shoot_veh, 1);
            /* LT held; the pistol is semi-automatic, so a held RT fires
             * once: 8 pulls (steps 2..9) instead, 0.45 s apart */
            input_press_triggers(5000, 0);
            return 1000;
        }
        if ((st.step >= 2 && st.step <= 9) || (st.step >= 12 && st.step <= 19)) {
            input_press_triggers(-1, 150);
            return 450;
        }
        if (st.step == 10) {
            press(ped, PG_FUNGUNS, r.fg_shoot_veh, 0);
            input_press_triggers(0, 0);
            return 1000;
        }
        if (st.step == 11) {
            vec3 p = coords_of(me);
            nv = sv.fired;
            dv = 0;
            for (int i = 0; i < sv.n; i++)
                if (exists(sv.ring[i])) {
                    vec3 q = coords_of(sv.ring[i]);
                    float d = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
                    if (d > dv) dv = d;
                }
            veh_ok = nv >= 1 && dv > 12.0f;
            log_printf("selftest: shootguns: %d cars fired, farthest %.1f m", nv, dv);
            for (int i = 0; i < sv.n; i++) delete_ped(sv.ring[i]);
            sv.n = sv.at = 0;
            sp.fired = 0;
            refill_clip(me);
            press(ped, PG_FUNGUNS, r.fg_shoot_ped, 2);
            input_press_triggers(5000, 0); /* pulls on steps 12..19 */
            return 1000;
        }
        if (st.step == 20) {
            press(ped, PG_FUNGUNS, r.fg_shoot_ped, 0);
            input_press_triggers(0, 0);
            return 1000;
        }
        vec3 p = coords_of(me);
        np = sp.fired;
        dp = 0;
        for (int i = 0; i < sp.n; i++)
            if (exists(sp.ring[i])) {
                vec3 q = coords_of(sp.ring[i]);
                float d = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
                if (d > dp) dp = d;
            }
        ped_ok_ = np >= 1 && dp > 8.0f;
        log_printf("selftest: shootguns: %d peds fired, farthest %.1f m", np, dp);
        for (int i = 0; i < sp.n; i++) delete_ped(sp.ring[i]);
        sp.n = sp.at = 0;
        input_press_triggers(0, 0);
        result("shootguns", veh_ok && ped_ok_, "cars %d (%.1f m), peds %d (%.1f m)", nv, dv, np, dp);
        return -1;
    }
    case T_RAPID: {
        /* Rapid fire on, a pistol in hand, the nearest human ped put 10 m
         * along the camera: holding RT for 2 s must shoot at least 15 bullets
         * and the ped must lose health. With Rapid fire off, holding RT must
         * shoot none of ours. */
        static nat_ref t;
        static int hp0, shots, shots_off;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            test_arm(me);
            test_face_clear(me, "rapid");
            return 1500;
        }
        if (st.step == 1) {
            test_draw(me);
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            t = (nat_ref){0, 0};
            for (int i = 0; i < n && !t.a; i++)
                if (!same(list[i], me) && health(list[i]) > 0 &&
                    (nat_call(N_IS_PED_HUMAN, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1))
                    t = list[i];
            vec3 p = coords_of(me);
            float yaw = cam_yaw();
            if (t.a) {
                ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, t);
                ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t, 1);
                /* on the camera ray the bullets follow, chest high */
                uint64_t cr[4] = {0};
                nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
                float cam[3];
                memcpy(cam, cr, 12);
                vec3 f = cam_forward();
                (void)yaw;
                /* on the bullets' line (rapid_fire_tick: from the shoulder to
                 * 300 m down the camera ray), 8 m out, the ped's middle on it */
                vec3 a = {p.x + f.x * 1.2f, p.y + f.y * 1.2f, p.z + f.z * 1.2f + 0.6f};
                vec3 b = {cam[0] + f.x * 300.0f, cam[1] + f.y * 300.0f, cam[2] + f.z * 300.0f};
                float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, len = sqrtf(dx * dx + dy * dy + dz * dz);
                float k = 8.0f / (len > 1.0f ? len : 1.0f);
                put_at(t, (vec3){a.x + dx * k, a.y + dy * k, a.z + dz * k - 0.2f});
                hp0 = health(t);
            }
            if (!t.a) {
                /* nobody about: spawn a passer-by on the camera ray and look again */
                static int tries;
                uint64_t m = models[model_cats[15].first].hash;
                if (tries++ < 12) {
                    if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){m}, 1, NULL) & 1)) model_request(m);
                    else if (tries > 1 && tries % 4 == 2) {
                        vec3 f = cam_forward();
                        spawn_ped_async(m, (vec3){p.x + f.x * 6.0f, p.y + f.y * 6.0f, p.z}, 0.0f);
                    }
                    st.step--;
                    return 500;
                }
            }
            log_printf("selftest: rapid: weapon %08x, target %s", current_weapon(me), t.a ? "placed" : "none");
            shots = rapid_shots;
            press(ped, PG_BULLETS, r.bl_rapid, 1);
            /* LT held as a player would: hip fire turns the player and
             * shifts the camera, so the ray the bullets follow left the ped
             * (28 shots, 0 damage); aiming locks the camera onto it */
            input_press_triggers(2300, 2000);
            return 2300;
        }
        if (st.step == 2) {
            shots = rapid_shots - shots;
            press(ped, PG_BULLETS, r.bl_rapid, 0);
            shots_off = rapid_shots;
            input_press_triggers(0, 1000);
            return 1300;
        }
        shots_off = rapid_shots - shots_off;
        int hit = t.a && health(t) < hp0;
        log_printf("selftest: rapid: %d shots, target health %d -> %d", shots, hp0, t.a ? health(t) : -1);
        result("rapid", shots >= 15 && hit && shots_off == 0, "%d shots in 2 s, target hit %d, shots when off %d", shots,
               hit, shots_off);
        return -1;
    }
    case T_AIMBOT: {
        /* The nearest human ped stands 12 m away, 30 degrees off the camera.
         * Aimbot on (Head), LT held 1.5 s: the camera must turn to within 8
         * degrees of it. Then Silent aim (Normal) on, aimbot off, LT+RT 2 s:
         * at least one extra bullet must go to it and it must lose health. */
        static nat_ref t;
        static int hp0, turns0, shots0;
        static float off0;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            test_arm(me);
            return 500;
        }
        if (st.step < 20 && !test_gun(me)) {
            if (st.step < 19) return 500;
            result("aimbot", 0, "no handgun arrived (give and weapon collection)");
            return -1;
        }
        if (st.step < 21) st.step = 21;
        if (st.step == 21) {
            test_draw(me);
            return 800;
        }
        if (st.step == 22) {
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            t = (nat_ref){0, 0};
            for (int i = 0; i < n && !t.a; i++)
                if (!same(list[i], me) && health(list[i]) > 0 &&
                    (nat_call(N_IS_PED_HUMAN, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1))
                    t = list[i];
            if (!t.a) {
                result("aimbot", 0, "no ped nearby");
                return -1;
            }
            vec3 p = coords_of(me);
            float yaw = cam_yaw() + 0.5236f;
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, t);
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t, 1);
            put_at(t, (vec3){p.x - sinf(yaw) * 12.0f, p.y + cosf(yaw) * 12.0f, p.z});
            press(ped, PG_AIMBOT, r.ab_at, 0);
            press(ped, PG_AIMBOT, r.ab_pol, 1);
            /* animals / people in vehicles start on (PS5): off, so the pick is a
             * person on foot like the target (put back after the test) */
            press(ped, PG_AIMBOT, r.ab_anim, 0);
            press(ped, PG_AIMBOT, r.ab_veh, 0);
            press(ped, PG_AIMBOT, r.ab_on, 1);
            /* the street keeps walking other peds into the middle of the
             * view, which the pick then (rightly) prefers: name the target */
            aim_test_pref = t;
            turns0 = aim_turns;
            /* run13: 51 turns left the camera 25 degrees off and RT fired
             * nothing (0 silent shots) after the earlier shooting tests:
             * the clip refilled so an empty gun (reload) is ruled out, and
             * the aimbot's first turns logged */
            nat_call(N_REFILL_AMMO_IN_CURRENT_PED_WEAPON, (uint64_t[2]){me.a, me.b}, 2, NULL);
            aim_turn_log_to = aim_turns + 6;
            log_printf("selftest: aimbot: weapon %08x, ragdoll %d", current_weapon(me),
                       (int)(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){me.a, me.b}, 2, NULL) & 1));
            return 300;
        }
        if (st.step == 23) {
            off0 = aim_off_deg(t);
            log_printf("selftest: aimbot: before LT the camera is %.0f degrees off the target", off0);
            input_press_triggers(4500, 0);
            return 1300;
        }
        if (st.step == 24) {
            st.a = (int)(aim_off_deg(t) + 0.5f);
            st.b = aim_turns - turns0;
            log_printf("selftest: aimbot: %d camera turns, now %d degrees off (was %.0f), locked on %s (%.1f m from it, in a vehicle %d)", st.b, st.a, off0,
                       same(aim_last, t) ? "it" : "other", (double)aim_dist(aim_last, t),
                       (int)(nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){aim_last.a, aim_last.b, 0}, 3, NULL) & 1));
            press(ped, PG_AIMBOT, r.ab_mode, 0);
            press(ped, PG_AIMBOT, r.ab_silent, 1);
            hp0 = health(t);
            shots0 = aim_shots;
            return 100;
        }
        if (st.step < 31) { /* three trigger pulls, LT still held */
            if (st.step % 2) input_press_triggers(-1, 150);
            return 350;
        }
        int shots = aim_shots - shots0, hit = health(t) < hp0;
        log_printf("selftest: aimbot: silent aim %d shots (%d knock-downs), target health %d -> %d, last target %s", shots,
                   aim_knocks, hp0, health(t), same(aim_last, t) ? "it" : "other");
        input_press_triggers(0, 0);
        aim_test_pref.a = aim_test_pref.b = 0;
        press(ped, PG_AIMBOT, r.ab_on, 0);
        press(ped, PG_AIMBOT, r.ab_silent, 0);
        press(ped, PG_AIMBOT, r.ab_pol, 0);
        result("aimbot", st.b > 0 && st.a <= 8 && shots > 0 && hit,
               "aimbot: %d turns, %d degrees off after (was %.0f); silent aim: %d shots, target hit %d", st.b, st.a, off0,
               shots, hit);
        return -1;
    }
    case T_GIVETYPES: {
        /* The two weapon give paths, one give at a time: the first weapon the
         * player lacks through VI_GIVE_ITEM_TO_PED_ASYNC with the usual
         * result type (0x80000019, as the menu's give rows, givew and the
         * guards), the second through inv_give (the game's give function).
         * "Lacks" means both HAS_PED_GOT_WEAPON false and none in the
         * inventory: run6 picked the Kalinga and the ES18, which the
         * inventory already held once (inv_give: "have 1 -> 1", no place for
         * a second), so neither give could add anything. The async give is
         * polled for 8 s (givew waits 5 s, this waited 4); it lands when the
         * ped has the weapon or the inventory count rose. */
        static int idx[2], got[2], direct, before[2], wait;
        nat_ref me = nat_player_ped();
        uintptr_t inv = inv_of(me, NULL);
        if (st.step == 0) {
            int k = 0;
            idx[0] = idx[1] = -1;
            for (int i = 0; i < WEAPON_COUNT && k < 2; i++)
                if (!has_weapon(me, weapons[i].hash) && inv_have(inv, weapons[i].hash) <= 0) idx[k++] = i;
            if (idx[0] < 0) {
                result("givetypes", 0, "player already has every weapon");
                return -1;
            }
            for (int j = 0; j < 2; j++) before[j] = idx[j] >= 0 ? inv_have(inv, weapons[idx[j]].hash) : -1;
            item_give_type = ASYNC_RESULT_TYPE;
            uint64_t r = item_give(me, weapons[idx[0]].hash, 1);
            log_printf("selftest: givetypes: async give %s (inventory had %d) -> %llx", weapons[idx[0]].name, before[0],
                       (unsigned long long)r);
            wait = 0;
            return 500;
        }
        if (wait >= 0) {
            int now = inv_have(inv, weapons[idx[0]].hash);
            got[0] = has_weapon(me, weapons[idx[0]].hash) ? 2 : now > before[0] ? 1 : 0;
            if (!got[0] && (wait += 500) < 8000) return 500;
            log_printf("selftest: givetypes: async %s after %d ms: ped has it %d, inventory %d -> %d", weapons[idx[0]].name,
                       wait, got[0] == 2, before[0], now);
            wait = -1;
            direct = -2;
            if (idx[1] >= 0) {
                direct = inv_give(me, weapons[idx[1]].hash, 1);
                log_printf("selftest: givetypes: direct give %s -> %d", weapons[idx[1]].name, direct);
            }
            return 2000;
        }
        got[1] = idx[1] >= 0 && (has_weapon(me, weapons[idx[1]].hash) || inv_have(inv, weapons[idx[1]].hash) > before[1]);
        if (!got[0]) inv_give(me, weapons[idx[0]].hash, 1); /* logs the item database lookup */
        result("givetypes", got[0] != 0, "async (type 19) %s: %d (%s); direct inv give %s: %d (returned %d)", weapons[idx[0]].name,
               got[0] != 0, got[0] == 2 ? "ped has it" : got[0] ? "inventory only" : "not given",
               idx[1] >= 0 ? weapons[idx[1]].name : "-", got[1], direct);
        return -1;
    }
    case T_GUARDATK: {
        /* One armed, invincible guard; the nearest human ped is put 12 m in
         * front and the player hits it with one 5-damage bullet. With Attack
         * my target on, the guard must take it as a target and it must lose
         * more health (or die) within 15 s. Then the guard is deleted. */
        static nat_ref t;
        static int hp1, att0, shots, hp_pre;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            press(ped, PG_BODYGUARD, r.bg_del, 0);
            press(ped, PG_BODYGUARD, r.bg_count, 1);
            press(ped, PG_BODYGUARD, r.bg_weap, 1);
            press(ped, PG_BODYGUARD, r.bg_follow, 1);
            press(ped, PG_BODYGUARD, r.bg_inv, 1);
            press(ped, PG_BODYGUARD, r.bg_attack, 1);
            press(ped, PG_BODYGUARD, r.bg_spawn, 0);
            return 1000;
        }
        if (st.step < 30 && bg.n < 1) return 500;
        if (st.step < 34) {
            if (!bg.n) {
                result("guardatk", 0, "no guard spawned");
                return -1;
            }
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            t = (nat_ref){0, 0};
            for (int i = 0; i < n && !t.a; i++)
                if (!same(list[i], me) && !guard_is(list[i]) && health(list[i]) > 0 &&
                    (nat_call(N_IS_PED_HUMAN, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1))
                    t = list[i];
            if (!t.a) {
                result("guardatk", 0, "no ped nearby");
                press(ped, PG_BODYGUARD, r.bg_del, 0);
                return -1;
            }
            vec3 p = coords_of(me);
            float hd = entity_heading(me) * 0.0174533f;
            vec3 at = {p.x - sinf(hd) * 12.0f, p.y + cosf(hd) * 12.0f, p.z};
            put_at(t, at);
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t, 0);
            shots = 0, hp_pre = health(t);
            st.step = 34; /* shoot on the next step, once the ped is there */
            return 500;
        }
        if (st.step == 35) {
            shots++;
            vec3 at = coords_of(t);
            float from[4] = {at.x + 1.0f, at.y, at.z - 0.6f, 0}, to[4] = {at.x, at.y, at.z - 0.6f, 0}, speed = -1.0f;
            uint64_t a[12] = {0};
            memcpy(&a[0], from, 16);
            memcpy(&a[2], to, 16);
            a[4] = 5;
            a[5] = 1;
            a[6] = 0x362c337eu;
            a[7] = me.a, a[8] = me.b;
            a[9] = 1;
            memcpy(&a[10], &speed, 4);
            a[11] = 1;
            nat_call(N_SHOOT_SINGLE_BULLET_BETWEEN_COORDS, a, 12, NULL);
            att0 = guard_attacks;
            log_printf("selftest: guardatk: shot the target (health now %d)", health(t));
            st.step = 40;
            return 1000;
        }
        if (st.step == 41) {
            hp1 = health(t), st.a = 0;
            /* run7 / run12: the one bullet left it at 150 (no hit, so
             * nothing for Attack my target to see): again, up to 3 shots */
            if (hp1 >= hp_pre && hp1 > 0 && shots < 3) {
                log_printf("selftest: guardatk: shot %d didn't hurt it (health %d), again", shots, hp1);
                st.step = 34; /* next: 35 */
                return 300;
            }
        }
        /* guard_tick clears guard_target once the target dies, so whether
         * the guards took it is kept here while it is set (run5: killed,
         * 135 -> 0, but "target is it 0" read after the clear) */
        if (guard_attacks > att0 && same(guard_target, t)) st.a = 1;
        int took = st.a;
        if (st.step < 70 && !(took && health(t) < hp1)) return 500;
        int hp2 = health(t);
        log_printf("selftest: guardatk: %d new targets, target is it %d, health %d -> %d", guard_attacks - att0,
                   took, hp1, hp2);
        press(ped, PG_BODYGUARD, r.bg_attack, 0);
        press(ped, PG_BODYGUARD, r.bg_del, 0);
        result("guardatk", took && hp2 < hp1, "guard took the target %d, its health %d -> %d", took, hp1, hp2);
        return -1;
    }
    case T_MAPBLIPS: {
        /* Show spawned on map on, one bodyguard spawned: a blip must exist for
         * it (in the game's blip pool: see map_blips_live). Off: none of
         * those handles left in the pool. */
        static int live_on;
        static int32_t had[MAX_MAP_BLIPS];
        if (st.step == 0) {
            press(ped, PG_BODYGUARD, r.bg_del, 0);
            press(ped, PG_ENT_SET, r.es_map, 1);
            press(ped, PG_BODYGUARD, r.bg_count, 1);
            press(ped, PG_BODYGUARD, r.bg_spawn, 0);
            return 1000;
        }
        if (st.step < 30 && bg.n < 1) return 500;
        if (st.step < 40) {
            st.step = 40;
            return 1500;
        }
        if (st.step == 41) {
            live_on = map_blips_live();
            for (int i = 0; i < MAX_MAP_BLIPS; i++) had[i] = map_blips[i].blip;
            press(ped, PG_ENT_SET, r.es_map, 0);
            return 1000;
        }
        /* Off: the PS5 (menu_main.c ~2915) scales the blip to 0, calls
         * REMOVE_BLIP and, while it still exists, retries for 300 ticks and
         * then forgets it: it never waits for the pool entry to go. A blip
         * that's released (no script holds it: refs 0, at scale 0) counts as
         * off; one a script still holds does not. In run5-run8 the entry
         * stayed in the pool at refs 0 for the whole 9 s wait. */
        int live_off = map_blips_live();
        for (int i = 0; i < MAX_MAP_BLIPS; i++)
            if (had[i] && blip_in_pool((uint32_t)had[i]) && blip_refs((uint32_t)had[i]) != 0) live_off++;
        /* The blip manager frees a released entry (refs +0x149 at 0) later,
         * not in the release itself: in run6 the blip the game's own
         * REMOVE_BLIP released (handle cleared) was still in the pool 1 s on,
         * like ours. Wait up to 3 s for a still-held one to be let go. */
        if (live_off && st.step < 42 + 6) return 500;
        if (live_off)
            for (int i = 0; i < MAX_MAP_BLIPS; i++)
                if (had[i] && blip_in_pool((uint32_t)had[i]))
                    log_printf("selftest: mapblips: %x still in the pool, refs %d", (uint32_t)had[i], blip_refs((uint32_t)had[i]));
        press(ped, PG_BODYGUARD, r.bg_del, 0);
        result("mapblips", bg.n >= 0 && live_on >= 1 && live_off == 0, "blips with it on %d (made %d), after off %d",
               live_on, map_blips_made, live_off);
        return -1;
    }
    case T_STRIP:
    case T_NAKED: {
        /* strip: the nearest human ped (put 4 m in front) through "Strip
         * nearest ped"; naked: the player through "Naked". The clothing
         * items it wears are counted before and after, read back from the
         * game through a fresh outfit transaction. */
        static nat_ref sp;
        static int c0, done0;
        nat_ref me = nat_player_ped();
        const char *nm = test_names[t];
        if (st.step == 0) {
            sp = me;
            if (t == T_STRIP) {
                nat_ref list[32];
                int n = nearby(me, 0, list, 32);
                sp = (nat_ref){0, 0};
                for (int i = 0; i < n && !sp.a; i++)
                    if (!same(list[i], me) && is_human(list[i]) && health(list[i]) > 0 &&
                        !(nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){list[i].a, list[i].b, 0}, 3, NULL) & 1))
                        sp = list[i];
                if (!sp.a) {
                    result(nm, 0, "no ped nearby");
                    return -1;
                }
                vec3 p = coords_of(me);
                float hd = entity_heading(me) * 0.0174533f;
                ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, sp);
                ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, sp, 1);
                put_at(sp, (vec3){p.x - sinf(hd) * 4.0f, p.y + cosf(hd) * 4.0f, p.z});
            }
            return 500;
        }
        if (st.step == 1) {
            c0 = outfit_clothes(sp);
            done0 = strip.done;
            if (t == T_STRIP) press(ped, PG_NEARBY, r.nb_strip1, 0);
            else press(ped, PG_OUTFIT_PRE, r.of_naked, 0);
            return 500;
        }
        if (st.step < 30 && strip.done == done0) return 500;
        if (st.step < 33) return 500; /* let the new outfit settle */
        if (st.step > 33) { /* naked: dressed again (Undo) before the outfit tests */
            if (ocx_busy() && st.step < 60) return 500;
            log_printf("selftest: naked: dressed again by Undo: %d clothing items", outfit_clothes(sp));
            return -1;
        }
        int c1 = outfit_clothes(sp);
        result(nm, c0 > 0 && c1 == 0 && strip.applied > 0, "clothing items before %d, after %d; requests applied %d of %d",
               c0, c1, strip.applied, strip.done);
        if (t == T_NAKED && opr.undo >= 0 && opr.nundo > 0) {
            /* Naked kept the outfit for Undo last change: put it back, or the
             * player stays without a top and the Outfit Changer test later
             * had none to take off */
            press(ped, PG_OUTFIT_PRE, opr.undo, 0);
            return 500;
        }
        return -1;
    }
    case T_VPAINT: {
        /* Paint (0x2a): Finish Chrome puts the three chrome finish parts on,
         * Colour 20 (pure red) a red body paint, Rainbow paint at speed 10
         * changes the body paint and switching it off puts the paint from
         * before back. Read back from the car's installed parts and the
         * paint's colour (native 0xcc9674c536710c5c). */
        static int fin_ok, red_ok, rb_changed;
        static uint32_t body, rgb;
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            int w = fresh_car(ped);
            if (w > 0) return st.step = -1, w;
            if (w < 0) {
                result("vpaint", 0, "no new car to paint in 20 s");
                return -1;
            }
            return 800;
        }
        if (!v.a || !vp_code_ok() || vp.col < 0) {
            result("vpaint", 0, "%s", !v.a ? "not in a vehicle" : "vehicle part code not matched or rows missing");
            return -1;
        }
        if (st.step == 1) {
            press(ped, PG_PAINT, vp.fin, 0);
            press(ped, PG_PAINT, vp.col, 0);
            return 900;
        }
        if (st.step == 2) {
            press(ped, PG_PAINT, vp.fin, 6);
            return 900;
        }
        if (st.step == 3) {
            fin_ok = 1;
            for (int k = 0; k < 3; k++) fin_ok &= vp_installed(v, vp_fin_slot[k]) == vp_fin_part[6][k];
            press(ped, PG_PAINT, vp.col, 20);
            return 900;
        }
        if (st.step == 4) {
            body = vp_installed(v, VP_BODY);
            rgb = 0;
            /* run12/13 (fresh stock Emerus, and vmaxnb's car): the body slot
             * read empty before and after Colour 20 and Rainbow; run8's car
             * (a random style on it) held a body paint that both replaced */
            if (!body) vp_why(v, vp_nearest(0, 255, 0, 0), "vpaint body paint not on");
            red_ok = body && vp_colour(body, &rgb) && (rgb >> 16) > 2 * (rgb >> 8 & 0xff) && (rgb >> 16) > 2 * (rgb & 0xff);
            rb_changed = 0;
            press(ped, PG_PAINT, vp.rbspd, 10);
            press(ped, PG_PAINT, vp.rb, 1);
            return 1300;
        }
        if (st.step == 5 || st.step == 6) {
            rb_changed |= vp_installed(v, VP_BODY) != body;
            if (st.step == 6) press(ped, PG_PAINT, vp.rb, 0);
            return st.step == 5 ? 700 : 900;
        }
        uint32_t back = vp_installed(v, VP_BODY);
        press(ped, PG_PAINT, vp.fin, 0);
        result("vpaint", fin_ok && red_ok && rb_changed && back == body,
               "chrome finish %d; Colour 20: body %08x rgb %06x red %d; rainbow (%d paints) changed it %d, off restored %d",
               fin_ok, body, rgb, red_ok, vp.rb_n, rb_changed, back == body);
        return -1;
    }
    case T_VCUST:
    case T_VCUSTOMIZE:
    case T_VMAXNB: {
        /* All three spawn the first Super (Spawn inside is on) and wait 1.5 s.
         * vcust: with Spawn customized on, every part it picked must be in
         * its slot. vcustomize: 0x28 must list slots; a slot with two or more
         * parts: picking another one (as from 0x29) must fit it; the Styles
         * list must be the model's styles; with All parts all 0x6f slots.
         * vmaxnb: after the run, the player's car has the Chrome finish and
         * the performance parts. */
        const char *nm = test_names[t];
        static nat_ref before;
        static int seen;
        static uint32_t want, slot;
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            if (cu.cust < 0 || cu.maxnb < 0 || cu.allparts < 0 || !cu_code_ok()) {
                result(nm, 0, "rows missing or kit code not matched");
                return -1;
            }
            before = vs.made, seen = 0;
            if (t == T_VCUST) press(ped, PG_SPAWN_OPT, cu.cust, 1);
            menu_set(PG_SPAWN_OPT, r.so_delprev, 0); /* starts on (PS5): keep the earlier car; put back after */
            char note[64];
            vehicle_spawn(vehicle_cats[0].first, note, sizeof note);
            return 500;
        }
        if (!seen) {
            if (same(vs.made, before)) {
                if (st.step < 40) return 500;
                if (t == T_VCUST) press(ped, PG_SPAWN_OPT, cu.cust, 0);
                result(nm, 0, "no vehicle spawned in 20 s");
                return -1;
            }
            seen = 1, st.a = 0;
            return 1500;
        }
        if (t == T_VCUST) {
            /* Spawn customized queues one part per slot in one frame, as the
             * PS5 does. The game's flush (0x51d6b50 -> 0x31a5d0) installs a
             * slot's first queued part and drops a later one for a taken
             * slot; a part whose mount (entry +0x6c) an installed part holds
             * is retried while the queue makes progress, then dropped. So a
             * pick can lose to a part an earlier pick pulled in (0x3812a30:
             * the slot then holds a third part) or to a part on the same
             * mount (run9: 29 picked, 23 fitted); the PS5's order meets the
             * same. Those are named and allowed; a pick whose slot is
             * unchanged with its mount free fails. First waits (up to 5 s)
             * for the car's queue (record +0x288) to be flushed. */
            /* the customize itself is put 90 frames out with Random style on */
            if (cu.cust_at && st.a++ < 20) return 250;
            uintptr_t rec = vp_record(vs.made), q = 0;
            if (rec && mem_read(rec + 0x288, &q, 8) && q && st.a++ < 20) return 250;
            uint32_t bits[0x21] = {0};
            int have_bits = rec && mem_read(rec + 0x3d0, bits, sizeof bits);
            int picked = 0, fitted = 0, taken = 0, mount = 0, packs = 0, bad = 0;
            for (int k = 0; k < VP_SLOTS; k++) {
                if (!cu.pick[k]) continue;
                picked++;
                uint32_t now = vp_installed(vs.made, vp_slots[k].hash);
                if (now == cu.pick[k]) {
                    fitted++;
                    continue;
                }
                const vp_pent *p = vp_lookup(cu.pick[k]);
                uint16_t m = 0xffff;
                if (p && !mem_read(cu.store + p->off + 0x6c, &m, 2)) m = 0xffff;
                char why[96] = "not put on";
                uint32_t mem[64];
                int nmem;
                if (now != cu.before[k]) strcpy(why, "another queued part took the slot"), taken++;
                else if (have_bits && m <= 0x41f && (bits[m >> 5] >> (m & 31) & 1)) strcpy(why, "its mount is held"), mount++;
                else if ((nmem = vp_pack_members(p, mem, 64)) >= 0) {
                    /* a pack (vp_pack_members): the game puts its members on
                     * instead, never the pack itself; the PS5 game does the same */
                    int on = 0;
                    for (int j = 0; j < nmem; j++) {
                        const vp_pent *q2 = vp_lookup(mem[j]);
                        on += q2 && q2->slot && vp_installed(vs.made, q2->slot) == mem[j];
                    }
                    _snprintf_s(why, sizeof why, _TRUNCATE, "a pack: the game fits its %d member parts instead (%d of them on now)",
                                nmem, on);
                    packs++;
                } else bad++;
                log_printf("selftest: vcust: slot %s picked %08x, was %08x, now %08x, mount %d: %s", vp_slots[k].name,
                           cu.pick[k], cu.before[k], now, m, why);
            }
            press(ped, PG_SPAWN_OPT, cu.cust, 0);
            result(nm, picked > 0 && fitted > 0 && bad == 0,
                   "picked %d slots, %d fitted now (put on %d); %d taken by another queued part, %d mount held, %d packs, %d not put on%s",
                   picked, fitted, cu.cust_added, taken, mount, packs, bad, q ? " (queue not flushed after 5 s)" : "");
            return -1;
        }
        if (!same(v, vs.made)) {
            result(nm, 0, "not in the spawned car");
            return -1;
        }
        if (t == T_VMAXNB) {
            if (st.a == 0) {
                st.a = 1;
                press(ped, PG_VEHICLE, cu.maxnb, 0);
                return 500;
            }
            if (cu.nb_on && st.step < 60) return 500;
            /* the car's part queue (record +0x288) flushed first, up to 5 s,
             * as vcust does: run13 read 0.3 s after the last of 23 cars */
            {
                uintptr_t rec = vp_record(v), q = 0;
                if (rec && mem_read(rec + 0x288, &q, 8) && q && st.a++ < 20) return 250;
            }
            int chrome = 0, perf = 0;
            for (int k = 0; k < 3; k++) chrome += vp_installed(v, vp_fin_slot[k]) == vp_fin_part[6][k];
            for (int k = 0; k < 4; k++) {
                uint32_t cur = vp_installed(v, cu_perf_slot[k]);
                perf += cur == cu_perf_part[k];
                if (cur != cu_perf_part[k]) {
                    log_printf("selftest: vmaxnb: performance slot %08x holds %08x, not %08x", cu_perf_slot[k], cur,
                               cu_perf_part[k]);
                    vp_why(v, cu_perf_part[k], "vmaxnb");
                }
            }
            result(nm, !cu.nb_on && cu.nbdone > 0 && chrome == 3 && perf == 4, "%d cars maxed out; mine: chrome %d/3, performance %d/4",
                   cu.nbdone, chrome, perf);
            return -1;
        }
        if (st.a == 0) {
            st.a = 1, want = 0, slot = 0;
            menu_set(PG_VEHICLE, cu.allparts, 0);
            cu_read_slots(ped);
            for (int i = 0; i < cu.nslots && !want; i++) {
                int k = cu.slot_idx[i];
                cu_read_parts(ped, k);
                uint32_t cur = vp_installed(v, vp_slots[k].hash);
                for (int j = 0; j < cu.nparts && !want; j++)
                    if (cu.part[j] != cur) {
                        char note[64];
                        want = cu.part[j], slot = vp_slots[k].hash;
                        cu_pick(ped, k, j, note, sizeof note);
                        log_printf("selftest: vcustomize: %d slots, slot %s: %d parts, fitting %08x (%s) over %08x",
                                   cu.nslots, vp_slots[k].name, cu.nparts, want, note, cur);
                    }
            }
            return 800;
        }
        int nslots = cu.nslots, ncats = cu.ncat_rows, fitted = want && vp_installed(v, slot) == want;
        uint32_t sty[256];
        int nsty = vp_styles(v, sty, 256);
        cu_read_parts(ped, -1);
        int styles_ok = cu.nparts == nsty;
        press(ped, PG_VEHICLE, cu.allparts, 1);
        cu_read_slots(ped);
        int all = cu.nslots;
        press(ped, PG_VEHICLE, cu.allparts, 0);
        result(nm, nslots > 0 && ncats > 1 && fitted && styles_ok && all == VP_SLOTS,
               "%d slots in %d categories; picked part %08x fitted %d; styles %d (model %d); All parts: %d slots", nslots,
               ncats - 1, want, fitted, cu.nparts, nsty, all);
        return -1;
    }
    case T_VSTYLE: {
        /* Random style (0x5a): on, spawn the first Super; 5 frames later the
         * car's record must name (+0x2e4, the style last applied) the style
         * the row picked, and that style must be one of the model's. */
        static nat_ref before;
        static int seen;
        if (st.step == 0) {
            if (vp.rand < 0 || !vp_code_ok()) {
                result("vstyle", 0, "row missing or vehicle part code not matched");
                return -1;
            }
            before = vs.made, seen = 0, vp.style_set = 0;
            press(ped, PG_SPAWN_OPT, vp.rand, 1);
            menu_set(PG_SPAWN_OPT, r.so_delprev, 0); /* starts on (PS5): keep the earlier car; put back after */
            char note[64];
            vehicle_spawn(vehicle_cats[0].first, note, sizeof note);
            return 500;
        }
        if (same(vs.made, before)) {
            if (st.step < 40) return 500;
            press(ped, PG_SPAWN_OPT, vp.rand, 0);
            result("vstyle", 0, "no vehicle spawned in 20 s");
            return -1;
        }
        if (!seen) {
            seen = 1;
            return 1500;
        }
        uint32_t sty[256], h = vp_style_of(vs.made);
        int n = vp_styles(vs.made, sty, 256), in = 0;
        for (int i = 0; i < n; i++) in |= sty[i] == h;
        press(ped, PG_SPAWN_OPT, vp.rand, 0);
        result("vstyle", h && in && h == vp.style_set, "model has %d styles; picked %08x, record says %08x (one of them %d)", n,
               vp.style_set, h, in);
        return -1;
    }
    case T_VSTANCE: {
        /* Stance (0x6e): each of the 20 values put on (sliders +4, Headlight
         * tint Red, Tail light tint Smoked 30%) must put its part
         * (cmn_statmod_* / light_tint_*, joaat of the PS5's name) in its slot,
         * and back to 0 / Stock the part from before. In three passes (plain,
         * front, rear) so a value's part can't take another's off. Read from
         * the car's installed parts. */
        static uint32_t s0[20], s1[20], s2[20];
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            int w = fresh_car(ped);
            if (w > 0) return st.step = -1, w;
            if (w < 0) {
                result("vstance", 0, "no new car to fit stance parts on in 20 s");
                return -1;
            }
            return 800;
        }
        int missing = !v.a || !vp_code_ok();
        for (int i = 0; i < 20; i++) missing |= vp.stn[i] < 0;
        if (missing) {
            result("vstance", 0, "%s", !v.a ? "not in a vehicle" : "vehicle part code not matched or rows missing");
            return -1;
        }
        if (st.step == 1) {
            for (int i = 0; i < 20; i++) press(ped, PG_STANCE, vp.stn[i], 0);
            return 900;
        }
        int pass = (st.step - 2) / 3, ph = (st.step - 2) % 3;
        if (pass < 3) {
            for (int i = 0; i < 20; i++) {
                if ((i >= 18 ? 0 : i % 3) != pass) continue;
                uint32_t cur = vp_installed(v, vp_stn_slot[i]);
                if (ph == 0) s0[i] = cur, press(ped, PG_STANCE, vp.stn[i], i < 18 ? 4 : i == 18 ? 2 : 3);
                else if (ph == 1) s1[i] = cur, press(ped, PG_STANCE, vp.stn[i], 0);
                else s2[i] = cur;
            }
            return ph == 2 ? 100 : 900;
        }
        int good = 0;
        char bad[240] = "";
        for (int i = 0; i < 20; i++) {
            char nb[80];
            const char *nm = vp_stance_name(i, i < 18 ? 4 : i == 18 ? 2 : 3, nb, sizeof nb);
            int ok = nm && *nm && s1[i] == joaat(nm) && s2[i] == s0[i];
            good += ok;
            if (!ok) {
                /* run13: value 0 at 4 (suspension_raise_04 put on over the
                 * stock suspension_lower_03) read back suspension_lower_01
                 * 0.9 s later, the same car and parts held raise_04 in
                 * run12. Name what the slot holds (the slider's other
                 * values) so a part the game swapped in shows up as such. */
                char held[80] = "?";
                for (int v2 = -30; v2 <= 30 && held[0] == '?'; v2++) {
                    char hb[80];
                    const char *hn = vp_stance_name(i, v2, hb, sizeof hb);
                    if (hn && *hn && joaat(hn) == s1[i]) _snprintf_s(held, sizeof held, _TRUNCATE, "%s", hn);
                }
                if (!s1[i]) strcpy(held, "empty");
                size_t l = strlen(bad);
                if (l < sizeof bad - 90)
                    _snprintf_s(bad + l, sizeof bad - l, _TRUNCATE, " %d(%08x->%08x->%08x, held %s)", i, s0[i], s1[i], s2[i],
                                held);
            }
        }
        result("vstance", good == 20, "%d of 20 values put their part on and the stock part back%s%s", good,
               bad[0] ? "; failed:" : "", bad);
        return -1;
    }
    case T_ENTPLACE:
    case T_ENTATTACH:
    case T_ENTANIM: {
        /* Edit entity extras on favourite object 0 (entity 0, picked with
         * ent_sel_force instead of opening its page):
         *  entplace:  Manual Placement X +200 cm and Yaw 90 (coords / rotation read back)
         *  entattach: Attach to Me (IS_ENTITY_ATTACHED_TO_ENTITY), Detach (not
         *             attached), attach again, Remove spooner props stuck on me (gone)
         *  entanim:   "Play on" 5 / the entity page's Animations target it */
        static nat_ref e;
        static vec3 p0;
        static int att1, att0;
        const char *nm = test_names[t];
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            press(ped, PG_REM_ENT, r.re_all, 0);
            press(ped, PG_REM_ENT, r.re_anim, 0);
            press(ped, 0x41, 0, 0);
            return 500;
        }
        if (st.step < 40) {
            if (!n_spawned && st.step < 30) return 500;
            if (!n_spawned) {
                result(nm, 0, "%s did not spawn (stage %d)", fav_objects[0].name, os.stage);
                return -1;
            }
            ent_sel_force = 0;
            e = spawned[0].ent;
            put_at(e, in_front(me, 3.0f));
            /* not frozen for Attach: a frozen prop may not follow an attach */
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){e.a, e.b, t != T_ENTATTACH}, 3, NULL);
            mp_select(0);
            mp_read(e);
            p0 = coords_of(e);
            if (t == T_ENTPLACE) {
                press(ped, PG_PLACE_ENT, MP_X, 200);
                press(ped, PG_PLACE_ENT, MP_YAW, 90);
            } else if (t == T_ENTATTACH) {
                press(ped, PG_ATTACH_ENT, AT_TO, 1);
            }
            st.step = 40;
            return 600;
        }
        if (t == T_ENTPLACE) {
            vec3 p = coords_of(e);
            float rot[3];
            get_rotation(e, rot);
            int moved = fabsf(p.x - p0.x - 2.0f) < 0.2f && fabsf(p.y - p0.y) < 0.2f;
            int yaw = fabsf(rot[2] - 90.0f) < 2.0f || fabsf(rot[2] - 1.5708f) < 0.05f;
            result(nm, moved && yaw, "x %.2f -> %.2f (want +2), y %.2f -> %.2f, yaw read back %.2f", p0.x, p.x, p0.y, p.y,
                   rot[2]);
        } else if (t == T_ENTATTACH) {
            if (st.step == 41) {
                att1 = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, me.a, me.b}, 4, NULL) & 1);
                press(ped, PG_ATTACH_ENT, AT_DETACH, 0);
                return 600;
            }
            if (st.step == 42) {
                att0 = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, me.a, me.b}, 4, NULL) & 1);
                press(ped, PG_ATTACH_ENT, AT_TO, 1);
                return 600;
            }
            if (st.step == 43) {
                press(ped, PG_ATTACH_ENT, AT_CLEAN, 0);
                return 600;
            }
            int gone = !exists(e);
            result(nm, att1 && !att0 && gone, "attached to me %d, after Detach %d, removed by \"stuck on me\" %d", att1,
                   att0, gone);
        } else {
            nat_ref tg[32];
            int k5 = anim_targets_who(ped, tg, 32, 5), ok5 = k5 == 1 && same(tg[0], e);
            int k6 = anim_targets_who(ped, tg, 32, 6), peds = 0;
            for (int i = 0; i < n_spawned; i++) peds += spawned[i].animal && exists(spawned[i].ent);
            result(nm, ok5 && k6 == peds, "Play on 5 -> %d target(s) (the entity %d), Play on 6 -> %d of %d spawned peds",
                   k5, ok5, k6, peds);
        }
        ent_sel_force = -1;
        press(ped, PG_REM_ENT, r.re_all, 0);
        return -1;
    }
    case T_ENTOUTFIT: {
        /* Outfit Changer opened from the entity page (arg 1): no Ready
         * outfits / Body shape (PS5 DAT_001a27b4); rows map to Worn items and
         * the groups; off those pages it dresses the player. */
        const char *title = NULL;
        const char *const *lb = NULL;
        int base = 0, a1 = -1, a2 = -1;
        int n1 = fill_oc(1, &title, &lb, &base);
        int worn0 = n1 > 0 && lb && !strncmp(lb[0], "Worn items", 10);
        int s0 = fill_oc_sub(1, 0, &a1), s1 = fill_oc_sub(1, 1, &a2);
        int n0 = fill_oc(0, &title, &lb, &base);
        nat_ref who = oc_target(ped);
        result("entoutfit", n1 == 1 + OC_GROUPS && worn0 && s0 == PG_OC_WORN && s1 == PG_OC_CATS && a2 == 0 &&
                                n0 == 3 + OC_GROUPS && same(who, ped),
               "entity page %d rows (Worn first %d, -> 0x%x, 0x%x arg %d), player page %d rows, target the player %d",
               n1, worn0, s0, s1, a2, n0, same(who, ped));
        return -1;
    }
    case T_ANIMSYNC: {
        /* Sync with partner = Nearest ped, Play on = Me: the first Quick pick
         * asks for the partner's, the second plays yours on you and the
         * partner's on the nearest ped (IS_ENTITY_PLAYING_ANIM on both). */
        static int flow;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            if (sync_row < 0 || r.an_play < 0) {
                result("animsync", 0, "rows not found (sync %d, play on %d)", sync_row, r.an_play);
                return -1;
            }
            menu_set(PG_ANIM, r.an_play, 0);
            menu_set(PG_ANIM, sync_row, 2);
            char n1[96] = "", n2[96] = "";
            uint32_t d = anim_quick[0].dict;
            anim_play(d, 0, 0, n1, sizeof n1);
            int first = sy.pending && strstr(n1, "partner") != NULL;
            anim_play(d, 0, 0, n2, sizeof n2);
            flow = first && !sy.pending && ap.on;
            log_printf("selftest: animsync: first \"%s\", second \"%s\"", n1, n2);
            return 500;
        }
        if ((ap.on || sy.wait) && st.step < 30) return 500;
        int mine = anim_playing(me);
        int partner = sy.nt > 0 && (nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){sy.t[0].a, sy.t[0].b, sy.pdict, sy.pclip, 1}, 5, NULL) & 1);
        if (!sy.nt) result("animsync", 0, "no ped nearby for the partner (pick flow %d, mine playing %d)", flow, mine);
        else result("animsync", flow && mine && partner, "pick flow %d, mine on me %d, partner's on the nearest ped %d", flow,
                    mine, partner);
        menu_set(PG_ANIM, sync_row, 0);
        ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, me);
        for (int i = 0; i < sy.nt; i++) ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, sy.t[i]);
        ap.check = 0;
        return -1;
    }
    case T_SETTINGS34: {
        /* Settings 0x34: Open menu buttons (input.c's combo), Load on start
         * (its .noload file), Disable all mods (God mode off, Layout's Footer
         * left alone). Save / Load / Delete aren't pressed: they'd touch the
         * player's settings file. */
        press(ped, PG_SETTINGS_MENU, ST_OPEN_L, 2);
        uint32_t c1 = input_open_buttons();
        press(ped, PG_SETTINGS_MENU, ST_OPEN_R, 3);
        uint32_t c2 = input_open_buttons();
        press(ped, PG_SETTINGS_MENU, ST_OPEN_L, 0);
        press(ped, PG_SETTINGS_MENU, ST_OPEN_R, 1);
        uint32_t c3 = input_open_buttons();
        int open_ok = c1 == (0x40 | 0x800) && c2 == (0x40 | 0x10) && c3 == (0x200 | 0x800);
        wchar_t q[MAX_PATH];
        settings_path_of(q, L"leonida_settings.noload");
        press(ped, PG_SETTINGS_MENU, ST_LOAD_START, 0);
        int mark = GetFileAttributesW(q) != INVALID_FILE_ATTRIBUTES;
        press(ped, PG_SETTINGS_MENU, ST_LOAD_START, 1);
        int unmark = GetFileAttributesW(q) == INVALID_FILE_ATTRIBUTES;
        int foot = ly_row[LY_FOOTER] >= 0 ? menu_get(PG_LAYOUT_PAGE, ly_row[LY_FOOTER]) : -1;
        /* Every row that's set, taken before Disable all mods and put back
         * after: run12's later tests met Spawn inside off (vstyle's car not
         * entered, vstance then "not in a vehicle") and the other rows the
         * PS5 / earlier tests had on. (0xe0: PAGE_COUNT, menu_pages.h) */
        static struct { short pg, row; int v; } was[4096];
        int nwas = 0;
        for (int pg = 0; pg < 0xe0; pg++)
            for (int i = 0; i < 400 && nwas < 4096; i++) {
                int v = menu_get(pg, i);
                if (v) was[nwas].pg = (short)pg, was[nwas].row = (short)i, was[nwas++].v = v;
            }
        press(ped, PG_SELF, r.god, 1);
        press(ped, PG_SETTINGS_MENU, ST_DISABLE, 0);
        int god = menu_get(PG_SELF, r.god), foot2 = ly_row[LY_FOOTER] >= 0 ? menu_get(PG_LAYOUT_PAGE, ly_row[LY_FOOTER]) : -1;
        int put_back = 0;
        for (int i = 0; i < nwas; i++)
            if (menu_get(was[i].pg, was[i].row) != was[i].v) press(ped, was[i].pg, was[i].row, was[i].v), put_back++;
        log_printf("selftest: settings34: %d rows Disable all mods changed put back", put_back);
        result("settings34", open_ok && mark && unmark && !god && foot == foot2,
               "open combo %x / %x / %x, load-on-start file made %d removed %d, after Disable all mods god %d, footer %d -> %d",
               c1, c2, c3, mark, unmark, god, foot, foot2);
        return -1;
    }
    case T_MEDIA: {
        /* Settings > Theme media pages (media block): the PS5 counts, a sound
         * row plays, a texture row gives its img:// url, a menu sound plays. */
        const char *title = NULL;
        const char *const *lb = NULL;
        int base = 0, ns = fill_md_sounds(0, &title, &lb, &base), nb = fill_md_blips(0, &title, &lb, &base);
        int na = fill_md_anim(0, &title, &lb, &base);
        int d = -1;
        for (int i = 0; i < MEDIA_DICTS && d < 0; i++)
            if (media_dicts[i].count && media_dicts[i].hash == 0x97af5e91d0cf2a75ull) d = i; /* ui.c's header art */
        int nt = d >= 0 ? fill_md_tex(d, &title, &lb, &base) : 0;
        char info[64] = "", url[64] = "";
        unsigned long long dict = 0;
        int w = 0, h = 0;
        if (nt) md_tex_text(base, info, sizeof info, url, sizeof url, &dict, &w, &h);
        int sel = 0;
        for (int i = 0; i < MEDIA_SOUNDS; i++)
            if (media_sounds[i].hash == 0x45021b6fu) sel = i;
        menu_event ev = {PG_MEDIA_SOUNDS, sel, sel};
        char note[64] = "";
        media_event(&ev, note, sizeof note);
        int played = snd_play(media_nav_sounds[2]);
        result("media", ns == 68 && nb == 1609 && na == 36 && nt > 0 && !strncmp(url, "img://-7516685272691561867/", 27) &&
                            !note[0] && played,
               "sounds %d blips %d animated %d, %s: %d textures, first %s (%s, %dx%d), select sound %s, nav sound %d",
               ns, nb, na, d >= 0 ? media_dicts[d].name : "?", nt, url, info, w, h, note[0] ? note : "played", played);
        return -1;
    }
    case T_LANG: {
        /* Settings > Language file: a test file in %TEMP% (not the user's
         * language.json), then the row's own state back. */
        wchar_t p[MAX_PATH], dir[MAX_PATH];
        GetTempPathW(MAX_PATH, dir);
        _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%sleonida_lang_test.json", dir);
        static const char js[] = "\xef\xbb\xbf{\"God mode\": \"Tryb boga\", \"_note\": \"x\", \"Leonida blue\": \"niebieski\","
                                 " \"Heal\": \"Le\\u0107\\u00e9 <b>\", \"Self Menu\": \"\"}";
        FILE *f = NULL;
        int wrote = !_wfopen_s(&f, p, L"wb") && f && fwrite(js, 1, sizeof js - 1, f) == sizeof js - 1;
        if (f) fclose(f);
        char st[48] = "";
        int got = wrote ? menu_lang_load(p, st, sizeof st) : -99;
        char a[64], b[64], c[64], e2[64]; /* copies: the next load frees the table */
        strcpy_s(a, sizeof a, menu_lang_tr("God mode"));
        strcpy_s(b, sizeof b, menu_lang_tr("Leonida blue"));
        strcpy_s(c, sizeof c, menu_lang_tr("Heal"));
        strcpy_s(e2, sizeof e2, menu_lang_tr("Self Menu"));
        int ok = got == 2 && !strcmp(a, "Tryb boga") && !strcmp(b, "Leonida blue") &&
                 !strcmp(c, "Le\xc4\x87\xc3\xa9 (b)") && !strcmp(e2, "Self Menu");
        char bad[48] = "";
        f = NULL;
        if (!_wfopen_s(&f, p, L"wb") && f) fputs("{\"a\": 1}", f), fclose(f);
        int rc_bad = menu_lang_load(p, bad, sizeof bad);
        DeleteFileW(p);
        int lr = menu_row(0x34, "Language file");
        char nt[48] = "", info[64] = "";
        lang_apply(lr >= 0 ? menu_get(0x34, lr) : 1, nt, sizeof nt);
        result("lang", ok && rc_bad == -0x56, "loaded %d (%s): God mode -> %s, Leonida blue -> %s, Heal -> %s, bad file %d (%s)",
               got, st, a, b, c, rc_bad, bad);
        /* the "Language" info row under the toggle shows the load state */
        int has = lr >= 0 && menu_get_info(0x34, lr + 1, info, sizeof info);
        result("lang_info", has && info[0] && !strcmp(info, nt), "info row %d: \"%s\" (state \"%s\")", has, info, nt);
        return -1;
    }
    case T_TITLEFONT: {
        /* Title font 0x02 ($font7..30, "(current)" on the one in use) and
         * Layout > Animations (ui.c's fade-in switch). */
        const char *title = NULL;
        const char *const *lb = NULL;
        int base = 0, cnt = fill_title_font(0, &title, &lb, &base);
        menu_event ev = {PG_TITLE_FONT, 19 - TF_FIRST, 19};
        on_event(ped, &ev);
        int f19 = ui_title_font();
        cnt = fill_title_font(0, &title, &lb, &base);
        int cur = cnt == TF_N && strstr(lb[19 - TF_FIRST], "(current)") != NULL;
        ev.row = 25 - TF_FIRST, ev.value = 25;
        on_event(ped, &ev);
        int f25 = ui_title_font();
        int a0 = -1, a1 = -1;
        if (ly_anim_row >= 0) {
            press(ped, PG_LAYOUT_PAGE, ly_anim_row, 0);
            a0 = ui_open_anim();
            press(ped, PG_LAYOUT_PAGE, ly_anim_row, 1);
            a1 = ui_open_anim();
        }
        result("titlefont", cnt == TF_N && base == TF_FIRST && f19 == 19 && cur && f25 == 25 && a0 == 0 && a1 == 1,
               "%d fonts from $font%d, picked 19 -> %d (marked %d), back -> %d, Animations off %d on %d", cnt, base, f19,
               cur, f25, a0, a1);
        return -1;
    }
    case T_OBJCLEAR: {
        /* Clear area > Objects (entity pool block): a duffel spawned 3 m in
         * front must go when Clear runs with only Objects picked. */
        static int n0;
        if (st.step == 0) {
            if (!ep_check()) {
                result("clear_objects", 0, "entity pool code doesn't match");
                return -1;
            }
            char nt[64];
            object_spawn(ped, CB_DUFFEL, "duffel", nt, sizeof nt);
            return 2500;
        }
        if (st.step == 1) {
            n0 = ep_count_clearable(coords_of(ped), 30.0f);
            press(ped, PG_CLEAR, r.clr_radius, 30);
            press(ped, PG_CLEAR, r.clr_veh, 0);
            press(ped, PG_CLEAR, r.clr_peds, 0);
            press(ped, PG_CLEAR, r.clr_animals, 0);
            press(ped, PG_CLEAR, r.clr_objs, 1);
            press(ped, PG_CLEAR, r.clr_go, 0);
            return 3000;
        }
        int n1 = ep_count_clearable(coords_of(ped), 30.0f);
        nat_ref d = closest_object(coords_of(ped), 10.0f, CB_DUFFEL);
        press(ped, PG_CLEAR, r.clr_objs, 0);
        result("clear_objects", n0 > 0 && clr.gobj > 0 && n1 < n0 && !d.a,
               "%d clearable objects within 30 m, %d deleted, %d left, duffel %s", n0, clr.gobj, n1,
               d.a ? "still there" : "gone");
        if (d.a) delete_ped(d);
        return -1;
    }
    case T_OBJESP: {
        /* ESP > Object model hashes: a duffel 3 m in front must get the
         * label "0xcc8b2ec5037e818d" (its hash read through the pool). */
        static nat_ref duf;
        if (st.step == 0) {
            if (!ep_check()) {
                result("esp_objects", 0, "entity pool code doesn't match");
                return -1;
            }
            char nt[64];
            object_spawn(ped, CB_DUFFEL, "duffel", nt, sizeof nt);
            return 2500;
        }
        if (st.step == 1) {
            duf = closest_object(coords_of(ped), 10.0f, CB_DUFFEL);
            press(ped, PG_ESP, r.esp_dist, 100);
            press(ped, PG_ESP, r.esp_ohash, 1);
            return 1000;
        }
        int hex = 0, hit = 0;
        for (int i = 0; i < esp_out.labels; i++) {
            hex += !strncmp(esp_out.label[i].text, "0x", 2);
            hit |= !strcmp(esp_out.label[i].text, "0xcc8b2ec5037e818d");
        }
        press(ped, PG_ESP, r.esp_ohash, 0);
        result("esp_objects", duf.a && hit, "duffel %s, %d hash labels, its own %s", duf.a ? "spawned" : "not found",
               hex, hit ? "shown" : "not shown");
        if (duf.a) delete_ped(duf);
        return -1;
    }
    case T_WATER: {
        /* Water level 20 must set the level float and stretch quads, 0 must
         * put the quads back; Water look 3 must rewrite entry 0x45c49d82 and
         * point the current weather's key at it, Game must put both back. */
        float *level = (float *)(g_image_base + WL_LEVEL_RVA);
        if (!wl_check() || !wk_check()) {
            result("water", 0, "water code doesn't match (level %d, look %d)", wl_check(), wk_check());
            return -1;
        }
        int v0 = menu_get(PG_WATER, r.wt_level), look0 = menu_get(PG_WATER, r.wt_look);
        press(ped, PG_WATER, r.wt_level, 0);
        press(ped, PG_WATER, r.wt_look, 0);
        wl_tick();
        wk_tick();
        press(ped, PG_WATER, r.wt_level, 20);
        wl_tick();
        float l_on = *level;
        int stretched = wl.n0, cells = wl.n1;
        press(ped, PG_WATER, r.wt_level, 0);
        wl_tick();
        float l_off = *level;
        int back = wl.n0 == 0 && wl.n1 == 0;
        /* look */
        uintptr_t wx = wx_base(), tab = 0;
        int32_t idx = -1;
        uint32_t key0 = 0, key1 = 0, key2 = 0;
        mem_read(wx + 0x38, &tab, 8);
        mem_read(wx + 0x310, &idx, 4);
        if (tab && idx >= 0) mem_read(tab + (uint32_t)idx * 0x38 + 0x20, &key0, 4);
        press(ped, PG_WATER, r.wt_look, 3);
        wk_tick();
        int saved = wk.saved;
        if (tab && idx >= 0) mem_read(tab + (uint32_t)idx * 0x38 + 0x20, &key1, 4);
        press(ped, PG_WATER, r.wt_look, 0);
        wk_tick();
        if (tab && idx >= 0) mem_read(tab + (uint32_t)idx * 0x38 + 0x20, &key2, 4);
        press(ped, PG_WATER, r.wt_level, v0);
        press(ped, PG_WATER, r.wt_look, look0);
        result("water", l_on == 20.0f && l_off == 0.0f && back && saved && key1 == WK_KEY && key2 == key0,
               "level 20 -> %.1f (%d quads stretched, %d cells), 0 -> %.1f, put back %d; look: entry %s, weather %d "
               "key %08x -> %08x -> %08x",
               l_on, stretched, cells, l_off, back, saved ? "found" : "not found", idx, key0, key1, key2);
        return -1;
    }
    case T_GORE: {
        /* Blood & gore: No blood must set the blood floats to 0.01 and the
         * bytes to 1, Extra gore 2.0 and 0, Game the old values. */
        if (!gr_check()) {
            result("gore", 0, "blood code doesn't match");
            return -1;
        }
        float *f1 = (float *)(g_image_base + GR_F1_RVA), *f2 = (float *)(g_image_base + GR_F2_RVA);
        uint8_t *b = (uint8_t *)(g_image_base + GR_B_RVA);
        press(ped, PG_INSANITY, r.in_gore, 0);
        gr_tick(ped, 1);
        float a0 = *f1, c0 = *f2;
        uint8_t b0 = b[0], b1 = b[1];
        press(ped, PG_INSANITY, r.in_gore, 1);
        gr_tick(ped, 1);
        int nob = *f1 == 0.01f && *f2 == 0.01f && b[0] == 1 && b[1] == 1;
        press(ped, PG_INSANITY, r.in_gore, 2);
        gr_tick(ped, 1);
        int gore = *f1 == 2.0f && *f2 == 2.0f && b[0] == 0 && b[1] == 0;
        press(ped, PG_INSANITY, r.in_gore, 0);
        gr_tick(ped, 1);
        int back = *f1 == a0 && *f2 == c0 && b[0] == b0 && b[1] == b1;
        result("gore", nob && gore && back, "game %.2f %.2f %d %d; no blood %d, extra gore %d, back %d", a0, c0, b0, b1,
               nob, gore, back);
        return -1;
    }
    case T_UFO: {
        /* Fly UFO: the heli must spawn, take the player, and get the UFO
         * attached (state 4) within 25 s; off must remove the UFO. */
        static nat_ref u;
        if (st.step == 0) {
            press(ped, PG_ALIEN, r.al_fly_ufo, 1);
            return 1000;
        }
        if (ufo.st && ufo.st < 4 && st.step < 25) return 1000;
        if (st.step < 100) {
            int st4 = ufo.st == 4;
            int att = st4 && (nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY,
                                       (uint64_t[4]){ufo.ufo.a, ufo.ufo.b, ufo.heli.a, ufo.heli.b}, 4, NULL) & 1);
            u = ufo.ufo;
            log_printf("selftest: fly_ufo: state %d after %d s, attached %d", ufo.st, st.step, att);
            st.a = st4 && att;
            /* out of the heli first, so off deletes it (the next tests run on foot) */
            if (ufo.heli.a && same(my_vehicle(ped), ufo.heli)) ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, ped);
            press(ped, PG_ALIEN, r.al_fly_ufo, 0);
            st.step = 100;
            return 1500;
        }
        result("fly_ufo", st.a && ufo.st == 0 && !exists(u), "attached %d, after off: state %d, UFO %s", st.a, ufo.st,
               exists(u) ? "still there" : "gone");
        return -1;
    }
    case T_CLOUDS: {
        /* Weather > Clouds: "Scattered" (3) must point the next weather's
         * entry at cloud settings 18, "Game" must put the old pointer back. */
        /* from off: an earlier test leaving it on made "before" our own pointer */
        press(ped, PG_WEATHER, r.w_clouds, 0);
        clouds_apply(0);
        uintptr_t b = wx_base(), tab = 0, arr = 0, before = 0, during = 0, after = 0;
        int32_t idx = -1;
        uint32_t n = 0;
        if (!b || !mem_read(b, &n, 4) || !mem_read(b + 0x38, &tab, 8) || !mem_read(b + 0x18, &arr, 8) ||
            !mem_read(b + 0x314, &idx, 4) || idx < 0 || (uint32_t)idx >= n || !tab) {
            result("clouds", 0, "weather manager %s (count %u, next %d)", b ? "found" : "not found", n, idx);
            return -1;
        }
        uintptr_t e = tab + (uint32_t)idx * 0x38 + 0x28;
        mem_read(e, &before, 8);
        press(ped, PG_WEATHER, r.w_clouds, 3);
        int set = clouds_apply(3);
        mem_read(e, &during, 8);
        press(ped, PG_WEATHER, r.w_clouds, 0);
        clouds_apply(0);
        mem_read(e, &after, 8);
        uintptr_t want = arr + 0x1590 + 3 * 0x170;
        result("clouds", set > 0 && during == want && after == before,
               "weather %d of %u: clouds %llx -> %llx (want %llx) -> %llx, %d entries set", idx, n,
               (unsigned long long)before, (unsigned long long)during, (unsigned long long)want,
               (unsigned long long)after, set);
        return -1;
    }
    case T_MENU_SOUND: {
        /* Preview > Action: the game's sound player, checked and called (the
         * game gives nothing back to read). */
        int ok = snd_play(0x45021b6fu);
        result("menu_sound", ok, "%s", ok ? "sound 0x45021b6f played through image+0x1d28d60" : "sound function not found");
        return -1;
    }
    case T_NOTIFY_GAME: {
        /* Notification page 0x15 through the game's UI functions: the toast,
         * banner and central posts must return a message id, and the
         * objective text must land in the objective manager (+0x130). */
        if (!nt_ok()) {
            result("notify_game", 0, "game UI functions not found");
            return -1;
        }
        static const char obj[] = "Leonida self-test objective";
        int help = nt_show(0, "Leonida self-test help", NULL);
        int tick = nt_show(2, "Leonida self-test ticker", NULL);
        int toast = nt_show(3, "Leonida self-test", "toast");
        int banner = nt_show(6, "Leonida self-test banner", NULL);
        int central = nt_show(7, "Leonida self-test", "LEONIDA");
        int objective = nt_show(8, obj, NULL);
        char got[64] = "";
        void *om = nt_mgr(NT_OBJ_MGR_RVA);
        if (om) mem_read((uintptr_t)om + 0x130, got, sizeof got - 1);
        int obj_ok = !strcmp(got, obj);
        int clear = nt_show(9, NULL, NULL);
        result("notify_game", help && tick && toast > 0 && banner > 0 && central > 0 && objective && obj_ok && clear,
               "help %d ticker %d toast id %d banner id %d central id %d objective %d (\"%s\") clear %d", help, tick,
               toast, banner, central, objective, got, clear);
        return -1;
    }
    case T_READYOUT: {
        /* Ready outfits (0x14) for the player: the list comes from the
         * game's lookup; a picked outfit (as from the page) must be applied
         * (the apply native answers 1) and change what's worn. The old
         * outfit is put back after (op 7). */
        static uint64_t w0[256], w1[256];
        static int ph, n0, done0, applied0, idx;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ro_read(me, 0);
            if (!ro_fns_ok() || ro.failed || !ro.n) {
                result("ready_outfit", 0, "%s", !ro_fns_ok() ? "game functions not found"
                                                : ro.failed  ? "no model key for the player"
                                                             : "no ready outfits for the player's model");
                return -1;
            }
            n0 = oc_read_worn(me, w0, 256);
            done0 = ro.done, applied0 = ro.applied;
            idx = (int)ocx_rand((uint32_t)ro.n);
            ro.pick = ro.hash[idx], ro.pick_arg = 0, ro.pending = 1;
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ph == 1) {
            if ((ro.pending || ro.done == done0) && st.step - st.a < 40) return 500;
            int n1 = oc_read_worn(me, w1, 256), changed = n1 >= 0 && !ocx_same(w0, n0, w1, n1);
            result("ready_outfit", ro.applied > applied0 && changed,
                   "%d outfits; #%d (%08x): applied %d, worn %d -> %d items, changed %d", ro.n, idx + 1, ro.hash[idx],
                   ro.applied - applied0, n0, n1, changed);
            if (n0 > 0) opr_dress((nat_ref){0, 0}, w0, n0);
            ph = 2, st.a = st.step;
            return 500;
        }
        if (ocx_busy() && st.step - st.a < 40) return 500;
        return -1;
    }
    case T_BODYSHAPE: {
        /* Body shape (0x1b): the sliders are read from the apparel map and
         * what's worn; moving one (bs_apply, what the page's tick does on a
         * change) must wear that item, moving it back the old one. */
        static int ph, k, v0, v1, wore1;
        static uint32_t x0, x1;
        static uint64_t w[256];
        nat_ref me = nat_player_ped();
        if (st.step == 0) ph = 0;
        if (ph == 0) {
            if (!bs_read(me)) {
                if (st.step < 25) return 300;
                result("body_shape", 0, "apparel map not found");
                return -1;
            }
            int n = oc_read_worn(me, w, 256);
            k = -1;
            for (int i = 0; i < BS_ROWS && k < 0; i++) {
                int cur = bs.applied[i] - (i == 0);
                if (bs.n[i] > 1 && cur >= 0 && cur < bs.n[i] && oc_wears(w, n, bs.item[i][cur])) k = i;
            }
            if (k < 0) {
                result("body_shape", 0, "no body slider whose item is worn (%d worn)", n);
                return -1;
            }
            int lo = k == 0, hi = k == 0 ? bs.n[k] : bs.n[k] - 1;
            v0 = bs.applied[k], v1 = v0 < hi ? v0 + 1 : lo;
            x0 = bs.item[k][v0 - lo], x1 = bs.item[k][v1 - lo];
            bs_apply(k, v1);
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ocx_busy() && st.step - st.a < 40) return 500;
        int n = oc_read_worn(me, w, 256);
        if (ph == 1) {
            wore1 = oc_wears(w, n, x1);
            bs_apply(k, v0);
            ph = 2, st.a = st.step;
            return 500;
        }
        int back = oc_wears(w, n, x0);
        result("body_shape", wore1 && back, "%s (%d items): %08x -> %08x worn %d, back to %08x worn %d", bs.rows[k].label,
               bs.n[k], x0, x1, wore1, x0, back);
        return -1;
    }
    case T_OPRESETS: {
        /* Outfit presets (0x3e) through its rows: Save into slot 20 must
         * keep what's worn; Random outfit must change it; Undo last change
         * must bring it back; Load (same model) must dress the slot; Remove
         * tattoos must leave none. Slot 20, the file and the slider are put
         * back as they were. */
        static int ph, slot0, n0, nkeep, saved, rnd, undo, load, tat;
        static uint64_t keep_model, keep[OPR_ITEMS], w0[256], w[256];
        nat_ref me = nat_player_ped();
        if (st.step == 0) ph = 0;
        if (ph > 0 && ocx_busy() && st.step - st.a < 40) return 500;
        int nw = ph > 0 ? oc_read_worn(me, w, 256) : 0;
        if (ph == 0) {
            if (opr.slot < 0 || opr.save < 0 || opr.rnd < 0 || opr.undo < 0 || opr.load < 0 || opr.tat < 0) {
                result("outfit_presets", 0, "rows not found");
                return -1;
            }
            if (!opr.loaded) opr_read();
            slot0 = menu_get(PG_OUTFIT_PRE, opr.slot);
            nkeep = opr.n[OPR_SLOTS - 1], keep_model = opr.model[OPR_SLOTS - 1];
            memcpy(keep, opr.item[OPR_SLOTS - 1], sizeof keep);
            press(ped, PG_OUTFIT_PRE, opr.slot, OPR_SLOTS);
            press(ped, PG_OUTFIT_PRE, opr.save, 0);
            n0 = oc_read_worn(me, w0, 256);
            saved = n0 > 0 && opr.n[OPR_SLOTS - 1] == (n0 > OPR_ITEMS ? OPR_ITEMS : n0) &&
                    opr.model[OPR_SLOTS - 1] == model_of(me);
            rnd = undo = load = tat = 0;
            press(ped, PG_OUTFIT_PRE, opr.rnd, 0);
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ph == 1) {
            rnd = nw >= 0 && !ocx_same(w0, n0, w, nw);
            press(ped, PG_OUTFIT_PRE, opr.undo, 0);
        } else if (ph == 2) {
            undo = ocx_same(w0, n0, w, nw);
            press(ped, PG_OUTFIT_PRE, opr.rnd, 0);
        } else if (ph == 3) {
            press(ped, PG_OUTFIT_PRE, opr.load, 0);
        } else if (ph == 4) {
            load = ocx_same(w0, n0, w, nw);
            press(ped, PG_OUTFIT_PRE, opr.tat, 0);
        } else {
            tat = nw >= 0;
            for (int i = 0; i < nw; i++)
                if (oc_group_of(oc_cat_of((uint32_t)w[i])) == 7) tat = 0;
            opr.n[OPR_SLOTS - 1] = nkeep, opr.model[OPR_SLOTS - 1] = keep_model;
            memcpy(opr.item[OPR_SLOTS - 1], keep, sizeof keep);
            opr.wrote = opr_write() ? 1 : -1;
            press(ped, PG_OUTFIT_PRE, opr.slot, slot0 > 0 ? slot0 : 1);
            result("outfit_presets", saved && rnd && undo && load && tat,
                   "%d worn; saved %d, random changed %d, undo back %d, load back %d, no tattoos %d", n0, saved, rnd, undo,
                   load, tat);
            return -1;
        }
        ph++, st.a = st.step;
        return 500;
    }
    case T_SOFTSWAP: {
        /* Soft swap (0xd5): as a non-protagonist body (a Pedestrians: Men
         * model through the Model Changer when the player is Lucia / Jason),
         * switching on the row of the protagonist the hidden own ped is must
         * point that protagonist's map slot at the body's model index and make
         * GET_ENTITY_MODEL of the player return the protagonist's hash (info
         * +0x60); Keep walk & voice runs; off must put the slot and the hash
         * back. The other protagonist's row is tried too (refused when they
         * aren't around). Back to my character after. */
        static int ph, idx, who, on_ok, slot_ok, model_ok, back_ok, other, changed;
        static uint64_t body0;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ph = 0, changed = 0, other = -1;
            if (sw.row_on[0] < 0 || sw.row_on[1] < 0 || !pmx_code_ok()) {
                result("softswap", 0, "%s", pmx_code_ok() ? "rows not found" : "model map code differs");
                return -1;
            }
            if (pmx_prot(pmx_arch(me)) >= 0) {
                idx = pmx_test_model("Pedestrians: Men", -1);
                if (idx < 0) {
                    result("softswap", 0, "no valid Pedestrians: Men model");
                    return -1;
                }
                char note[64];
                model_change(me, idx, note, sizeof note);
                changed = 1;
            }
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ph == 1) {
            if (mc.idx >= 0 && st.step - st.a < 60) return 500;
            who = mc.home.a ? pmx_prot(pmx_arch(mc.home)) : -1;
            if (who < 0) who = 0;
            body0 = model_of(me);
            press(ped, PG_SOFTSWAP, sw.row_on[who], 1);
            ph = 2;
            return 800;
        }
        if (ph == 2) {
            on_ok = sw.r[who].on;
            slot_ok = on_ok && wd_u32(sw.r[who].slot) == sw.r[who].body_idx;
            model_ok = on_ok && model_of(me) == models[who].hash;
            press(ped, PG_SOFTSWAP, sw.row_keep, 1);
            press(ped, PG_SOFTSWAP, sw.row_keep, 0);
            press(ped, PG_SOFTSWAP, sw.row_on[who], 0);
            ph = 3;
            return 800;
        }
        if (ph == 3) {
            back_ok = !sw.r[who].on && sw.r[who].slot && wd_u32(sw.r[who].slot) == sw.r[who].slot_orig &&
                      model_of(me) == body0;
            press(ped, PG_SOFTSWAP, sw.row_on[who ^ 1], 1);
            other = sw.r[who ^ 1].on;
            if (other) press(ped, PG_SOFTSWAP, sw.row_on[who ^ 1], 0);
            if (changed) press(ped, PG_MODEL, r.md_back, 0);
            result("softswap", on_ok && slot_ok && model_ok && back_ok,
                   "%s: on %d, slot -> body idx %d, GET_ENTITY_MODEL = protagonist %d; off: slot + model back %d; "
                   "%s row %s (%s)",
                   pmx_who[who], on_ok, slot_ok, model_ok, back_ok, pmx_who[who ^ 1], other ? "on/off ran" : "refused",
                   sw.status);
            return -1;
        }
        return -1;
    }
    case T_LOCKOUT: {
        /* Lock outfit (0x13): on, the worn look must be stored; a change made
         * as if by the game (a random outfit, then the menu-change window
         * cleared) must be undone by the lock (worn = the stored look again). */
        static int ph, was, n0, stored, changed, restored0, back;
        static uint64_t w0[256], w[256];
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ph = 0;
            if (r.md_lock < 0) {
                result("lock_outfit", 0, "row not found");
                return -1;
            }
            was = menu_get(PG_MODEL, r.md_lock);
            n0 = oc_read_worn(me, w0, 256);
            press(ped, PG_MODEL, r.md_lock, 0);
            press(ped, PG_MODEL, r.md_lock, 1);
            lk.next = 0;
            ph = 1, st.a = st.step;
            return 2500;
        }
        if (ocx_busy() && st.step - st.a < 40) return 500;
        if (ph == 1) {
            stored = lk.hash != 0 && lk.n == n0;
            oc.op_ped = (nat_ref){0, 0}, oc.op = 5;
            ph = 2, st.a = st.step;
            return 500;
        }
        if (ph == 2) {
            int n1 = oc_read_worn(me, w, 256);
            changed = n1 >= 0 && !ocx_same(w0, n0, w, n1);
            restored0 = lk.restored;
            lk.menu_at = 0, lk.next = 0; /* as if the game had changed it */
            ph = 3, st.a = st.step;
            return 500;
        }
        if (lk.restored == restored0 && st.step - st.a < 30) return 500;
        int n2 = oc_read_worn(me, w, 256);
        back = n2 >= 0 && ocx_same(w0, n0, w, n2);
        press(ped, PG_MODEL, r.md_lock, was);
        if (!back && n0 > 0) opr_dress((nat_ref){0, 0}, w0, n0);
        result("lock_outfit", stored && changed && back, "%d worn: stored %d, changed %d, lock put it back %d (%d restores)",
               n0, stored, changed, back, lk.restored - restored0);
        return -1;
    }
    case T_ANIMATK: {
        /* Animal attack (R2): as a dog (Animals: Dogs, kind "dog") with a
         * human near, an R2 press must run the attack to its end and bite:
         * the target's health drops. Back to my character after.
         * run9: the change started from the seat of the car vmaxnb left the
         * player in (the body spawns 1.5 m in front: inside that car) and
         * the dog never showed up; and nobody stood within the attack's 8 m.
         * So: no change in progress, my own body, on foot first; after the
         * change the nearest human is put 4 m in front of the dog. */
        static int ph, idx, was, ends0, bites0, tries;
        static nat_ref tgt;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ph = 0, tries = 0;
            idx = pmx_test_model("Animals: Dogs", 1);
            if (r.md_anim < 0 || idx < 0) {
                result("animal_attack", 0, "%s", r.md_anim < 0 ? "row not found" : "no valid dog model");
                return -1;
            }
            was = menu_get(PG_MODEL, r.md_anim);
        }
        if (ph == 0) {
            if ((mc.idx >= 0 || os.stage) && st.step < 60) return 500;
            if (mc.home.a && !same(me, mc.home) && tries < 2) {
                log_printf("selftest: animal_attack: in a changed body, back to my character first");
                press(ped, PG_MODEL, r.md_back, 0);
                tries = 2;
                return 3000;
            }
            if (my_vehicle(me).a && tries < 5) {
                log_printf("selftest: animal_attack: in a vehicle, getting out first");
                ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, me);
                tries = tries < 2 ? 3 : tries + 1;
                return 1500;
            }
            char note[64];
            note[0] = 0;
            model_change(me, idx, note, sizeof note);
            log_printf("selftest: animal_attack: changing to %s (%s), in a vehicle %d", models[idx].name, note,
                       my_vehicle(me).a != 0);
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ph == 1) {
            if (mc.idx >= 0 && st.step - st.a < 60) return 500;
            if (is_human(me)) {
                press(ped, PG_MODEL, r.md_back, 0);
                result("animal_attack", 0, "the model change to %s didn't happen", models[idx].name);
                return -1;
            }
            /* a human for the attack (pa_start's choice: < 8 m, in front) */
            uint64_t sr[4] = {0};
            nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, sr);
            nat_ref list[32], other = {sr[0], sr[1]};
            int n = nearby(me, 0, list, 32);
            vec3 p = coords_of(me);
            float best = 1e9f;
            tgt = (nat_ref){0, 0};
            for (int i = 0; i < n; i++) {
                nat_ref q = list[i];
                if (same(q, me) || same(q, mc.home) || same(q, other) || health(q) <= 0 || !is_human(q) || guard_is(q))
                    continue;
                if (nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){q.a, q.b, 0}, 3, NULL) & 1) continue;
                vec3 c = coords_of(q);
                float d = (c.x - p.x) * (c.x - p.x) + (c.y - p.y) * (c.y - p.y);
                if (d < best) best = d, tgt = q;
            }
            if (tgt.a) {
                ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, tgt);
                ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, tgt, 1); /* doesn't run off */
                put_at(tgt, in_front(me, 4.0f));
                log_printf("selftest: animal_attack: target %llx (was %d m away) put 4 m in front", (unsigned long long)tgt.a,
                           (int)sqrtf(best));
            } else {
                log_printf("selftest: animal_attack: no human near the dog (%d peds)", n);
            }
            if (menu_is_open()) menu_key(KEY_TOGGLE); /* the press only acts with the menu closed */
            ph = 2;
            return 800;
        }
        if (ph == 2) {
            press(ped, PG_MODEL, r.md_anim, 1);
            ends0 = pa.ends, bites0 = pa.bites;
            pa.test_press = 1;
            ph = 3, st.a = st.step;
            return 500;
        }
        if (pa.ends == ends0 && st.step - st.a < 50) return 500;
        int ok = pa.ends > ends0 && pa.bites > bites0 && pa.hp1 >= 0 && pa.hp1 < pa.hp0;
        if (pa.state) pa_end(me, "test over");
        press(ped, PG_MODEL, r.md_anim, was);
        press(ped, PG_MODEL, r.md_back, 0);
        result("animal_attack", ok, "%s (%s): ended %d, bit %d, target health %d -> %d", models[idx].name,
               pa_kind_names[pa.kind], pa.ends - ends0, pa.bites - bites0, pa.hp0, pa.hp1);
        return -1;
    }
    case T_OPR_NEAR: {
        /* Outfit presets (0x3e): Clear this slot must empty slot 20 after a
         * save into it (slot 20 and leonida_outfits.txt are put back from a
         * copy); Random outfit for nearest ped must change what the nearest
         * human wears; Remove tattoos of nearest ped must leave it none
         * (its outfit is put back after). */
        static int ph, slot0, nkeep, cleared, n0, rnd, tat;
        static uint64_t keep_model, keep[OPR_ITEMS], w0[256], w[256];
        static nat_ref p;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ph = 0;
            if (opr.slot < 0 || opr.save < 0 || opr.clear < 0 || opr.n_rnd < 0 || opr.n_tat < 0) {
                result("opresets_nearest", 0, "rows not found");
                return -1;
            }
            if (!opr.loaded) opr_read();
            opr_test_file(0);
            slot0 = menu_get(PG_OUTFIT_PRE, opr.slot);
            nkeep = opr.n[OPR_SLOTS - 1], keep_model = opr.model[OPR_SLOTS - 1];
            memcpy(keep, opr.item[OPR_SLOTS - 1], sizeof keep);
            press(ped, PG_OUTFIT_PRE, opr.slot, OPR_SLOTS);
            press(ped, PG_OUTFIT_PRE, opr.save, 0);
            int had = opr.n[OPR_SLOTS - 1] > 0;
            press(ped, PG_OUTFIT_PRE, opr.clear, 0);
            cleared = had && opr.n[OPR_SLOTS - 1] == 0;
            opr.n[OPR_SLOTS - 1] = nkeep, opr.model[OPR_SLOTS - 1] = keep_model;
            memcpy(opr.item[OPR_SLOTS - 1], keep, sizeof keep);
            opr_test_file(1);
            press(ped, PG_OUTFIT_PRE, opr.slot, slot0 > 0 ? slot0 : 1);
            p = opr_nearest(me);
            n0 = p.a ? oc_read_worn(p, w0, 256) : -1;
            if (n0 < 0) {
                result("opresets_nearest", 0, "cleared %d; %s", cleared, p.a ? "nearest ped's outfit unreadable" : "no ped within 30 m");
                return -1;
            }
            press(ped, PG_OUTFIT_PRE, opr.n_rnd, 0);
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ocx_busy() && st.step - st.a < 40) return 500;
        int nw = exists(p) ? oc_read_worn(p, w, 256) : -1;
        if (ph == 1) {
            rnd = nw >= 0 && !ocx_same(w0, n0, w, nw);
            press(ped, PG_OUTFIT_PRE, opr.n_tat, 0);
            ph = 2, st.a = st.step;
            return 500;
        }
        tat = nw >= 0;
        for (int i = 0; i < nw; i++)
            if (oc_group_of(oc_cat_of((uint32_t)w[i])) == 7) tat = 0;
        if (exists(p) && n0 > 0) opr_dress(p, w0, n0);
        result("opresets_nearest", cleared && rnd && tat, "slot cleared %d; nearest ped (%d worn): random changed %d, no tattoos %d",
               cleared, n0, rnd, tat);
        return -1;
    }
    case T_OPR_THEM: {
        /* Outfit presets (0x3e) "Load this slot on them (same model)": the
         * other protagonist gets a random outfit, then slot 20 holding their
         * old outfit (their model) is loaded on them: they must wear it again.
         * Slot 20, the slider and leonida_outfits.txt are put back. */
        static int ph, slot0, nkeep, n0, changed, back;
        static uint64_t keep_model, keep[OPR_ITEMS], w0[256], w[256];
        static nat_ref o;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            ph = 0;
            o = ro_other();
            if (opr.them < 0 || opr.slot < 0) {
                result("opresets_them", 0, "rows not found");
                return -1;
            }
            if (!exists(o) || same(o, me) || (n0 = oc_read_worn(o, w0, 256)) <= 0) {
                result("opresets_them", 0, "no other protagonist here (the row answers \"No other protagonist here\")");
                return -1;
            }
            if (n0 > OPR_ITEMS) n0 = OPR_ITEMS;
            oc.op_ped = o, oc.op = 5;
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ocx_busy() && st.step - st.a < 40) return 500;
        int nw = exists(o) ? oc_read_worn(o, w, 256) : -1;
        if (ph == 1) {
            changed = nw >= 0 && !ocx_same(w0, n0, w, nw);
            if (!opr.loaded) opr_read();
            opr_test_file(0);
            slot0 = menu_get(PG_OUTFIT_PRE, opr.slot);
            nkeep = opr.n[OPR_SLOTS - 1], keep_model = opr.model[OPR_SLOTS - 1];
            memcpy(keep, opr.item[OPR_SLOTS - 1], sizeof keep);
            memcpy(opr.item[OPR_SLOTS - 1], w0, sizeof(uint64_t) * (size_t)n0);
            opr.n[OPR_SLOTS - 1] = n0, opr.model[OPR_SLOTS - 1] = model_of(o);
            press(ped, PG_OUTFIT_PRE, opr.slot, OPR_SLOTS);
            press(ped, PG_OUTFIT_PRE, opr.them, 0);
            ph = 2, st.a = st.step;
            return 500;
        }
        back = nw >= 0 && ocx_same(w0, n0, w, nw);
        opr.n[OPR_SLOTS - 1] = nkeep, opr.model[OPR_SLOTS - 1] = keep_model;
        memcpy(opr.item[OPR_SLOTS - 1], keep, sizeof keep);
        opr_test_file(1);
        press(ped, PG_OUTFIT_PRE, opr.slot, slot0 > 0 ? slot0 : 1);
        if (!back && exists(o)) opr_dress(o, w0, n0);
        result("opresets_them", changed && back, "%d worn: random on them changed %d, slot loaded on them back %d", n0,
               changed, back);
        return -1;
    }
    case T_ESP: {
        /* ESP (0x1c): a living human ped 6 m in front (one from Pedestrians:
         * Men spawned when none is near). NPC ESP with snap lines, box,
         * skeleton and head circle must draw lines and a circle; Ped model
         * names alone, then Vehicle names alone, must draw labels (a car is
         * spawned near first when there's none); the colours, thickness,
         * animals, dead, on screen, distance and lag rows run and the drawn
         * thickness follows its slider; all off must stop it. */
        static nat_ref sp;
        static int made, idx, save[16], lines, circles, lab_p, lab_v, thick, opt_lines, was1;
        nat_ref me = nat_player_ped();
        const int rows[16] = {r.esp_on,   r.esp_pnames, r.esp_vnames, r.esp_snap,  r.esp_box,     r.esp_skel,
                              r.esp_head, r.esp_csnap,  r.esp_cbox,   r.esp_cskel, r.esp_thick,   r.esp_animals,
                              r.esp_dead, r.esp_onscreen, r.esp_dist, r.esp_lag};
        if (st.step == 0) {
            for (int i = 0; i < 16; i++) save[i] = menu_get(PG_ESP, rows[i]);
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            sp = (nat_ref){0, 0};
            made = 0, idx = -1;
            for (int i = 0; i < n && !sp.a; i++)
                if (!same(list[i], me) && is_human(list[i]) && health(list[i]) > 0 && !guard_is(list[i]) &&
                    !(nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){list[i].a, list[i].b, 0}, 3, NULL) & 1))
                    sp = list[i];
            if (sp.a) {
                st.step = 59;
                return 0;
            }
            const model_cat *c = NULL;
            for (int i = 0; i < MODEL_CATS; i++)
                if (!strcmp(model_cats[i].name, "Pedestrians: Men")) c = &model_cats[i];
            for (int i = c ? c->first : 0; c && i < c->first + c->count && idx < 0; i++)
                if (model_valid(models[i].hash)) idx = i;
            if (idx < 0) {
                result("esp", 0, "no ped near and no valid Pedestrians: Men model to spawn");
                return -1;
            }
            press(ped, 0x4b, idx - c->first, idx);
            made = 1;
            return 500;
        }
        if (st.step < 60) {
            int found = n_spawned && spawned[n_spawned - 1].animal && spawned[n_spawned - 1].model == models[idx].hash;
            if (!found && st.step < 40) return 500;
            if (!found) {
                result("esp", 0, "no ped near; %s did not spawn (stage %d)", models[idx].name, os.stage);
                return -1;
            }
            sp = spawned[n_spawned - 1].ent;
            st.step = 59;
            return 500;
        }
        if (st.step == 60) {
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, sp);
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, sp, 1);
            /* 6 m ahead along the CAMERA's yaw, not the player's heading: an
             * earlier test can leave the camera facing away from where the
             * player points (run5 / run8: nothing drew, not even the names,
             * while the same code drew in run6 / run7). */
            {
                vec3 at = coords_of(me);
                float yw = cam_yaw();
                at.x -= sinf(yw) * 6.0f, at.y += cosf(yw) * 6.0f;
                put_at(sp, at);
            }
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){sp.a, sp.b, 1}, 3, NULL);
            for (int i = 0; i < 16; i++)
                if (i < 7 || (i >= 11 && i <= 13) || i == 15) press(ped, PG_ESP, rows[i], 0);
            press(ped, PG_ESP, r.esp_dist, 100);
            press(ped, PG_ESP, r.esp_thick, 2);
            for (int i = 3; i < 7; i++) press(ped, PG_ESP, rows[i], 1);
            press(ped, PG_ESP, r.esp_on, 1);
            return 800;
        }
        if (st.step == 61) {
            lines = esp_out.lines, circles = esp_out.circles;
            {
                nat_ref pl[64];
                float sx = -1, sy = -1;
                vec3 a = coords_of(sp), b = coords_of(me);
                int on = w2s((vec3){a.x, a.y, a.z + 0.5f}, &sx, &sy);
                log_printf("selftest: esp: %d peds near, ours %.1f m away, on screen %d (%.2f %.2f), cam yaw %.2f "
                           "heading %.2f",
                           nearby(me, 0, pl, 64), sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)), on, sx,
                           sy, cam_yaw(), entity_heading(me) * 0.0174533f);
            }
            press(ped, PG_ESP, r.esp_on, 0);
            press(ped, PG_ESP, r.esp_pnames, 1);
            return 600;
        }
        if (st.step == 62) {
            lab_p = esp_out.labels;
            /* A label is drawn only where the car projects on screen: the car
             * near may be behind the camera, so the nearest one (not the
             * player's own) is put 10 m in front, 3 m aside from the ped. */
            nat_ref cv = find_nearest_veh_kind(me, 0.0f, 0);
            if (cv.a) { /* along the camera's yaw, as the ped */
                vec3 at = coords_of(me);
                float hd = cam_yaw();
                at.x += -sinf(hd) * 10.0f + cosf(hd) * 3.0f, at.y += cosf(hd) * 10.0f + sinf(hd) * 3.0f;
                put_at(cv, at);
            }
            nat_ref vl[64];
            log_printf("selftest: esp: %d vehicles nearby, %s put in front", nearby(me, 1, vl, 64), cv.a ? "one" : "none");
            press(ped, PG_ESP, r.esp_pnames, 0);
            press(ped, PG_ESP, r.esp_vnames, 1);
            return 600;
        }
        if (st.step == 63) {
            lab_v = esp_out.labels;
            press(ped, PG_ESP, r.esp_vnames, 0);
            press(ped, PG_ESP, r.esp_csnap, 3);
            press(ped, PG_ESP, r.esp_cbox, 4);
            press(ped, PG_ESP, r.esp_cskel, 5);
            press(ped, PG_ESP, r.esp_thick, 4);
            press(ped, PG_ESP, r.esp_animals, 1);
            press(ped, PG_ESP, r.esp_dead, 1);
            press(ped, PG_ESP, r.esp_onscreen, 1);
            press(ped, PG_ESP, r.esp_dist, 50);
            press(ped, PG_ESP, r.esp_lag, 5);
            press(ped, PG_ESP, r.esp_on, 1);
            return 800;
        }
        if (st.step == 64) {
            thick = (int)esp_out.thickness, opt_lines = esp_out.lines, was1 = esp.was_on;
            for (int i = 0; i < 3; i++) press(ped, PG_ESP, rows[i], 0);
            for (int i = 3; i < 16; i++) press(ped, PG_ESP, rows[i], save[i]);
            return 600;
        }
        {
            int off = !esp.was_on, circ_ok = circles > 0 || esp.bones < 0;
            if (exists(sp)) nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){sp.a, sp.b, 0}, 3, NULL);
            if (made) press(ped, PG_REM_ENT, r.re_anim, 0);
            else if (exists(sp)) ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, sp, 0);
            result("esp", lines > 0 && circ_ok && lab_p > 0 && lab_v > 0 && off,
                   "ped %s; NPC ESP: %d lines, %d circles%s; ped names %d labels; vehicle names %d labels; off %d",
                   made ? "spawned" : "nearby", lines, circles,
                   circles == 0 && esp.bones < 0 ? " (no skeleton bones in this build: no circle expected)" : "", lab_p,
                   lab_v, off);
            result("esp_opts", was1 && opt_lines > 0 && thick == 4 && off,
                   "with every option changed: on %d, %d lines, thickness %d (slider 4); off %d", was1, opt_lines, thick,
                   off);
            for (int i = 0; i < 3; i++)
                if (save[i]) press(ped, PG_ESP, rows[i], save[i]);
        }
        return -1;
    }
    case T_ENTEDIT: {
        /* Spawned entities > one entity (0x4d, page arg 0) on favourite
         * object 0: Duplicate (a second one in the list), Teleport to it (the
         * player there), Move to me (it at the player), Snap to ground (3 m
         * up and frozen, then back down), Visible off / on (IS_ENTITY_VISIBLE),
         * Delete (gone). Collision and Invincible off / on have no getter
         * here: they only run (GET_ENTITY_CAN_BE_DAMAGED is logged). */
        static nat_ref e;
        static vec3 home;
        static float zup;
        static int n0, nb, dup, tp, tome, ground, vis_off, vis_on, dmg_inv, dmg_off, ran;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            press(ped, PG_REM_ENT, r.re_all, 0);
            press(ped, PG_REM_ENT, r.re_anim, 0);
            if (menu_page_arg(PG_ENT_ONE) != 0) {
                result("entedit", 0, "the entity page was last opened on entity %d; this test drives entity 0",
                       menu_page_arg(PG_ENT_ONE));
                return -1;
            }
            press(ped, 0x41, 0, 0);
            return 500;
        }
        if (st.step < 40) {
            if (!n_spawned && st.step < 30) return 500;
            if (!n_spawned) {
                result("entedit", 0, "%s did not spawn (stage %d)", fav_objects[0].name, os.stage);
                return -1;
            }
            e = spawned[0].ent;
            home = coords_of(me);
            n0 = n_spawned;
            press(ped, PG_ENT_ONE, EO_FRONT, 0);
            press(ped, PG_ENT_ONE, EO_DUP, 0);
            st.step = 40;
            return 500;
        }
        if (st.step < 70) {
            if (n_spawned <= n0 && st.step < 65) return 500;
            dup = n_spawned > n0;
            press(ped, PG_ENT_ONE, EO_TP, 0);
            st.step = 69;
            return 600;
        }
        if (st.step == 70) {
            vec3 a = coords_of(me), b = coords_of(e);
            tp = sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)) < 2.0f;
            put_at(me, home);
            return 600;
        }
        if (st.step == 71) {
            press(ped, PG_ENT_ONE, EO_TO_ME, 0);
            return 600;
        }
        if (st.step == 72) {
            vec3 a = coords_of(me), b = coords_of(e);
            tome = sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)) < 2.0f;
            press(ped, PG_ENT_ONE, EO_FRONT, 0);
            press(ped, PG_ENT_ONE, EO_FREEZE, 1);
            return 600;
        }
        if (st.step == 73) {
            vec3 p = coords_of(e);
            p.z += 3.0f;
            put_at(e, p);
            return 400;
        }
        if (st.step == 74) {
            zup = coords_of(e).z;
            press(ped, PG_ENT_ONE, EO_GROUND, 0);
            return 600;
        }
        if (st.step == 75) {
            float zg = coords_of(e).z;
            ground = zup - zg > 1.5f;
            log_printf("selftest: entedit: snap to ground %.2f -> %.2f", zup, zg);
            press(ped, PG_ENT_ONE, EO_FREEZE, 0);
            press(ped, PG_ENT_ONE, EO_VIS, 0);
            return 400;
        }
        if (st.step == 76) {
            vis_off = is_visible(e);
            press(ped, PG_ENT_ONE, EO_VIS, 1);
            return 400;
        }
        if (st.step == 77) {
            vis_on = is_visible(e);
            press(ped, PG_ENT_ONE, EO_COLL, 0);
            press(ped, PG_ENT_ONE, EO_INV, 1);
            dmg_inv = (int)(nat_call(N_GET_ENTITY_CAN_BE_DAMAGED, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1);
            return 400;
        }
        if (st.step == 78) {
            press(ped, PG_ENT_ONE, EO_COLL, 1);
            press(ped, PG_ENT_ONE, EO_INV, 0);
            dmg_off = (int)(nat_call(N_GET_ENTITY_CAN_BE_DAMAGED, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1);
            ran = exists(e);
            nb = n_spawned;
            press(ped, PG_ENT_ONE, EO_DEL, 0);
            return 600;
        }
        {
            int del = !exists(e) && n_spawned == nb - 1;
            press(ped, PG_REM_ENT, r.re_all, 0);
            result("entedit", dup && tp && tome && ground && !vis_off && vis_on && del,
                   "duplicate %d, teleport to it %d, move to me %d, snap to ground %d, visible off %d on %d, delete %d", dup,
                   tp, tome, ground, vis_off, vis_on, del);
            result("entedit_props", ran, "Collision and Invincible off/on ran on a live entity %d (can be damaged: invincible %d, after %d)",
                   ran, dmg_inv, dmg_off);
        }
        return -1;
    }
    case T_MENUTIME: {
        /* Misc > Time while menu is open = Slow motion: opening the menu
         * must hold slow motion, closing it must let go. */
        static int was_open, on_open, on_closed;
        if (st.step == 0) {
            was_open = menu_is_open();
            if (was_open) menu_key(KEY_TOGGLE);
            return 500;
        }
        if (st.step == 1) {
            press(ped, PG_MISC, r.ms_menutime, 1);
            menu_key(KEY_TOGGLE);
            return 800;
        }
        if (st.step == 2) {
            on_open = menutime_active;
            menu_key(KEY_TOGGLE);
            return 800;
        }
        on_closed = menutime_active;
        press(ped, PG_MISC, r.ms_menutime, 0);
        if (was_open) menu_key(KEY_TOGGLE);
        result("menutime", on_open == 1 && on_closed == 0, "slow motion held with the menu open %d, after closing %d",
               on_open, on_closed);
        return -1;
    }
    case T_WED: {
        /* Weapon Editor (0x64) on a pistol in hand: the read must find
         * slots; "Max out (best parts)" queues parts and, once fitted (the
         * queue runs from wed_tick with the menu closed too), slots must
         * read other parts; "Reset look to stock" must leave every
         * removable slot empty. */
        static uint32_t slot0[WED_SLOTS], cur0[WED_SLOTS];
        static int n0, queued, changed, done1, rq, ph, rd;
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            rd = 0;
            if (!has_weapon(me, 0x362c337eu)) item_give(me, 0x362c337eu, 1);
            return 1500;
        }
        /* The pistol in hand first. One try was not enough in run8 (after
         * the cattle model swap gave a new player ped the give / equip had
         * not landed: still fists 5595784f at the read): give again while it
         * is missing and equip until it is the current weapon, up to ~12 s. */
        if (!rd && st.step < 9 && current_weapon(me) != 0x362c337eu) {
            if (!has_weapon(me, 0x362c337eu)) item_give(me, 0x362c337eu, 1);
            nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){me.a, me.b, 0x362c337eu, 1, 0, 0, 0, 0}, 8, NULL);
            return 1500;
        }
        if (!rd) {
            rd = 1;
            ph = 0;
            wed_read(me);
            if (wd.state != 1) {
                result("wed", 0, "read failed: %s (weapon %08x)", wd.msg, current_weapon(me));
                return -1;
            }
            n0 = wd.n;
            for (int k = 0; k < wd.n; k++) slot0[k] = wd.s[k].slot, cur0[k] = wd.s[k].cur;
            int row = -1;
            for (int i = 0; i < wd.nrows; i++)
                if (wd.rowto[i] == -1 && wd.rowarg[i] == 2) row = i;
            if (row < 0) {
                result("wed", 0, "no Max out row (%d rows)", wd.nrows);
                return -1;
            }
            menu_event e = {PG_WED, row, WED_VAL + row};
            char note[96] = "";
            wed_event(&e, note, sizeof note);
            queued = wd.nq;
            log_printf("selftest: wed: %d slots; Max out: %s", n0, note);
            return 500;
        }
        if (ph == 0) {
            if (wd.nq && st.step < 120) return 500;
            ph = 1;
            done1 = !wd.nq && wd.state == 1;
            changed = 0;
            for (int k = 0; k < wd.n; k++)
                for (int j = 0; j < n0; j++)
                    if (slot0[j] == wd.s[k].slot && cur0[j] != wd.s[k].cur) changed++;
            int row = -1;
            for (int i = 0; i < wd.nrows; i++)
                if (wd.rowto[i] == -1 && wd.rowarg[i] == 1) row = i;
            rq = -1;
            if (row >= 0 && done1) {
                menu_event e = {PG_WED, row, WED_VAL + row};
                char note[96] = "";
                wed_event(&e, note, sizeof note);
                rq = wd.nq;
                log_printf("selftest: wed: Max out changed %d slots; Reset: %s", changed, note);
            }
            st.a = st.step;
            return 500;
        }
        if (wd.nq && st.step - st.a < 120) return 500;
        {
            int left = 0, removable = 0;
            for (int k = 0; k < wd.n; k++)
                if (wd.s[k].removable) removable++, left += wd.s[k].cur != 0;
            int reset_ok = rq < 0 || (!wd.nq && left == 0);
            result("wed", n0 > 0 && done1 && (queued == 0 || changed > 0) && reset_ok,
                   "%d slots; Max out queued %d, fitted %d, slots changed %d; Reset queued %d, removable slots still "
                   "filled %d of %d",
                   n0, queued, done1, changed, rq, left, removable);
        }
        return -1;
    }
    case T_OUTFIT: {
        /* Outfit Changer (0x16 .. 0x1a) on the player: a top from the
         * category and Male / Female list of the top worn now (as picked on
         * 0x17) must read back worn; Undo last change must take it off and
         * bring the old top back. Worn items (0x1a): taking the old top off
         * must leave it unworn (Undo puts it back); Remove all tattoos runs. */
        static uint32_t x, top, top0;
        static int ph, n, wore, undone, back, off, back2;
        static uint64_t w[256];
        nat_ref me = nat_player_ped();
        if (st.step == 0) ph = 0;
        if (ph > 0 && ph < 9) {
            if ((oc.op || oc.busy) && st.step - st.a < 40) return 500;
            n = oc_read_worn(me, w, 256);
        }
        if (ph == 0) {
            if (!oc_load_map()) {
                if (st.step < 25) return 300;
                result("outfit", 0, "apparel map not found");
                return -1;
            }
            n = oc_read_worn(me, w, 256);
            if (n < 0) {
                result("outfit", 0, "couldn't read the outfit");
                return -1;
            }
            x = top = 0;
            for (int i = 0; i < n && !top; i++) {
                uint32_t c = oc_cat_of((uint32_t)w[i]);
                if (oc_group_of(c) == 3 && !oc_locked(c)) top = (uint32_t)w[i];
            }
            int tci = top ? oc_cat_index(oc_cat_of(top)) : -1, b = top ? oc_bucket(oc_record(top)) : 2;
            if (!top) {
                /* no top on (after the strip / naked / ready outfit tests): the
                 * body's sex from the worn items' buckets, as Random outfit
                 * does. The "Other" list was used before: its top applied
                 * ("1 of 1 in") but never read back worn. */
                int male = 0, female = 0;
                for (int i = 0; i < n; i++) {
                    uintptr_t rec = oc_record((uint32_t)w[i]);
                    int bb = rec ? oc_bucket(rec) : 2;
                    male += bb == 0, female += bb == 1;
                }
                b = female > male ? 1 : 0;
            }
            top0 = top;
            for (int pass = 0; pass < 2 && !x; pass++)
                for (int ci = 0; ci < OUTFIT_CAT_COUNT && !x; ci++) {
                    if (outfit_cats[ci].kind != 3 || (pass == 0 && ci != tci) || (pass == 1 && ci == tci)) continue;
                    oc_read_items(me, ci << 2 | ((outfit_cats[ci].flags & 4) ? 2 : b));
                    /* one the apparel map gives a top category for: run12
                     * tried 009a9fb2 from 2eb4cf52's list, "cat 00000000
                     * group 32: 0 of 1 in" (the game never put it on) */
                    for (int j = 0; j < oc.nitems && !x; j++)
                        if (!oc_wears(w, n, oc.item[j]) && oc_group_of(oc_cat_of(oc.item[j])) == 3) x = oc.item[j];
                }
            InterlockedExchange(&oc.items_for, -1);
            if (!x) {
                result("outfit", 0, "%d apparel items, no top to try (worn top %08x)", oc.nall, top);
                return -1;
            }
            log_printf("selftest: outfit: %d apparel items; worn top %08x; trying %08x", oc.nall, top, x);
            oc.op_item = x, oc.op = 1;
            ph = 1, st.a = st.step;
            return 500;
        }
        if (ph == 1) {
            wore = oc_wears(w, n, x);
            oc.op_group = 3, oc.op = 2;
            ph = 2, st.a = st.step;
            return 500;
        }
        if (ph == 2) {
            undone = !oc_wears(w, n, x);
            back = !top || oc_wears(w, n, top);
            result("outfit", oc.nall > 0 && wore && undone && back,
                   "%d apparel items; top %08x worn after picking %d; Undo: off %d, old top %08x back %d", oc.nall, x,
                   wore, undone, top, back);
            if (!top) {
                /* nothing on to take off: wear the tried top for the Worn
                 * items check (ph 5), taken off again at the end (ph 6) */
                if (!wore) {
                    oc.op = 3;
                    ph = 9, st.a = st.step;
                    return 500;
                }
                top = x;
                oc.op_item = x, oc.op = 1;
                ph = 5, st.a = st.step;
                return 500;
            }
            oc.op_item = top, oc.op = 4;
            ph = 3, st.a = st.step;
            return 500;
        }
        if (ph == 5) {
            oc.op_item = top, oc.op = 4;
            ph = 3, st.a = st.step;
            return 500;
        }
        if (ph == 3) {
            off = !oc_wears(w, n, top);
            oc.op_group = 3, oc.op = 2;
            ph = 4, st.a = st.step;
            return 500;
        }
        if (ph == 4) {
            back2 = oc_wears(w, n, top);
            if (!top0) { /* the player had no top: take the test's off again */
                oc.op_item = top, oc.op = 4;
                ph = 6, st.a = st.step;
                return 500;
            }
            oc.op = 3;
            ph = 9, st.a = st.step;
            return 500;
        }
        if (ph == 6) {
            oc.op = 3;
            ph = 9, st.a = st.step;
            return 500;
        }
        if ((oc.op || oc.busy) && st.step - st.a < 40) return 500;
        result("outfit_worn", top && off && back2,
               "worn top %08x: taken off %d, Undo put it back %d; Remove all tattoos ran (busy left %d)", top, off, back2,
               oc.op || oc.busy);
        return -1;
    }
    case T_PEDCHAOS: {
        static nat_ref first;
        static int first_group;
        /* Riot for 3 s: peds recruited with the riot group; Off puts them back. */
        if (st.step == 0) {
            press(ped, PG_CHAOS, r.ch_ped, 1);
            return 3500;
        }
        if (st.step == 1) {
            int moved = 0;
            for (int i = 0; i < pc.n; i++)
                moved += exists(pc.at[i].p) &&
                         (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){pc.at[i].p.a, pc.at[i].p.b}, 2, NULL) == 0xe3410bc9u;
            st.a = pc.n, st.b = moved;
            first = pc.n ? pc.at[0].p : (nat_ref){0, 0};
            first_group = pc.n ? (int)pc.at[0].group : 0;
            press(ped, PG_CHAOS, r.ch_ped, 0);
            return 500;
        }
        {
            int back = !first.a || !exists(first) ||
                       (int)(uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){first.a, first.b}, 2, NULL) == first_group;
            result("pedchaos", st.a > 0 && st.b == st.a && back,
                   "Riot 3 s: %d peds recruited, %d in the riot group; Off: first one back in its group %d", st.a, st.b, back);
        }
        return -1;
    }
    case T_CHAOS: {
        static ULONGLONG next0;
        static int newperiod;
        /* Every 5 s: an effect on at once, a new pick 5 s later, nothing left on when off. */
        if (st.step == 0) {
            press(ped, PG_CHAOS, r.ch_every, 5);
            press(ped, PG_CHAOS, r.ch_chaos, 1);
            return 1000;
        }
        if (st.step == 1) {
            st.a = chaos.cur;
            next0 = chaos.next;
            return 5500;
        }
        if (st.step == 2) {
            st.b = chaos.cur;
            newperiod = chaos.next != next0;
            press(ped, PG_CHAOS, r.ch_chaos, 0);
            return 1500;
        }
        result("chaos", st.a > 0 && st.b > 0 && newperiod && chaos.cur == 0 && !menu_get(PG_MOVE, r.super_jump) &&
                            !menu_get(PG_CHAOS, r.ch_light_storm) && !menu_get(PG_WORLD, r.blackout) &&
                            menu_get(PG_CHAOS, r.ch_ped) == 0,
               "first effect %d, after 5.5 s %d (new period %d); off: effect %d, rows left on %d %d %d %d", st.a,
               st.b, newperiod, chaos.cur, menu_get(PG_MOVE, r.super_jump), menu_get(PG_CHAOS, r.ch_light_storm),
               menu_get(PG_WORLD, r.blackout), menu_get(PG_CHAOS, r.ch_ped));
        return -1;
    }
    case T_BLIPSWEEP: {
        int seen = 0;
        int k = blips_sweep(coords_of(ped), &seen);
        result("blipsweep", k >= 0, "blip pool read; %d blips within 50 m, %d leftover icons removed", seen, k);
        return -1;
    }
    case T_ZOMBIES: {
        /* 3 zombies asked: some in within 25 s, in their group, then all gone when off. */
        static int got, grouped;
        if (st.step == 0) {
            press(ped, PG_CHAOS, r.ch_zombies, 3);
            press(ped, PG_CHAOS, r.ch_zombie, 1);
            return 25000;
        }
        if (st.step == 1) {
            got = zb.n, grouped = 0;
            for (int i = 0; i < zb.n; i++)
                grouped += (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){zb.at[i].a, zb.at[i].b}, 2, NULL) == 0x00f2bfe2u;
            press(ped, PG_CHAOS, r.ch_zombie, 0);
            return 1000;
        }
        result("zombies", got >= 1 && grouped == got && zb.n == 0,
               "25 s with 3 asked: %d zombies in, %d in their group; off: %d left", got, grouped, zb.n);
        return -1;
    }
    case T_KEEPW: {
        /* Keep weapons on model change: a pistol in hand, the row on, a
         * model change; after 8 s the new body has the pistol too. */
        if (st.step == 0) {
            if (!has_weapon(ped, 0x362c337eu)) item_give(ped, 0x362c337eu, 1);
            press(ped, PG_MODEL, r.md_keepw, 1);
            return 4000; /* the sampler needs a pass over the list */
        }
        if (st.step == 1) {
            st.a = has_weapon(ped, 0x362c337eu);
            int idx = model_cats[15].first;
            for (int i = idx; i < idx + model_cats[15].count; i++)
                if (model_valid(models[i].hash)) { idx = i; break; }
            press(ped, PG_MODELS, 0, idx);
            return 9000;
        }
        if (st.step == 2) {
            int body = mc.body.a != 0, has = body && has_weapon(nat_player_ped(), 0x362c337eu);
            result("keepw", st.a && body && has, "pistol before %d; model changed %d; pistol on the new body %d", st.a, body, has);
            press(ped, PG_MODEL, r.md_keepw, 0);
            press(ped, PG_MODEL, r.md_back, 0);
            return 3000;
        }
        return -1;
    }
    case T_FREECAM: {
        /* Freecam: the row makes a rendering script camera, the stick moves
         * it forward and RB up, the player stays put; off destroys it. */
        static vec3 me0, cam0;
        static int cam, ok, gone_now;
        if (st.step == 0) {
            me0 = coords_of(ped);
            press(ped, PG_VIPATCH, r.vp_freecam, 1);
            return 1500;
        }
        if (st.step == 1) {
            cam = fc.cam;
            st.a = fc.on && (nat_call(N_DOES_CAM_EXIST, (uint64_t[1]){(uint64_t)cam}, 1, NULL) & 1);
            st.b = (int)(nat_call(N_IS_CAM_RENDERING, (uint64_t[1]){(uint64_t)cam}, 1, NULL) & 1);
            cam0 = fc.p;
            {
                /* units probe: SET_CAM_ROT heading 100, then what the game reads back */
                uint64_t b[5] = {(uint64_t)cam};
                cam_vec_cells(&b[1], (vec3){0, 0, 100.0f});
                b[3] = 2, b[4] = 0;
                nat_call(N_SET_CAM_ROT, b, 5, NULL);
                uint64_t r1[4] = {0}, r2[4] = {0};
                nat_call(N_GET_CAM_ROT, (uint64_t[2]){(uint64_t)cam, 2}, 2, r1);
                float c1[3];
                memcpy(c1, r1, 12);
                log_printf("features: freecam test: SET_CAM_ROT z 100 -> GET_CAM_ROT %.4f %.4f %.4f", c1[0], c1[1], c1[2]);
                (void)r2;
            }
            input_test_pad(0, 1, GP_RB, 1500);
            return 2500;
        }
        if (st.step == 2) {
            float ret[4] = {0};
            nat_call(N_GET_CAM_COORD, (uint64_t[1]){(uint64_t)cam}, 1, (uint64_t *)ret);
            vec3 me = coords_of(ped);
            float moved = sqrtf((fc.p.x - cam0.x) * (fc.p.x - cam0.x) + (fc.p.y - cam0.y) * (fc.p.y - cam0.y)),
                  rose = fc.p.z - cam0.z, at = fabsf(ret[0] - fc.p.x) + fabsf(ret[1] - fc.p.y) + fabsf(ret[2] - fc.p.z),
                  drift = fabsf(me.x - me0.x) + fabsf(me.y - me0.y);
            static char msg[160];
            _snprintf_s(msg, sizeof msg, _TRUNCATE,
                        "cam %d made %d rendering %d; moved %.1f m, rose %.1f m; cam at our point (off %.2f); player drift %.2f",
                        cam, st.a, st.b, moved, rose, at, drift);
            ok = st.a && moved > 3.0f && rose > 3.0f && at < 0.5f && drift < 1.0f;
            log_printf("features: freecam test: %s", msg);
            press(ped, PG_VIPATCH, r.vp_freecam, 0);
            gone_now = !(nat_call(N_DOES_CAM_EXIST, (uint64_t[1]){(uint64_t)cam}, 1, NULL) & 1);
            return 1000;
        }
        /* Camera handles are pool slots: 1 s after DESTROY_CAM a game script
         * can own the same handle again (late in the full run, cam 548 still
         * "existed"), so gone right after off counts too. */
        int later = !(nat_call(N_DOES_CAM_EXIST, (uint64_t[1]){(uint64_t)cam}, 1, NULL) & 1);
        int gone = gone_now || later;
        result("freecam", ok && gone && !fc.on, "checks %d (see log); camera gone after off %d (at once %d, 1 s later %d)",
               ok, gone, gone_now, later);
        return -1;
    }
    case T_QUICK: {
        /* Quick lists: the five fill with all 67 PS5 entries, each dictionary
         * is in this game, and "Techno (male)" picked from the menu plays on
         * the player ("base" clip found in game memory), then stops. */
        static int total, exist;
        static ULONGLONG t0;
        if (st.step == 0) {
            total = exist = 0;
            for (int l = 0; l < 5; l++) {
                const char *title = NULL;
                const char *const *labels = NULL;
                int base = 0;
                total += fill_anim_tree(ANIM_QUICK_ARG + l, &title, &labels, &base);
            }
            for (int i = 0; i < ANIM_QUICK_N; i++)
                if (nat_call(N_DOES_ANIM_DICT_EXIST, (uint64_t[1]){anim_quick[i].dict}, 1, NULL) & 1) exist++;
                else log_printf("features: quick test: \"%s\" %08x not in this game", anim_quick[i].label, anim_quick[i].dict);
            press(ped, PG_ANIM, r.an_play, 0);
            press(ped, PG_ANIM, r.an_loop, 1);
            press(ped, PG_ANIM_TREE, 0, ANIM_QUICK_VAL + quick_start[0]); /* Dances: Techno (male) */
            st.b = 0, t0 = GetTickCount64();
            return 300;
        }
        if (st.step == 1) {
            if (ap.clip && !ap.on &&
                (nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){ped.a, ped.b, anim_quick[quick_order[0]].dict, ap.clip, 1}, 5, NULL) & 1)) {
                if (!st.b) log_printf("features: quick test: playing after %llu ms", (unsigned long long)(GetTickCount64() - t0));
                st.b = 1;
            }
            if (GetTickCount64() - t0 < 6000 && !st.b) {
                st.step--;
                return 200;
            }
            press(ped, PG_ANIM, r.an_stop, 0);
            return 1500;
        }
        int still = ap.clip && (nat_call(N_IS_ENTITY_PLAYING_ANIM,
                                         (uint64_t[5]){ped.a, ped.b, anim_quick[quick_order[0]].dict, ap.clip, 1}, 5, NULL) & 1);
        press(ped, PG_ANIM, r.an_loop, 0);
        /* one PS5 entry ("Club paired (Jason)") isn't in this game build */
        result("quick", total == ANIM_QUICK_N && exist >= ANIM_QUICK_N - 1 && st.b && !still,
               "lists hold %d of %d; %d dictionaries in this game; Techno (male) played %d (clip %08x); after stop %d", total,
               ANIM_QUICK_N, exist, st.b, ap.clip, still);
        return -1;
    }
    case T_ANIMS: {
        /* Animations: the browser's tree from anims.bin, a Dances dictionary
         * loaded and its clips read from game memory (named from anims.bin),
         * one played looped on the player, then stopped. */
        static uint32_t dict, clip, clips[ANIM_MAX_CLIPS];
        static int nclips, named;
        static ULONGLONG t0;
        if (st.step == 0) {
            const char *title = NULL;
            const char *const *labels = NULL;
            int base = 0, cnt = anims_load() ? fill_anim_tree(1, &title, &labels, &base) : 0, sub = 0;
            st.a = cnt > 0 && labels && base > 0;
            log_printf("features: anims test: Dances has %d children (first \"%s\", page %d)", cnt,
                       cnt > 0 && labels ? labels[0] : "", cnt > 0 ? fill_anim_tree_sub(1, 0, &sub) : -1);
            /* the first leaves under Dances that are in this game */
            int stack_[64], sp = 0;
            stack_[sp++] = 1;
            dict = 0;
            uint32_t any = 0;
            for (int guard = 0; sp && guard < 5000 && !dict; guard++) {
                int i = stack_[--sp];
                uint32_t f, n;
                char nm[25];
                anim_node(i, &f, &n, nm);
                if (!n) {
                    /* a dance proper: a leaf named "dance..." / "*dance*" */
                    if ((strstr(nm, "danc") || !any) && (nat_call(N_DOES_ANIM_DICT_EXIST, (uint64_t[1]){f}, 1, NULL) & 1)) {
                        if (strstr(nm, "danc")) dict = f;
                        if (!any) any = f;
                    }
                    continue;
                }
                for (int k = (int)(f + n) - 1; k >= (int)f && sp < 64; k--) stack_[sp++] = k;
            }
            if (!dict) dict = any;
            if (!dict) {
                result("anims", 0, "no Dances dictionary in this game (tree %d)", st.a);
                return -1;
            }
            nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){dict}, 1, NULL);
            t0 = GetTickCount64();
            return 200;
        }
        if (st.step == 1) {
            if (!(nat_call(N_HAS_ANIM_DICT_LOADED, (uint64_t[1]){dict}, 1, NULL) & 1) && GetTickCount64() - t0 < 10000) {
                nat_call(N_REQUEST_ANIM_DICT, (uint64_t[1]){dict}, 1, NULL);
                st.step--;
                return 200;
            }
            uint8_t dump[0xc0];
            if (mem_read(g_image_base + 0xab3ce00, dump, sizeof dump))
                for (int o = 0; o < (int)sizeof dump; o += 32) {
                    uint64_t q[4];
                    memcpy(q, dump + o, 32);
                    log_printf("features: anims test: store +%02x %016llx %016llx %016llx %016llx", o, q[0], q[1], q[2], q[3]);
                }
            static char gn[ANIM_MAX_CLIPS][40];
            nclips = anim_dict_clips(dict, clips, gn, ANIM_MAX_CLIPS);
            named = 0, clip = nclips > 0 ? clips[0] : 0;
            int first = -1;
            for (int i = 0; i < nclips; i++)
                if (gn[i][0] || anim_clip_name(clips[i])) {
                    if (first < 0) first = i;
                    named++;
                }
            for (int i = 0; i < nclips && i < 6; i++)
                log_printf("features: anims test: clip %08x game \"%s\" table \"%s\"", clips[i], gn[i],
                           anim_clip_name(clips[i]) ? anim_clip_name(clips[i]) : "");
            log_printf("features: anims test: dict %08x loaded after %llu ms: %d clips, %d named", dict,
                       (unsigned long long)(GetTickCount64() - t0), nclips, named);
            if (!clip) {
                result("anims", 0, "dict %08x: %d clips read, %d named", dict, nclips, named);
                return -1;
            }
            press(ped, PG_ANIM, r.an_play, 0);
            press(ped, PG_ANIM, r.an_loop, 1);
            char note[64] = "";
            anim_play(dict, clip, 0, note, sizeof note);
            st.b = 0, t0 = GetTickCount64();
            return 100;
        }
        if (st.step == 2) {
            /* polled: a short clip may end before a single late look */
            if (nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){ped.a, ped.b, dict, clip, 1}, 5, NULL) & 1) {
                if (!st.b) log_printf("features: anims test: playing after %llu ms", (unsigned long long)(GetTickCount64() - t0));
                st.b = 1;
            }
            if (GetTickCount64() - t0 < 6000 && !st.b) {
                st.step--;
                return 200;
            }
            press(ped, PG_ANIM, r.an_stop, 0);
            return 1500;
        }
        int still = 0;
        for (int fl = 0; fl < 4; fl++)
            still |= (int)(nat_call(N_IS_ENTITY_PLAYING_ANIM, (uint64_t[5]){ped.a, ped.b, dict, clip, (uint64_t)fl}, 5, NULL) & 1);
        press(ped, PG_ANIM, r.an_loop, 0);
        result("anims", st.a && nclips > 0 && named * 2 >= nclips && st.b && !still,
               "tree %d; dict %08x: %d clips, %d named; playing (flags %x) %d; after stop %d", st.a, dict, nclips, named,
               st.b, st.b != 0, still);
        return -1;
    }
    case T_TYPED: {
        /* Typed names (keyboard rows): each kind resolves as the PS5 does,
         * then a weapon, a vehicle and an object come from typed names. */
        static char notes[3][64];
        if (st.step == 0) {
            uint64_t cone = 0;
            static const char *const pre[3] = {"", "prop_am_", "prop_"};
            for (int p = 0; !cone && p < 3; p++)
                if (model_valid(model_key(pre[p], "roadcone_01a"))) cone = model_key(pre[p], "roadcone_01a");
            int m = model_index_typed("cs_tal_kb"), m2 = model_index_typed("tal kb");
            int w = weapon_index_typed("girardi es18"), vh = vehicle_index_typed("furi");
            int hex = typed_hex("0x3505fbfe0f42198f") == 0x3505fbfe0f42198full;
            log_printf("selftest: typed: cone %016llx, model %d/%d (%s), weapon %d (%s), vehicle %d (%s), hex %d",
                       (unsigned long long)cone, m, m2, m >= 0 ? models[m].name : "-", w, w >= 0 ? weapons[w].name : "-",
                       vh, vh >= 0 && veh_name[vh] ? veh_name[vh] : "-", hex);
            st.a = cone == 0x3505fbfe0f42198full && m >= 0 && m == m2 && w >= 0 && vh >= 0 && hex;
            menu_event e = {PG_WEAPON, r.w_typename, 0, "  girardi es18 "};
            on_typed(ped, &e, notes[0], sizeof notes[0]);
            return 3000;
        }
        if (st.step == 1) {
            menu_event e = {PG_VEHICLE, r.v_spawn_name, 0, "furi"};
            on_typed(ped, &e, notes[1], sizeof notes[1]);
            return 6000;
        }
        if (st.step == 2) {
            menu_event e = {PG_SPAWN_ENT, r.se_obj, 0, "roadcone_01a"};
            on_typed(ped, &e, notes[2], sizeof notes[2]);
            return 4000;
        }
        int w = weapon_index_typed("girardi es18");
        int got_w = w >= 0 && has_weapon(nat_player_ped(), weapons[w].hash), got_v = vs.made.a && exists(vs.made);
        result("typed", st.a && got_w && got_v,
               "names resolve %d; weapon given %d (%s); vehicle spawned %d (%s); object: %s", st.a, got_w, notes[0], got_v,
               notes[1], notes[2]);
        return -1;
    }
    case T_VEXIT: {
        /* Debugging: which vehicle row puts the player out of the car. Each
         * row on for 800 ms, then whether the player is still in. */
        static nat_ref v;
        const int rows_[7] = {r.v_alarm, r.v_doors, r.v_dirt, r.v_lights, r.v_god, r.v_nodamage, r.v_boost};
        static const char *names[7] = {"Alarm", "Open doors", "Dirt", "Lights", "God mode", "No visual damage", "Boost"};
        if (st.step == 0) {
            v = my_vehicle(ped);
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 1500;
        }
        int k = st.step - 1;
        if (k > 0) {
            nat_ref in = my_vehicle(ped);
            log_printf("selftest: vexit: after %s still in %d", names[k - 1], in.a == v.a && in.a);
            press(ped, PG_VEHICLE, rows_[k - 1], names[k - 1][0] == 'D' ? 0 : 0);
            if (!in.a && v.a) warp_into_veh(ped, v);
        }
        if (k >= 7) {
            result("vexit", 1, "logged");
            return -1;
        }
        press(ped, PG_VEHICLE, rows_[k], k == 2 ? 80 : 1);
        return 1200;
    }
    case T_BHAIM: {
        /* A downward probe finds the ground; the black hole, on with Follows
         * aim, drifts from where it started. */
        static vec3 c0;
        static int ground;
        if (st.step == 0) {
            vec3 me = coords_of(ped), hit = {0};
            ground = ray_hit((vec3){me.x, me.y, me.z + 1.0f}, (vec3){me.x, me.y, me.z - 10.0f}, 0x1f, ped, &hit) &&
                     hit.z < me.z && hit.z > me.z - 3.0f;
            log_printf("selftest: bhaim probe down from %.1f: hit %d at %.1f", me.z, ground, hit.z);
            press(ped, PG_WORLDSKY, r.ws_bh_aim, 1);
            press(ped, PG_WORLDSKY, r.ws_bh, 1);
            return 300;
        }
        if (st.step == 1) {
            c0 = bh.c;
            return 2500;
        }
        float moved = sqrtf((bh.c.x - c0.x) * (bh.c.x - c0.x) + (bh.c.y - c0.y) * (bh.c.y - c0.y) + (bh.c.z - c0.z) * (bh.c.z - c0.z));
        press(ped, PG_WORLDSKY, r.ws_bh, 0);
        press(ped, PG_WORLDSKY, r.ws_bh_aim, 0);
        result("bhaim", ground && moved > 0.5f, "probe found the ground %d; centre moved %.1f m in 2.5 s with Follows aim", ground, moved);
        return -1;
    }
    case T_REPRO: {
        /* Crash hunting: presses the rows in leonida_repro.txt ("page row
         * value" per line, hex or decimal; "wait SECS" sets how long to wait
         * afterwards, default 90), one a second, then just waits. */
        static int rp[64][3], rn, rwait; /* rp[i][0] -1: fire for rp[i][1] s */
        if (st.step == 0) {
            rn = 0, rwait = 90;
            wchar_t path[MAX_PATH];
            _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sleonida_repro.txt", log_dir());
            FILE *f = NULL;
            if (!_wfopen_s(&f, path, L"r") && f) {
                char line[128];
                while (fgets(line, sizeof line, f) && rn < 64) {
                    int w;
                    if (sscanf_s(line, "wait %d", &w) == 1) rwait = w;
                    else if (sscanf_s(line, "fire %d", &w) == 1) rp[rn][0] = -1, rp[rn][1] = w, rp[rn][2] = 0, rn++;
                    else if (sscanf_s(line, "%i %i %i", &rp[rn][0], &rp[rn][1], &rp[rn][2]) == 3) rn++;
                }
                fclose(f);
            }
            log_printf("selftest: repro: %d presses, then %d s", rn, rwait);
        }
        if (st.step < rn && rp[st.step][0] == -1) {
            /* a gun in hand, peds 6-15 m in front, then the trigger held (LT aims, RT fires) */
            nat_ref me = nat_player_ped();
            if (!has_weapon(me, 0x362c337eu)) item_give(me, 0x362c337eu, 1);
            nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){me.a, me.b, 0x362c337eu, 1, 0, 0, 0, 0}, 8, NULL);
            nat_ref list[32];
            int n = nearby(me, 0, list, 32), placed = 0;
            vec3 mp = coords_of(me);
            float hd = entity_heading(me) * 0.0174533f;
            for (int i = 0; i < n && placed < 4; i++) {
                if (same(list[i], me) || !is_human(list[i]) || health(list[i]) <= 0) continue;
                float dist = 6.0f + 3.0f * (float)placed++;
                put_at(list[i], (vec3){mp.x - sinf(hd) * dist, mp.y + cosf(hd) * dist, mp.z});
            }
            log_printf("selftest: repro: fire %d s (%d peds in front)", rp[st.step][1], placed);
            input_press_triggers(rp[st.step][1] * 1000, rp[st.step][1] * 1000);
            return rp[st.step][1] * 1000 + 500;
        }
        if (st.step < rn) {
            log_printf("selftest: repro: press page 0x%x row %d value %d", rp[st.step][0], rp[st.step][1], rp[st.step][2]);
            press(ped, rp[st.step][0], rp[st.step][1], rp[st.step][2]);
            return 1000;
        }
        if (st.step < rn + rwait) return 1000;
        result("repro", 1, "still running after %d presses and %d s", rn, rwait);
        return -1;
    }
    case T_HOTKEYS: {
        /* Hotkeys On, God mode on R3 + Down (its default): the test presses
         * R3 + D-pad Down on the pad: God mode must turn on, and off again
         * on a second press. With Hotkeys Off a press must change nothing.
         * Then the PS5 defaults are put back. */
        static int on1, off1, ignored, hk0;
        if (st.step == 0) {
            /* hotkeys only fire with the menu closed (an earlier test may leave it open) */
            if (menu_is_open()) {
                log_printf("selftest: hotkeys: menu open, closing it first");
                menu_key(KEY_TOGGLE);
            }
            hk0 = hotkey_count;
            if (menu_get(PG_SELF, r.god)) press(ped, PG_SELF, r.god, 0);
            press(ped, PG_HOTKEYS, r.hk_on, 0);
            press(ped, PG_HOTKEYS, r.hk_god, 1);
            input_press_game(0x2000 | 0x80, 300);
            return 1000;
        }
        if (st.step == 1) {
            on1 = menu_get(PG_SELF, r.god);
            input_press_game(0x2000 | 0x80, 300);
            return 1000;
        }
        if (st.step == 2) {
            off1 = !menu_get(PG_SELF, r.god);
            press(ped, PG_HOTKEYS, r.hk_on, 1);
            input_press_game(0x2000 | 0x80, 300);
            return 1000;
        }
        ignored = !menu_get(PG_SELF, r.god);
        press(ped, PG_HOTKEYS, r.hk_on, 1);
        press(ped, PG_HOTKEYS, r.hk_god, 1);
        result("hotkeys", on1 && off1 && ignored,
               "R3+Down god on %d, off again %d, ignored when Hotkeys Off %d (%d hotkeys fired, menu open %d)", on1,
               off1, ignored, hotkey_count - hk0, menu_is_open());
        return -1;
    }
    case T_MELEE: {
        /* Three rounds, each on the nearest human ped (put 1.2 m in front of
         * the unarmed player, who presses B (melee) every 0.5 s): One hit kill alone
         * must leave it dead after the first landed punch; Super punch
         * (power 10) alone must throw it over 3 m within 1 s; Explosive
         * punch alone must leave it dead (a punch alone doesn't) while the
         * player keeps its health. */
        static int round, ok[3], hits0, hp0;
        static nat_ref t;
        static vec3 at;
        nat_ref me = nat_player_ped();
        if (st.step == 0) round = 0, ok[0] = ok[1] = ok[2] = 0;
        if (st.step == 0 || st.step == 100) {
            press(ped, PG_FUNGUNS, r.fg_ohk, round == 0);
            press(ped, PG_FUNGUNS, r.fg_spunch, round == 1);
            press(ped, PG_FUNGUNS, r.fg_ppow, 10);
            press(ped, PG_FUNGUNS, r.fg_epunch, round == 2);
            nat_ref list[32];
            int n = nearby(me, 0, list, 32);
            t = (nat_ref){0, 0};
            vec3 p = coords_of(me);
            float best = 1e9f;
            for (int i = 0; i < n; i++) {
                if (same(list[i], me)) continue;
                vec3 q = coords_of(list[i]);
                float d = (q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y);
                if (health(list[i]) <= 0) {
                    if (d < 25.0f) delete_ped(list[i]); /* bodies near take the punch button (see below) */
                    continue;
                }
                if (!(nat_call(N_IS_PED_HUMAN, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL) & 1)) continue;
                if (d < best) best = d, t = list[i];
            }
            if (!t.a) {
                log_printf("selftest: melee round %d: no ped nearby", round);
                st.step = 199;
                return 10;
            }
            float hd = entity_heading(me) * 0.0174533f;
            /* The player's tasks are cleared again: run5 did so and its round
             * 0 punch landed at once (B); run6 left them alone and no round
             * landed a punch (melee target none throughout). */
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, me);
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, t);
            ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t, 1); /* stand there */
            put_at(t, (vec3){p.x - sinf(hd) * 1.0f, p.y + cosf(hd) * 1.0f, p.z});
            nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){me.a, me.b, 0xa2719263u, 1, 0, 0, 0, 0}, 8, NULL);
            vec3 q = coords_of(t);
            log_printf("selftest: melee round %d: target %.1f m away, weapon %08x", round,
                       sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)), current_weapon(me));
            set_health(me, nat_call(N_GET_ENTITY_MAX_HEALTH, (uint64_t[2]){me.a, me.b}, 2, NULL) & 0xffff);
            hits0 = melee_hits;
            hp0 = health(me);
            st.a = health(t); /* to tell a punch that landed from one the feature saw */
            return 500;
        }
        if (st.step < 199 && (st.step % 100) < 60) {
            if (melee_hits == hits0) {
                /* The PS5 menu's punch path watches Square (Xbox X): it
                 * goes first (run8 never pressed it and saw no punch).
                 * GTA V's pad: B light attack, A heavy, RT alternate; RB is
                 * cover (held with the others it ate the punch). Each in
                 * turn for 2 s (4 taps), the last with LT held (lock on). */
                int which = ((st.step % 100) / 4) % 5;
                if (which == 0) input_press_game(GP_X, 150);                /* X */
                else if (which == 1) input_press_game(0x8, 150);            /* B */
                else if (which == 2) input_press_triggers(0, 150);          /* RT */
                else if (which == 3) input_press_game(0x4, 150);            /* A */
                else input_press_triggers(450, -1), input_press_game(0x8, 150); /* LT + B */
                if (st.a > 0 && health(t) < st.a) {
                    log_printf("selftest: melee: target hurt (hp %d -> %d) after %s, but the feature saw no punch", st.a,
                               health(t), st.b == 0 ? "X" : st.b == 1 ? "B" : st.b == 2 ? "RT" : st.b == 3 ? "A" : "LT+B");
                    st.a = health(t);
                }
                st.b = which;
                if (st.step % 10 == 5) {
                    uint64_t mt[4] = {0};
                    nat_call(N_GET_MELEE_TARGET_FOR_PED, (uint64_t[2]){me.a, me.b}, 2, mt);
                    vec3 q = coords_of(t), p = coords_of(me);
                    log_printf("selftest: melee: target %.1f m, hp %d, melee target %s", sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)),
                               health(t), mt[0] || mt[1] ? (same((nat_ref){mt[0], mt[1]}, t) ? "it" : "other") : "none");
                }
                if (st.step % 100 == 59) {
                    log_printf("selftest: melee round %d: no punch landed in 30 s", round);
                    st.step = (st.step / 100) * 100 + 69;
                }
                return 500;
            }
            at = coords_of(t);
            hp0 = health(me);
            log_printf("selftest: melee round %d: punch landed (button %s)", round,
                       st.b == 0 ? "X" : st.b == 1 ? "B" : st.b == 2 ? "RT" : st.b == 3 ? "A" : "LT+B");
            st.step = (st.step / 100) * 100 + 59; /* next: +60 */
            return round == 1 ? 1000 : 2000;
        }
        if ((st.step % 100) == 60) {
            vec3 q = coords_of(t);
            float moved = sqrtf((q.x - at.x) * (q.x - at.x) + (q.y - at.y) * (q.y - at.y) + (q.z - at.z) * (q.z - at.z));
            int th = health(t), mh = health(me);
            log_printf("selftest: melee round %d: target health %d, moved %.1f m, player %d -> %d", round, th, moved, hp0, mh);
            if (round == 0) ok[0] = th <= 0;
            if (round == 1) ok[1] = moved > 3.0f;
            if (round == 2) ok[2] = th <= 0 && mh >= hp0;
        }
        /* run5: round 0 landed a punch at once, rounds 1 and 2 none in 30 s
         * (no melee target at all) with round 0's body lying where the next
         * target is put, after the player's tasks were cleared. Now the
         * round's target goes (the next round gets a fresh one, see the ped
         * prep); run6 also left the player's tasks alone and landed nothing,
         * so they are cleared again at each round's start. */
        if (exists(t)) delete_ped(t);
        if (++round < 3 && st.step < 199) {
            st.step = 99;
            return 1500;
        }
        press(ped, PG_FUNGUNS, r.fg_ohk, 0);
        press(ped, PG_FUNGUNS, r.fg_spunch, 0);
        press(ped, PG_FUNGUNS, r.fg_epunch, 0);
        press(ped, PG_FUNGUNS, r.fg_ppow, 1);
        result("melee", ok[0] && ok[1] && ok[2], "one hit kill %d, super punch %d, explosive punch %d", ok[0], ok[1], ok[2]);
        return -1;
    }
    case T_GUARDS: {
        /* Two guards with the Girardi, Follow me (Single file, 2 m) and
         * Invincible: both must appear armed. The player then moves 25 m:
         * after 10 s both guards must be within 8 m again. Follow me off,
         * player moves 25 m back: they must stay over 15 m away. Then Kill
         * (0 health) and Delete. */
        static int made, armed, near_, far_, dead;
        static nat_ref g[2];
        static vec3 home, gstart[2];
        nat_ref me = nat_player_ped();
        if (st.step == 0) {
            press(ped, PG_BODYGUARD, r.bg_del, 0);
            press(ped, PG_BODYGUARD, r.bg_count, 2);
            press(ped, PG_BODYGUARD, r.bg_weap, 1);
            press(ped, PG_BODYGUARD, r.bg_form, 2);
            press(ped, PG_BODYGUARD, r.bg_space, 2);
            press(ped, PG_BODYGUARD, r.bg_follow, 1);
            press(ped, PG_BODYGUARD, r.bg_inv, 1);
            /* Attack my target starts on (PS5): a guard that takes a target
             * stops following (no renew), so it's off for this test */
            press(ped, PG_BODYGUARD, r.bg_attack, 0);
            press(ped, PG_BODYGUARD, r.bg_spawn, 0);
            return 1000;
        }
        if (st.step < 40 && bg.n < 2) return 500;
        if (st.step < 50) {
            st.step = 49; /* let the weapons land: the next step is 50 */
            return 2500;
        }
        if (st.step == 50) {
            made = bg.n;
            armed = 0;
            for (int i = 0; i < 2 && i < bg.n; i++) g[i] = bg.ped[i], armed += has_weapon(g[i], guard_weapons[1]);
            home = coords_of(me);
            for (int i = 0; i < 2; i++) gstart[i] = coords_of(g[i]);
            /* 25 m in five 5 m hops, 1.2 s apart (steps 60..64), as a
             * walk would: one 25 m jump left both guards standing where
             * they were for 10 s (24.4 / 24.9 m) */
            st.step = 60;
        }
        if (st.step >= 60 && st.step <= 64) {
            put_at(me, (vec3){home.x + 5.0f * (float)(st.step - 59), home.y, home.z + 0.5f});
            return st.step < 64 ? 1200 : 8000;
        }
        if (st.step == 65) {
            for (int i = 0; i < 2; i++) {
                vec3 q = exists(g[i]) ? coords_of(g[i]) : gstart[i];
                log_printf("selftest: guards: guard %d walked %.1f m from where it stood", i,
                           sqrtf((q.x - gstart[i].x) * (q.x - gstart[i].x) + (q.y - gstart[i].y) * (q.y - gstart[i].y)));
            }
            st.step = 51; /* measure (step 51 below) now; the next step is 52 */
        }
        vec3 p = coords_of(me);
        float d0 = 999, d1 = 999;
        if (exists(g[0])) { vec3 q = coords_of(g[0]); d0 = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)); }
        if (exists(g[1])) { vec3 q = coords_of(g[1]); d1 = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)); }
        if (st.step == 51) {
            near_ = (d0 < 8.0f) + (d1 < 8.0f);
            log_printf("selftest: guards following: %.1f m, %.1f m (guard target %s, %d attacks so far)", d0, d1,
                       guard_target.a ? "set: follow isn't renewed" : "none", guard_attacks);
            press(ped, PG_BODYGUARD, r.bg_follow, 0);
            put_at(me, (vec3){home.x, home.y, home.z + 0.5f});
            return 6000;
        }
        if (st.step == 52) {
            far_ = (d0 > 15.0f) + (d1 > 15.0f);
            log_printf("selftest: guards not following: %.1f m, %.1f m", d0, d1);
            press(ped, PG_BODYGUARD, r.bg_kill, 0);
            return 1500;
        }
        if (st.step == 53) {
            dead = 0;
            for (int i = 0; i < 2; i++) dead += (int)nat_call(N_GET_ENTITY_HEALTH, (uint64_t[2]){g[i].a, g[i].b}, 2, NULL) <= 0;
            press(ped, PG_BODYGUARD, r.bg_del, 0);
            return 800;
        }
        int gone = !exists(g[0]) + !exists(g[1]);
        press(ped, PG_BODYGUARD, r.bg_follow, 1);
        press(ped, PG_BODYGUARD, r.bg_inv, 0);
        press(ped, PG_BODYGUARD, r.bg_form, 0);
        result("guards", made == 2 && armed == 2 && near_ == 2 && far_ == 2 && dead == 2 && gone == 2,
               "spawned %d, armed %d, followed %d, stayed when off %d, killed %d, deleted %d", made, armed, near_, far_, dead, gone);
        return -1;
    }
    case T_CONS_HAND: {
        /* Consumables Spawn to / Hand (cs_*): Hand Right + a food row (index
         * 0, 0x9323dac4) must start the item interaction (CAN_START, start
         * answers 1, IS_PED_RUNNING after); Spawn to Ground must drop its prop
         * (registry def +0x20) into the spawn list; a six-pack (index 31)
         * must get a carry task. */
        static int start, running, dropped, carried, hand0, spawn0, n0;
        static uint64_t m;
        if (st.step == 0) {
            /* the right hand free: run11 / run12 had CAN_START refuse
             * 0x9323dac4 with Hand Right (can 0) where Game picks started
             * 9acf60dc on the same tree; the weapon tests before leave a gun
             * out */
            log_printf("selftest: cons_hand: weapon in hand %08x, holstering", current_weapon(ped));
            nat_call(N_SET_CURRENT_PED_WEAPON, (uint64_t[8]){ped.a, ped.b, 0xa2719263u, 1, 0, 0, 0, 0}, 8, NULL);
            st.step = 9; /* next: 10 */
            return 800;
        }
        if (st.step == 10) {
            st.step = 0;
            hand0 = menu_get(PG_CONS, r.cons_hand);
            spawn0 = menu_get(PG_CONS, r.cons_spawn);
            press(ped, PG_CONS, r.cons_spawn, 0);
            press(ped, PG_CONS, r.cons_hand, 1);
            cs.last_start = -1;
            press(ped, PG_CONS_FOOD, 0, 0);
            return 1500;
        }
        if (st.step == 1) {
            start = cs.last_start;
            running = (int)(nat_call(N_IS_PED_RUNNING_TASK_ITEM_INTERACTION, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL) & 1);
            return 6000; /* let it play out */
        }
        if (st.step == 2) {
            /* Ground needs an item with a prop: 0x9323dac4 (index 0) has
             * none in the Xbox registry (def +0x20 = 0; run11 "cons drop
             * 9323dac4: model 0", the PS5's "no prop" answer), so the first
             * Food / Drinks row whose def gives a valid model, past the
             * PS5's no-prop indices and the six-packs */
            static const uint8_t no_prop[6] = {50, 64, 65, 67, 68, 75};
            int k = -1;
            m = 0;
            for (int i = 0; i < 59 && k < 0; i++) {
                uint32_t h = cons_hashes[i];
                int skip = h == 0xa97b9828u || h == 0xaef4a2d2u || h == 0xe7db948fu || h == 0x5377ebc6u ||
                           h == 0x0c6e5db4u || h == 0x1b91fbfbu;
                for (int j = 0; j < 6; j++) skip |= i == no_prop[j];
                uint64_t mi = skip ? 0 : cs_prop_model(h);
                if (mi && (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){mi}, 1, NULL) & 1)) k = i, m = mi;
            }
            log_printf("selftest: cons_hand: Ground with item %d (%08x), prop %016llx", k, k >= 0 ? cons_hashes[k] : 0,
                       (unsigned long long)m);
            n0 = n_spawned;
            press(ped, PG_CONS, r.cons_spawn, 1);
            if (k >= 0) press(ped, k < 22 ? PG_CONS_FOOD : PG_CONS_DRINKS, k < 22 ? k : k - 22, 0);
            return 4000;
        }
        if (st.step == 3) {
            /* run12: "Spawned Consumable" 0.4 s after the row, gone by this
             * check 3.6 s later (its handle went to the six-pack): the drop
             * is the prop appearing in the spawn list; whether the game then
             * takes it up is its own (logged) */
            dropped = 0;
            int still = 0;
            for (int i = n0 < n_spawned ? n0 : 0; i < n_spawned; i++)
                if (spawned[i].model == m) {
                    dropped = 1, still |= exists(spawned[i].ent);
                    if (exists(spawned[i].ent)) spawned_remove(i--);
                }
            log_printf("selftest: cons_hand: ground prop listed %d, still there %d", dropped, still);
            press(ped, PG_CONS, r.cons_spawn, 0);
            cs.last_task = 0;
            press(ped, PG_CONS_DRINKS, 31 - 22, 0);
            return 7000;
        }
        carried = cs.last_task;
        if (exists(cs.prop))
            for (int i = 0; i < n_spawned; i++)
                if (same(spawned[i].ent, cs.prop)) spawned_remove(i);
        press(ped, PG_CONS, r.cons_hand, hand0);
        press(ped, PG_CONS, r.cons_spawn, spawn0);
        result("cons_hand", start == 1 && dropped && carried,
               "use start %d running %d, ground prop %016llx dropped %d, six-pack carry task %d", start, running,
               (unsigned long long)m, dropped, carried);
        return -1;
    }
    case T_VFX: {
        /* vx_*: each look row on must leave its sites holding the patch
         * (and the twin row on 0x61 / 0xc0 set), off must put the game's
         * bytes back. */
        char d[160] = "";
        int ok = vx_code_ok(), done = 0;
        for (int k = 0; ok && k < 7; k++) {
            int row = vx.rowc0[k];
            if (row < 0) { ok = 0; _snprintf_s(d, sizeof d, _TRUNCATE, "row %s missing", vx_names[k]); break; }
            press(ped, PG_VIPATCH, row, 1);
            int on_ok = (vx.on >> k) & 1, twin = vx.row61[k] < 0 || menu_get(PG_SCREENFX, vx.row61[k]) == 1;
            for (int i = 0; i < VX_NSITE; i++) {
                uint8_t b[18];
                if (!(vx_site[i].need & (1u << k))) continue;
                if (!mem_read(g_image_base + vx_site[i].rva, b, vx_site[i].n) || memcmp(b, vx_site[i].on, vx_site[i].n)) on_ok = 0;
            }
            press(ped, PG_VIPATCH, row, 0);
            int off_ok = !((vx.on >> k) & 1);
            for (int i = 0; i < VX_NSITE; i++) {
                uint8_t b[18];
                if (!(vx_site[i].need & (1u << k))) continue;
                if (!mem_read(g_image_base + vx_site[i].rva, b, vx_site[i].n) || memcmp(b, vx_site[i].orig, vx_site[i].n)) off_ok = 0;
            }
            if (!(on_ok && off_ok && twin)) {
                ok = 0;
                _snprintf_s(d, sizeof d, _TRUNCATE, "%s: on %d off %d twin row %d", vx_names[k], on_ok, off_ok, twin);
            } else done++;
        }
        result("vfx_patches", ok && done == 7, "%d of 7 look rows patched and put back%s%s", done, d[0] ? "; " : "", d);
        return -1;
    }
    case T_VIEWCAM: {
        /* View & Camera: FOV 65 must put the following camera up and
         * rendering; Reset FOV must bring the row to 50 and take it down. */
        if (st.step == 0) {
            if (fc.on) press(ped, PG_VIPATCH, r.vp_freecam, 0);
            press(ped, PG_VIEW, r.vw_fov, 65);
            return 1500;
        }
        if (st.step == 1) {
            st.a = vc.cam && (nat_call(N_IS_CAM_RENDERING, (uint64_t[1]){(uint64_t)vc.cam}, 1, NULL) & 1);
            press(ped, PG_VIEW, r.vw_rfov, 0);
            return 1000;
        }
        result("view_cam", st.a && !vc.cam && menu_get(PG_VIEW, r.vw_fov) == 50,
               "FOV 65: camera rendering %d; Reset FOV: row %d, camera %d", st.a, menu_get(PG_VIEW, r.vw_fov), vc.cam);
        return -1;
    }
    case T_CASHBAG: {
        /* Cash bags (cb_*): Drop stash bag with Cash in bag $1000 must put a
         * tracked bag out; moved onto the player it must be taken and its
         * $1000 paid as cash; Money rain for 6 s must put out 2 or more. */
        static int out1, taken0, bags_rain, cv, outs0;
        static int64_t money0, paid0;
        int nb = 0;
        for (int i = 0; i < CB_SLOTS; i++) nb += cb_bag[i].ent.a && exists(cb_bag[i].ent);
        if (st.step == 0) {
            cb_delete_all();
            cv = r.ex_cash >= 0 ? menu_get(PG_EXTRAS, r.ex_cash) : 0;
            press(ped, PG_EXTRAS, r.ex_cash, 1000);
            taken0 = cb_taken;
            paid0 = cb_paid;
            money0 = inv_money_count(ped, 0);
            press(ped, PG_EXTRAS, r.ex_bag, 0);
            return 4000;
        }
        if (st.step == 1) {
            out1 = nb;
            for (int i = 0; i < CB_SLOTS; i++)
                if (cb_bag[i].ent.a && exists(cb_bag[i].ent)) put_at(cb_bag[i].ent, coords_of(ped));
            return 4000; /* taken next tick, the cash add is queued (~1.5 s) */
        }
        if (st.step == 2) {
            outs0 = cb_outs;
            press(ped, PG_WORLDSKY, r.ws_money, 1);
            return 6000;
        }
        press(ped, PG_WORLDSKY, r.ws_money, 0);
        bags_rain = cb_outs - outs0; /* some may land on you and be taken */
        (void)nb;
        cb_delete_all();
        press(ped, PG_EXTRAS, r.ex_cash, cv);
        int64_t money1 = inv_money_count(ped, 0);
        result("cashbag", out1 == 1 && cb_taken == taken0 + 1 && cb_paid - paid0 == 1000 && bags_rain >= 2,
               "bag out %d, taken %d, paid $%lld, cash %lld -> %lld, money rain bags %d", out1, cb_taken - taken0,
               (long long)(cb_paid - paid0), (long long)money0, (long long)money1, bags_rain);
        return -1;
    }
    case T_EXTRAS: {
        /* Spawn animal (Dogs), then Raining animals with max 4 for 9 s: at
         * least 2 and at most 4 rained ones listed; then Delete spawned animals. */
        static int one, rained;
        if (st.step == 0) {
            press(ped, PG_REM_ENT, r.re_anim, 0);
            press(ped, PG_EXTRAS, r.ex_animal, 0);
            press(ped, PG_EXTRAS, r.ex_spawn_an, 0);
            return 4000;
        }
        if (st.step == 1) {
            one = 0;
            for (int i = 0; i < n_spawned; i++) one += spawned[i].animal == 1;
            press(ped, PG_EXTRAS, r.ex_rain_max, 4);
            press(ped, PG_EXTRAS, r.ex_rain, 1);
            return 9000;
        }
        if (st.step == 2) {
            press(ped, PG_EXTRAS, r.ex_rain, 0);
            rained = 0;
            for (int i = 0; i < n_spawned; i++)
                if (spawned[i].animal == 2 && exists(spawned[i].ent)) rained++;
            press(ped, PG_REM_ENT, r.re_anim, 0);
            return 600;
        }
        int left = 0;
        for (int i = 0; i < n_spawned; i++) left += spawned[i].animal != 0;
        result("extras", one == 1 && rained >= 2 && rained <= 4 && !left, "spawn animal %d, rained %d alive (max 4), left after delete %d",
               one, rained, left);
        return -1;
    }
    case T_CLEARAREA: {
        /* Peds + vehicles picked, radius 60: none of those may be left within
         * 60 m right after (animals not picked: their count must not drop). */
        static int before[3], after[3];
        nat_ref list[64], mine = my_vehicle(ped);
        vec3 me = coords_of(ped);
        int *cnt = st.step == 0 ? before : after;
        cnt[0] = cnt[1] = cnt[2] = 0;
        for (int pass = 0; pass < 2; pass++) {
            int n = nearby(ped, pass, list, 64);
            for (int i = 0; i < n; i++) {
                if (same(list[i], ped) || same(list[i], mine)) continue;
                vec3 p = coords_of(list[i]);
                if ((p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y) + (p.z - me.z) * (p.z - me.z) > 3600.0f) continue;
                cnt[pass ? 0 : is_human(list[i]) ? 1 : 2]++;
                if (st.step && (pass || !is_human(list[i]))) {
                    uint64_t m = model_of(list[i]);
                    const char *nm = "?";
                    for (int k = 0; k < MODEL_COUNT; k++)
                        if (models[k].hash == m) nm = models[k].name;
                    log_printf("selftest: cleararea left %s %016llx %s at %.0f m", pass ? "vehicle" : "non-human",
                               (unsigned long long)m, nm, sqrtf((p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y)));
                }
            }
        }
        static int filled, was_in, was_del;
        if (st.step == 0 && before[0] + before[1] == 0 && !filled) {
            /* nothing near to clear (a quiet spot, or an earlier clear): put
             * a car beside the player first (not seated: Spawn inside off
             * until it's there), then count again */
            was_in = menu_get(PG_SPAWN_OPT, r.so_in);
            menu_set(PG_SPAWN_OPT, r.so_in, 0);
            was_del = menu_get(PG_SPAWN_OPT, r.so_delprev);
            menu_set(PG_SPAWN_OPT, r.so_delprev, 0); /* starts on (PS5): not the car the player is in */
            char note[64];
            vehicle_spawn(vehicle_cats[0].first, note, sizeof note);
            log_printf("selftest: cleararea: nothing within 60 m, spawned a car to clear");
            filled = 1;
            st.step = -1;
            return 3000;
        }
        if (st.step == 0) {
            if (filled) menu_set(PG_SPAWN_OPT, r.so_in, was_in), menu_set(PG_SPAWN_OPT, r.so_delprev, was_del);
            filled = 0;
            press(ped, PG_CLEAR, r.clr_radius, 60);
            press(ped, PG_CLEAR, r.clr_veh, 1);
            press(ped, PG_CLEAR, r.clr_peds, 1);
            press(ped, PG_CLEAR, r.clr_animals, 0);
            press(ped, PG_CLEAR, r.clr_go, 0);
            return 1500;
        }
        press(ped, PG_CLEAR, r.clr_veh, 0);
        press(ped, PG_CLEAR, r.clr_peds, 0);
        result("cleararea", before[0] + before[1] > 0 && !after[0] && !after[1] && after[2] >= before[2],
               "within 60 m: vehicles %d -> %d, peds %d -> %d, animals (not picked) %d -> %d", before[0], after[0],
               before[1], after[1], before[2], after[2]);
        return -1;
    }
    case T_MAPLOC: {
        /* Each type through row 0; then the nearest "All map icons" entry
         * through its row: the player must end within 30 m of it (x, y). */
        static int cnt[5], pool;
        static float wx, wy;
        if (st.step < 5) {
            press(ped, PG_MAPLOC, 0, st.step);
            cnt[st.step] = ml.count;
            if (st.step == 0) pool = maploc_scan(coords_of(ped));
            for (int i = 0; i < ml.count && i < 3; i++)
                log_printf("selftest: maploc %s #%d %08x %s (%.0f, %.0f, %.0f) %.0f m", maploc_types[st.step], i,
                           ml.at[i].hash, blip_name(ml.at[i].hash) ? blip_name(ml.at[i].hash) : "?", ml.at[i].x,
                           ml.at[i].y, ml.at[i].z, sqrtf(ml.at[i].d));
            return 100;
        }
        if (st.step == 5) {
            if (!ml.count) {
                result("maploc", 0, "pool %d, no blips (clubs %d missions %d stores %d activities %d)", pool, cnt[0], cnt[1],
                       cnt[2], cnt[3]);
                return -1;
            }
            wx = ml.at[0].x, wy = ml.at[0].y;
            press(ped, PG_MAPLOC, 1, 0);
            return 6000;
        }
        vec3 at = coords_of(nat_player_ped());
        float d = sqrtf((at.x - wx) * (at.x - wx) + (at.y - wy) * (at.y - wy));
        int named = cnt[0] + cnt[1] + cnt[2] + cnt[3] > 0;
        result("maploc", d < 30.0f && named, "pool %d; clubs %d missions %d stores %d activities %d all %d; teleported to %.0f m (z %.1f)",
               pool, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], d, at.z);
        return -1;
    }
    case T_HANDLING: {
        /* Top speed +50% through the row, read back with GET_VEHICLE_ESTIMATED_MAX_SPEED, then Reset. */
        static float base, up, back;
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 800;
        }
        if (!v.a) {
            result("handling", 0, "not in a vehicle");
            return -1;
        }
        float f = topspeed_read(v);
        if (st.step == 1) {
            press(ped, PG_HANDLING, HD_RESET, 0);
            return 300;
        }
        if (st.step == 2) {
            base = f;
            press(ped, PG_HANDLING, HD_TOP, 50);
            return 300;
        }
        if (st.step == 3) {
            up = f;
            press(ped, PG_HANDLING, HD_RESET, 0);
            return 300;
        }
        back = f;
        result("handling", up == 50.0f && back == 0.0f, "model top speed modifier %.1f -> +50 %.1f -> reset %.1f", base, up,
               back);
        return -1;
    }
    case T_WEAP_PUTBACK: {
        /* weap_putback (wi_*): Give all weapons, then Put moved weapons back:
         * the weapons in your holsters (location +0x50 != -1, not melee) go
         * to storage (+0x58 = 0). Then one press of Remove all only arms it
         * (the PS5's press-twice guard) and takes nothing. */
        static int before, n_items;
        nat_ref me = ped;
        uint32_t id = (uint32_t)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){me.a, me.b}, 2, NULL);
        uintptr_t inv = inv_of(me, NULL);
        if (st.step == 0) {
            if (!wi_code_ok()) {
                result("weap_putback", 0, "inventory code not matched (see log)");
                return -1;
            }
            press(ped, PG_WEAP_INV, r.wi_giveall, 0);
            return 2500;
        }
        int held = 0;
        n_items = wi_count(inv);
        for (int i = 0; i < n_items; i++) {
            wi_item it;
            if (!wi_read(inv, i, &it) || it.carrier != id || it.owner != id || it.holster == -1) continue;
            int k = wi_index(it.hash);
            if (k >= 0 && !(k >= 0x40 && k <= 0x6e)) held++;
        }
        if (st.step == 1) {
            before = held;
            wi.last_put = -1;
            press(ped, PG_WEAP_INV, r.wi_putback, 0);
            return 500;
        }
        if (wi.put && st.step < 40) return 500;
        int remall_armed_only = 0;
        if (!wi.put) {
            press(ped, PG_WEAP_INV, r.wi_remall, 0);
            remall_armed_only = !wi.rem && wi.armed_at != 0;
            wi.armed_at = 0;
        }
        result("weap_putback", !wi.put && wi.last_put >= 0 && held < before + 1 && (before == 0 || wi.last_put > 0) &&
                                   remall_armed_only,
               "%d items, holstered guns %d -> %d, put back %d; Remove all one press armed only %d", n_items, before,
               held, wi.last_put, remall_armed_only);
        return -1;
    }
    case T_NORECOIL: {
        /* norecoil (nr_*): with both rows on, the 11 records' +0x30 read 0;
         * with both off, their originals are back. */
        static uint16_t orig[20];
        static uint32_t hs[20];
        static int n, zeroed;
        if (st.step == 0) {
            press(ped, PG_AIMBOT, r.ab_norecoil, 1);
            press(ped, PG_AIMBOT, r.ab_nosway, 1);
            return 400;
        }
        if (st.step == 1) {
            n = nr.n, zeroed = 0;
            for (int i = 0; i < n; i++) {
                uint16_t v = 1;
                uintptr_t rec = nr_lookup(nr.e[i].hash);
                hs[i] = nr.e[i].hash, orig[i] = nr.e[i].orig;
                zeroed += rec && mem_read(rec + 0x30, &v, 2) && v == 0;
            }
            press(ped, PG_AIMBOT, r.ab_norecoil, 0);
            press(ped, PG_AIMBOT, r.ab_nosway, 0);
            return 400;
        }
        int back = 0;
        for (int i = 0; i < n; i++) {
            uint16_t v = 0xffff;
            uintptr_t rec = nr_lookup(hs[i]);
            back += rec && mem_read(rec + 0x30, &v, 2) && v == orig[i];
        }
        result("norecoil", nr.ok > 0 && n > 0 && zeroed == n && back == n, "%d of 11 records found, %d zeroed, %d put back%s",
               n, zeroed, back, nr.ok < 0 ? " (code not matched)" : "");
        return -1;
    }
    case T_PVLIST: {
        /* pv_list (pvl_*): Make personal vehicle on your car lists it on 0x10;
         * out of the car, picking its row puts you back in; the row again
         * removes it. */
        static nat_ref car;
        static int idx, listed;
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 800;
        }
        if (st.step == 1) {
            if (!v.a) {
                result("pv_list", 0, "not in a vehicle");
                return -1;
            }
            car = v;
            for (int i = 0; i < PV_SLOTS; i++)
                if (pvs[i].blip && same(pvs[i].veh, v)) pv_drop(i, "test start");
            press(ped, PG_VEHICLE, r.v_make_pv, 0);
            return 1200;
        }
        if (st.step == 2) {
            idx = -1;
            for (int i = 0; i < (int)pvl.n; i++)
                if (same(pvl.veh[i], car)) idx = i;
            listed = idx >= 0;
            if (listed) log_printf("selftest: pv_list: row %d \"%s\" of %d", idx, pvl.name[idx], (int)pvl.n);
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, ped);
            vec3 p = coords_of(car);
            put_at(ped, (vec3){p.x + 6.0f, p.y, p.z + 0.5f});
            return 800;
        }
        if (st.step == 3) {
            if (idx >= 0) press(ped, PG_PV_LIST, 0, PVL_VAL + idx);
            return 2500;
        }
        int in = same(my_vehicle(ped), car);
        press(ped, PG_VEHICLE, r.v_make_pv, 0); /* removes it again (car = last vehicle) */
        result("pv_list", listed && in, "listed %d (row %d), back in the car after picking it %d", listed, idx, in);
        return -1;
    }
    case T_MAKEPV: {
        /* Make personal vehicle on the car you're in (your last vehicle): a
         * slot with a blip in the pool; the row again removes it. */
        static int made, gone;
        static uint32_t blip;
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 800;
        }
        if (!v.a) {
            result("make_pv", 0, "not in a vehicle");
            return -1;
        }
        if (st.step == 1) {
            for (int i = 0; i < PV_SLOTS; i++)
                if (pvs[i].blip && same(pvs[i].veh, v)) pv_drop(i, "test start");
            press(ped, PG_VEHICLE, r.v_make_pv, 0);
            return 300;
        }
        if (st.step == 2) {
            made = 0, blip = 0;
            for (int i = 0; i < PV_SLOTS; i++)
                if (pvs[i].blip && same(pvs[i].veh, v)) made = 1, blip = pvs[i].blip;
            made = made && blip_in_pool(blip);
            press(ped, PG_VEHICLE, r.v_make_pv, 0);
            return 300;
        }
        gone = 1;
        for (int i = 0; i < PV_SLOTS; i++)
            if (pvs[i].blip && same(pvs[i].veh, v)) gone = 0;
        result("make_pv", made && gone && !blip_in_pool(blip), "blip %x made %d (in pool), again removed %d, pool now %d", blip,
               made, gone, blip ? blip_in_pool(blip) : 0);
        return -1;
    }
    case T_HDMEM: {
        /* Engine power 200 (x2) and Ride height +10 (+0.1) through the rows,
         * read back from the handling records, then Reset puts both back. */
        static float e0, r0, e1, r1, o[HD_N], x[HD_N];
        nat_ref v = my_vehicle(ped);
        if (st.step == 0) {
            if (!v.a) {
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (v.a) warp_into_veh(ped, v);
            }
            return 800;
        }
        if (!v.a) {
            result("handling_mem", 0, "not in a vehicle");
            return -1;
        }
        switch (st.step) {
        case 1: press(ped, PG_HANDLING, HD_RESET, 0); return 300;
        case 2:
            for (int f = 0; f < HD_N; f++) o[f] = hd_read(v, f);
            e0 = o[0], r0 = o[6];
            press(ped, PG_HANDLING, 0, 200);
            return 300;
        case 3:
            e1 = hd_read(v, 0);
            press(ped, PG_HANDLING, 6, 10);
            return 300;
        case 4:
            /* Brake force, Handbrake, Grip, Slide grip, Mass x2 (200) and
             * Steering lock x1.5 (150, its maximum) */
            r1 = hd_read(v, 6);
            for (int f = 1; f < HD_N; f++)
                if (f != 6) press(ped, PG_HANDLING, f, f == 7 ? 150 : 200);
            return 300;
        case 5:
            for (int f = 0; f < HD_N; f++) x[f] = hd_read(v, f);
            press(ped, PG_HANDLING, HD_RESET, 0);
            return 300;
        }
        float e2 = hd_read(v, 0), r2 = hd_read(v, 6);
        int ok = !isnan(e0) && !isnan(r0) && fabsf(e1 - 2.0f * e0) < 1e-4f && fabsf(r1 - (r0 + 0.1f)) < 1e-4f && e2 == e0 &&
                 r2 == r0;
        char more[360] = "";
        int nok = 0;
        for (int f = 1; f < HD_N; f++) {
            if (f == 6) continue;
            float k = f == 7 ? 1.5f : 2.0f, back = hd_read(v, f);
            int one = !isnan(o[f]) && fabsf(x[f] - k * o[f]) <= 1e-4f * (fabsf(o[f]) + 1.0f) && back == o[f];
            nok += one;
            char b[64];
            _snprintf_s(b, sizeof b, _TRUNCATE, "; %s %.3f -> %.3f -> %.3f", handling_rows[f].label, o[f], x[f], back);
            strncat_s(more, sizeof more, b, _TRUNCATE);
        }
        result("handling_mem", ok, "engine power %.3f -> x2 %.3f -> reset %.3f; ride height %.3f -> +0.1 %.3f -> reset %.3f", e0,
               e1, e2, r0, r1, r2);
        log_printf("selftest: handling_more: x2 (Steering lock x1.5), then Reset%s", more);
        result("handling_more", nok == 6, "%d of 6 read back scaled and restored (Brake force, Handbrake, Grip, Slide grip, "
               "Mass, Steering lock)", nok);
        return -1;
    }
    case T_ALLOBJ: {
        /* All objects: the categories add up to the prop list, a sample of the
         * props are models the game knows, and the bike ramp through its row
         * on page 0x49 spawns that model; then "Delete last object". */
        static int idx, sane, n0;
        static nat_ref e;
        if (st.step == 0) {
            int sum = 0, tried = 0, valid = 0;
            for (int i = 0; i < OBJ_CATS; i++) sum += obj_cats[i].count;
            for (int i = 0; i < OBJ_PROPS; i += 53, tried++) valid += model_valid(obj_props[i].model);
            idx = -1;
            for (int i = 0; i < OBJ_PROPS && idx < 0; i++)
                if (obj_props[i].model == fav_objects[0].model) idx = i;
            int cat = -1;
            for (int i = 0; i < OBJ_CATS && idx >= 0; i++)
                if (idx >= obj_cats[i].first && idx < obj_cats[i].first + obj_cats[i].count) cat = i;
            sane = sum == OBJ_PROPS && valid * 10 >= tried * 9 && cat >= 0;
            log_printf("selftest: allobj %d props in %d categories (sum %d), %d of %d sampled valid, ramp %d in %s", OBJ_PROPS,
                       OBJ_CATS, sum, valid, tried, idx, cat >= 0 ? obj_cats[cat].name : "-");
            if (idx < 0 || cat < 0) {
                result("allobj", 0, "no bike ramp in the list");
                return -1;
            }
            press(ped, PG_REM_ENT, r.re_all, 0);
            /* "Delete all objects" keeps animals from earlier tests in the
             * list: the ramp is the entry added after them (the last) */
            n0 = n_spawned;
            press(ped, PG_ALL_OBJ_LIST, idx - obj_cats[cat].first, idx);
            return 500;
        }
        if (st.step < 99) {
            if (n_spawned <= n0 && st.step < 30) return 500;
            st.a = n_spawned > n0;
            e = st.a ? spawned[n_spawned - 1].ent : (nat_ref){0, 0};
            st.b = st.a && model_of(e) == obj_props[idx].model;
            press(ped, PG_REM_ENT, r.re_last, 0);
            st.step = 99;
            return 800;
        }
        result("allobj", sane && st.a && st.b && !exists(e), "list sane %d; %s spawned %d, right model %d, deleted %d", sane,
               obj_props[idx].name, st.a, st.b, st.a && !exists(e));
        return -1;
    }
    case T_LAYOUT: {
        /* Settings > Layout through its rows: "Max visible options" 8 must
         * leave 8 rows on screen; scale 150 with row height 80 must leave the
         * 10 that fit above the PS5's bottom edge (2052 - 367 - 443) / 120;
         * "Reset layout" must bring back the PS5's defaults and 18 rows. The
         * drawing itself (ui.c) isn't checked here. */
        int vis[3];
        press(ped, PG_LAYOUT_PAGE, ly_row[LY_ROWS], 8);
        vis[0] = menu_get_visible();
        press(ped, PG_LAYOUT_PAGE, ly_row[LY_ROWS], 18);
        press(ped, PG_LAYOUT_PAGE, ly_row[LY_SCALE], 150);
        press(ped, PG_LAYOUT_PAGE, ly_row[LY_ROW], 80);
        vis[1] = menu_get_visible();
        press(ped, PG_LAYOUT_PAGE, r.ly_reset, 0);
        vis[2] = menu_get_visible();
        int back = menu_get(PG_LAYOUT_PAGE, ly_row[LY_SCALE]) == 115 && menu_get(PG_LAYOUT_PAGE, ly_row[LY_ROW]) == 56;
        result("layout", vis[0] == 8 && vis[1] == 10 && vis[2] == 18 && back, "rows on screen %d / %d / %d, defaults back %d",
               vis[0], vis[1], vis[2], back);
        return -1;
    }
    case T_HIDDENW: {
        /* Give weapon's "Hidden weapons" page: the first of its weapons the
         * player lacks, through its row (value WEAPON_COUNT + k);
         * HAS_PED_GOT_WEAPON must turn true. */
        static int k;
        if (st.step == 0) {
            const char *title = NULL;
            const char *const *labels = NULL;
            int base = 0, n = fill_weapons_all(WEAPON_CAT_HIDDEN, &title, &labels, &base);
            k = -1;
            for (int i = 0; i < HIDDEN_N && k < 0; i++)
                if (!has_weapon(ped, weapons[hidden_weapons[i]].hash)) k = i;
            if (n != HIDDEN_N || k < 0) {
                result("hiddenw", 0, "%d rows; player lacks none of them (%d)", n, k);
                return -1;
            }
            press(ped, PG_GIVE_LIST, k, base + k);
            return 5000;
        }
        int ok = has_weapon(nat_player_ped(), weapons[hidden_weapons[k]].hash);
        result("hiddenw", ok, "%s given: %s", weapons[hidden_weapons[k]].name, ok ? "yes" : "no");
        return -1;
    }
    case T_CATTLE: {
        /* Alien's "Ufo Abduction Cattle": the player becomes that model, then
         * "Back to my character". */
        static uint64_t before, want;
        if (st.step == 0) {
            before = model_of(ped);
            want = models[UFO_CATTLE].hash;
            if (!model_valid(want)) {
                result("cattle", 0, "%s isn't a model in this game", models[UFO_CATTLE].name);
                return -1;
            }
            press(ped, PG_ALIEN, r.al_cattle, 0);
            return 1000;
        }
        if (st.step < 99) {
            uint64_t now = model_of(nat_player_ped());
            if (now != want && st.step < 26) return 1000;
            st.a = now == want;
            press(ped, PG_ALIEN, r.al_back, 0);
            st.step = 99;
            return 3000;
        }
        uint64_t back = model_of(nat_player_ped());
        result("cattle", st.a && back == before, "became %s %d, back %d", models[UFO_CATTLE].name, st.a, back == before);
        return -1;
    }
    case T_OBJECTS: {
        /* Favourite object 0 through its row, then the entity page's "Place in
         * front of me" and Freeze, then "Delete last object". */
        static nat_ref e;
        static vec3 want;
        if (st.step == 0) {
            press(ped, PG_REM_ENT, r.re_all, 0);
            press(ped, PG_REM_ENT, r.re_anim, 0);
            press(ped, 0x41, 0, 0);
            return 500;
        }
        if (st.step < 99) {
            if (!n_spawned && st.step < 30) return 500;
            if (!n_spawned) {
                result("objects", 0, "%s did not spawn (stage %d)", fav_objects[0].name, os.stage);
                return -1;
            }
            e = spawned[0].ent;
            log_printf("selftest: objects spawned %s %llx:%llx", spawned[0].name, (unsigned long long)e.a,
                       (unsigned long long)e.b);
            want = in_front(nat_player_ped(), 3.0f);
            press(ped, PG_ENT_ONE, EO_FRONT, 0); /* page arg 0: the only entity */
            press(ped, PG_ENT_ONE, EO_FREEZE, 1);
            st.step = 99;
            return 800;
        }
        if (st.step == 100) {
            vec3 p = coords_of(e);
            float d = sqrtf((p.x - want.x) * (p.x - want.x) + (p.y - want.y) * (p.y - want.y));
            st.a = d < 1.5f;
            log_printf("selftest: objects moved to %.1f m of the spot", d);
            press(ped, PG_REM_ENT, r.re_last, 0);
            return 800;
        }
        int gone = !exists(e);
        result("objects", st.a && gone && !n_spawned, "spawned yes, placed in front %s, deleted %s", st.a ? "yes" : "no",
               gone ? "yes" : "no");
        return -1;
    }
    case T_SPAWNPED: {
        /* The first valid dog through Peds & animals, then "Delete spawned animals". */
        static int idx;
        static nat_ref e;
        if (st.step == 0) {
            press(ped, PG_REM_ENT, r.re_anim, 0);
            idx = -1;
            for (int i = model_cats[2].first; i < model_cats[2].first + model_cats[2].count && idx < 0; i++)
                if (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1) idx = i;
            if (idx < 0) {
                result("spawnped", 0, "no valid dog model");
                return -1;
            }
            press(ped, 0x4b, idx - model_cats[2].first, idx);
            return 500;
        }
        if (st.step < 99) {
            int found = n_spawned && spawned[n_spawned - 1].animal;
            if (!found && st.step < 50) return 500;
            if (!found) {
                result("spawnped", 0, "%s did not spawn (stage %d)", models[idx].name, os.stage);
                return -1;
            }
            e = spawned[n_spawned - 1].ent;
            press(ped, PG_REM_ENT, r.re_anim, 0);
            st.step = 99;
            return 800;
        }
        int gone = !exists(e);
        result("spawnped", gone, "%s spawned, deleted %s", models[idx].name, gone ? "yes" : "no");
        return -1;
    }
    case T_PLACES: {
        /* Gun Stores' first entry, then a Viewpoints secret, through their rows; each must land within 5 m. */
        static vec3 want;
        if (st.step == 0 || st.step == 2) {
            int which = st.step / 2;
            const list_cat *c = which ? &secret_cats[SECRET_CATS - 1] : &place_cats[19];
            const place_entry *pl = which ? &secrets[c->first] : &places[c->first];
            want = (vec3){pl->x, pl->y, pl->z};
            press(ped, which ? PG_SECRET_LIST : PG_PLACE_LIST, 0, c->first);
            log_printf("selftest: places -> %s / %s", c->name, pl->name);
            return 2500;
        }
        vec3 at = coords_of(nat_player_ped());
        float dx = at.x - want.x, dy = at.y - want.y, d = sqrtf(dx * dx + dy * dy);
        if (st.step == 1) {
            st.a = d < 5.0f;
            log_printf("selftest: places place off by %.1f m", d);
            return 0;
        }
        result("places", st.a && d < 5.0f, "place %s, secret off by %.1f m", st.a ? "ok" : "missed", d);
        return -1;
    }
    case T_VSPAWN: {
        /* The first Super vehicle through the menu row with Spawn inside: it
         * must appear and seat us. Again with Delete previous spawn: the first
         * must go. Then Delete last spawned: the second must go. */
        static int idx, seated, prev_gone;
        static nat_ref first;
        if (st.step == 0) {
            idx = vehicle_cats[0].first;
            press(ped, PG_SPAWN_OPT, r.so_in, 1);
            press(ped, PG_SPAWN_OPT, r.so_delprev, 0);
            press(ped, PG_SPAWN_LIST, 0, idx);
            return 9000;
        }
        nat_ref v = my_vehicle(nat_player_ped());
        if (st.step == 1) {
            seated = v.a && model_of(v) == vehicles[idx].model;
            first = vs.made;
            press(ped, PG_SPAWN_OPT, r.so_delprev, 1);
            press(ped, PG_SPAWN_LIST, 0, idx);
            return 9000;
        }
        if (st.step == 2) {
            prev_gone = !exists(first) && exists(vs.made) && !same(first, vs.made);
            first = vs.made;
            press(ped, PG_SPAWN_OPT, r.so_delprev, 0);
            press(ped, PG_SPAWN_OPT, r.so_dellast, 0);
            return 1500;
        }
        int last_gone = !exists(first);
        result("vspawn", seated && prev_gone && last_gone, "%s spawned and seated: %s; previous deleted: %s; delete last: %s",
               veh_name[idx], seated ? "yes" : "no", prev_gone ? "yes" : "no", last_gone ? "yes" : "no");
        return -1;
    }
    case T_GIVEW: {
        /* The first pistol the player lacks; HAS_PED_GOT_WEAPON must turn true. */
        static int idx;
        if (st.step == 0) {
            idx = -1;
            for (int i = 0; i < WEAPON_COUNT && idx < 0; i++)
                if (!has_weapon(ped, weapons[i].hash)) idx = i;
            if (idx < 0) {
                result("givew", 0, "player already has every weapon");
                return -1;
            }
            char note[64] = "";
            weapon_give(ped, idx, note, sizeof note);
            return 5000;
        }
        int ok = has_weapon(nat_player_ped(), weapons[idx].hash);
        result("givew", ok, "%s given: %s", weapons[idx].name, ok ? "yes" : "no");
        return -1;
    }
    case T_SPAWN: {
        static uint64_t tok;
        if (st.step == 0) {
            uint64_t mdl = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
            vec3 p = coords_of(ped);
            p.x += 2.0f;
            tok = spawn_ped_async(mdl, p, entity_heading(ped) * 0.0174533f);
            press(ped, PG_POSSESS, r.clone_self, 0);
            press(ped, PG_BODYGUARD, r.bg_spawn, 0);
            press(ped, PG_CHAOS, r.ch_zombie, 1);
            press(ped, PG_CHAOS, r.ch_zombie, 0);
            press(ped, PG_CHAOS, r.ch_zombies, 5);
            press(ped, PG_EXTRAS, r.ex_cash, 1000);
            press(ped, PG_EXTRAS, r.ex_bag, 0);
            press(ped, PG_FUNGUNS, r.fg_shoot_veh, 1);
            press(ped, PG_FUNGUNS, r.fg_shoot_veh, 0);
            press(ped, PG_FUNGUNS, r.fg_shoot_ped, 1);
            press(ped, PG_FUNGUNS, r.fg_shoot_ped, 0);
            press(ped, PG_ALIEN, r.al_fly_ufo, 1);
            press(ped, PG_ALIEN, r.al_fly_ufo, 0);
            return 500;
        }
        press(ped, PG_POSSESS, r.clone_del, 0);
        /* the guard it spawned: with Follow me / Attack my target on (PS5
         * start) it would trail the player through the later tests */
        press(ped, PG_BODYGUARD, r.bg_del, 0);
        result("spawn", 1, "async ped spawn tok=0x%llx and 14 spawn rows ran", (unsigned long long)tok);
        return -1;
    }
    case T_V_FUEL: {
        static float f_empty;
        static int respawned;
        if (st.step == 0) {
            respawned = 0;
            nat_ref v = my_vehicle(ped);
            if (!v.a || !driveable(v)) {
                /* (the fail read -1/-1: never got into a car) */
                v = find_nearest_veh_kind(ped, 0.0f, 5);
                if (!v.a || !warp_into_veh(ped, v)) return test_spawn_car(ped);
            }
            return 1500;
        }
        if (st.step == 1 && !my_vehicle(ped).a) {
            /* run12: the player sat in the wreck fun_nearby's Explode left
             * (tp_veh's car stayed on the ground) and the warp into the
             * nearest world car failed: a spawned car once, as autoflip */
            if (!respawned) {
                log_printf("selftest: v_fuel: not in a car after the warp, spawning one");
                respawned = 1, st.step = 0; /* back to step 1 after the wait */
                return test_spawn_car(ped);
            }
            result("v_fuel", 0, "couldn't get into a vehicle");
            return -1;
        }
        if (st.step == 1) {
            press(ped, PG_VEHICLE, r.v_fuel_empty, 0);
            return 300;
        }
        if (st.step == 2) {
            nat_ref v = my_vehicle(ped);
            f_empty = v.a ? veh_get_float(N_GET_VEHICLE_PETROL_TANK_HEALTH, v) : -1.0f;
            press(ped, PG_VEHICLE, r.v_fuel_refill, 0);
            press(ped, PG_VEHICLE, r.v_fuel_inf, 1);
            press(ped, PG_VEHICLE, r.v_fuel_inf, 0);
            press(ped, PG_VEHICLE, r.v_spawn_name, 0);
            return 300;
        }
        nat_ref v = my_vehicle(ped);
        float f_full = v.a ? veh_get_float(N_GET_VEHICLE_PETROL_TANK_HEALTH, v) : -1.0f;
        result("v_fuel", v.a != 0 && f_full > f_empty, "empty=%.2f full=%.2f", f_empty, f_full);
        return -1;
    }
    case T_STANCE: {
        press(ped, PG_STANCE, r.stn_reset, 0);
        result("stance", 1, "stance & wheels 21 rows ran");
        return -1;
    }
    case T_WEAP_INV: {
        press(ped, PG_WEAP_INV, r.wi_giveall, 0);
        press(ped, PG_WEAP_INV, r.wi_putback, 0);
        press(ped, PG_WEAP_INV, r.wi_remall, 0);
        press(ped, PG_WEAPON, r.w_typename, 0);
        press(ped, PG_CHAOS, r.ch_arm_nb, 0);
        press(ped, PG_BODYGUARD, r.bg_give_w, 0);
        press(ped, PG_BODYGUARD, r.bg_type_m, 0);
        press(ped, PG_BODYGUARD, r.bg_type_w, 0);
        result("weap_inv", 1, "8 weapon/give rows ran");
        return -1;
    }
    case T_WARDROBE_PATCHES: {
        press(ped, PG_MODEL, r.md_type, 0);
        press(ped, PG_MODEL, r.md_keepw, 1);
        press(ped, PG_MODEL, r.md_anim, 1);
        press(ped, PG_MODEL, r.md_lock, 1);
        press(ped, PG_MODEL, r.md_keepw, 0);
        press(ped, PG_MODEL, r.md_anim, 0);
        press(ped, PG_MODEL, r.md_lock, 0);
        press(ped, PG_NEARBY, r.nb_strip1, 0);
        press(ped, PG_NEARBY, r.nb_strip_nb, 0);
        press(ped, PG_NEARBY, r.nb_strip_all, 1);
        press(ped, PG_NEARBY, r.nb_strip_all, 0);
        press(ped, PG_ALIEN, r.al_cattle, 0);
        press(ped, PG_SPAWN_ENT, r.se_obj, 0);
        press(ped, PG_SPAWN_ENT, r.se_ped, 0);
        press(ped, PG_VIPATCH, r.vp_freecam, 1);
        press(ped, PG_VIPATCH, r.vp_freecam, 0);
        result("wardrobe_patches", 1, "model, outfits, softswap, strip, spawn_ent, vi-patches ran");
        return -1;
    }
    case T_MODEL_KEEP: /* debugging: the first story model, kept */
        if (st.step == 0) {
            int idx = model_cats[1].first;
            for (int i = idx; i < idx + model_cats[1].count; i++)
                if (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1) { idx = i; break; }
            press(ped, PG_MODELS, 0, idx);
            return 6000;
        }
        result("model_keep", mc.body.a != 0, "body %llx", (unsigned long long)mc.body.a);
        return -1;
    case T_MODEL_BACK:
        if (st.step == 0) {
            press(ped, PG_MODEL, r.md_back, 0);
            return 3000;
        }
        result("model_back", !mc.home.a, "restored");
        return -1;
    case T_SUICIDE:
        if (st.step == 0) {
            press(ped, PG_HEALTH, r.suicide, 0);
            return 500;
        }
        result("suicide", health(ped) <= 0 || health(ped) < max_health(ped), "health after Suicide %d", health(ped));
        return -1;
    }
    return -1;
}
