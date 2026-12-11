/* Part of features.c, compiled only through it: spawned objects / peds, bodyguards, map blips, entity database and editor. */
/* --- objects (Favourite objects 0x41, spawn options, Remove entities) ---
 * The PS5 builds objects with the game's own request functions; Xbox has
 * VI_CREATE_OBJECT_ASYNC, whose handler (0x4c129c0) reads 11 cells: model u64,
 * x y z (2 cells), bool, bool, (unused), bool, bool, int, token, task type.
 * The object turns up a tick or two later; GET_CLOSEST_OBJECT_OF_TYPE (6
 * cells: x y z, radius, model u64, (unused), bool) finds it by model. */
#define MAX_SPAWNED 64
static struct {
    nat_ref ent;
    uint64_t model;
    const char *name;
    int animal; /* a ped from Peds & animals (deleted by "Delete spawned animals") */
} spawned[MAX_SPAWNED];
static int n_spawned;
static char note_buf[96];

/* Bodyguards (page 0x42), spawned through the same pipeline (os.guard). */
#define MAX_GUARDS 8
static struct {
    nat_ref ped[MAX_GUARDS];
    int n, pending;
    int model; /* models[] index picked through "Pick model", -1: the player's own model */
    uint64_t typed_model; /* "Type model name" (not in models[]); 0: none */
    uint32_t typed_weapon; /* "Type weapon name for guards"; 0: the Weapon list */
    nat_ref grp; /* the group the player leads (made by the menu) */
} bg = {.model = -1};
static void guard_setup(nat_ref g);

static struct {
    uint64_t model;
    nat_ref pre; /* the same model already closest to the spot before the create */
    const char *name;
    vec3 at;
    int ped;   /* a ped / animal (spawn_ped_async), not an object */
    int rain;  /* from Raining animals */
    int guard; /* a bodyguard */
    int stage; /* 1 loading, 2 created, looking for it */
    ULONGLONG deadline;
} os;

static void spawned_add(nat_ref e, uint64_t model, const char *name, int animal) {
    if (n_spawned == MAX_SPAWNED) {
        memmove(&spawned[0], &spawned[1], sizeof spawned[0] * (MAX_SPAWNED - 1));
        n_spawned--;
    }
    spawned[n_spawned].ent = e;
    spawned[n_spawned].model = model;
    spawned[n_spawned].name = name;
    spawned[n_spawned].animal = animal;
    n_spawned++;
}

static vec3 in_front(nat_ref ped, float dist) {
    vec3 p = coords_of(ped);
    float hd = entity_heading(ped) * 0.0174533f;
    p.x -= sinf(hd) * dist;
    p.y += cosf(hd) * dist;
    return p;
}

static nat_ref closest_object(vec3 at, float radius, uint64_t model) {
    uint64_t a[6] = {0};
    float v[4] = {at.x, at.y, at.z, 0};
    memcpy(&a[0], v, 16);
    memcpy(&a[2], &radius, 4);
    a[3] = model;
    uint64_t out[2] = {0};
    nat_call(N_GET_CLOSEST_OBJECT_OF_TYPE, a, 6, out);
    return (nat_ref){out[0], out[1]};
}

static void refresh_entity_db(void);

static void object_spawn(nat_ref ped, uint64_t model, const char *name, char *note, size_t n) {
    if (!(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){model}, 1, NULL) & 1)) {
        _snprintf_s(note, n, _TRUNCATE, "%s: not a model in this build", name);
        return;
    }
    if (os.stage) {
        _snprintf_s(note, n, _TRUNCATE, "Still spawning %s", os.name);
        return;
    }
    os.ped = os.rain = os.guard = 0;
    os.model = model;
    os.name = name;
    os.at = in_front(ped, 3.0f);
    /* The new object is found as the closest of its model to the spot, so
     * the spot must be clear of one already there (Duplicate: the original
     * stands right in front): step 2.5 m to the side until it is. */
    {
        float hd = entity_heading(ped) * 0.0174533f;
        for (int k = 0; k < 4 && closest_object(os.at, 2.5f, model).a; k++)
            os.at.x += cosf(hd) * 2.5f, os.at.y += sinf(hd) * 2.5f;
    }
    os.stage = 1;
    os.deadline = GetTickCount64() + 10000;
    os.pre = closest_object(os.at, 5.0f, model);
    model_request(model);
    _snprintf_s(note, n, _TRUNCATE, "Spawning %s...", name);
}

static void object_tick(void) {
    if (!os.stage) return;
    if (GetTickCount64() > os.deadline) {
        _snprintf_s(note_buf, sizeof note_buf, _TRUNCATE, os.stage == 1 ? "%s did not load" : "%s did not spawn",
                    os.name);
        menu_note(note_buf);
        log_printf("features: object %016llx %s", (unsigned long long)os.model, note_buf);
        os.stage = 0;
        return;
    }
    if (os.stage == 1) {
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){os.model}, 1, NULL) & 1)) {
            model_request(os.model);
            return;
        }
        uint64_t r;
        if (os.ped) {
            r = spawn_ped_async(os.model, os.at, 0.0f);
        } else {
            uint64_t a[11] = {0};
            float v[4] = {os.at.x, os.at.y, os.at.z, 0};
            a[0] = os.model;
            memcpy(&a[1], v, 16);
            a[4] = 1; /* dynamic */
            a[10] = ASYNC_RESULT_TYPE;
            r = nat_call(N_VI_CREATE_OBJECT_ASYNC, a, 11, NULL);
        }
        log_printf("features: object create %016llx -> %llx", (unsigned long long)os.model, (unsigned long long)r);
        os.stage = 2;
        os.deadline = GetTickCount64() + 5000;
        return;
    }
    nat_ref e = {0, 0};
    if (os.ped) {
        nat_ref list[64];
        int cnt = nearby(nat_player_ped(), 0, list, 64);
        float best = 25.0f;
        for (int i = 0; i < cnt; i++) {
            if (model_of(list[i]) != os.model) continue;
            int known = list[i].a == nat_player_ped().a && list[i].b == nat_player_ped().b;
            for (int k = 0; k < n_spawned; k++) known |= spawned[k].ent.a == list[i].a && spawned[k].ent.b == list[i].b;
            for (int k = 0; k < bg.n; k++) known |= bg.ped[k].a == list[i].a && bg.ped[k].b == list[i].b;
            vec3 p = coords_of(list[i]);
            float d = (p.x - os.at.x) * (p.x - os.at.x) + (p.y - os.at.y) * (p.y - os.at.y);
            if (!known && d < best) best = d, e = list[i];
        }
    } else {
        e = closest_object(os.at, 5.0f, os.model);
    }
    if (!e.a || (e.a == os.pre.a && e.b == os.pre.b)) return;
    for (int i = 0; i < n_spawned; i++)
        if (spawned[i].ent.a == e.a && spawned[i].ent.b == e.b) return; /* an older one: wait for the new */
    if (os.guard) {
        guard_setup(e);
        os.stage = 0;
        return;
    }
    spawned_add(e, os.model, os.name, os.ped ? 1 + os.rain : 0);
    if (os.rain) put_at(e, (vec3){os.at.x, os.at.y, os.at.z + 30.0f});
    refresh_entity_db();
    if (menu_get(PG_ENT_SET, r.es_freeze)) nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){e.a, e.b, 1}, 3, NULL);
    _snprintf_s(note_buf, sizeof note_buf, _TRUNCATE, "Spawned %s", os.name);
    menu_note(note_buf);
    log_printf("features: %s", note_buf);
    os.stage = 0;
}

/* 0x41 Favourite objects: the PS5's 49 props. */
static const char *fav_labels[FAV_OBJECT_COUNT];

static void ped_spawn(nat_ref ped, int idx, char *note, size_t n) {
    if (idx < 0 || idx >= MODEL_COUNT) return;
    object_spawn(ped, models[idx].hash, models[idx].name, note, n);
    if (os.stage) os.ped = 1, os.pre = (nat_ref){0, 0};
}

/* 0x4a Peds & animals: the Model Changer's 17 categories, each opening 0x4b
 * (as the PS5: 0x4b01, entries from the 0x18adb0 table) to spawn one. */
static const char *spawnped_labels[MODEL_COUNT];
static int fill_spawn_peds(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= MODEL_CATS) return 0;
    const model_cat *c = &model_cats[arg];
    for (int i = 0; i < c->count; i++) spawnped_labels[i] = models[c->first + i].name;
    *title = c->name;
    *labels = spawnped_labels;
    *base = c->first;
    return c->count;
}

static int spawned_alive(int i) { return i >= 0 && i < n_spawned && exists(spawned[i].ent); }

static void spawned_remove(int i) {
    if (i < 0 || i >= n_spawned) return;
    delete_ped(spawned[i].ent); /* SET_ENTITY_AS_MISSION_ENTITY + DELETE_ENTITY: any entity */
    memmove(&spawned[i], &spawned[i + 1], sizeof spawned[0] * (n_spawned - i - 1));
    n_spawned--;
}

/* Extras' animals: "Animal" picks one of the Model Changer's animal
 * categories (Dogs .. Farm, model_cats 2-7); "Spawn animal" spawns a random
 * valid model of it in front of you; "Raining animals" drops one from 30 m
 * above a spot within 15 m every 1.5 s, deleting the oldest past "Rain max
 * count". All go into the entity list (Delete spawned animals removes them). */
static int random_animal(int cat) {
    const model_cat *c = &model_cats[2 + (cat < 0 || cat > 5 ? 0 : cat)];
    for (int k = 0; k < 12; k++) {
        int i = c->first + (int)(GetTickCount64() * 2654435761u >> 7 ^ (unsigned)k * 40503u) % c->count;
        if (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){models[i].hash}, 1, NULL) & 1) return i;
    }
    return -1;
}

static ULONGLONG rain_next;
static void rain_tick(nat_ref ped) {
    if (!menu_get(PG_EXTRAS, r.ex_rain) || os.stage || GetTickCount64() < rain_next) return;
    rain_next = GetTickCount64() + 1500;
    int max = menu_get(PG_EXTRAS, r.ex_rain_max), have = 0, oldest = -1;
    if (max < 4) max = 4;
    for (int i = 0; i < n_spawned; i++)
        if (spawned[i].animal == 2) {
            if (oldest < 0) oldest = i;
            have++;
        }
    if (have >= max && oldest >= 0) spawned_remove(oldest);
    int idx = random_animal(menu_get(PG_EXTRAS, r.ex_animal));
    if (idx < 0) return;
    char note[64];
    ped_spawn(ped, idx, note, sizeof note);
    if (os.stage) {
        vec3 me = coords_of(ped);
        float ang = (float)(GetTickCount64() % 628) / 100.0f, d = 4.0f + (float)(GetTickCount64() % 11);
        os.at = (vec3){me.x + cosf(ang) * d, me.y + sinf(ang) * d, me.z}; /* lifted 30 m once found */
        os.rain = 1;
    }
}

/* Bodyguards: "Spawn bodyguard(s)" makes Count guards (the model picked
 * through "Pick model", else your own) one after another in front of you.
 * Each takes your relationship group, the Weapon row's weapon and
 * Invincible, and follows you (below) while Follow me is on. Attack my
 * target isn't mapped to VI's combat task arguments yet. */
static const uint32_t guard_weapons[] = {0, 0x362c337eu, 0x78f78badu, 0xf238661cu, 0x298d4e30u, 0x5dd5e66du, 0xd1882243u}; /* PS5 0x18b1b0 */

static nat_ref my_group(nat_ref ped) {
    uint64_t ret[4] = {0};
    nat_call(N_GET_PED_GROUP_INDEX, (uint64_t[2]){ped.a, ped.b}, 2, ret);
    return (nat_ref){ret[0], ret[1]};
}

/* Follow me: VI gives the player no ped group of their own, and a group
 * made with CREATE_GROUP doesn't take the player as leader
 * (IS_PED_GROUP_LEADER stays 0), so guards follow with
 * TASK_FOLLOW_TO_OFFSET_OF_ENTITY (handler 0x44c58a0: ped, entity, offset,
 * speed @0x30, timeout @0x38, stopping range @0x40, bools @0x58 / @0x68),
 * renewed every 4 s. Each guard's offset (player-relative: x right, y
 * forward) comes from the Formation row, spaced by Spacing (m). */
static vec3 guard_offset(int k, int n) {
    float sp = (float)menu_get(PG_BODYGUARD, r.bg_space);
    if (sp < 1.0f) sp = 2.0f;
    switch (menu_get(PG_BODYGUARD, r.bg_form)) {
    case 1: return (vec3){(k - (n - 1) * 0.5f) * sp, -sp, 0};             /* Line behind */
    case 2: return (vec3){0, -(k + 1) * sp, 0};                             /* Single file */
    case 3: return (vec3){(k % 2 ? 1 : -1) * (k / 2 + 1) * sp, -(k / 2 + 1) * sp, 0}; /* V / wedge */
    case 5: return (vec3){(k % 2 ? 1 : -1) * (k / 2 + 1) * sp, 0, 0};      /* Side by side */
    case 4: {                                                               /* Circle around me */
        float a = 6.2831853f * k / (n ? n : 1);
        return (vec3){sinf(a) * sp, cosf(a) * sp, 0};
    }
    default: return (vec3){(k % 2 ? 1 : -1) * sp * 0.8f, -(k / 2 + 1) * sp * 1.2f, 0}; /* Loose */
    }
}

/* Guard k's slot in the world: the player's position plus the Formation
 * offset turned by the player's heading (x right, y forward), as the PS5
 * works it out (menu_00100000.c ~5185, auVar63). */
static vec3 guard_slot(int k, int n, nat_ref me) {
    vec3 o = guard_offset(k, n), pm = coords_of(me);
    float h = entity_heading(me) * 0.0174533f, fx = -sinf(h), fy = cosf(h); /* forward; right is (fy, -fx) */
    return (vec3){pm.x + fy * o.x + fx * o.y, pm.y - fx * o.x + fy * o.y, pm.z};
}

/* As the PS5 (menu_00100000.c ~5475): a guard the follow task left standing
 * (moved under 0.5 m while over its slot distance + 3 m from the player
 * both when the task was given and now, judged at least 3 s after) is switched to
 * TASK_GO_TO_ENTITY for good. run5: both guards stood (0.7 / 0.0 m) for
 * 12 s while the player went 25 m. Kept by handle (bg.ped is compacted). */
static struct {
    nat_ref p;
    int go, issued;
    vec3 was;
    float dwas; /* its distance to the player then */
    ULONGLONG at;
} gfol[MAX_GUARDS];

static void guard_follow(nat_ref g, int k, int on) {
    nat_ref me = nat_player_ped();
    int s = -1;
    for (int i = 0; i < MAX_GUARDS && s < 0; i++)
        if (same(gfol[i].p, g)) s = i;
    for (int i = 0; i < MAX_GUARDS && s < 0; i++)
        if (!gfol[i].p.a || !exists(gfol[i].p)) s = i, gfol[i].p = g, gfol[i].go = gfol[i].issued = 0;
    if (!on) {
        ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, g);
        ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g, 0);
        if (s >= 0) gfol[s].issued = 0;
        return;
    }
    /* While following, the guard ignores non-temporary events (shocking
     * events, gunfire, peds falling from the sky): run6 had guard 0 stand
     * (0.2 m in 4 s, go-to-entity too) and guard 1 walk 24.7 m yet end
     * 17.3 m off, a cower and a flee, right after the extras test rained
     * animals. Combat still comes through TASK_COMBAT_PED (guard_targets). */
    ped_bool(N_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, g, 1);
    vec3 o = guard_offset(k, bg.n), q = coords_of(g), pm = coords_of(me);
    float d = sqrtf((q.x - pm.x) * (q.x - pm.x) + (q.y - pm.y) * (q.y - pm.y));
    if (s >= 0) {
        if (gfol[s].issued && !gfol[s].go && GetTickCount64() >= gfol[s].at + 3000) {
            float mv = sqrtf((q.x - gfol[s].was.x) * (q.x - gfol[s].was.x) + (q.y - gfol[s].was.y) * (q.y - gfol[s].was.y));
            float slot = sqrtf(o.x * o.x + o.y * o.y) + 3.0f;
            if (mv < 0.5f && d > slot && gfol[s].dwas > slot) {
                gfol[s].go = 1;
                log_printf("features: guard %d: follow task did not move it (%.1f m in %.1f s, %.1f m off, ragdoll %d), using go-to-entity", k,
                           mv, (double)(GetTickCount64() - gfol[s].at) / 1000.0, d,
                           (int)(nat_call(N_IS_PED_RAGDOLL, (uint64_t[2]){g.a, g.b}, 2, NULL) & 1));
                ped_only(N_CLEAR_PED_TASKS_IMMEDIATELY, g); /* out of whatever holds it (a cower) */
            }
        }
        gfol[s].issued = 1;
        gfol[s].was = q;
        gfol[s].dwas = d;
        gfol[s].at = GetTickCount64();
    }
    /* Speed and stopping range as the PS5 (menu_00100000.c ~5315): by the
     * guard's distance to its slot, walk (1.0) within 5 m, run (2.0) within
     * 20 m, sprint (3.0) past that; stop 0.4 m in a formation, 2.0 m Loose. */
    vec3 sl = guard_slot(k, bg.n, me);
    float ds2 = (q.x - sl.x) * (q.x - sl.x) + (q.y - sl.y) * (q.y - sl.y);
    float speed = ds2 > 400.0f ? 3.0f : ds2 > 25.0f ? 2.0f : 1.0f;
    if (s >= 0 && gfol[s].go) {
        /* 7 cells: ped, target, timeout -1 (all 8 bytes), distance 3.0, speed */
        float dist = 3.0f;
        uint64_t a[7] = {g.a, g.b, me.a, me.b, ~0ull, 0, 0};
        memcpy(&a[5], &dist, 4);
        memcpy(&a[6], &speed, 4);
        nat_call(N_TASK_GO_TO_ENTITY, a, 7, NULL);
        return;
    }
    float off[4] = {o.x, o.y, o.z, 0}, stop = menu_get(PG_BODYGUARD, r.bg_form) ? 0.4f : 2.0f;
    uint64_t a[14] = {g.a, g.b, me.a, me.b};
    memcpy(&a[4], off, 16);
    memcpy(&a[6], &speed, 4);
    a[7] = ~0ull; /* timeout -1, all 8 bytes as the PS5 */
    memcpy(&a[8], &stop, 4);
    a[9] = 1; /* the PS5 sets the byte at 0x48 */
    nat_call(N_TASK_FOLLOW_TO_OFFSET_OF_ENTITY, a, 14, NULL);
}

static void guard_weapon(nat_ref g) {
    if (bg.typed_weapon) {
        if (!has_weapon(g, bg.typed_weapon)) item_give(g, bg.typed_weapon, 1);
        return;
    }
    int w = menu_get(PG_BODYGUARD, r.bg_weap);
    if (w > 0 && w < (int)(sizeof guard_weapons / sizeof *guard_weapons) && !has_weapon(g, guard_weapons[w]))
        item_give(g, guard_weapons[w], 1);
}

static void guard_setup(nat_ref g) {
    nat_ref me = nat_player_ped();
    if (bg.n < MAX_GUARDS) bg.ped[bg.n++] = g;
    uint64_t rel = nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){me.a, me.b}, 2, NULL);
    nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){g.a, g.b, (uint32_t)rel}, 3, NULL);
    guard_follow(g, bg.n - 1, menu_get(PG_BODYGUARD, r.bg_follow));
    set_invincible(g, menu_get(PG_BODYGUARD, r.bg_inv));
    guard_weapon(g);
    _snprintf_s(note_buf, sizeof note_buf, _TRUNCATE, "Bodyguard %d ready", bg.n);
    menu_note(note_buf);
    log_printf("features: %s %llx:%llx", note_buf, (unsigned long long)g.a, (unsigned long long)g.b);
}

/* Guard targets (PS5 menu_00100000.c ~4270). Every 15 frames the guards
 * look for peds within 60 m that are in combat with the player; with Attack
 * my target on, also peds the player has damaged, and every 10 frames the
 * ped the player is free-aiming at. Peds in the player's or a friendly
 * relationship group (0xa448ef1c, 0x6f0783f5) and the guards themselves
 * are skipped. A new target gets TASK_COMBAT_PED from every guard. */
static nat_ref guard_target;
static int guard_attacks;

static int guard_is(nat_ref p) {
    for (int i = 0; i < bg.n; i++)
        if (same(bg.ped[i], p)) return 1;
    return 0;
}

static int guard_target_ok(nat_ref me, nat_ref t) {
    if (!t.a || same(t, me) || guard_is(t) || !exists(t) || health(t) <= 0) return 0;
    uint32_t g = (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){t.a, t.b}, 2, NULL);
    uint32_t mine = (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){me.a, me.b}, 2, NULL);
    return g != mine && g != 0xa448ef1cu && g != 0x6f0783f5u;
}

/* A target not found again by the scans for 450 frames expires (PS5
 * menu_00100000.c ~4253 "guards: target %x expired": DAT_001cb710 is set to
 * the frame whenever a scan finds a target). Without it a target from an
 * earlier fight (still alive, out of combat) kept Follow me from being
 * renewed and guard_catch_up off for good (run13 guards: followed 0). */
static unsigned guard_target_tick;
static void guard_targets(nat_ref me, unsigned tick_n) {
    if (guard_target.a && tick_n - guard_target_tick > 450) {
        log_printf("features: guards: target %llx expired", (unsigned long long)guard_target.a);
        guard_target.a = guard_target.b = 0;
    }
    if (!bg.n) return;
    int attack = menu_get(PG_BODYGUARD, r.bg_attack);
    nat_ref t = {0, 0};
    if (attack && tick_n % 10 == 3) {
        nat_ref a = {0, 0};
        uint64_t c[2] = {0, (uint64_t)(uintptr_t)&a};
        if ((nat_call(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, c, 2, NULL) & 1) && guard_target_ok(me, a)) t = a;
    }
    if (!t.a && tick_n % 15 == 8) {
        /* "Damaged by the player" sticks to a ped for good (an explosion of
         * the player's long ago counts too), so it only picks a ped whose
         * health dropped since the last scan: the peds' health is kept. */
        static struct { nat_ref p; int hp; } seen[64];
        static int nseen;
        nat_ref list[64];
        int hp[64];
        int n = nearby(me, 0, list, 64);
        vec3 mp = coords_of(me);
        float best = 3600.0f;
        for (int i = 0; i < n; i++) {
            hp[i] = health(list[i]);
            int prev = -1;
            for (int j = 0; j < nseen && prev < 0; j++)
                if (same(seen[j].p, list[i])) prev = seen[j].hp;
            vec3 q = coords_of(list[i]);
            float d = (q.x - mp.x) * (q.x - mp.x) + (q.y - mp.y) * (q.y - mp.y);
            if (d >= best || !guard_target_ok(me, list[i])) continue;
            int hit = (int)(nat_call(N_IS_PED_IN_COMBAT, (uint64_t[4]){list[i].a, list[i].b, me.a, me.b}, 4, NULL) & 1);
            if (!hit && attack && prev > hp[i])
                hit = (int)(nat_call(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY,
                                     (uint64_t[6]){list[i].a, list[i].b, me.a, me.b, 0, 0}, 6, NULL) & 1);
            if (hit) best = d, t = list[i];
        }
        for (nseen = 0; nseen < n; nseen++) seen[nseen].p = list[nseen], seen[nseen].hp = hp[nseen];
    }
    if (t.a) guard_target_tick = tick_n;
    if (!t.a || same(t, guard_target)) return;
    guard_target = t;
    guard_attacks++;
    log_printf("features: guards attack %llx:%llx", (unsigned long long)t.a, (unsigned long long)t.b);
    for (int i = 0; i < bg.n; i++)
        nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){bg.ped[i].a, bg.ped[i].b, t.a, t.b, 0, 16, 0, 0}, 8, NULL);
}

/* Show spawned on map (PS5 menu_main.c ~2860): every spawned entity and
 * bodyguard gets a blip of type 0x9a7fb0bf, from BLIP_ADD_FOR_ENTITY with
 * the first style key the game accepts (0x815a8e18, 0x04d1b9a7, 0x7608a33b,
 * 0x4ba17616); when none does, a coordinate blip that is moved along with
 * the entity. Off, or the entity gone: the blip is removed. */
#define MAX_MAP_BLIPS (MAX_SPAWNED + MAX_GUARDS)
static struct {
    nat_ref ent;
    int32_t blip;
    int coords; /* a coordinate blip, moved by hand */
    uintptr_t owner; /* the script handler that was current when it was made (blip_owner_now) */
} map_blips[MAX_MAP_BLIPS];
static int map_blip_key[2], map_blips_made;

static int blip_release(uint32_t h);

/* The script handler of the script running now: what BLIP_ADD_* registers
 * the blip with (0x44f8de0 -> 0xd3b910 on image+0xa54d90(), which is
 * [thread+0x378] of the current script thread). 0 if none / unexpected code. */
#define SCRIPT_HANDLER_NOW_RVA 0xa54d90u
static uintptr_t blip_owner_now(void) {
    static int ok = -1;
    if (ok < 0) {
        static const uint8_t b[] = {0x56, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8d, 0x74, 0x24, 0x2c, 0x48, 0x89, 0xf1, 0xe8};
        ok = g_image_base && ptr_ok((void *)(g_image_base + SCRIPT_HANDLER_NOW_RVA)) &&
             !memcmp((void *)(g_image_base + SCRIPT_HANDLER_NOW_RVA), b, sizeof b);
    }
    return ok ? (uintptr_t)((void *(*)(void))(g_image_base + SCRIPT_HANDLER_NOW_RVA))() : 0;
}
static void map_blip_drop(int i) {
    if (map_blips[i].blip) blip_release((uint32_t)map_blips[i].blip);
    map_blips[i].blip = 0;
    map_blips[i].ent.a = map_blips[i].ent.b = 0;
}

static void map_blips_tick(unsigned tick_n) {
    static const uint32_t keys[4] = {0x815a8e18u, 0x04d1b9a7u, 0x7608a33bu, 0x4ba17616u};
    int on = menu_get(PG_ENT_SET, r.es_map);
    nat_ref want[MAX_MAP_BLIPS];
    int grp[MAX_MAP_BLIPS], n = 0;
    if (on) {
        for (int i = 0; i < n_spawned && n < MAX_MAP_BLIPS; i++) grp[n] = 0, want[n++] = spawned[i].ent;
        for (int i = 0; i < bg.n && n < MAX_MAP_BLIPS; i++) grp[n] = 1, want[n++] = bg.ped[i];
    }
    for (int i = 0; i < MAX_MAP_BLIPS; i++) {
        if (!map_blips[i].blip) continue;
        int keep = 0;
        for (int j = 0; j < n && !keep; j++) keep = same(want[j], map_blips[i].ent);
        if (!keep || !exists(map_blips[i].ent)) map_blip_drop(i);
    }
    for (int j = 0; j < n; j++) {
        if (!exists(want[j])) continue;
        int have = -1, free_ = -1;
        for (int i = 0; i < MAX_MAP_BLIPS; i++) {
            if (map_blips[i].blip && same(map_blips[i].ent, want[j])) have = i;
            if (!map_blips[i].blip && free_ < 0) free_ = i;
        }
        if (have >= 0) {
            if (map_blips[have].coords && tick_n % 15 == 0) {
                vec3 p = coords_of(want[j]);
                float c[4] = {p.x, p.y, p.z, 0};
                uint64_t a[3] = {(uint64_t)(uint32_t)map_blips[have].blip};
                memcpy(&a[1], c, 16);
                nat_call(N_SET_BLIP_COORDS, a, 3, NULL);
            }
            continue;
        }
        if (free_ < 0) break;
        int32_t id = 0;
        while (!id && map_blip_key[grp[j]] < 4) {
            id = (int32_t)nat_call(N_BLIP_ADD_FOR_ENTITY,
                                   (uint64_t[8]){0x9a7fb0bfu, want[j].a, want[j].b, keys[map_blip_key[grp[j]]], 0, 0, 0, 0}, 8, NULL);
            if (!id) map_blip_key[grp[j]]++;
        }
        int coords = 0;
        if (!id) {
            vec3 p = coords_of(want[j]);
            float c[4] = {p.x, p.y, p.z, 0};
            uint64_t a[3] = {0x9a7fb0bfu};
            memcpy(&a[1], c, 16);
            id = (int32_t)nat_call(N_BLIP_ADD_FOR_COORDS, a, 3, NULL);
            coords = 1;
        }
        if (!id) continue;
        map_blips[free_].ent = want[j];
        map_blips[free_].blip = id;
        map_blips[free_].coords = coords;
        map_blips[free_].owner = blip_owner_now();
        map_blips_made++;
        if (map_blips_made <= 4)
            log_printf("features: map blip %x for %llx (%s)", id, (unsigned long long)want[j].a, coords ? "coords" : "entity");
    }
}

/* DOES_BLIP_EXIST (handler 0x44bdb20 -> 0x20f47a0) first asks whether the
 * script running the native owns the blip (0x548f2d0, resource type 0x10).
 * Our tick runs inside whichever script called the hooked native, so a blip
 * made in one tick reads as missing from another. Live blips are counted
 * in the game's blip pool instead (blip_in_pool: the slot the handle names
 * is in use and holds that handle); DOES_BLIP_EXIST is logged beside. */
static int blip_in_pool(uint32_t h);
static int map_blips_live(void) {
    int k = 0, dbe = 0;
    for (int i = 0; i < MAX_MAP_BLIPS; i++) {
        if (!map_blips[i].blip) continue;
        k += blip_in_pool((uint32_t)map_blips[i].blip);
        dbe += (int)(nat_call(N_DOES_BLIP_EXIST, (uint64_t[1]){(uint32_t)map_blips[i].blip}, 1, NULL) & 1);
    }
    log_printf("features: map blips: %d in the blip pool, DOES_BLIP_EXIST says %d", k, dbe);
    return k;
}

/* Stuck guards are placed on their slot, as the PS5 (menu_00100000.c ~5205,
 * "guard %d stuck %d m off its slot: placed"): with Follow me on, a
 * formation picked (not Loose), no combat target and the player on foot,
 * a guard over 10 m off its slot once the player has stood (moved under
 * 0.3 m) for 150 frames (2.5 s) is set onto the slot and given the follow
 * task again; the next placement waits another 2.5 s. run8: both guards
 * walked 22-25 m yet stood 17-18 m off 8 s after the player stopped. */
static vec3 guard_still_at;
static ULONGLONG guard_still_since;
static void guard_follow(nat_ref g, int k, int on);
static void guard_catch_up(nat_ref me) {
    vec3 pm = coords_of(me);
    ULONGLONG now = GetTickCount64();
    float mx = pm.x - guard_still_at.x, my = pm.y - guard_still_at.y;
    if (mx * mx + my * my > 0.09f) {
        guard_still_at = pm;
        guard_still_since = now;
        return;
    }
    if (now - guard_still_since <= 2500 || !menu_get(PG_BODYGUARD, r.bg_form) || guard_target.a ||
        (nat_call(N_IS_PED_IN_ANY_VEHICLE, (uint64_t[3]){me.a, me.b, 0}, 3, NULL) & 1))
        return;
    for (int i = 0; i < bg.n; i++) {
        nat_ref g = bg.ped[i];
        if (health(g) <= 0) continue;
        vec3 q = coords_of(g), sl = guard_slot(i, bg.n, me);
        float d2 = (q.x - sl.x) * (q.x - sl.x) + (q.y - sl.y) * (q.y - sl.y);
        if (d2 <= 100.0f) continue;
        put_at(g, sl);
        guard_follow(g, i, 1);
        guard_still_since = now;
        log_printf("features: guard %d stuck %.0f m off its slot: placed", i, sqrtf(d2));
    }
}

static ULONGLONG guard_renew;
static void guard_tick(nat_ref ped) {
    for (int i = bg.n - 1; i >= 0; i--)
        if (!exists(bg.ped[i])) bg.ped[i] = bg.ped[--bg.n];
    if (guard_target.a && (!exists(guard_target) || health(guard_target) <= 0)) guard_target.a = guard_target.b = 0;
    if (bg.n && menu_get(PG_BODYGUARD, r.bg_follow)) guard_catch_up(ped);
    if (bg.n && !guard_target.a && menu_get(PG_BODYGUARD, r.bg_follow) && GetTickCount64() >= guard_renew) {
        guard_renew = GetTickCount64() + 4000;
        for (int i = 0; i < bg.n; i++) guard_follow(bg.ped[i], i, 1);
    }
    if (!bg.pending || os.stage) return;
    bg.pending--;
    uint64_t m = bg.typed_model ? bg.typed_model : bg.model >= 0 ? models[bg.model].hash : model_of(ped);
    char note[64];
    object_spawn(ped, m, !bg.typed_model && bg.model >= 0 ? models[bg.model].name : "Bodyguard", note, sizeof note);
    if (os.stage) {
        os.ped = os.guard = 1;
        os.pre = (nat_ref){0, 0};
        os.at = in_front(ped, 2.0f + (float)(bg.n % 3));
    }
}

static void guard_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->row == r.bg_spawn) {
        int want = menu_get(PG_BODYGUARD, r.bg_count);
        if (want < 1) want = 1;
        if (want > MAX_GUARDS - bg.n) want = MAX_GUARDS - bg.n;
        bg.pending = want;
        _snprintf_s(note, n, _TRUNCATE, want ? "Spawning %d bodyguard(s)..." : "Already %d bodyguards", want ? want : bg.n);
    } else if (e->row == r.bg_del || e->row == r.bg_kill) {
        int k = bg.n;
        for (int i = 0; i < bg.n; i++) {
            if (e->row == r.bg_del) delete_ped(bg.ped[i]);
            else {
                set_invincible(bg.ped[i], 0);
                nat_call(N_SET_ENTITY_HEALTH, (uint64_t[7]){bg.ped[i].a, bg.ped[i].b, 0, 0, 0, 0, 0}, 7, NULL);
            }
        }
        if (e->row == r.bg_del) bg.n = 0;
        bg.pending = 0;
        _snprintf_s(note, n, _TRUNCATE, e->row == r.bg_del ? "Deleted %d bodyguards" : "Killed %d bodyguards", k);
    } else if (e->row == r.bg_give_w) {
        for (int i = 0; i < bg.n; i++) guard_weapon(bg.ped[i]);
    } else if (e->row == r.bg_inv) {
        for (int i = 0; i < bg.n; i++) set_invincible(bg.ped[i], e->value);
    } else if (e->row == r.bg_follow || e->row == r.bg_form || e->row == r.bg_space) {
        int on = menu_get(PG_BODYGUARD, r.bg_follow);
        for (int i = 0; i < bg.n; i++) guard_follow(bg.ped[i], i, on);
        guard_renew = GetTickCount64() + 4000;
    }
    (void)ped;
}

/* 0x4c Manage Entity Database: what the menu spawned, each opening 0x4d. */
#define PG_ENT_DB 0x4c
#define PG_ENT_ONE 0x4d
static menu_rowdef entdb_rows[MAX_SPAWNED];
static void refresh_entity_db(void) {
    for (int i = n_spawned - 1; i >= 0; i--)
        if (!exists(spawned[i].ent)) {
            memmove(&spawned[i], &spawned[i + 1], sizeof spawned[0] * (n_spawned - i - 1));
            n_spawned--;
        }
    if (!n_spawned) {
        static const menu_rowdef none[] = {{"Nothing spawned yet", ROW_ACTION, 0}};
        menu_set_page_rows(PG_ENT_DB, NULL, none, 1);
        return;
    }
    for (int i = 0; i < n_spawned; i++)
        entdb_rows[i] = (menu_rowdef){spawned[i].name, ROW_SUB, 1, PG_ENT_ONE, NULL, 0, 0, 0, 0, i};
    menu_set_page_rows(PG_ENT_DB, NULL, entdb_rows, n_spawned);
}

/* 0x4d, the PS5's per-entity page: Actions, Properties, then rows not ported. */
enum { EO_DUP = 1, EO_DEL, EO_TP, EO_TO_ME, EO_FRONT, EO_GROUND, EO_FREEZE = 8, EO_COLL, EO_VIS, EO_INV };
static const menu_rowdef entone_rows[] = {
    {"Actions", ROW_SECTION, 0},
    {"Duplicate", ROW_ACTION, 1},
    {"Delete", ROW_ACTION, 1},
    {"Teleport to it", ROW_ACTION, 1},
    {"Move to me", ROW_ACTION, 1},
    {"Place in front of me", ROW_ACTION, 1},
    {"Snap to ground (props)", ROW_ACTION, 1},
    {"Properties", ROW_SECTION, 0},
    {"Freeze", ROW_TOGGLE, 1},
    {"Collision", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1},
    {"Visible", ROW_TOGGLE, 1, 0, NULL, 0, 0, 0, 1},
    {"Invincible", ROW_TOGGLE, 1},
    {"Scale % (props, test)", ROW_SLIDER, 0, 0, NULL, 10, 1000, 10, 100},
    /* PS5 rows 0xe-0x11: pages 0x5f, 0x62, 0x3f (arg 5), 0x16 (arg 1);
     * see "Edit entity extras" before TODO_ROW */
    {"Manual Placement", ROW_SUB, 1, 0x5f},
    {"Attachment", ROW_SUB, 1, 0x62},
    {"Animations (play on it)", ROW_SUB, 1, 0x3f, NULL, 0, 0, 0, 0, 5},
    {"Outfit Changer (dress it)", ROW_SUB, 1, 0x16, NULL, 0, 0, 0, 0, 1},
};

static void entity_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    int i = menu_page_arg(PG_ENT_ONE);
    if (!spawned_alive(i)) {
        _snprintf_s(note, n, _TRUNCATE, "That entity is gone");
        refresh_entity_db();
        return;
    }
    nat_ref t = spawned[i].ent;
    switch (e->row) {
    case EO_DUP:
        object_spawn(ped, spawned[i].model, spawned[i].name, note, n);
        if (os.stage && spawned[i].animal) os.ped = 1, os.pre = (nat_ref){0, 0};
        break;
    case EO_DEL:
        _snprintf_s(note, n, _TRUNCATE, "Deleted %s", spawned[i].name);
        spawned_remove(i);
        refresh_entity_db();
        break;
    case EO_TP: put_at(ped, coords_of(t)); break;
    case EO_TO_ME: put_at(t, coords_of(ped)); break;
    case EO_FRONT: put_at(t, in_front(ped, 3.0f)); break;
    case EO_GROUND: {
        vec3 p = coords_of(t);
        float wh[4] = {0}, nrm[4] = {0};
        float pv[4] = {p.x, p.y, p.z + 2.0f, 0};
        uint64_t a[4] = {0, 0, (uint64_t)(uintptr_t)wh, (uint64_t)(uintptr_t)nrm};
        memcpy(&a[0], pv, 16);
        if (nat_call(N_GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, a, 4, NULL) & 1) {
            p.z = wh[0];
            put_at(t, p);
            strcpy(note, "Snapped to ground");
        } else {
            strcpy(note, "No ground found");
        }
        break;
    }
    case EO_FREEZE: nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){t.a, t.b, (uint64_t)!!e->value}, 3, NULL); break;
    case EO_COLL: collision(t, e->value); break;
    case EO_VIS: ped_bool(N_SET_ENTITY_VISIBLE, t, e->value); break;
    case EO_INV: set_invincible(t, e->value); break;
    }
}


/* ---- All objects (PS5 pages 0x48 / 0x49) and Alien's cattle ----
 * The PS5 reads its prop list from a file the loader ships ("LSP1", 103
 * categories, 13412 props): 0x48 lists the
 * categories, 0x49 a category's props by name; picking one spawns it in
 * front of the player like Favourite objects. */
#include "data/object_data.h"
#define PG_ALL_OBJ 0x48
#define PG_ALL_OBJ_LIST 0x49
#define UFO_CATTLE 0x26a /* models[] index the PS5's "Ufo Abduction Cattle" row changes into */
static const char *obj_cat_labels[OBJ_CATS], *obj_labels[OBJ_CAT_MAX];

static int fill_all_objects(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= OBJ_CATS) return 0;
    const list_cat *c = &obj_cats[arg];
    for (int i = 0; i < c->count && i < OBJ_CAT_MAX; i++) obj_labels[i] = obj_props[c->first + i].name;
    *title = c->name;
    *labels = obj_labels;
    *base = c->first;
    return c->count;
}

/* ==== Edit entity extras (PS5 0x4d rows 0xe-0x11: Manual Placement 0x5f,
 * Attachment 0x62, Animations (play on it) 0x3f arg 5, Outfit Changer 0x16
 * arg 1), Sync with partner (0x3f), Settings (0x34), Title font (0x02),
 * Layout > Animations ====
 *
 * Manual Placement (PS5 menu_0014f476.c case 0x5f, menu_main.c ~3405-3900):
 * "Step" picks 1/5/10/50/100 cm and 1/5/15/45/90 degrees (0x19c0b0 /
 * 0x19c0d0); X / Y / Z are cm from where the entity was when the page
 * opened (or from the attach point while attached), Pitch / Roll / Yaw its
 * rotation in degrees. Applied with SET_ENTITY_COORDS_NO_OFFSET and
 * SET_ENTITY_ROTATION (order 2) as the PS5 does, or by attaching again.
 * L1 / R1 don't step it here (the list row does).
 *
 * Attachment (PS5 case 0x62, menu_main.c ~3645-3830): Attach to Off / Me /
 * My vehicle, Bone (me) Root .. Pelvis (tags 0x18ad70 through native
 * 0x3893EDB145357016, Root -1), Collision while attached, Detach, Remove
 * spooner props stuck on me. Attaching first detaches (0x4071352C9B321629
 * with 1, 1), puts the offset at the bone's default (0x18ad40 cm; a vehicle
 * 1.5 m up) and calls ATTACH_ENTITY_TO_ENTITY with the PS5's 14 cells
 * (rotation in radians, cell 9 and "is ped" set when on me, the collision
 * cell from the toggle, rotation order 2); detaching also turns collision back on
 * and unfreezes it. The PS5 attaches physically to a vehicle when
 * collision is on (ATTACH_ENTITY_TO_ENTITY_PHYSICALLY with its own record);
 * here it's always the plain attach. "Remove spooner props stuck on me"
 * deletes the menu's spawned entities attached to the player (the PS5 walks
 * the object pool for its favourite-object models).
 *
 * Sync with partner (PS5 sync_00148d00, menu_main.c ~12865, table 0x18c760
 * = {0, 0, 1, 3, 5}): with it on, the first animation picked is yours
 * ("Sync: now pick the partner's animation"), the second the partner's; yours
 * plays on "Play on", the partner's on Me / Nearest ped / the bodyguards /
 * the selected Spooner ped, minus your own targets. The PS5's lining up of
 * the partner in front of you isn't done.
 *
 * Settings 0x34 (PS5 open_menu_00153303, row order 0x19c180): Disable all
 * mods (every live toggle off and "Off"/"Game" lists back, but not on the
 * Settings pages or the entity editor, menu_main.c ~14350), the Settings
 * sub-pages, Save & load (PS5 page 0xe0, inline here: the Xbox menu has no
 * page 0xe0), Open menu: left / right button (input.c), Language. */
#define PG_SETTINGS_MENU 0x34
#define PG_TITLE_FONT 0x02
#define PG_PLACE_ENT 0x5f
#define PG_ATTACH_ENT 0x62

static void on_event(nat_ref ped, const menu_event *e);
static int ent_sel_force = -1; /* self-test: the entity to edit without opening its page */
static int ent_sel_index(void) {
    int i = ent_sel_force >= 0 ? ent_sel_force : menu_page_arg(PG_ENT_ONE);
    return spawned_alive(i) ? i : -1;
}

/* "Play on" 5 Spooner ped (selected): the entity being edited; 6 All
 * Spooner peds: the peds the menu spawned. */
static int ent_anim_targets(nat_ref *out, int max, int who) {
    int n = 0;
    if (who == 5) {
        int i = ent_sel_index();
        if (i >= 0 && max > 0) out[n++] = spawned[i].ent;
        return n;
    }
    for (int i = 0; i < n_spawned && n < max; i++)
        if (spawned[i].animal && exists(spawned[i].ent)) out[n++] = spawned[i].ent;
    return n;
}

/* ---- Manual Placement 0x5f, Attachment 0x62 ---- */
static const char *const mp_steps[] = {"0.01 m | 1 deg", "0.05 m | 5 deg", "0.1 m | 15 deg", "0.5 m | 45 deg",
                                       "1 m | 90 deg", NULL};
static const int mp_cm[5] = {1, 5, 10, 50, 100}, mp_deg[5] = {1, 5, 15, 45, 90};
enum { MP_STEP, MP_X, MP_Y, MP_Z, MP_PITCH, MP_ROLL, MP_YAW, MP_N };
enum { AT_TO, AT_BONE, AT_COLL, AT_DETACH, AT_CLEAN, AT_N };
static const char *const at_to_opts[] = {"Off", "Me", "My vehicle", NULL};
static const char *const at_bone_opts[] = {"Root", "Head", "Spine", "Left hand", "Right hand", "Pelvis", NULL};
static const int16_t at_bone_off[6][3] = {{0, 0, 0}, {5, -10, -30}, {0, 0, 0}, {8, 0, 0}, {8, 0, 0}, {0, 0, 0}};
static const uint32_t at_bone_tag[6] = {0, 0x34c53e77u, 0x2b3fa955u, 0xa49bbd43u, 0xb35aba83u, 0x8133de19u}; /* 0x18ad70 */
static struct {
    int v[MP_N];
    nat_ref ent;            /* the entity the rows are about */
    vec3 base;              /* where it was when the page opened (not attached) */
    int to, bone, coll, on; /* attachment: the rows, and whether it's attached now */
    int last_page;
} mp = {{2}, {0, 0}, {0, 0, 0}, 0, 0, 0, 0, -1};

static void mp_rows(void) {
    int s = mp.v[MP_STEP] >= 0 && mp.v[MP_STEP] < 5 ? mp.v[MP_STEP] : 2;
    const menu_rowdef d[MP_N] = {
        {"Step (L1 / R1)", ROW_LIST, 1, 0, mp_steps, 0, 0, 0, s},
        {"X offset (cm)", ROW_SLIDER, 1, 0, NULL, -100000, 100000, mp_cm[s], mp.v[MP_X]},
        {"Y offset (cm)", ROW_SLIDER, 1, 0, NULL, -100000, 100000, mp_cm[s], mp.v[MP_Y]},
        {"Z offset (cm)", ROW_SLIDER, 1, 0, NULL, -100000, 100000, mp_cm[s], mp.v[MP_Z]},
        {"Pitch", ROW_SLIDER, 1, 0, NULL, -180, 180, mp_deg[s], mp.v[MP_PITCH]},
        {"Roll", ROW_SLIDER, 1, 0, NULL, -180, 180, mp_deg[s], mp.v[MP_ROLL]},
        {"Yaw", ROW_SLIDER, 1, 0, NULL, -180, 180, mp_deg[s], mp.v[MP_YAW]},
    };
    menu_set_page_rows(PG_PLACE_ENT, "Manual Placement", d, MP_N);
}

static int deg_round(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return (int)(a < 0 ? a - 0.5f : a + 0.5f);
}

/* Not attached: offsets from where it is now, its rotation as it is. */
static void mp_read(nat_ref e) {
    float rot[3];
    mp.base = coords_of(e);
    get_rotation(e, rot);
    mp.v[MP_X] = mp.v[MP_Y] = mp.v[MP_Z] = 0;
    /* GET/SET_ENTITY_ROTATION are in radians in this build (Yaw 90 passed
     * as degrees read back 2.04 = 90 rad mod 2 pi); the rows are degrees. */
    const float d = 57.2957795f;
    mp.v[MP_PITCH] = deg_round(rot[0] * d), mp.v[MP_ROLL] = deg_round(rot[1] * d), mp.v[MP_YAW] = deg_round(rot[2] * d);
    mp_rows();
}

/* SET_ENTITY_COLLISION with the PS5's cells for the attachment (menu_main.c
 * ~3844 and FUN_00141146: FUN_0013f59e(0x6b62a10, e, 5, coll, 1), cell 4
 * left 0). The shared collision() passes (on, on, 1): with the Collision row
 * off that is keep-physics 0, and the Xbox handler 0x3c134d0 -> 0x20833e0
 * then calls the object's vtable +0x2a8 (its physics taken out), which
 * dropped the attachment: run8 "attach took" yet IS_ENTITY_ATTACHED_TO_ENTITY
 * 0 600 ms later, and Remove spooner props found none on the player. */
static void ent_collision(nat_ref e, int on) {
    nat_call(N_SET_ENTITY_COLLISION, (uint64_t[5]){e.a, e.b, (uint64_t)!!on, 1, 0}, 5, NULL);
}

static void ent_detach(nat_ref e) {
    nat_call(N_DETACH_ENTITY, (uint64_t[4]){e.a, e.b, 1, 1}, 4, NULL);
    ent_collision(e, 1);
    nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){e.a, e.b, 0}, 3, NULL);
    mp.on = 0;
}

/* Attaches mp.ent as the rows say (offset / rotation from Manual Placement). */
static int ent_attach(nat_ref ped, char *note, size_t n) {
    nat_ref e = mp.ent;
    if (!exists(e)) return 0;
    if (!mp.to) {
        if (mp.on) ent_detach(e);
        return 1;
    }
    nat_ref tgt = mp.to == 1 ? ped : my_vehicle(ped);
    if (!tgt.a || same(tgt, e)) {
        _snprintf_s(note, n, _TRUNCATE, mp.to == 2 ? "Not in a vehicle" : "Can't attach it to itself");
        mp.to = 0;
        menu_set(PG_ATTACH_ENT, AT_TO, 0);
        return 0;
    }
    int64_t bone = -1;
    if (mp.to == 1 && mp.bone > 0 && mp.bone < 6)
        bone = (int32_t)nat_call(N_ATTACH_BONE_INDEX, (uint64_t[3]){ped.a, ped.b, at_bone_tag[mp.bone]}, 3, NULL);
    if (!mp.on) nat_call(N_DETACH_ENTITY, (uint64_t[4]){e.a, e.b, 1, 1}, 4, NULL);
    const float k = 0.0174532924f;
    float off[4] = {mp.v[MP_X] / 100.0f, mp.v[MP_Y] / 100.0f, mp.v[MP_Z] / 100.0f, 0};
    float rot[4] = {mp.v[MP_PITCH] * k, mp.v[MP_ROLL] * k, mp.v[MP_YAW] * k, 0};
    /* cells 9..13 as the PS5 fills them (menu_main.c ~3784-3803, its flag
     * word DAT_001c6210 never set, so 0): 9 = 1 on me, 10 soft pinning 0,
     * 11 collision = the Collision row (1 when on: the PS5 also gives the
     * same value to SET_ENTITY_COLLISION; it was inverted here), 12 = 1 on
     * me (local_1000 = 1: "is ped"; it was 0 here, and the self-test's prop
     * never read back attached to the player), 13 rotation order 2. */
    uint64_t a[14] = {e.a, e.b, tgt.a, tgt.b, (uint64_t)bone, 0, 0, 0, 0,
                      (uint64_t)(mp.to == 1), 0, (uint64_t)(mp.coll != 0), (uint64_t)(mp.to == 1), 2};
    memcpy(&a[5], off, 16);
    memcpy(&a[7], rot, 16);
    nat_call(N_ATTACH_ENTITY_TO_ENTITY, a, 14, NULL);
    /* The self-test never read the prop back as attached to the player (runs
     * 5 and 6) with these cells, which match the PS5's and the Xbox handler
     * 0x3c05b90 (cells 0-1 / 2-3 entities, 4 bone, 5-6 / 7-8 offset /
     * rotation, 9..12 bools, 13 rotation order: a 32-byte table index in
     * 0x3c36900). Checked at once (the attach 0xadf190 is synchronous); if it
     * didn't take, tried again without "is ped" (cell 12, flag 0x400: in GTA V
     * it's for attaching a ped, ours is a prop), then with bone 0 for Root. */
    int took = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, tgt.a, tgt.b}, 4, NULL) & 1), how = 0;
    if (!took && a[12]) {
        a[12] = 0;
        nat_call(N_ATTACH_ENTITY_TO_ENTITY, a, 14, NULL);
        took = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, tgt.a, tgt.b}, 4, NULL) & 1), how = 1;
    }
    if (!took && bone == -1) {
        a[4] = 0;
        nat_call(N_ATTACH_ENTITY_TO_ENTITY, a, 14, NULL);
        took = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, tgt.a, tgt.b}, 4, NULL) & 1), how = 2;
    }
    log_printf("features: entity: attach %s (%s)", took ? "took" : "didn't take",
               how == 0 ? "PS5 cells" : how == 1 ? "without is-ped" : "without is-ped, bone 0");
    ent_collision(e, mp.coll);
    took = (int)(nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){e.a, e.b, tgt.a, tgt.b}, 4, NULL) & 1);
    if (!took) log_printf("features: entity: no longer attached after its collision was set");
    mp.on = 1;
    log_printf("features: entity: attach to %d bone %d (%lld) col %d off %d %d %d", mp.to, mp.bone, (long long)bone,
               mp.coll, mp.v[MP_X], mp.v[MP_Y], mp.v[MP_Z]);
    return 1;
}

/* Attach to / Bone picked: the offset back to the bone's default. */
static void mp_attach_defaults(void) {
    int b = mp.to == 1 && mp.bone >= 0 && mp.bone < 6 ? mp.bone : 0;
    mp.v[MP_X] = at_bone_off[b][0], mp.v[MP_Y] = at_bone_off[b][1];
    mp.v[MP_Z] = mp.to == 2 ? 150 : at_bone_off[b][2];
    mp.v[MP_PITCH] = mp.v[MP_ROLL] = mp.v[MP_YAW] = 0;
    mp_rows();
}

/* Another entity picked: its own placement, nothing attached. */
static void mp_select(int i) {
    if (i < 0 || same(spawned[i].ent, mp.ent)) return;
    mp.ent = spawned[i].ent;
    mp.to = mp.bone = mp.coll = mp.on = 0;
    menu_set(PG_ATTACH_ENT, AT_TO, 0);
    menu_set(PG_ATTACH_ENT, AT_BONE, 0);
    menu_set(PG_ATTACH_ENT, AT_COLL, 0);
    mp_read(mp.ent);
}

static void mp_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    int i = ent_sel_index();
    if (i < 0) {
        _snprintf_s(note, n, _TRUNCATE, "That entity is gone");
        return;
    }
    mp_select(i);
    if (e->row < 0 || e->row >= MP_N) return;
    mp.v[e->row] = e->value;
    if (e->row == MP_STEP) {
        mp_rows();
        return;
    }
    if (mp.on) {
        ent_attach(ped, note, n);
        return;
    }
    vec3 p = {mp.base.x + mp.v[MP_X] / 100.0f, mp.base.y + mp.v[MP_Y] / 100.0f, mp.base.z + mp.v[MP_Z] / 100.0f};
    if (e->row <= MP_Z) put_at(mp.ent, p);
    else {
        const float k = 0.0174532924f; /* the rows are degrees, the native radians (see mp_read) */
        set_rotation(mp.ent, mp.v[MP_PITCH] * k, mp.v[MP_ROLL] * k, mp.v[MP_YAW] * k);
    }
}

static void attach_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->row == AT_CLEAN) {
        int k = 0;
        for (int j = n_spawned - 1; j >= 0; j--) {
            nat_ref s = spawned[j].ent;
            if (exists(s) && (nat_call(N_IS_ENTITY_ATTACHED_TO_ENTITY, (uint64_t[4]){s.a, s.b, ped.a, ped.b}, 4, NULL) & 1)) {
                if (same(s, mp.ent)) mp.on = 0, mp.to = 0, menu_set(PG_ATTACH_ENT, AT_TO, 0);
                spawned_remove(j), k++;
            }
        }
        refresh_entity_db();
        _snprintf_s(note, n, _TRUNCATE, "%d spooner props on the player deleted", k);
        log_printf("features: entity: %d spooner props on the player deleted", k);
        return;
    }
    int i = ent_sel_index();
    if (i < 0) {
        _snprintf_s(note, n, _TRUNCATE, "That entity is gone");
        return;
    }
    mp_select(i);
    switch (e->row) {
    case AT_TO:
        mp.to = e->value;
        if (!mp.to) {
            if (mp.on) ent_detach(mp.ent), mp_read(mp.ent);
            break;
        }
        mp_attach_defaults();
        ent_attach(ped, note, n);
        break;
    case AT_BONE:
        mp.bone = e->value;
        if (mp.to == 1) mp_attach_defaults(), ent_attach(ped, note, n);
        break;
    case AT_COLL:
        mp.coll = e->value;
        if (mp.on) ent_attach(ped, note, n);
        break;
    case AT_DETACH:
        ent_detach(mp.ent);
        mp.to = 0;
        menu_set(PG_ATTACH_ENT, AT_TO, 0);
        mp_read(mp.ent);
        strcpy_s(note, n, "Detached");
        break;
    }
}
