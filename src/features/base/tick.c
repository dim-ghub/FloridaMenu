static void populate_dynamic_pages(void) {
    name_vehicles_fallback();
    static const char *const s34_lbl[] = {"Preview", "Layout", "Hotkeys", "Notification Menu",
                                          "Title font", "Sounds", "Blips", "Images", "Animated"};
    static const int s34_pg[] = {0x04, 0x3c, 0x3d, 0x15, 0x02, 0x03, 0x07, 0x08, 0x0a};
    menu_set_page_subs(0x34, s34_lbl, s34_pg, 9);

    static const char *pcats[PLACE_CATS];
    for (int i = 0; i < PLACE_CATS; i++) pcats[i] = place_cats[i].name;
    menu_set_page_subs_arg(PG_PLACE_CATS, pcats, PG_PLACE_LIST, PLACE_CATS);
    menu_set_fill(PG_PLACE_LIST, fill_places);
    menu_set_row_arg(PG_TELEPORT, menu_row(PG_TELEPORT, "Nightclubs"), 1); /* category 1; Strip clubs defaults to 0 */
    /* 0x23 Screen effects: Post FX links open categories 0-2, Alien's "UFO effects" opens 3. */
    menu_set_fill(0x23, fill_effects);
    {
        int k = 0;
        for (int i = 0; i < 8; i++)
            if (menu_row_target(PG_POSTFX, i) == 0x23) menu_set_row_arg(PG_POSTFX, i, k++);
        menu_set_row_arg(PG_ALIEN, menu_row(PG_ALIEN, "UFO effects"), 3);
    }
    ml.type = 0;
    maploc_rows();
    menu_set_page_rows(PG_HANDLING, NULL, handling_rows, (int)(sizeof handling_rows / sizeof *handling_rows));

    for (int i = 0; i < FAV_OBJECT_COUNT; i++) fav_labels[i] = fav_objects[i].name;
    menu_set_page_actions(0x41, fav_labels, FAV_OBJECT_COUNT);
    static const char *mcats[MODEL_CATS];
    for (int i = 0; i < MODEL_CATS; i++) mcats[i] = model_cats[i].name;
    menu_set_page_subs_arg(0x4a, mcats, 0x4b, MODEL_CATS);
    menu_set_fill(0x4b, fill_spawn_peds);
    refresh_entity_db();
    menu_set_page_rows(PG_ENT_ONE, NULL, entone_rows, (int)(sizeof entone_rows / sizeof *entone_rows));
    static const char *scats[SECRET_CATS];
    for (int i = 0; i < SECRET_CATS; i++) scats[i] = secret_cats[i].name;
    menu_set_page_subs_arg(PG_SECRET_CATS, scats, PG_SECRET_LIST, SECRET_CATS);
    menu_set_fill(PG_SECRET_LIST, fill_secrets);

    static const char *vcats[VEHICLE_CATS];
    for (int i = 0; i < VEHICLE_CATS; i++) vcats[i] = vehicle_cats[i].name;
    menu_set_page_subs_arg(PG_SPAWN_CATS, vcats, PG_SPAWN_LIST, VEHICLE_CATS);
    menu_set_fill(PG_SPAWN_LIST, fill_vehicles);
    static const char *wcats[WEAPON_CATS];
    for (int i = 0; i < WEAPON_CATS; i++) wcats[i] = weapon_cats[i].name;
    menu_set_page_subs_arg(PG_GIVE_CATS, wcats, PG_GIVE_LIST, WEAPON_CATS);
    menu_set_fill(PG_GIVE_LIST, fill_weapons);
    menu_set_preview_page(PG_SPAWN_LIST, 1);
    menu_set_preview_page(PG_GIVE_LIST, 1);
    menu_set_preview_check(PG_SPAWN_LIST, vehicle_has_picture);
    menu_set_preview_check(PG_GIVE_LIST, weapon_has_picture);
    all_objects_pages();
    layout_init();
    static const char *cats[MODEL_CATS];
    for (int i = 0; i < MODEL_CATS; i++) cats[i] = model_cats[i].name;
    menu_set_page_subs_arg(0x11, cats, PG_MODELS, MODEL_CATS);
    menu_set_fill(PG_MODELS, fill_models);
    /* Map Anim sub-rows to anims.bin nodes (0..13) or Quick lists. */
    anims_load();
    {
        int from = menu_row(PG_ANIM, "All animations"), to = menu_row(PG_ANIM, "Quick"), k = 0, q = 0;
        anim_quick_init();
        for (int i = 0; i < 64; i++)
            if (menu_row_target(PG_ANIM, i) == PG_ANIM_TREE)
                menu_set_row_arg(PG_ANIM, i, i > from && i < to && k < ANIM_CATS ? k++
                                             : i > to && q < 5          ? ANIM_QUICK_ARG + q++
                                                                        : -1);
    }
    menu_set_fill(PG_ANIM_TREE, fill_anim_tree);
    menu_set_fill_subs(PG_ANIM_TREE, fill_anim_tree_sub);
    menu_set_fill(PG_ANIM_CLIPS, fill_anim_clips);
    menu_set_fill(PG_WED, fill_wed);
    menu_set_fill_subs(PG_WED, fill_wed_sub);
    menu_set_fill(PG_WED_GROUP, fill_wed_group);
    menu_set_fill_subs(PG_WED_GROUP, fill_wed_group_sub);
    menu_set_fill(PG_WED_ITEMS, fill_wed_items);
    menu_set_fill(PG_OC, fill_oc);
    menu_set_fill_subs(PG_OC, fill_oc_sub);
    menu_set_fill(PG_OC_CATS, fill_oc_cats);
    menu_set_fill_subs(PG_OC_CATS, fill_oc_cats_sub);
    menu_set_fill(PG_OC_SEX, fill_oc_sex);
    menu_set_fill_subs(PG_OC_SEX, fill_oc_sex_sub);
    menu_set_fill(PG_OC_ITEMS, fill_oc_items);
    menu_set_fill(PG_OC_WORN, fill_oc_worn);
    ocx_init();
    pmx_init();
    menu_set_fill(PG_PV_LIST, fill_pv_list);
    vp_init();
    ent_extra_init();
    media_init();
    kp_init();
    kv_init();
    kw_init();
    kd_init();
    cv_init();
    lua_feat_init();
}

static void on_dynamic_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (lua_feat_event(ped, e, note, n)) return;
    if (kp_event(ped, e, note, n)) return;
    if (kv_event(ped, e, note, n)) return;
    if (kw_event(ped, e, note, n)) return;
    if (kd_event(ped, e, note, n)) return;
    if (cv_event(ped, e, note, n)) return;
    if (rx_event(ped, e, note, n)) return;
    if (media_event(e, note, n)) return;
    if (pvl_event(ped, e, note, n)) return;
    if (wi_event(ped, e, note, n)) return;
    if (cb_event(ped, e, note, n)) return;
    if (pmx_event(ped, e, note, n)) return;
    if (ent_extra_event(ped, e, note, n)) return;
    if (lm_event(ped, e, note, n)) return;
    nat_ref ent = my_vehicle(ped);
    if (!ent.a) ent = ped;
    vp_event(e);
    cu_event(ped, e, note, n);
    if (e->page == PG_WED || e->page == PG_WED_ITEMS) {
        wed_event(e, note, n);
    } else if (e->page == PG_OC_ITEMS || e->page == PG_OC_WORN) {
        oc_event(e, note, n);
    } else if (e->page == PG_READY || e->page == PG_OUTFIT_PRE) {
        ocx_event(ped, e, note, n);
    } else if (e->page == PG_MODELS && menu_parent_of(PG_MODELS) == PG_BODYGUARD && e->value >= 0 && e->value < MODEL_COUNT) {
        bg.model = e->value; /* "Pick model (Model Changer list)" under Bodyguards */
        bg.typed_model = 0;
        _snprintf_s(note, n, _TRUNCATE, "Bodyguard model: %s", models[e->value].name);
    } else if (e->page == PG_ANIM_TREE && e->value >= ANIM_QUICK_VAL && e->value < ANIM_QUICK_VAL + ANIM_QUICK_N) {
        anim_play(anim_quick[quick_order[e->value - ANIM_QUICK_VAL]].dict, 0, 0, note, n);
    } else if (e->page == PG_ANIM_CLIPS) {
        int node = menu_page_arg(PG_ANIM_CLIPS);
        if (e->value >= 0 && e->value < ac.n && ac.ready > 0 && ac.node == node)
            anim_play(ac.dict, ac.clip[e->value], anim_top_cat(node) == 0, note, n);
    } else if (e->page == PG_MODELS) {
        model_change(ped, e->value, note, n);
    } else if (e->page == PG_SPAWN_LIST) {
        vehicle_spawn(e->value, note, n);
    } else if (e->page == 0x23) {
        effect_apply(e->value, note, n);
    } else if (e->page == 0x41 && e->row >= 0 && e->row < FAV_OBJECT_COUNT) {
        object_spawn(ped, fav_objects[e->row].model, fav_objects[e->row].name, note, n);
    } else if (e->page == PG_ALL_OBJ_LIST && e->value >= 0 && e->value < OBJ_PROPS) {
        object_spawn(ped, obj_props[e->value].model, obj_props[e->value].name, note, n);
    } else if (e->page == 0x4b) {
        ped_spawn(ped, e->value, note, n);
    } else if (e->page == PG_BODYGUARD) {
        guard_event(ped, e, note, n);
    } else if (e->page == PG_EXTRAS && e->row == r.ex_spawn_an) {
        int idx = random_animal(menu_get(PG_EXTRAS, r.ex_animal));
        if (idx < 0) strcpy(note, "No animal of that kind in this build");
        else ped_spawn(ped, idx, note, n);
    } else if (e->page == PG_SPAWN_OPT && e->row == r.so_dellast) {
        if (exists(vs.made)) {
            delete_ped(vs.made);
            strcpy(note, "Deleted the last spawned vehicle");
        } else {
            strcpy(note, "Nothing spawned");
        }
        vs.made = (nat_ref){0, 0};
    } else if (e->page == PG_MAPLOC) {
        maploc_event(ped, e, note, n);
    } else if (e->page == PG_HANDLING) {
        handling_event(ped, e, note, n);
    } else if (e->page == PG_ENT_ONE) {
        entity_event(ped, e, note, n);
    } else if (e->page == PG_REM_ENT) {
        int k = 0;
        if (e->row == r.re_last) {
            if (n_spawned) {
                _snprintf_s(note, n, _TRUNCATE, "Deleted %s", spawned[n_spawned - 1].name);
                spawned_remove(n_spawned - 1);
            } else {
                strcpy(note, "Nothing spawned");
            }
        } else if (e->row == r.re_all || e->row == r.re_anim) {
            for (int i = n_spawned - 1; i >= 0; i--)
                if (e->row == r.re_all ? !spawned[i].animal : spawned[i].animal) spawned_remove(i), k++;
            _snprintf_s(note, n, _TRUNCATE, "Deleted %d", k);
        } else if (e->row == r.re_blips) {
            int seen = 0;
            k = blips_sweep(coords_of(ped), &seen);
            if (k < 0) strcpy(note, "Map icons not readable");
            else _snprintf_s(note, n, _TRUNCATE, "Removed %d leftover map icons", k);
        }
        refresh_entity_db();
    } else if (e->page == PG_GIVE_LIST) {
        weapon_give(ped, hidden_weapon(e->value), note, n);
    } else if (e->page == PG_PLACE_LIST && e->value >= 0 && e->value < PLACE_COUNT) {
        const place_entry *pl = &places[e->value];
        put_at(ent, (vec3){pl->x, pl->y, pl->z});
        _snprintf_s(note, n, _TRUNCATE, "Teleported: %s", pl->name);
    } else if (e->page == PG_SECRET_LIST && e->value >= 0 && e->value < SECRET_COUNT) {
        const place_entry *pl = &secrets[e->value];
        put_at(ent, (vec3){pl->x, pl->y, pl->z});
        _snprintf_s(note, n, _TRUNCATE, "Teleported: %s", pl->name);
    }
}

static int frozen_wanted = -1;
static int game_max_wanted = -1;
static int pending_stars = -1; /* temporary max-wanted cap target */
static ULONGLONG pending_until, trace_until;
static unsigned ticks;

static void set_health(nat_ref p, int h);
static int health(nat_ref p);
static int max_health(nat_ref p);
static void set_health_0(nat_ref p) { set_health(p, 0); }
static void press_off_god(nat_ref p) {
    menu_set(PG_SELF, r.god, 0);
    set_invincible(p, 0);
}

static int model_index_typed(const char *t) {
    uint32_t h = joaat(t);
    for (int i = 0; i < MODEL_COUNT; i++)
        if (models[i].name_hash == h || same_text(models[i].name, t)) return i;
    return -1;
}

static uint64_t ped_key_typed(const char *t) {
    uint64_t h = typed_hex(t);
    if (!h) h = model_key("", t);
    if (!model_valid(h) || !(nat_call(N_MODEL_IS_PED, (uint64_t[1]){h}, 1, NULL) & 1)) return 0;
    return h;
}

static int weapon_index_typed(const char *t) {
    uint32_t plain = joaat(t), spec = joaat_end(joaat_part(joaat_part(0, "weaponspec_"), t)),
             wpn = joaat_end(joaat_part(joaat_part(0, "weapon_"), t));
    for (int i = 0; i < WEAPON_COUNT; i++)
        if (weapons[i].hash == plain || weapons[i].hash == spec || joaat(weapons[i].name) == plain ||
            same_text(weapons[i].name, t) ||
            (!(weapons[i].flags & 0x20) && (weapons[i].alt == plain || weapons[i].alt == wpn)))
            return i;
    return -1;
}

static int vehicle_index_typed(const char *t) {
    uint32_t h = joaat(t);
    int part = -1;
    for (int i = 0; i < VEHICLE_COUNT; i++) {
        if (vehicles[i].label == h) return i;
        const char *nm = veh_name[i];
        if (!nm || !*nm) continue;
        if (same_text(nm, t)) return i;
        if (part < 0 && has_text(nm, t)) part = i;
    }
    return part;
}

static void on_typed(nat_ref ped, const menu_event *e, char *note, size_t n) {
    char t[48];
    const char *s = e->text;
    while (*s == ' ') s++;
    strncpy_s(t, sizeof t, s, _TRUNCATE);
    for (size_t k = strlen(t); k && t[k - 1] == ' ';) t[--k] = 0;
    if (!t[0]) return;
    log_printf("features: typed \"%s\" on page 0x%x row %d", t, e->page, e->row);
    if (e->page == PG_ANIM && (e->row == r.an_type || e->row == r.an_ftype)) {
        uint32_t d, c;
        if (anim_typed(t, &d, &c)) anim_play(d, c, e->row == r.an_ftype, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "Type the dictionary, a space, then the clip");
        return;
    }
    if (e->page == PG_MODEL && e->row == r.md_type) {
        int i = model_index_typed(t);
        if (i >= 0) model_change(ped, i, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "No model \"%s\"", t);
    } else if (e->page == PG_BODYGUARD && e->row == r.bg_type_m) {
        int i = model_index_typed(t);
        uint64_t k = i < 0 ? ped_key_typed(t) : 0;
        if (i >= 0) bg.model = i, bg.typed_model = 0;
        else if (k) bg.typed_model = k;
        if (i >= 0 || k) _snprintf_s(note, n, _TRUNCATE, "Bodyguard model: %s", i >= 0 ? models[i].name : t);
        else _snprintf_s(note, n, _TRUNCATE, "No ped model \"%s\"", t);
    } else if (e->page == PG_WEAPON && e->row == r.w_typename) {
        int i = weapon_index_typed(t);
        if (i >= 0) weapon_give(ped, i, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "No weapon \"%s\"", t);
    } else if (e->page == PG_BODYGUARD && e->row == r.bg_type_w) {
        int i = weapon_index_typed(t);
        if (i >= 0) {
            bg.typed_weapon = weapons[i].hash;
            for (int g = 0; g < bg.n; g++) guard_weapon(bg.ped[g]);
            _snprintf_s(note, n, _TRUNCATE, "Guards' weapon: %s", weapons[i].name);
        } else {
            _snprintf_s(note, n, _TRUNCATE, "No weapon \"%s\"", t);
        }
    } else if (e->page == PG_VEHICLE && e->row == r.v_spawn_name) {
        int i = vehicle_index_typed(t);
        if (i >= 0) vehicle_spawn(i, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "No vehicle \"%s\"", t);
    } else if (e->page == PG_SPAWN_ENT && e->row == r.se_ped) {
        int i = model_index_typed(t);
        uint64_t k = i < 0 ? ped_key_typed(t) : 0;
        if (i >= 0) ped_spawn(ped, i, note, n);
        else if (k) {
            object_spawn(ped, k, t, note, n);
            if (os.stage) os.ped = 1, os.pre = (nat_ref){0, 0};
        } else _snprintf_s(note, n, _TRUNCATE, "No ped model \"%s\"", t);
    } else if (e->page == PG_SPAWN_ENT && e->row == r.se_obj) {
        static const char *const pre[3] = {"", "prop_am_", "prop_"};
        uint64_t k = typed_hex(t);
        for (int p = 0; !k && p < 3; p++) {
            uint64_t c = model_key(pre[p], t);
            if (model_valid(c)) k = c;
        }
        log_printf("features: object \"%s\" -> %016llx", t, (unsigned long long)k);
        if (k) object_spawn(ped, k, t, note, n);
        else _snprintf_s(note, n, _TRUNCATE, "No object \"%s\"", t);
    }
}

static void on_event(nat_ref ped, const menu_event *e) {
    char note[64] = "";
    if (e->text[0]) {
        on_typed(ped, e, note, sizeof note);
        if (note[0]) menu_note(note);
        return;
    }
    if (e->page == PG_SELF && e->row == r.god) {
        set_invincible(ped, e->value);
        strcpy(note, e->value ? "God mode on" : "God mode off");
    } else if (e->page == PG_SELF && e->row == r.heal) {
        full_heal(ped);
        strcpy(note, "Healed");
    } else if (e->page == PG_SELF && e->row == r.armour) {
        armour_row(ped);
        strcpy(note, "Armour refill");
    } else if (e->page == PG_SELF && e->row == r.first_person) {
        first_person_tick(ped);
        strcpy(note, e->value ? "First person on" : "First person off");
    } else if (e->page == PG_WANTED && e->row == r.set_stars) {
        int now = wanted_level(ped);
        if (e->value > now) {
            raise_wanted(ped, e->value);
        } else if (e->value == 0) {
            clear_wanted(ped);
        } else if (e->value < now) {
            /* Raising never lowers and clear+raise snaps back; temporarily cap max instead. */
            if (game_max_wanted < 0) game_max_wanted = (int)nat_call(N_GET_MAX_WANTED_LEVEL, NULL, 0, NULL);
            set_max_wanted(e->value);
            pending_stars = e->value;
            pending_until = GetTickCount64() + 1500;
        }
        _snprintf_s(note, sizeof note, _TRUNCATE, "Wanted level set to %d", e->value);
    } else if (e->page == PG_WANTED && e->row == r.clear_wanted) {
        clear_wanted(ped);
        strcpy(note, "Wanted level cleared");
    } else if (e->page == PG_WANTED && e->row == r.never_wanted) {
        if (e->value) clear_wanted(ped);
        if (nat_ok(N_SET_DISABLE_PLAYER_WANTED_LEVEL))
            ped_bool(N_SET_DISABLE_PLAYER_WANTED_LEVEL, ped, e->value);
        if (e->value) set_max_wanted(0);
        else set_max_wanted(game_max_wanted >= 0 ? game_max_wanted : 5);
    } else if (e->page == PG_WANTED && e->row == r.freeze_wanted) {
        frozen_wanted = e->value ? wanted_level(ped) : -1;
    } else if (e->page == PG_WANTED && e->row == r.police_ignore) {
        police_ignore(ped, e->value);
    } else if (e->page == PG_WANTED && e->row == r.max_wanted) {
        /* options: "Game", "0".."5" */
        if (game_max_wanted < 0) game_max_wanted = (int)nat_call(N_GET_MAX_WANTED_LEVEL, NULL, 0, NULL);
        set_max_wanted(e->value == 0 ? game_max_wanted : e->value - 1);
    } else if (e->page == PG_WANTED && e->row == r.police_diff) {
        if (e->value <= 0 || e->value >= 6) ped_only(N_RESET_WANTED_LEVEL_DIFFICULTY, ped);
        else ped_float(N_SET_WANTED_LEVEL_DIFFICULTY, ped, police_diffs[e->value]);
    } else if (e->page == PG_TIME && e->row == r.sync_clock) {
        if (e->value) {
            SYSTEMTIME lt;
            GetLocalTime(&lt);
            set_clock(lt.wHour, lt.wMinute);
        }
    } else if (e->page == PG_TIME && (e->row == r.hour || e->row == r.minute)) {
        set_clock(menu_get(PG_TIME, r.hour), menu_get(PG_TIME, r.minute));
    } else if (e->page == PG_TIME && e->row == r.freeze) {
        pause_clock(e->value);
    } else if (e->page == PG_TIME && (e->row == r.plus_hour || e->row == r.minus_hour)) {
        add_clock(e->row == r.plus_hour ? 1 : -1);
    } else if (e->page == PG_TIME) {
        for (int i = 0; i < 7; i++)
            if (e->row == r.preset[i]) {
                set_clock(presets[i].hour, 0);
                _snprintf_s(note, sizeof note, _TRUNCATE, "Time set to %02d:00", presets[i].hour);
            }
    } else if (e->page == PG_HEALTH && e->row == r.no_ragdoll) {
        if (e->value) hold_up_ragdoll(ped);
        else let_go_ragdoll(ped);
    } else if (e->page == PG_HEALTH && e->row == r.breath) {
        ped_float(N_SET_PED_MAX_TIME_UNDERWATER, ped, e->value ? 100000.0f : 10.0f);
    } else if (e->page == PG_HEALTH && e->row == r.suicide) {
        if (menu_get(PG_SELF, r.god)) press_off_god(ped);
        set_health_0(ped);
        strcpy(note, "Goodbye");
    } else if (e->page == PG_HEALTH && e->row == r.clean) {
        ped_only(N_CLEAR_PED_BLOOD_DAMAGE, ped);
        ped_only(N_CLEAR_PED_WETNESS, ped);
        ped_float(N_SET_PED_SWEAT, ped, 0.0f);
        strcpy(note, "Cleaned up");
    } else if (e->page == PG_HEALTH && (e->row == r.sweat || e->row == r.lock_sweat)) {
        ped_float(N_SET_PED_SWEAT, ped, (float)menu_get(PG_HEALTH, r.sweat));
    } else if (e->page == PG_MOVE && (e->row == r.super_run || e->row == r.run_speed)) {
        int v = menu_get(PG_MOVE, r.run_speed);
        ped_float(N_SET_PED_MOVE_RATE_OVERRIDE, ped,
                  menu_get(PG_MOVE, r.super_run) ? run_rates[v >= 0 && v < 4 ? v : 0] : 1.0f);
    } else if (e->page == PG_MOVE && e->row == r.slowmo) {
        set_float(N_SET_TIME_SCALE, slowmo_scales[e->value >= 0 && e->value < 4 ? e->value : 0]);
    } else if (e->page == PG_MOVE && (e->row == r.noclip || e->row == r.walls)) {
        if (e->value) menu_set(PG_MOVE, e->row == r.noclip ? r.walls : r.noclip, 0);
        if (menu_get(PG_MOVE, r.noclip) || menu_get(PG_MOVE, r.walls)) fly_start(ped);
        else fly_stop(ped);
    } else if (e->page == PG_STEALTH && e->row == r.undetectable) {
        undetectable(ped, e->value);
    } else if (e->page == PG_STEALTH && e->row == r.ignore_me) {
        ped_bool(N_SET_EVERYONE_IGNORE_PLAYER, ped, e->value);
    } else if (e->page == PG_STEALTH && (e->row == r.invisible || e->row == r.alpha)) {
        int on = menu_get(PG_STEALTH, r.invisible);
        ped_bool(N_SET_ENTITY_VISIBLE, ped, !on || menu_get(PG_STEALTH, r.alpha) > 0);
        if (!on || menu_get(PG_STEALTH, r.alpha) > 0) vis_fix_until = GetTickCount64() + 3000;
        if (on && menu_get(PG_STEALTH, r.alpha) > 0) set_alpha(ped, menu_get(PG_STEALTH, r.alpha) * 255 / 100);
        else ped_only(N_RESET_ENTITY_ALPHA, ped);
    } else if (e->page == PG_WEAPON && e->row == r.no_reload) {
        ped_bool(N_SET_PED_INFINITE_AMMO_CLIP, ped, e->value);
    } else if (e->page == PG_WEAPON && e->row == r.inf_ammo) {
        ped_bool(N_SET_PED_INFINITE_AMMO, ped, e->value);
    } else if (e->page == PG_WEAPON && e->row == r.max_ammo) {
        int mx = max_ammo(ped, current_weapon(ped));
        if (mx > 0) _snprintf_s(note, sizeof note, _TRUNCATE, "Ammo set to %d", mx);
        else strcpy(note, current_weapon(ped) ? "No ammo for this weapon" : "No weapon in hand");
    } else if (e->page == PG_WEAPON && e->row == r.refill_clip) {
        refill_clip(ped);
        strcpy(note, current_weapon(ped) ? "Clip refilled" : "No weapon in hand");
    } else if (e->page == PG_WEATHER && e->row == r.natural) {
        natural_weather();
        menu_set(PG_WEATHER, r.hold_weather, 0);
        strcpy(note, "Natural weather");
    } else if (e->page == PG_WEATHER && e->row == r.hold_weather) {
        nat_call(N_SET_WEATHER_TYPE_FROZEN, (uint64_t[1]){(uint64_t)!!e->value}, 1, NULL);
    } else if (e->page == PG_WEATHER && r.weather0 >= 0 && e->row >= r.weather0 && e->row < r.weather0 + N_WEATHERS) {
        const int i = e->row - r.weather0;
        set_weather(weathers[i].hash);
        if (menu_get(PG_WEATHER, r.hold_weather))
            nat_call(N_SET_WEATHER_TYPE_FROZEN, (uint64_t[1]){1}, 1, NULL);
        _snprintf_s(note, sizeof note, _TRUNCATE, "Weather: %s", weathers[i].name);
    } else if (e->page == PG_POSSESS && e->row == r.possess_nearest) {
        float rad = (float)menu_get(PG_POSSESS, r.possess_radius);
        if (rad < 10.0f) rad = 50.0f;
        int ok = possess_nearest(ped, rad);
        strcpy(note, ok ? "Possessed ped" : "No ped in range");
    } else if (e->page == PG_POSSESS && e->row == r.possess_return) {
        int ok = possess_return(ped);
        strcpy(note, ok ? "Returned to character" : "Already your character");
    } else if (e->page == PG_TELEPORT && e->row == r.tp_save) {
        saved_pos = coords_of(ped);
        has_saved_pos = 1;
        strcpy(note, "Position saved");
    } else if (e->page == PG_TELEPORT && e->row == r.tp_load) {
        if (!has_saved_pos) strcpy(note, "No saved position");
        else {
            nat_ref v = my_vehicle(ped);
            put_at(v.a ? v : ped, saved_pos);
            strcpy(note, "Teleported to saved position");
        }
    } else if (e->page == PG_TP_VEH && e->row == r.tp_near_veh) {
        nat_ref v = find_nearest_veh_kind(ped, (float)menu_get(PG_TP_VEH, r.tp_near_min),
                                          r.tp_near_type >= 0 ? menu_get(PG_TP_VEH, r.tp_near_type) : 0);
        if (v.a) {
            warp_into_veh(ped, v);
            strcpy(note, "Warped to vehicle");
        } else {
            strcpy(note, "No vehicle found");
        }
    } else if (e->page == PG_TP_VEH && e->row == r.tp_last_veh) {
        nat_ref v = last_vehicle();
        if (v.a) {
            warp_into_veh(ped, v);
            strcpy(note, "Warped to last vehicle");
        } else {
            strcpy(note, "No last vehicle");
        }
    } else if (e->page == PG_TP_VEH && e->row == r.tp_launch_veh) {
        nat_ref v = my_vehicle(ped);
        if (!v.a) v = find_nearest_veh(ped, 0.0f);
        if (v.a) {
            vec3 up = {0, 0, 40.0f};
            set_velocity(v, up);
            strcpy(note, "Vehicle launched");
        } else {
            strcpy(note, "No vehicle found");
        }
    } else if (e->page == PG_TP_MOVE && e->row == r.tp_fwd) {
        float dist = (float)menu_get(PG_TP_MOVE, r.tp_fwd_dist);
        if (dist < 5.0f) dist = 10.0f;
        nat_ref ent = my_vehicle(ped);
        if (!ent.a) ent = ped;
        vec3 p = coords_of(ent);
        float h = entity_heading(ent) * (3.14159265f / 180.0f);
        p.x -= sinf(h) * dist;
        p.y += cosf(h) * dist;
        put_at(ent, p);
    } else if (e->page == PG_TP_MOVE && e->row == r.tp_up) {
        float alt = (float)menu_get(PG_TP_MOVE, r.tp_up_alt);
        if (alt < 200.0f) alt = 200.0f;
        nat_ref ent = my_vehicle(ped);
        if (!ent.a) ent = ped;
        vec3 p = coords_of(ent);
        p.z += alt;
        put_at(ent, p);
    } else if (e->page == PG_TP_MOVE && e->row == r.tp_space) {
        nat_ref ent = my_vehicle(ped);
        if (!ent.a) ent = ped;
        vec3 p = coords_of(ent);
        p.z += 4000.0f;
        put_at(ent, p);
        strcpy(note, "Space!");
    } else if (e->page == PG_TP_MOVE && e->row == r.tp_fow) {
        fow_tile = 0;
        strcpy(note, "Revealing map...");
    } else if (e->page == PG_WORLD && e->row == r.blackout) {
        uint64_t a[1] = {(uint64_t)!!e->value};
        nat_call(N_DISABLE_FAR_ARTIFICIAL_LIGHTS, a, 1, NULL);
    } else if (e->page == PG_CLEAR && e->row == r.clr_go) {
        float rad = (float)menu_get(PG_CLEAR, r.clr_radius);
        if (rad < 10.0f) rad = 50.0f;
        int tv = menu_get(PG_CLEAR, r.clr_veh), tp = menu_get(PG_CLEAR, r.clr_peds), ta = menu_get(PG_CLEAR, r.clr_animals);
        int to = r.clr_objs >= 0 && menu_get(PG_CLEAR, r.clr_objs);
        if (tv || tp || ta || to) {
            clr_nseen = 0;
            clear_types(ped, rad, tv, tp, ta, clr.got);
            clr.left = 60, clr.rad = rad, clr.tv = tv, clr.tp = tp, clr.ta = ta;
            clr.to = to, clr.gobj = to ? ep_clear_objects(coords_of(ped), rad) : 0;
            _snprintf_s(note, sizeof note, _TRUNCATE, "Clearing (%d vehicles, %d peds, %d animals so far)", clr.got[0],
                        clr.got[1], clr.got[2]);
        } else {
            clear_area_now(ped, rad); /* fallback to CLEAR_AREA when no filter is selected */
            strcpy(note, "Area cleared");
        }
    } else if (e->page == PG_NEARBY && (e->row == r.nb_strip1 || e->row == r.nb_strip_nb)) {
        float rad = e->row == r.nb_strip1 ? 30.0f : (float)menu_get(PG_NEARBY, r.nb_radius);
        if (rad < 5.0f) rad = 50.0f;
        int q = strip_peds(ped, rad, e->row == r.nb_strip1);
        _snprintf_s(note, sizeof note, _TRUNCATE, q ? "Stripping %d ped(s)" : "No ped near", q);
    } else if (e->page == PG_NEARBY && e->row == r.nb_strip_all) {
        strip.nseen = 0;
        strcpy(note, e->value ? "Strip everyone on" : "Strip everyone off");
    } else if (e->page == PG_OUTFIT_PRE && e->row == r.of_naked) {
        strip_queue(ped);
        strcpy(note, "Taking clothes off");
    } else if (e->page == PG_NEARBY && e->row != r.nb_radius && e->row != r.nb_flee && e->row != r.nb_disco) {
        float rad = (float)menu_get(PG_NEARBY, r.nb_radius);
        if (rad < 5.0f) rad = 50.0f;
        int hit = nearby_action(ped, e->row, rad);
        _snprintf_s(note, sizeof note, _TRUNCATE, "Hit %d nearby", hit);
    } else if (e->page == PG_CONS_FOOD || e->page == PG_CONS_DRINKS || e->page == PG_CONS_MED ||
               e->page == PG_CONS_OTHER) {
        int base_idx = e->page == PG_CONS_FOOD ? 0 : e->page == PG_CONS_DRINKS ? 22 : e->page == PG_CONS_MED ? 59 : 67;
        int max_cnt = e->page == PG_CONS_FOOD ? 22 : e->page == PG_CONS_DRINKS ? 37 : e->page == PG_CONS_MED ? 8 : 9;
        if (e->row >= 0 && e->row < max_cnt) {
            int amt = menu_get(PG_CONS, r.cons_amt);
            if (amt < 1) amt = 1;
            cs_give(ped, base_idx + e->row, amt, note, sizeof note);
        }
    } else if (e->page == PG_STATS) {
        if (e->row == r.st_rel) {
            static const int rel_presets[4] = {0, 33, 67, 100};
            int pts = rel_presets[e->value >= 0 && e->value < 4 ? e->value : 2];
            menu_set(PG_STATS, r.st_rel_pts, pts);
            set_relationship(pts);
        } else if (e->row == r.st_rel_pts) {
            set_relationship(e->value);
        } else if (r.st_lucia0 > 0 && e->row >= r.st_lucia0 && e->row < r.st_lucia0 + 7) {
            int off = e->row - r.st_lucia0;
            if (off == 0) set_char_profile(0, e->value);
            else if (off == 1) reset_char_profile(0);
            else if (off >= 2 && off <= 5) set_char_stat(0, off - 2, e->value);
            else if (off == 6) {
                for (int s = 0; s < 4; s++) {
                    set_char_stat(0, s, 100);
                    menu_set(PG_STATS, r.st_lucia0 + 2 + s, 100);
                }
                strcpy(note, "Lucia stats maxed");
            }
        } else if (r.st_jason0 > 0 && e->row >= r.st_jason0 && e->row < r.st_jason0 + 7) {
            int off = e->row - r.st_jason0;
            if (off == 0) set_char_profile(1, e->value);
            else if (off == 1) reset_char_profile(1);
            else if (off >= 2 && off <= 5) set_char_stat(1, off - 2, e->value);
            else if (off == 6) {
                for (int s = 0; s < 4; s++) {
                    set_char_stat(1, s, 100);
                    menu_set(PG_STATS, r.st_jason0 + 2 + s, 100);
                }
                strcpy(note, "Jason stats maxed");
            }
        } else if (e->row == r.st_add_cash || e->row == r.st_rem_cash) {
            static const int mvals[5] = {1000, 10000, 100000, 1000000, 10000000};
            int delta = mvals[e->value >= 0 && e->value < 5 ? e->value : 0];
            /* Prefer inventory cash (updates HUD); fall back to SET_PED_MONEY if refused. */
            int done = e->row == r.st_add_cash ? inv_money_add(ped, 0, delta) : inv_money_take(ped, 0, delta);
            if (done > 0) {
                _snprintf_s(note, sizeof note, _TRUNCATE, e->row == r.st_add_cash ? "Cash +$%d" : "Cash -$%d", done);
            } else {
                int cur = get_ped_money(ped);
                if (e->row == r.st_add_cash) set_ped_money(ped, cur + delta);
                else set_ped_money(ped, cur > delta ? cur - delta : 0);
                _snprintf_s(note, sizeof note, _TRUNCATE, "Money: $%d", get_ped_money(ped));
            }
        } else if (e->row == r.st_add_bank || e->row == r.st_rem_bank) {
            static const int mvals[5] = {1000, 10000, 100000, 1000000, 10000000};
            int delta = mvals[e->value >= 0 && e->value < 5 ? e->value : 0];
            int done = e->row == r.st_add_bank ? inv_money_add(ped, 1, delta) : inv_money_take(ped, 1, delta);
            if (done > 0)
                _snprintf_s(note, sizeof note, _TRUNCATE, e->row == r.st_add_bank ? "Bank +$%d" : "Bank -$%d", done);
            else
                strcpy(note, "Refused by game");
        }
    } else if (e->page == PG_POSSESS && e->row == r.clone_self) {
        uint64_t mdl = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
        vec3 p = coords_of(ped);
        float h = entity_heading(ped);
        float rad = h * 0.0174533f;
        p.x -= sinf(rad) * 2.5f;
        p.y += cosf(rad) * 2.5f;
        uint64_t tok = spawn_ped_async(mdl, p, rad);
        _snprintf_s(note, sizeof note, _TRUNCATE, tok ? "Clone spawned" : "Clone requested");
    } else if (e->page == PG_POSSESS && e->row == r.clone_del) {
        uint64_t mdl = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
        nat_ref list[64];
        int n = nearby(ped, 0, list, 64), del = 0;
        for (int i = 0; i < n; i++) {
            if (list[i].a == ped.a && list[i].b == ped.b) continue;
            uint64_t m2 = nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){list[i].a, list[i].b}, 2, NULL);
            if (m2 != mdl) continue;
            nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){list[i].a, list[i].b, 1, 1}, 4, NULL);
            nat_ref tmp = list[i];
            nat_call(N_DELETE_ENTITY, (uint64_t[1]){(uint64_t)(uintptr_t)&tmp}, 1, NULL);
            del++;
        }
        _snprintf_s(note, sizeof note, _TRUNCATE, "Clones deleted: %d", del);
    } else if (e->page == PG_PREVIEW) {
        if (e->row == r.pv_reset) {
            menu_set(PG_PREVIEW, r.pv_t1, 0);
            menu_set(PG_PREVIEW, r.pv_t2, 1);
            menu_set(PG_PREVIEW, r.pv_s1, 0);
            menu_set(PG_PREVIEW, r.pv_s2, 0);
            menu_set(PG_PREVIEW, r.pv_s3, 0);
            menu_set(PG_PREVIEW, r.pv_l1, 0);
            strcpy(note, "Preview reset");
        }
    } else if (e->page == PG_WEATHER && e->row == r.w_waves) {
        static const float wvals[7] = {0.0f, 1.0f, 4.0f, 10.0f, 20.0f, 30.0f, 45.0f}; /* Game .. Hurricane */
        float v = wvals[e->value >= 0 && e->value < 7 ? e->value : 0];
        set_float(N_SET_WIND_SPEED, v);
        set_float(N_SET_CALMED_WAVE_HEIGHT_SCALER, v * 0.25f);
    } else if (e->page == PG_WATER && e->row == r.wt_wave) {
        set_float(N_SET_CALMED_WAVE_HEIGHT_SCALER, (float)e->value * 0.1f);
    } else if (e->page == PG_FUN && e->row == r.fn_drunk) {
        set_drunk(ped, e->value);
    } else if (e->page == PG_FUN && e->row == r.fn_slowmo) {
        set_float(N_SET_TIME_SCALE, slowmo_scales[e->value >= 0 && e->value < 4 ? e->value : 0]);
    } else if (e->page == PG_CHAOS && e->row == r.ch_light_aim) {
        nat_call(N_FORCE_LIGHTNING_FLASH, NULL, 0, NULL);
        float yaw = cam_yaw();
        vec3 me = coords_of(ped);
        vec3 p = {me.x - sinf(yaw) * 20.0f, me.y + cosf(yaw) * 20.0f, me.z};
        explode_at(ped, p);
        strcpy(note, "Lightning strike");
    } else if (e->page == PG_INSANITY && e->row == r.in_launch) {
        launch_everything(ped);
        strcpy(note, "Launched everything");
    } else if ((e->page == PG_ALIEN && e->row == r.al_clear) || (e->page == PG_POSTFX && e->row == r.pf_clear)) {
        nat_call(N_ANIMPOSTFX_STOP_ALL, NULL, 0, NULL);
        nat_call(N_CLEAR_TIMECYCLE_MODIFIER, NULL, 0, NULL);
        strcpy(note, "Screen effects cleared");
    } else if (e->page == PG_TELEPORT && e->row == r.tp_obj) {
        int k = objective_teleport(ped);
        strcpy(note, k > 0 ? "Teleported to objective" : k < 0 ? "Map icons not readable" : "No objective on the map");
    } else if (e->page == PG_TELEPORT && e->row == r.tp_wp) {
        if (nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1) {
            uint64_t ret[4] = {0};
            nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, ret);
            vec3 wp;
            memcpy(&wp, ret, 12);
            if (wp.z < 1.0f) wp.z = 50.0f;
            nat_ref ent = my_vehicle(ped);
            put_at(ent.a ? ent : ped, wp);
            strcpy(note, "Teleported to waypoint");
        } else {
            strcpy(note, "No waypoint set");
        }
    } else if (e->page == PG_ANIM && e->row == r.an_stop) {
        anim_stop(ped);
        strcpy(note, "Animation stopped");
    } else if (e->page == PG_WANTED && e->row == r.crimes_no_stars) {
        if (e->value) {
            if (game_max_wanted < 0) game_max_wanted = (int)nat_call(N_GET_MAX_WANTED_LEVEL, NULL, 0, NULL);
            set_max_wanted(wanted_level(ped));
        } else if (game_max_wanted >= 0) {
            set_max_wanted(game_max_wanted);
        }
    } else if (e->page == PG_VEHICLE && e->row == r.v_make_pv && r.v_make_pv >= 0) {
        pv_make(ped, note, sizeof note);
    } else if (e->page == PG_VEHICLE && e->row == r.v_register && r.v_register >= 0) {
        veh_register(ped, note, sizeof note);
    } else if (e->page == PG_VEHICLE && e->row == r.v_notracker) {
        nat_ref v = my_vehicle(ped);
        if (v.a && e->value) {
            uint64_t a[3] = {v.a, v.b, 0};
            nat_call(N_VI_REMOVE_TRACKER, a, 3, NULL);
        }
    } else if (e->page == PG_VEHICLE && e->row == r.v_notracker_nb) {
        nat_ref list[64];
        int n = nearby(ped, 1, list, 64);
        for (int i = 0; i < n; i++) {
            uint64_t a[3] = {list[i].a, list[i].b, 0};
            nat_call(N_VI_REMOVE_TRACKER, a, 3, NULL);
        }
        _snprintf_s(note, sizeof note, _TRUNCATE, "Trackers removed: %d", n);
    } else if (e->page == PG_BODYGUARD) {
        if (e->row == r.bg_stop) {
            ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, ped);
            strcpy(note, "Animation stopped");
        } else if (e->row == r.bg_revive) {
            nat_ref list[64];
            int n = nearby(ped, 0, list, 64), revived = 0;
            vec3 me = coords_of(ped);
            for (int i = 0; i < n; i++) {
                nat_ref e2 = list[i];
                if (e2.a == ped.a && e2.b == ped.b) continue;
                vec3 p = coords_of(e2);
                float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
                if (dx * dx + dy * dy + dz * dz > 100.0f) continue;
                uint64_t qa[2] = {e2.a, e2.b};
                if (!(nat_call(N_IS_ENTITY_DEAD, qa, 2, NULL) & 0xff)) continue;
                int mh = max_health(e2);
                if (mh <= 0) mh = 200;
                set_health(e2, mh);
                uint64_t ra[7] = {e2.a, e2.b, 1, 0, 1, 1, 1};
                nat_call(N_VI_CLEAR_TASKS_REVIVE, ra, 7, NULL);
                revived++;
                break;
            }
            strcpy(note, revived ? "Ped revived" : "Nobody dead within 10 m");
        }
    }
    if (e->page == PG_VEHICLE) {
        nat_ref v = my_vehicle(ped);
        if (v.a) {
            if (e->row == r.v_neon) veh_bool(N_SUPPRESS_NEONS_ON_VEHICLE, v, e->value == 0);
            else if (e->row == r.v_air && !e->value) veh_bool(N_SET_VEHICLE_GRAVITY, v, 1);
            else if (e->row == r.v_nospeedcap && !e->value) veh_float(N_SET_VEHICLE_MAX_SPEED, v, 0.0f);
            else if (e->row == r.v_maxperf && !e->value) veh_float(N_SET_VEHICLE_CHEAT_POWER_INCREASE, v, 1.0f);
            else if (e->row == r.v_fuel_refill) {
                veh_float(N_SET_VEHICLE_PETROL_TANK_HEALTH, v, VEH_FULL);
                if (nat_ok(N_SET_PETROL_LEVEL_FRACTION)) veh_float(N_SET_PETROL_LEVEL_FRACTION, v, 1.0f);
                strcpy(note, "Fuel refilled");
            } else if (e->row == r.v_fuel_empty) {
                veh_float(N_SET_VEHICLE_PETROL_TANK_HEALTH, v, 0.0f);
                if (nat_ok(N_SET_MIN_PETROL_LEVEL_FRACTION)) veh_float(N_SET_MIN_PETROL_LEVEL_FRACTION, v, 0.0f);
                if (nat_ok(N_SET_PETROL_LEVEL_FRACTION)) veh_float(N_SET_PETROL_LEVEL_FRACTION, v, 0.0f);
                strcpy(note, "Fuel emptied");
            } else if (e->row == r.v_fuel_inf) {
                veh_bool(N_SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE, v, e->value);
                if (e->value) {
                    veh_float(N_SET_VEHICLE_PETROL_TANK_HEALTH, v, VEH_FULL);
                    if (nat_ok(N_SET_PETROL_LEVEL_FRACTION)) veh_float(N_SET_PETROL_LEVEL_FRACTION, v, 1.0f);
                    if (nat_ok(N_SET_MIN_PETROL_LEVEL_FRACTION)) veh_float(N_SET_MIN_PETROL_LEVEL_FRACTION, v, 1.0f);
                } else {
                    if (nat_ok(N_SET_MIN_PETROL_LEVEL_FRACTION)) veh_float(N_SET_MIN_PETROL_LEVEL_FRACTION, v, 0.0f);
                }
            }
        }
        on_vehicle_event(ped, e, note, sizeof note);
    } else if (e->page == PG_STANCE && e->row == r.stn_reset) {
        nat_ref v = my_vehicle(ped);
        if (v.a) {
            uint64_t a[3] = {v.a, v.b, 1};
            nat_call(N_RESET_VEHICLE_WHEELS, a, 3, NULL);
            strcpy(note, "Stance reset to stock");
        }
    } else if (e->page == PG_WEAP_INV) {
        if (e->row == r.wi_giveall) {
            uint64_t a[4] = {ped.a, ped.b, 0x05fc3c11u, 0xbc9403c8u};
            nat_call(N_GIVE_WEAPON_COLLECTION_TO_PED, a, 4, NULL);
            nat_call(N_REFILL_AMMO_IN_CURRENT_PED_WEAPON, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
            strcpy(note, "Weapons given");
        }
    } else if (e->page == PG_CHAOS && e->row == r.ch_arm_nb) {
        nat_ref list[64];
        int cnt = nearby(ped, 0, list, 64);
        for (int i = 0; i < cnt; i++) {
            if (list[i].a == ped.a && list[i].b == ped.b) continue;
            uint64_t a[4] = {list[i].a, list[i].b, 0x05fc3c11u, 0xbc9403c8u};
            nat_call(N_GIVE_WEAPON_COLLECTION_TO_PED, a, 4, NULL);
        }
        _snprintf_s(note, sizeof note, _TRUNCATE, "Armed %d nearby peds", cnt);
    } else if ((e->page == PG_MODEL && e->row == r.md_back) || (e->page == PG_ALIEN && e->row == r.al_back)) {
        strcpy(note, model_restore(ped) ? "Character restored" : "Already your character");
    } else if (e->page == PG_ALIEN && e->row == r.al_cattle) {
        if (UFO_CATTLE < MODEL_COUNT && has_text(models[UFO_CATTLE].name, "Ufo Abduction Cattle"))
            model_change(ped, UFO_CATTLE, note, sizeof note);
    } else if (e->page == PG_LAYOUT_PAGE) {
        layout_event(e, note, sizeof note);
    } else if (e->page == PG_VIPATCH) {
        if (e->row == r.vp_fp) set_first_person(e->value);
        else if (e->row == r.vp_freecam) {
            if (e->value) freecam_start(ped);
            else freecam_stop(ped);
            strcpy(note, fc.on ? "Freecam on (R3 + Left to leave)" : "Freecam off");
        }
    }
    vx_event(e, note, sizeof note);
    on_dynamic_event(ped, e, note, sizeof note);
    if (note[0]) menu_note(note);
    log_printf("features: page 0x%x row %d value %d%s%s", e->page, e->row, e->value, note[0] ? ": " : "", note);
}

static void selftest_tick(nat_ref ped);

static void hotkey_tick(nat_ref ped);
static void rapid_fire_tick(nat_ref ped);
static void aimbot_tick(nat_ref ped, unsigned tick_n);

/* Logs g_stage if a script tick stalls past 5 s. */
static const char *volatile g_stage = "";
static volatile ULONGLONG g_tick_since; /* 0 when idle */
static DWORD WINAPI watchdog_thread(void *arg) {
    (void)arg;
    ULONGLONG reported = 0;
    for (;;) {
        Sleep(1000);
        ULONGLONG t = g_tick_since;
        if (t && t != reported && GetTickCount64() - t > 5000) {
            reported = t;
            log_printf("features: WATCHDOG: one script tick has run %llu ms, inside %s", GetTickCount64() - t, g_stage);
        }
    }
}

static void welcome_tick(void) {
    static int done;
    static ULONGLONG first_ms;
    if (done) return;
    ULONGLONG now = GetTickCount64();
    if (!first_ms) first_ms = now;
    if (now - first_ms < 3000) return; /* wait for fade-in after first in-game tick */
    int l = menu_get(PG_SETTINGS_MENU, ST_OPEN_L);
    int rr = menu_get(PG_SETTINGS_MENU, ST_OPEN_R);
    static char msg[160];
    _snprintf_s(msg, sizeof msg, _TRUNCATE, "~BLIP_EMOJI_FIRE~ ~b~Florida Menu~b~~n~Press ~o~%s + %s~s~ or ~o~F4~s~ to open",
                st_right_opts[rr >= 0 && rr < 5 ? rr : 1], st_left_opts[l >= 0 && l < 7 ? l : 0]);
    if (nt_show(1, msg, NULL)) {
        done = 1;
        log_printf("features: welcome notification shown (%s + %s / F4)",
                   st_right_opts[rr >= 0 && rr < 5 ? rr : 1], st_left_opts[l >= 0 && l < 7 ? l : 0]);
    } else if (!nt_ok() || now - first_ms > 15000) {
        done = 1;
    }
}

static void tick(void) {
    nat_ref ped = nat_player_ped();
    if (!ped_ok(ped)) return;
    if (ticks % 1800 == 1799) log_printf("features: heartbeat tick %u, stage %s", ticks, g_stage);
    if (ticks++ == 0) log_printf("features: first tick, player ped %016llx:%016llx", (unsigned long long)ped.a,
                                 (unsigned long long)ped.b);
    menu_event e;
    if (ticks == 1) {
        resolve_vehicle_names();
        /* FLORIDA_SETTINGS=0 disables load/save for test runs. */
        char env[8] = "";
        GetEnvironmentVariableA("FLORIDA_SETTINGS", env, sizeof env);
        if (strcmp(env, "0") != 0 && settings_load_on_start()) {
            wchar_t path[MAX_PATH];
            _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%sflorida_settings.txt", log_dir());
            menu_settings_load(path);
            while (menu_take_restored(&e)) on_event(ped, &e);
        } else {
            log_printf("features: saved settings off (FLORIDA_SETTINGS=0)");
        }
    }
    if (ticks % 30 == 0) menu_settings_flush();
    welcome_tick();
    g_stage = "on_event";
    while (menu_take_event(&e)) on_event(ped, &e);
    g_stage = "model_tick";
    model_tick(ped);
    g_stage = "visible_fix_tick";
    visible_fix_tick(ped, ticks);
    g_stage = "vehicle_tick";
    vehicle_tick(ped);
    inv_money_tick(ped);
    g_stage = "shoot_vehicle_tick";
    shoot_vehicle_tick(ped);
    g_stage = "shoot_ped_tick";
    shoot_ped_tick(ped);
    g_stage = "object_tick";
    object_tick();
    g_stage = "topspeed_tick";
    topspeed_tick(ped);
    g_stage = "hd_tick";
    hd_tick(ped);
    g_stage = "pv_tick";
    pv_tick();
    g_stage = "pvl_tick";
    pvl_tick();
    g_stage = "vp_tick";
    vp_tick(ped);
    g_stage = "maploc_tick";
    maploc_tick(ped);
    g_stage = "rain_tick";
    rain_tick(ped);
    g_stage = "guard_tick";
    guard_tick(ped);
    g_stage = "ent_extra_tick";
    ent_extra_tick();
    g_stage = "rx_tick";
    rx_tick();
    g_stage = "md_sounds_tick";
    md_sounds_tick();
    g_stage = "wi_tick";
    wi_tick(ped);
    g_stage = "nr_tick";
    nr_tick();
    g_stage = "cb_tick";
    cb_tick(ped);
    g_stage = "cs_tick";
    cs_tick(ped);
    g_stage = "guard_targets";
    guard_targets(ped, ticks);
    g_stage = "map_blips_tick";
    map_blips_tick(ticks);
    g_stage = "clear_tick";
    clear_tick(ped);
    g_stage = "lm_tick";
    lm_tick(ped, ticks);
    g_stage = "hotkey_tick";
    hotkey_tick(ped);
    g_stage = "rapid_fire_tick";
    rapid_fire_tick(ped);
    g_stage = "aimbot_tick";
    aimbot_tick(ped, ticks);
    g_stage = "strip_tick";
    strip_tick(ped, ticks);
    if (armour_refill_left > 0) {
        armour_refill_left--;
        int n = refill_armour(ped);
        if (n > 0 || !armour_refill_left) {
            log_printf("features: armour refill: %d vital slots topped up", n);
            armour_refill_left = 0;
        }
    }

    /* Periodically re-apply toggles that missions/respawns can reset. */
    if (ticks % 30 == 0) {
        if (menu_get(PG_SELF, r.god)) set_invincible(ped, 1);
        if (menu_get(PG_WANTED, r.police_ignore)) police_ignore(ped, 1);
        if (menu_get(PG_TIME, r.freeze)) pause_clock(1);
        if (menu_get(PG_HEALTH, r.breath)) ped_float(N_SET_PED_MAX_TIME_UNDERWATER, ped, 100000.0f);
        if (menu_get(PG_HEALTH, r.lock_sweat)) ped_float(N_SET_PED_SWEAT, ped, (float)menu_get(PG_HEALTH, r.sweat));
        if (menu_get(PG_STEALTH, r.ignore_me)) ped_bool(N_SET_EVERYONE_IGNORE_PLAYER, ped, 1);
        if (menu_get(PG_STEALTH, r.undetectable)) undetectable(ped, 1);
        if (flying) {
            ped_bool(N_FREEZE_ENTITY_POSITION, ped, 1);
            collision(ped, 0);
        }
        if (menu_get(PG_WEAPON, r.no_reload)) ped_bool(N_SET_PED_INFINITE_AMMO_CLIP, ped, 1);
        if (menu_get(PG_WEAPON, r.inf_ammo)) ped_bool(N_SET_PED_INFINITE_AMMO, ped, 1);
        nat_ref v = my_vehicle(ped);
        if (v.a) {
            vehicle_protect(v);
            if (menu_get(PG_VEHICLE, r.v_autoflip)) {
                float rot[3];
                get_rotation(v, rot);
                if (fabsf(rot[0]) > 1.75f || fabsf(rot[1]) > 1.75f) flip_upright(v);
            }
        }
    }
    if (repair_tick && --repair_tick == 0) {
        veh_float(N_SET_VEHICLE_BODY_HEALTH, repair_again, VEH_FULL);
        veh_float(N_SET_VEHICLE_ENGINE_HEALTH, repair_again, VEH_FULL);
    }
    if (flying) fly_tick(ped, menu_get(PG_MOVE, r.walls));
    g_stage = "freecam_tick";
    freecam_tick(ped);
    g_stage = "vc_tick";
    vc_tick(ped);
    g_stage = "esp_tick";
    esp_tick(ped);
    g_stage = "kerosene_tick";
    kp_tick(ped);
    kv_tick(ped);
    kw_tick(ped);
    kd_tick(ped);
    g_stage = "chiev_tick";
    cv_tick(ped);
    g_stage = "lua_tick";
    lua_feat_tick(ped, ticks);
    g_stage = "notracker_tick";
    notracker_tick(ped);
    g_stage = "wed_tick";
    wed_tick(ped);
    g_stage = "oc_tick";
    oc_tick(ped);
    g_stage = "pmx_tick";
    pmx_tick(ped);
    g_stage = "menutime_tick";
    menutime_tick(ticks);
    g_stage = "anim_browse_tick";
    anim_browse_tick();
    g_stage = "anim_play_tick";
    anim_play_tick(ped);
    {
        nat_ref v = my_vehicle(ped);
        if (v.a) veh_drive_tick(ped, v, ticks);
    }
    g_stage = "warp_tick";
    warp_tick();
    g_stage = "keep_weapons_tick";
    keep_weapons_tick(ped, ticks);
    g_stage = "fun_world_tick";
    fun_world_tick(ped, ticks);
    g_stage = "ped_chaos_tick";
    ped_chaos_tick(ped);
    g_stage = "chaos_tick";
    chaos_tick(ped);
    g_stage = "zombie_tick";
    zombie_tick(ped);
    if (menu_get(PG_TELEPORT, r.tp_autowp) && ticks % 20 == 0 && (nat_call(N_IS_WAYPOINT_ACTIVE, NULL, 0, NULL) & 1)) {
        uint64_t ret[4] = {0};
        nat_call(N_GET_WAYPOINT_COORDS, NULL, 0, ret);
        vec3 wp;
        memcpy(&wp, ret, 12);
        if (wp.z < 1.0f) wp.z = 50.0f;
        nat_ref ent = my_vehicle(ped);
        put_at(ent.a ? ent : ped, wp);
        nat_call(N_SET_WAYPOINT_OFF, NULL, 0, NULL);
    }
    if (fow_tile >= 0) fow_tick();
    if (ticks % 10 == 3) first_person_tick(ped);
    if (menu_get(PG_POSSESS, r.possess_hold)) {
        game_pad pad;
        input_game_pad(&pad);
        if (pad.buttons & GP_X) { /* Xbox X / PS5 Square */
            if (!hold_x_since) hold_x_since = GetTickCount64();
            else if (!hold_x_fired && GetTickCount64() - hold_x_since >= 600) {
                hold_x_fired = 1;
                float rad = (float)menu_get(PG_POSSESS, r.possess_radius);
                possess_nearest(ped, rad >= 10.0f ? rad : 50.0f);
            }
        } else {
            hold_x_since = 0;
            hold_x_fired = 0;
        }
    }
    if (menu_get(PG_NEARBY, r.nb_flee)) ped_only(N_SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME, ped);
    if (menu_get(PG_NEARBY, r.nb_disco) && ticks % 10 == 0) {
        float rad = (float)menu_get(PG_NEARBY, r.nb_radius);
        disco_lights_tick(ped, rad >= 5.0f ? rad : 50.0f, (int)(ticks / 10));
    }
    if (menu_get(PG_POSSESS, r.forcefield) && ticks % 15 == 0) forcefield_tick(ped, menu_get(PG_POSSESS, r.forcefield));
    if (menu_get(PG_MOVE, r.super_jump)) jump_tick(ped);
    no_ragdoll_tick(ped);
    rel_grade_tick();
    if (menu_get(PG_HEALTH, r.inf_health)) {
        int h = health(ped), m = max_health(ped);
        if (h > 0 && h < m) set_health(ped, m);
    }
    if (menu_get(PG_HEALTH, r.focus) && ticks % 8 == 0 && focus_is_enabled(ped)) {
        focus_charge_once(ped);
    }
    /* Re-applied every tick; the game resets these each frame. */
    if (menu_get(PG_MOVE, r.super_run)) {
        int v = menu_get(PG_MOVE, r.run_speed);
        super_run_tick(ped, run_rates[v >= 0 && v < 4 ? v : 0]);
    }
    if (menu_get(PG_HEALTH, r.stamina)) {
        float max = ped_get_float(N_GET_PED_MAX_STAMINA, ped);
        if (max > 0 && ped_get_float(N_GET_PED_STAMINA, ped) < max) ped_float(N_RESTORE_PED_STAMINA, ped, max);
    }
    int level = wanted_level(ped);
    static int stars_set = -1, stars_recaps;
    if (pending_stars >= 0 && GetTickCount64() > pending_until) {
        int m = menu_get(PG_WANTED, r.max_wanted);
        set_max_wanted(m == 0 ? game_max_wanted : m - 1);
        log_printf("features: wanted capped at %d, reads %d; max back to %d", pending_stars, level,
                   m == 0 ? game_max_wanted : m - 1);
        trace_until = GetTickCount64() + 4000;
        if (stars_set != pending_stars) stars_recaps = 0;
        stars_set = pending_stars;
        pending_stars = -1;
    }
    if (trace_until && GetTickCount64() < trace_until) {
        static int last = -1;
        if (level != last) log_printf("features: wanted level now %d", level);
        last = level;
        /* Active police incidents can push wanted back up once uncapped; re-cap up to twice. */
        if (pending_stars < 0 && stars_set > 0 && level > stars_set && stars_recaps < 2) {
            stars_recaps++;
            log_printf("features: wanted rose back to %d after setting %d, capping again", level, stars_set);
            set_max_wanted(stars_set);
            pending_stars = stars_set;
            pending_until = GetTickCount64() + 1500;
        }
    } else {
        stars_set = -1;
    }
    if (menu_get(PG_WANTED, r.never_wanted)) {
        if (nat_ok(N_SET_DISABLE_PLAYER_WANTED_LEVEL))
            ped_bool(N_SET_DISABLE_PLAYER_WANTED_LEVEL, ped, 1);
        if (level > 0) {
            clear_wanted(ped);
            level = 0;
        }
    } else if (menu_get(PG_WANTED, r.freeze_wanted) && frozen_wanted >= 0 && level != frozen_wanted && ticks % 15 == 0) {
        if (frozen_wanted == 0) clear_wanted(ped);
        else if (level < frozen_wanted) raise_wanted(ped, frozen_wanted);
        else set_max_wanted(frozen_wanted);
    }
    if (ticks % 10 == 0) {
        char t[16];
        _snprintf_s(t, sizeof t, _TRUNCATE, "%d star%s", level, level == 1 ? "" : "s");
        menu_set_info(PG_WANTED, r.wanted_info, t);
        menu_set_info(PG_WANTED, r.police_info, level > 0 ? "Searching" : "None");
        SYSTEMTIME lt;
        GetLocalTime(&lt);
        _snprintf_s(t, sizeof t, _TRUNCATE, "%02d:%02d:%02d", lt.wHour, lt.wMinute, lt.wSecond);
        menu_set_info(PG_TIME, r.console_time, t);
        if (menu_get(PG_TIME, r.sync_clock)) set_clock(lt.wHour, lt.wMinute);
        int h = (int)nat_call(N_GET_CLOCK_HOURS, NULL, 0, NULL), m = (int)nat_call(N_GET_CLOCK_MINUTES, NULL, 0, NULL);
        if (h >= 0 && h < 24 && m >= 0 && m < 60) {
            menu_set(PG_TIME, r.hour, h);
            menu_set(PG_TIME, r.minute, m);
        }
    }
    g_stage = "selftest_tick";
    selftest_tick(ped);
}

static void press(nat_ref ped, int pg, int row, int value) {
    if (row < 0) return; /* row not in the menu */
    menu_set(pg, row, value);
    menu_event e = {pg, row, value};
    on_event(ped, &e);
}

/* Hotkey options: 0..9 = button bit, 10 = Off; hk_on == 0 means enabled. */
static int hotkey_count;
static void hotkey_tick(nat_ref ped) {
    uint32_t hk = input_take_hotkeys();
    if (hk & 4) {
        /* R3 + Left: Freecam (the row's own combo), unless a Hotkeys row uses Left */
        int taken = 0;
        const int rows_[5] = {r.hk_fp, r.hk_boost, r.hk_noclip, r.hk_god, r.hk_wp};
        for (int i = 0; i < 5 && menu_get(PG_HOTKEYS, r.hk_on) == 0; i++) taken |= menu_get(PG_HOTKEYS, rows_[i]) == 2;
        if (!taken) {
            int nv = !menu_get(PG_VIPATCH, r.vp_freecam);
            press(ped, PG_VIPATCH, r.vp_freecam, nv);
            menu_note(nv ? "Florida: Freecam on" : "Florida: Freecam off");
            hk &= ~4u;
        }
    }
    if (!hk || menu_get(PG_HOTKEYS, r.hk_on) != 0) return;
    const struct { int hrow, pg, row, toggle; const char *name; } map[5] = {
        {r.hk_fp, PG_SELF, r.first_person, 1, "First person"},
        {r.hk_boost, PG_VEHICLE, r.v_boost, 0, "Vehicle boost"},
        {r.hk_noclip, PG_MOVE, r.noclip, 1, "No clip"},
        {r.hk_god, PG_SELF, r.god, 1, "God mode"},
        {r.hk_wp, PG_TELEPORT, r.tp_wp, 0, "Teleport to waypoint"},
    };
    for (int i = 0; i < 5; i++) {
        int v = menu_get(PG_HOTKEYS, map[i].hrow);
        if (v < 0 || v > 9 || !(hk & (1u << v))) continue;
        int nv = map[i].toggle ? !menu_get(map[i].pg, map[i].row) : 0;
        press(ped, map[i].pg, map[i].row, nv);
        hotkey_count++;
        char note[80];
        if (map[i].toggle) _snprintf_s(note, sizeof note, _TRUNCATE, "Florida: %s %s", map[i].name, nv ? "on" : "off");
        else _snprintf_s(note, sizeof note, _TRUNCATE, "Florida: %s", map[i].name);
        menu_note(note);
        log_printf("features: hotkey '%s'", map[i].name);
    }
}
