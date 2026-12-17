/* Features ported from chiev-vi (Lechefdev/chiev-vi, GPL-3.0, samples/trainer/trainer.hpp).
 * Pages 0xe9..0xf6 are built here and linked from the main menus. Rows whose natives
 * didn't check out at start-up stay off. Nothing here is tested in game yet. */

#include "data/chiev_data.h"

enum {
    PG_CV_PLAYER = 0xe9,
    PG_CV_CROWD = 0xea,
    PG_CV_WEAPON = 0xeb,
    PG_CV_VEHICLE = 0xec,
    PG_CV_STORY = 0xed,
    PG_CV_MONEY = 0xee,
    PG_CV_WARDROBE = 0xef,
    PG_CV_PLACES = 0xf0,
    PG_CV_TAT_ZONES = 0xf1,
    PG_CV_TATTOOS = 0xf2,
    PG_CV_WARD_SLOTS = 0xf3,
    PG_CV_WARD_ITEMS = 0xf4,
    PG_CV_OUTFITS = 0xf5,
    PG_CV_BODY = 0xf6,
};

#define CV_JASON 0x072b3ff4u /* VI_GET_PLAYER_CHARACTER_HASH */
#define CV_LUCIA 0xd058819fu

static uint64_t cv_f(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static void cv_vec(uint64_t *cells, vec3 v) { /* x,y in one cell, z in the next */
    float f[4] = {v.x, v.y, v.z, 0};
    memcpy(cells, f, 16);
}
static vec3 cv_flat_forward(nat_ref e) {
    vec3 f = kv_forward(e);
    float len = sqrtf(f.x * f.x + f.y * f.y);
    return len > 0.01f ? (vec3){f.x / len, f.y / len, 0} : (vec3){0, 1, 0};
}
static uint32_t cv_character(void) {
    uint64_t idx = nat_call(N_GET_PLAYER_INDEX, NULL, 0, NULL);
    return (uint32_t)nat_call(N_VI_GET_PLAYER_CHARACTER_HASH, (uint64_t[1]){idx}, 1, NULL);
}
static nat_ref cv_other_character(nat_ref ped) {
    nat_ref o = {0, 0};
    if (!nat_ok(N_VI_GET_SECONDARY_PLAYER_PED)) return o;
    uint64_t r2[2] = {0, 0};
    nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, r2);
    o.a = r2[0], o.b = r2[1];
    return exists(o) && !same(o, ped) ? o : (nat_ref){0, 0};
}
static int cv_alive_human(nat_ref p) {
    if (!(nat_call(N_IS_PED_HUMAN, (uint64_t[2]){p.a, p.b}, 2, NULL) & 1)) return 0;
    if (nat_call(N_IS_PED_A_PLAYER, (uint64_t[2]){p.a, p.b}, 2, NULL) & 0xff) return 0;
    return !(nat_call(N_IS_PED_DEAD_OR_DYING, (uint64_t[3]){p.a, p.b, 1}, 3, NULL) & 1);
}
/* The closest living person (not the player or the other story character) within `radius` m. */
static nat_ref cv_nearest_person(nat_ref ped, float radius) {
    nat_ref list[64], best = {0, 0}, other = cv_other_character(ped);
    int n = nearby(ped, 0, list, 64);
    vec3 me = coords_of(ped);
    float bd = radius * radius;
    for (int i = 0; i < n; i++) {
        if (same(list[i], ped) || same(list[i], other) || !cv_alive_human(list[i])) continue;
        vec3 p = coords_of(list[i]);
        float d = (p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y) + (p.z - me.z) * (p.z - me.z);
        if (d < bd) bd = d, best = list[i];
    }
    return best;
}
static void cv_hands_up(nat_ref p, int ms, nat_ref toward) {
    nat_call(N_TASK_HANDS_UP, (uint64_t[7]){p.a, p.b, (uint64_t)ms, toward.a, toward.b, (uint64_t)(int64_t)-1, 0}, 7, NULL);
}
/* Pushes nearby vehicles and peds away from the player (chiev-vi PushAway). */
static void cv_push_away(nat_ref ped, float radius, float strength, float up, int limit) {
    vec3 me = coords_of(ped);
    nat_ref mine = my_vehicle(ped);
    for (int kind = 1; kind >= 0; kind--) {
        nat_ref list[64];
        int n = nearby(ped, kind, list, 64), k = 0;
        for (int i = 0; i < n && k < limit; i++) {
            if (same(list[i], ped) || same(list[i], mine)) continue;
            vec3 p = coords_of(list[i]);
            float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
            if (dx * dx + dy * dy + dz * dz > radius * radius) continue;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 0.5f) d = 0.5f;
            set_velocity(list[i], (vec3){dx / d * strength, dy / d * strength, up});
            k++;
        }
    }
}
/* A velocity along the car's facing (chiev-vi VehicleKick, after Menyoo). */
static int cv_vehicle_kick(nat_ref ped, float forward, float side, float up) {
    nat_ref v = my_vehicle(ped);
    if (!v.a) return 0;
    vec3 f = cv_flat_forward(v), right = {f.y, -f.x, 0};
    set_velocity(v, (vec3){f.x * forward + right.x * side, f.y * forward + right.y * side, up});
    return 1;
}

/* Police / service versions (Kerosene data/vehicles.txt "Police & Service", MIT, via chiev-vi). */
static const struct {
    const char *name;
    uint64_t model;
    uint32_t presets[6];
} cv_police[] = {
    {"Police APC", 0x3E44C05A19E2EBBDull, {0xC1445B20}},
    {"Police Bison 1800", 0x090032E09079F6FEull, {0x272B583F, 0x916E4C03}},
    {"Police Blast", 0xFDA9BEA1D416F987ull, {0x825481B7}},
    {"Police Brigade", 0x813B4B530E463889ull, {0x86A3B6ED}},
    {"Police Buffalo", 0x006FB8715D528CAEull, {0x845C4327, 0x84F29776, 0x6FCFC207}},
    {"Police Buffalo Classic", 0x4A107770FE63D53Aull, {0x1FD2CC6C}},
    {"Police Buzzard", 0x964E35F77D2E6F77ull, {0xFB5578D8, 0xE1681937, 0xA9D7B3AF, 0xEDACB07B, 0x5630C72C}},
    {"Police Coquette", 0x96F79E5E3405B7E9ull, {0x5E3E0034}},
    {"Police Gauntlet", 0x1E4C5B339626C217ull, {0x087D0BC4, 0x829DF565}},
    {"Police Granger", 0x1226EFAFEE3CCE80ull, {0xF6263CCA}},
    {"Police Landstalker", 0x0969E976D376E60Bull, {0x82D4A58C}},
    {"Police Lowline", 0xE72C86983FEF4C16ull, {0x25A217E7, 0xFEB8CA15, 0xF8C7DE61, 0xA8CE1EF9, 0x8FAD92A8, 0xAA183385}},
    {"Police Lurepredator (boat)", 0x4788466D317AC90Cull, {0x283E04D0}},
    {"Police Montagne", 0xAB8A9425D879B1C4ull, {0xB6213FB3}},
    {"Police Riot", 0x0BB9FDEFC4BDE3DBull, {0x0948AC66, 0x178648E1, 0x07EC61DC}},
    {"Police Stanier", 0xBF0A70C52349C98Full, {0x8BDE041C, 0x2CA274DE, 0x7F8AE636, 0xD75192A7}},
    {"Police Stockade", 0xBD6121AD56729DC4ull, {0x526BC3A0}},
    {"Police Tempesta", 0xC5DFEB180225A12Aull, {0x691E2C3B}},
    {"Coast Guard Granger 3600LX", 0xEAA63C6E490A96D5ull, {0x09BB8533}},
    {"Military Patriot", 0x4F973E5E23201EB3ull, {0x17F1455E, 0x72D8A125, 0x97AB04DB, 0x177A4C8A}},
    {"Taxi Minivan", 0xAFB9906D03F76A66ull, {0x1E3584FF}},
    {"Taxi Stanier", 0xBF0A70C52349C98Full, {0x56C55834, 0x9B0D3072, 0x6A501E37}},
};
#define CV_POLICE_N ((int)(sizeof cv_police / sizeof *cv_police))
static const char *cv_police_names[CV_POLICE_N];
static int cv_police_next[CV_POLICE_N];

static struct {
    /* Player Actions */
    int handsup, cower, stop, scenario, skydive, shockwave, wet, sixstar, bullet;
    /* Crowd Control */
    int cuff, uncuff, surrender, n_handsup, n_attack, noboats, notrains, radio;
    /* Weapon Extras */
    int hide, keepdead;
    /* Vehicle Extras */
    int factory, police, police_go, sidejump, dash, train;
    /* Story & Missions */
    int sw_char, take, to_other, lookalike;
    /* engine rows (engine.c) */
    int scale, fast;                                       /* Player Actions */
    int sea, lod;                                          /* Crowd Control > World */
    int sq_attacker, sq_gangwar, sq_waves, sq_delete;      /* Crowd Control > Squads */
    int nowear, clean, jam;                                /* Weapon Extras */
    int lights, vgrav, vgrav_hold, smoke, els_lights, els_sound, els_pattern; /* Vehicle Extras */
    int cs_skip, cs_auto, cs_open, mis[4], day;            /* Story & Missions */
    int mo_show, mo_bal[4], mo_stash, mo_nolimit;          /* Money */
    int w_jason, w_lucia, w_random, w_under, w_default, w_strip, w_ward, w_tat, w_tatoff, w_bagoff;
    int gym[4], gym_read, gym_apply, w_body;               /* Wardrobe Extras */
    int body[CVD_MORPHS], body_reset;                      /* Body shape */
    int p_ahead, p_far, p_unlock, p_mission, p_go, p_mark; /* Places & Waypoints */
} cv;

static struct {
    nat_ref cuffed;
    int bullet_on, boats_off, trains_off;
    nat_ref take;
    vec3 take_to;
    float take_heading;
    int take_tries;
    ULONGLONG take_at, take_check;
    /* engine rows */
    int fast_on, vgrav_on, nowear_on, lod_on, cs_open_on, jam_on, nolimit_on;
    nat_ref els_car;
    int els_on, els_muted, els_pattern, els_avail;
    uint32_t day_want, day_orig;
    int gym_read[4];
    uint32_t gym_scope;
    int place_next;
    ULONGLONG place_at, cs_at, money_at, item_at;
    struct {
        uint32_t item;
        int stack;
    } q[6];
    int qn, q_wait;
    char q_done[48];
    float body_val[CVD_MORPHS];
    int body_set[CVD_MORPHS], body_first;
    ULONGLONG body_at, body_until;
    nat_ref body_ped;
} cvs;

static int cv_row(int pg, const char *label, int ok) {
    int i = menu_row(pg, label);
    if (i >= 0 && ok) menu_mark_live(pg, i);
    return i;
}

/* ---- Squads (chiev-vi, after Menyoo's SpawnPedEx roles): attackers, gang war, survival waves. One ped at a time
 * through the game's async spawn, found again near the spot (as zombie mode does). Bodyguards here join the companion
 * relationship group and fight the attackers; attackers join the group that hates the player and fight you. ---- */
#define CV_SQUAD_MAX 24
enum { CV_GUARD, CV_ATTACKER, CV_LOOKALIKE };
static struct {
    uint8_t q[16], q_wave[16];
    int qn;
    nat_ref ped[CV_SQUAD_MAX];
    uint8_t role[CV_SQUAD_MAX];
    int n, stage, role_now, wave;
    ULONGLONG deadline, next, retask;
    vec3 spot;
    uint64_t model, look_model;
    uint32_t seed;
} sq;

static void cv_squad_queue(int role, int count, int wave) {
    for (int k = 0; k < count && sq.qn < 16; k++) sq.q[sq.qn] = (uint8_t)role, sq.q_wave[sq.qn] = (uint8_t)wave, sq.qn++;
}
static int cv_squad_alive(int role) {
    int k = 0;
    for (int i = 0; i < sq.n; i++) k += sq.role[i] == role;
    return k;
}
static void cv_squad_task(nat_ref ped, int i) {
    nat_ref p = sq.ped[i], target = ped;
    if (sq.role[i] == CV_LOOKALIKE) return;
    if (sq.role[i] == CV_GUARD) { /* the nearest live attacker, else stay */
        float best = 1e9f;
        vec3 me = coords_of(p);
        target = (nat_ref){0, 0};
        for (int k = 0; k < sq.n; k++) {
            if (sq.role[k] != CV_ATTACKER) continue;
            vec3 q = coords_of(sq.ped[k]);
            float d = (q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y);
            if (d < best) best = d, target = sq.ped[k];
        }
        if (!target.a) return;
    }
    nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){p.a, p.b, target.a, target.b, 0, 16, 120000, 0}, 8, NULL);
}
static void cv_squad_tick(nat_ref ped, ULONGLONG now) {
    if (now >= sq.next) {
        sq.next = now + 1000;
        int retask = now >= sq.retask;
        if (retask) sq.retask = now + 5000;
        for (int i = sq.n - 1; i >= 0; i--) {
            nat_ref p = sq.ped[i];
            if (!exists(p) || (nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){p.a, p.b}, 2, NULL) & 0xff)) {
                sq.ped[i] = sq.ped[--sq.n], sq.role[i] = sq.role[sq.n];
                continue;
            }
            if (retask) cv_squad_task(ped, i);
        }
        /* survival waves: when every attacker is down and nothing is spawning, the next wave, two more each time */
        if (cv.sq_waves >= 0 && menu_get(PG_CV_CROWD, cv.sq_waves) && !sq.qn && !sq.stage && !cv_squad_alive(CV_ATTACKER)) {
            sq.wave++;
            int count = 2 + 2 * sq.wave < 8 ? 2 + 2 * sq.wave : 8;
            cv_squad_queue(CV_ATTACKER, count, 1);
            char b[48];
            _snprintf_s(b, sizeof b, _TRUNCATE, "Wave %d: %d attackers", sq.wave, count);
            menu_note(b);
        }
    }
    if (sq.stage == 0) {
        if (!sq.qn || sq.n >= CV_SQUAD_MAX) return;
        sq.role_now = sq.q[0];
        memmove(sq.q, sq.q + 1, (size_t)--sq.qn), memmove(sq.q_wave, sq.q_wave + 1, (size_t)sq.qn);
        sq.model = sq.role_now == CV_LOOKALIKE ? sq.look_model : model_of(ped); /* else a copy of the player */
        model_request(sq.model);
        sq.stage = 1, sq.deadline = now + 10000;
        return;
    }
    if (sq.stage == 1) {
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){sq.model}, 1, NULL) & 1)) {
            if (now > sq.deadline) sq.stage = 0;
            else model_request(sq.model);
            return;
        }
        vec3 me = coords_of(ped);
        sq.seed = sq.seed * 1103515245u + 12345u + (uint32_t)now;
        float ang = (float)(sq.seed % 360) * 0.0174533f;
        float dist = sq.role_now == CV_LOOKALIKE ? 2.0f : sq.role_now == CV_GUARD ? 3.0f : 20.0f + (float)((sq.seed >> 9) % 11);
        vec3 p = {me.x + cosf(ang) * dist, me.y + sinf(ang) * dist, me.z};
        float wh[4] = {0}, nrm[4] = {0}, pv[4] = {p.x, p.y, p.z + 50.0f, 0};
        uint64_t a[4] = {0, 0, (uint64_t)(uintptr_t)wh, (uint64_t)(uintptr_t)nrm};
        memcpy(&a[0], pv, 16);
        if (nat_call(N_GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, a, 4, NULL) & 1) p.z = wh[0] + 0.5f;
        sq.spot = p;
        spawn_ped_async(sq.model, p, ang * 57.29578f + 180.0f);
        sq.stage = 2, sq.deadline = now + 5000;
        return;
    }
    nat_ref list[64], found = {0, 0};
    int cnt = nearby(ped, 0, list, 64);
    float best = 100.0f;
    for (int i = 0; i < cnt; i++) {
        if (same(list[i], ped) || model_of(list[i]) != sq.model) continue;
        int known = 0;
        for (int k = 0; k < sq.n && !known; k++) known = same(sq.ped[k], list[i]);
        if (known) continue;
        vec3 q = coords_of(list[i]);
        float d = (q.x - sq.spot.x) * (q.x - sq.spot.x) + (q.y - sq.spot.y) * (q.y - sq.spot.y);
        if (d < best) best = d, found = list[i];
    }
    if (found.a) {
        int k = sq.n++;
        sq.ped[k] = found, sq.role[k] = (uint8_t)sq.role_now;
        if (sq.role_now == CV_LOOKALIKE) {
            menu_note("The look-alike is here");
            sq.stage = 0;
            return;
        }
        nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH,
                 (uint64_t[3]){found.a, found.b, sq.role_now == CV_GUARD ? 0x880e50d5u : 0x84dcfaadu}, 3, NULL);
        guard_weapon(found);
        cv_squad_task(ped, k);
        if (!sq.qn) menu_note("Squad ready");
    } else if (now < sq.deadline) {
        return;
    } else {
        log_printf("chiev: squad spawn not found");
    }
    sq.stage = 0;
}

/* ---- engine pages: Money, Wardrobe Extras, Places & Waypoints, and the filled item pages ---- */
static const char *const cv_smoke_names[] = {"Black", "Graphite", "Silver", "White", "Red", "Orange", "Yellow",
                                             "Green", "Blue", "Navy", "Purple", "Pink", NULL};
static const uint32_t cv_smoke_rgb[12] = {0x0a0a0a, 0x2b2b2e, 0xa8abb0, 0xf2f2f2, 0xb01010, 0xe0600a,
                                          0xf0c010, 0x1e7a2e, 0x1640b0, 0x101e46, 0x5a1e8c, 0xe0559a};
static const char *const cv_day_names[] = {"Game's own", "Slow (15 s a minute)", "Very slow (60 s a minute)",
                                           "Fast (1 s a minute)", "Very fast (0.15 s a minute)", NULL};
static const uint32_t cv_day_ms[5] = {0, 15000, 60000, 1000, 150};
static const char *const cv_stash_names[] = {"$1,000", "$10,000", "$100,000", "$1,000,000", "$10,000,000",
                                             "$999,999,999", NULL};
static const int64_t cv_stash_amounts[6] = {1000, 10000, 100000, 1000000, 10000000, 999999999};
static const char *cv_mission_names[CVD_MISSIONS + 1];
/* Outfits: Jason's ('M' then 'U') and Lucia's ('F' then 'U'), as chiev-vi lists them. */
static const char *cv_outfit_names[2][CVD_OUTFITS];
static int cv_outfit_idx[2][CVD_OUTFITS], cv_outfit_n[2];
static char cv_tat_lbl[CVD_TAT_GROUPS][48], cv_ward_lbl[CVD_WARD_GROUPS][48];

static int cv_fill_outfits(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg > 1) return 0;
    *title = arg ? "Lucia's outfits" : "Jason's outfits";
    *labels = cv_outfit_names[arg], *base = arg * CVD_OUTFITS;
    return cv_outfit_n[arg];
}
static int cv_fill_tattoos(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= CVD_TAT_GROUPS) return 0;
    *title = cvd_tat_groups[arg].name;
    *labels = cvd_tat_names + cvd_tat_groups[arg].first, *base = cvd_tat_groups[arg].first;
    return cvd_tat_groups[arg].count;
}
static int cv_fill_ward(int arg, const char **title, const char *const **labels, int *base) {
    if (arg < 0 || arg >= CVD_WARD_GROUPS) return 0;
    *title = cvd_ward_groups[arg].name;
    *labels = cvd_ward_names + cvd_ward_groups[arg].first, *base = cvd_ward_groups[arg].first;
    return cvd_ward_groups[arg].count;
}

static void cv_init_engine_pages(void) {
    static const menu_rowdef money_rows[] = {
        {"Show balances", ROW_ACTION, 0},
        {"Cash", ROW_INFO, 0},
        {"Bank", ROW_INFO, 0},
        {"Stash", ROW_INFO, 0},
        {"Total", ROW_INFO, 0},
        {"Set the stash to", ROW_LIST, 0, 0, cv_stash_names, 0, 5, 1, 0},
        {"No wallet limit (up to $99,999,999)", ROW_TOGGLE, 0},
    };
    menu_set_page_rows(PG_CV_MONEY, "Money", money_rows, (int)(sizeof money_rows / sizeof *money_rows));
    cv.mo_show = cv_row(PG_CV_MONEY, "Show balances", eg_on(EG_WALLET));
    static const char *const bal[4] = {"Cash", "Bank", "Stash", "Total"};
    for (int i = 0; i < 4; i++) cv.mo_bal[i] = cv_row(PG_CV_MONEY, bal[i], eg_on(EG_WALLET));
    cv.mo_stash = cv_row(PG_CV_MONEY, "Set the stash to", eg_on(EG_WALLET));
    if (cv.mo_stash >= 0) menu_set_action_list(PG_CV_MONEY, cv.mo_stash);
    menu_no_save(PG_CV_MONEY, -1);
    cv.mo_nolimit = cv_row(PG_CV_MONEY, "No wallet limit (up to $99,999,999)", eg_item_def_find != NULL);

    for (int i = 0; i < CVD_OUTFITS; i++)
        for (int w = 0; w < 2; w++)
            if (cvd_outfits[i].who == (w ? 'F' : 'M')) cv_outfit_idx[w][cv_outfit_n[w]++] = i;
    for (int i = 0; i < CVD_OUTFITS; i++)
        for (int w = 0; w < 2; w++)
            if (cvd_outfits[i].who == 'U') cv_outfit_idx[w][cv_outfit_n[w]++] = i;
    for (int w = 0; w < 2; w++)
        for (int i = 0; i < cv_outfit_n[w]; i++) cv_outfit_names[w][i] = cvd_outfits[cv_outfit_idx[w][i]].name;
    menu_rowdef ward_rows[] = {
        {"Outfits", ROW_SECTION, 0},
        {"Jason's outfits", ROW_SUB, 0, PG_CV_OUTFITS, NULL, 0, 0, 0, 0, 0},
        {"Lucia's outfits", ROW_SUB, 0, PG_CV_OUTFITS, NULL, 0, 0, 0, 0, 1},
        {"Random outfit for this model", ROW_ACTION, 0},
        {"Underwear", ROW_ACTION, 0},
        {"Default outfit", ROW_ACTION, 0},
        {"Undress", ROW_ACTION, 0},
        {"Body shape", ROW_SUB, 0, PG_CV_BODY},
        {"Items", ROW_SECTION, 0},
        {"Wardrobe items", ROW_SUB, 0, PG_CV_WARD_SLOTS},
        {"Tattoos", ROW_SUB, 0, PG_CV_TAT_ZONES},
        {"Remove all tattoos", ROW_ACTION, 0},
        {"Take the bags off", ROW_ACTION, 0},
        {"Gym (changes the save)", ROW_SECTION, 0},
        {"Gym: body weight level", ROW_SLIDER, 0, 0, NULL, 1, 5, 1, 3},
        {"Gym: muscle level", ROW_SLIDER, 0, 0, NULL, 1, 5, 1, 3},
        {"Gym: cardio level", ROW_SLIDER, 0, 0, NULL, 1, 5, 1, 3},
        {"Gym: focus level", ROW_SLIDER, 0, 0, NULL, 1, 5, 1, 3},
        {"Read the gym levels", ROW_ACTION, 0},
        {"Apply the gym levels", ROW_ACTION, 0},
    };
    menu_set_page_rows(PG_CV_WARDROBE, "Wardrobe Extras", ward_rows, (int)(sizeof ward_rows / sizeof *ward_rows));
    int items = eg_on(EG_ITEMS), outfit = eg_on(EG_OUTFIT);
    cv.w_jason = cv_row(PG_CV_WARDROBE, "Jason's outfits", outfit);
    cv.w_lucia = cv_row(PG_CV_WARDROBE, "Lucia's outfits", outfit);
    cv.w_random = cv_row(PG_CV_WARDROBE, "Random outfit for this model", outfit);
    cv.w_under = cv_row(PG_CV_WARDROBE, "Underwear", outfit);
    cv.w_default = cv_row(PG_CV_WARDROBE, "Default outfit", outfit);
    cv.w_strip = cv_row(PG_CV_WARDROBE, "Undress", items);
    cv.w_body = cv_row(PG_CV_WARDROBE, "Body shape", eg_on(EG_BODY));
    static menu_rowdef body_rows[CVD_MORPHS + 1];
    body_rows[0] = (menu_rowdef){"Reset the body shape", ROW_ACTION, 0};
    for (int i = 0; i < CVD_MORPHS; i++)
        body_rows[i + 1] = (menu_rowdef){cvd_morphs[i].name, ROW_SLIDER, 0, 0, NULL, cvd_morphs[i].min10, cvd_morphs[i].max10, 1, 0};
    menu_set_page_rows(PG_CV_BODY, "Body shape (x0.1)", body_rows, CVD_MORPHS + 1);
    cv.body_reset = cv_row(PG_CV_BODY, "Reset the body shape", eg_on(EG_BODY));
    for (int i = 0; i < CVD_MORPHS; i++) {
        cv.body[i] = cv_row(PG_CV_BODY, cvd_morphs[i].name, eg_on(EG_BODY));
        if (cv.body[i] >= 0) menu_set_default(PG_CV_BODY, cv.body[i], 0);
    }
    menu_no_save(PG_CV_BODY, -1);
    cv.w_ward = cv_row(PG_CV_WARDROBE, "Wardrobe items", items);
    cv.w_tat = cv_row(PG_CV_WARDROBE, "Tattoos", items);
    cv.w_tatoff = cv_row(PG_CV_WARDROBE, "Remove all tattoos", items);
    cv.w_bagoff = cv_row(PG_CV_WARDROBE, "Take the bags off", items);
    static const char *const gym[4] = {"Gym: body weight level", "Gym: muscle level", "Gym: cardio level",
                                       "Gym: focus level"};
    for (int i = 0; i < 4; i++) {
        cv.gym[i] = cv_row(PG_CV_WARDROBE, gym[i], eg_on(EG_STATS));
        if (cv.gym[i] >= 0) menu_set_default(PG_CV_WARDROBE, cv.gym[i], 3), menu_no_save(PG_CV_WARDROBE, cv.gym[i]);
    }
    cv.gym_read = cv_row(PG_CV_WARDROBE, "Read the gym levels", eg_on(EG_STATS));
    cv.gym_apply = cv_row(PG_CV_WARDROBE, "Apply the gym levels", eg_on(EG_STATS));

    static menu_rowdef tat_rows[CVD_TAT_GROUPS], slot_rows[CVD_WARD_GROUPS];
    for (int i = 0; i < CVD_TAT_GROUPS; i++) {
        _snprintf_s(cv_tat_lbl[i], sizeof cv_tat_lbl[i], _TRUNCATE, "%s (%d)", cvd_tat_groups[i].name, cvd_tat_groups[i].count);
        tat_rows[i] = (menu_rowdef){cv_tat_lbl[i], ROW_SUB, items, PG_CV_TATTOOS, NULL, 0, 0, 0, 0, i};
    }
    for (int i = 0; i < CVD_WARD_GROUPS; i++) {
        _snprintf_s(cv_ward_lbl[i], sizeof cv_ward_lbl[i], _TRUNCATE, "%s (%d)", cvd_ward_groups[i].name, cvd_ward_groups[i].count);
        slot_rows[i] = (menu_rowdef){cv_ward_lbl[i], ROW_SUB, items, PG_CV_WARD_ITEMS, NULL, 0, 0, 0, 0, i};
    }
    menu_set_page_rows(PG_CV_TAT_ZONES, "Tattoos", tat_rows, CVD_TAT_GROUPS);
    menu_set_page_rows(PG_CV_WARD_SLOTS, "Wardrobe", slot_rows, CVD_WARD_GROUPS);
    menu_set_fill(PG_CV_TATTOOS, cv_fill_tattoos);
    menu_set_fill(PG_CV_WARD_ITEMS, cv_fill_ward);
    menu_set_fill(PG_CV_OUTFITS, cv_fill_outfits);
    menu_no_save(PG_CV_TAT_ZONES, -1);
    menu_no_save(PG_CV_WARD_SLOTS, -1);

    for (int i = 0; i < CVD_MISSIONS; i++) cv_mission_names[i] = cvd_missions[i].name;
    menu_rowdef place_rows[] = {
        {"Set the waypoint 500 m ahead", ROW_ACTION, 0},
        {"Set the waypoint 2 km ahead", ROW_ACTION, 0},
        {"Unlock all story places (733)", ROW_TOGGLE, 0},
        {"Mission starts", ROW_SECTION, 0},
        {"Mission", ROW_LIST, 0, 0, cv_mission_names, 0, CVD_MISSIONS - 1, 1, 0},
        {"Go to its start", ROW_ACTION, 0},
        {"Set the waypoint there", ROW_ACTION, 0},
    };
    menu_set_page_rows(PG_CV_PLACES, "Places & Waypoints", place_rows, (int)(sizeof place_rows / sizeof *place_rows));
    cv.p_ahead = cv_row(PG_CV_PLACES, "Set the waypoint 500 m ahead", eg_on(EG_WAYPOINT));
    cv.p_far = cv_row(PG_CV_PLACES, "Set the waypoint 2 km ahead", eg_on(EG_WAYPOINT));
    cv.p_unlock = cv_row(PG_CV_PLACES, "Unlock all story places (733)", nat_ok(N_PLACE_UNAVAILABLE_4FE6));
    cv.p_mission = cv_row(PG_CV_PLACES, "Mission", nat_ok(N_START_PLAYER_TELEPORT) || eg_on(EG_WAYPOINT));
    cv.p_go = cv_row(PG_CV_PLACES, "Go to its start", nat_ok(N_START_PLAYER_TELEPORT) && nat_ok(N_GET_PLAYER_INDEX));
    cv.p_mark = cv_row(PG_CV_PLACES, "Set the waypoint there", eg_on(EG_WAYPOINT));
}

static void cv_init(void) {
    eg_install();
    eg_install_more();
    static const menu_rowdef player_rows[] = {
        {"Hands up (15 s)", ROW_ACTION, 0},
        {"Cower (10 s)", ROW_ACTION, 0},
        {"Stop the emote", ROW_ACTION, 0},
        {"Use the nearest scenario (sit, lean)", ROW_ACTION, 0},
        {"Skydive (180 m up)", ROW_ACTION, 0},
        {"Shockwave (push everything away)", ROW_ACTION, 0},
        {"Wet clothes", ROW_TOGGLE, 0},
        {"Six-star wanted level", ROW_ACTION, 0},
        {"Bullet time while aiming", ROW_TOGGLE, 0},
        {"Player size (%)", ROW_SLIDER, 0, 0, NULL, 35, 300, 5, 100},
        {"Fast motion (game speed x2)", ROW_TOGGLE, 0},
    };
    menu_set_page_rows(PG_CV_PLAYER, "Player Actions", player_rows, (int)(sizeof player_rows / sizeof *player_rows));
    cv.handsup = cv_row(PG_CV_PLAYER, "Hands up (15 s)", nat_ok(N_TASK_HANDS_UP));
    cv.cower = cv_row(PG_CV_PLAYER, "Cower (10 s)", nat_ok(N_TASK_COWER));
    cv.stop = cv_row(PG_CV_PLAYER, "Stop the emote", nat_ok(N_CLEAR_PED_TASKS));
    cv.scenario = cv_row(PG_CV_PLAYER, "Use the nearest scenario (sit, lean)", nat_ok(N_TASK_USE_NEAREST_SCENARIO_TO_COORD));
    cv.skydive = cv_row(PG_CV_PLAYER, "Skydive (180 m up)", nat_ok(N_SET_ENTITY_VELOCITY));
    cv.shockwave = cv_row(PG_CV_PLAYER, "Shockwave (push everything away)", nat_ok(N_SET_ENTITY_VELOCITY));
    cv.wet = cv_row(PG_CV_PLAYER, "Wet clothes", nat_ok(N_SET_PED_WETNESS_ENABLED_THIS_FRAME) && nat_ok(N_SET_PED_WETNESS_HEIGHT));
    cv.sixstar = cv_row(PG_CV_PLAYER, "Six-star wanted level", nat_ok(N_SET_MAX_WANTED_LEVEL) && nat_ok(N_VI_RAISE_PLAYER_WANTED_LEVEL));
    cv.bullet = cv_row(PG_CV_PLAYER, "Bullet time while aiming", nat_ok(N_SET_TIME_SCALE) && nat_ok(N_IS_PLAYER_FREE_AIMING));
    cv.scale = cv_row(PG_CV_PLAYER, "Player size (%)", eg_on(EG_SCALE));
    cv.fast = cv_row(PG_CV_PLAYER, "Fast motion (game speed x2)", eg_on(EG_TIME) && nat_ok(N_SET_TIME_SCALE));
    if (cv.scale >= 0) menu_set_default(PG_CV_PLAYER, cv.scale, 100);

    static const menu_rowdef crowd_rows[] = {
        {"Handcuff the nearest person", ROW_ACTION, 0},
        {"Release the handcuffed person", ROW_ACTION, 0},
        {"Nearby people surrender", ROW_ACTION, 0},
        {"Nearest person puts their hands up", ROW_ACTION, 0},
        {"Nearest person attacks you", ROW_ACTION, 0},
        {"No random boats", ROW_TOGGLE, 0},
        {"No random trains", ROW_TOGGLE, 0},
        {"Next radio station", ROW_ACTION, 0},
        {"Squads", ROW_SECTION, 0},
        {"Spawn an attacker", ROW_ACTION, 0},
        {"Gang war (3 bodyguards against 3 attackers)", ROW_ACTION, 0},
        {"Survival waves", ROW_TOGGLE, 0},
        {"Delete the squad", ROW_ACTION, 0},
        {"World", ROW_SECTION, 0},
        {"Sea level (m, 0 normal)", ROW_SLIDER, 0, 0, NULL, -50, 120, 2, 0},
        {"Draw distance (x0.1, 10 normal)", ROW_SLIDER, 0, 0, NULL, 1, 30, 1, 10},
    };
    menu_set_page_rows(PG_CV_CROWD, "Crowd Control", crowd_rows, (int)(sizeof crowd_rows / sizeof *crowd_rows));
    int cuff_ok = nat_ok(N_SET_ENABLE_HANDCUFFS) && nat_ok(N_SET_ENABLE_BOUND_ANKLES) && nat_ok(N_TASK_HANDS_UP);
    cv.cuff = cv_row(PG_CV_CROWD, "Handcuff the nearest person", cuff_ok);
    cv.uncuff = cv_row(PG_CV_CROWD, "Release the handcuffed person", cuff_ok);
    cv.surrender = cv_row(PG_CV_CROWD, "Nearby people surrender", nat_ok(N_TASK_HANDS_UP));
    cv.n_handsup = cv_row(PG_CV_CROWD, "Nearest person puts their hands up", nat_ok(N_TASK_HANDS_UP));
    cv.n_attack = cv_row(PG_CV_CROWD, "Nearest person attacks you", nat_ok(N_TASK_COMBAT_PED) && nat_ok(N_SET_PED_KEEP_TASK));
    cv.noboats = cv_row(PG_CV_CROWD, "No random boats", nat_ok(N_SET_RANDOM_BOATS));
    cv.notrains = cv_row(PG_CV_CROWD, "No random trains", nat_ok(N_SET_RANDOM_TRAINS));
    cv.radio = cv_row(PG_CV_CROWD, "Next radio station", nat_ok(N_SKIP_RADIO_FORWARD));
    int squad = nat_ok(N_VI_CREATE_PED_ASYNC) && nat_ok(N_TASK_COMBAT_PED) && nat_ok(N_SET_PED_RELATIONSHIP_GROUP_HASH);
    cv.sq_attacker = cv_row(PG_CV_CROWD, "Spawn an attacker", squad);
    cv.sq_gangwar = cv_row(PG_CV_CROWD, "Gang war (3 bodyguards against 3 attackers)", squad);
    cv.sq_waves = cv_row(PG_CV_CROWD, "Survival waves", squad);
    cv.sq_delete = cv_row(PG_CV_CROWD, "Delete the squad", squad);
    if (cv.sq_waves >= 0) menu_no_save(PG_CV_CROWD, cv.sq_waves);
    cv.sea = cv_row(PG_CV_CROWD, "Sea level (m, 0 normal)", eg_on(EG_WATER));
    cv.lod = cv_row(PG_CV_CROWD, "Draw distance (x0.1, 10 normal)", eg_on(EG_LOD));
    if (cv.lod >= 0) menu_set_default(PG_CV_CROWD, cv.lod, 10);

    static const menu_rowdef weapon_rows[] = {
        {"Hide carried weapons", ROW_TOGGLE, 0},
        {"Keep weapons when dead", ROW_TOGGLE, 0},
        {"Weapon in hand never wears out", ROW_TOGGLE, 0},
        {"Clean the weapon in hand", ROW_ACTION, 0},
        {"Jam everyone else's guns", ROW_TOGGLE, 0},
    };
    menu_set_page_rows(PG_CV_WEAPON, "Weapon Extras", weapon_rows, (int)(sizeof weapon_rows / sizeof *weapon_rows));
    cv.hide = cv_row(PG_CV_WEAPON, "Hide carried weapons", nat_ok(N_HIDE_PED_WEAPONS));
    cv.keepdead = cv_row(PG_CV_WEAPON, "Keep weapons when dead", nat_ok(N_SET_PED_DROPS_WEAPONS_WHEN_DEAD));
    cv.nowear = cv_row(PG_CV_WEAPON, "Weapon in hand never wears out", nat_ok(N_WEAPON_NO_WEAR_778A));
    cv.clean = cv_row(PG_CV_WEAPON, "Clean the weapon in hand",
                      nat_ok(N_WEAPON_SOOT_1327) && nat_ok(N_WEAPON_DIRT_7340) && nat_ok(N_WEAPON_RUST_D24B));
    cv.jam = cv_row(PG_CV_WEAPON, "Jam everyone else's guns", g_image_base != 0);

    for (int i = 0; i < CV_POLICE_N; i++) cv_police_names[i] = cv_police[i].name;
    menu_rowdef vehicle_rows[] = {
        {"Next factory version of this car", ROW_ACTION, 0},
        {"Police / service version", ROW_LIST, 0, 0, cv_police_names, 0, CV_POLICE_N - 1, 1, 0},
        {"Spawn that version", ROW_ACTION, 0},
        {"Side jump", ROW_ACTION, 0},
        {"Dash forward", ROW_ACTION, 0},
        {"Into the nearest train", ROW_ACTION, 0},
        {"Lights brightness (x0.1)", ROW_SLIDER, 0, 0, NULL, 5, 100, 5, 10},
        {"Vehicle gravity (m/s2)", ROW_SLIDER, 0, 0, NULL, 0, 35, 1, 10},
        {"Hold vehicle gravity", ROW_TOGGLE, 0},
        {"Tyre smoke colour", ROW_LIST, 0, 0, cv_smoke_names, 0, 11, 1, 0},
        {"Emergency lights on / off (silent)", ROW_ACTION, 0},
        {"Siren sound on / off", ROW_ACTION, 0},
        {"Next light pattern", ROW_ACTION, 0},
    };
    menu_set_page_rows(PG_CV_VEHICLE, "Vehicle Extras", vehicle_rows, (int)(sizeof vehicle_rows / sizeof *vehicle_rows));
    cv.factory = cv_row(PG_CV_VEHICLE, "Next factory version of this car",
                        nat_ok(N_GET_POSSIBLE_PRESETS_FOR_VEHICLE) && nat_ok(N_VI_APPLY_VEHICLE_STYLE));
    cv.police = cv_row(PG_CV_VEHICLE, "Police / service version", nat_ok(N_VI_APPLY_VEHICLE_STYLE));
    cv.police_go = cv_row(PG_CV_VEHICLE, "Spawn that version", nat_ok(N_VI_APPLY_VEHICLE_STYLE));
    cv.sidejump = cv_row(PG_CV_VEHICLE, "Side jump", nat_ok(N_SET_ENTITY_VELOCITY));
    cv.dash = cv_row(PG_CV_VEHICLE, "Dash forward", nat_ok(N_SET_ENTITY_VELOCITY));
    cv.train = cv_row(PG_CV_VEHICLE, "Into the nearest train", nat_ok(N_IS_THIS_MODEL_A_TRAIN) && nat_ok(N_IS_VEHICLE_SEAT_FREE));
    cv.lights = cv_row(PG_CV_VEHICLE, "Lights brightness (x0.1)", eg_on(EG_ENGINE));
    cv.vgrav = cv_row(PG_CV_VEHICLE, "Vehicle gravity (m/s2)", eg_on(EG_ENGINE));
    cv.vgrav_hold = cv_row(PG_CV_VEHICLE, "Hold vehicle gravity", eg_on(EG_ENGINE));
    if (cv.lights >= 0) menu_set_default(PG_CV_VEHICLE, cv.lights, 10);
    cv.smoke = cv_row(PG_CV_VEHICLE, "Tyre smoke colour",
                      nat_ok(N_TYRE_SMOKE_1B9C) && nat_ok(N_TOGGLE_MOD_AA47) && eg_apply_variation && eg_extras_comp);
    if (cv.smoke >= 0) menu_set_action_list(PG_CV_VEHICLE, cv.smoke);
    int els = nat_ok(N_SIREN_LIGHTS_1B91) && nat_ok(N_SET_VEHICLE_HAS_MUTED_SIRENS) && nat_ok(N_HAS_SIREN_PATTERN_FC9D);
    cv.els_lights = cv_row(PG_CV_VEHICLE, "Emergency lights on / off (silent)", els);
    cv.els_sound = cv_row(PG_CV_VEHICLE, "Siren sound on / off", els);
    cv.els_pattern = cv_row(PG_CV_VEHICLE, "Next light pattern", els && nat_ok(N_SET_EMERGENCY_VEHICLE_SIREN_STATE));
    if (cv.vgrav >= 0) menu_set_default(PG_CV_VEHICLE, cv.vgrav, 10);

    static const menu_rowdef story_rows[] = {
        {"Switch to the other character", ROW_ACTION, 0},
        {"Take control of the other character", ROW_ACTION, 0},
        {"Teleport to the other character", ROW_ACTION, 0},
        {"Spawn the other character here (a look-alike)", ROW_ACTION, 0},
        {"Cutscenes", ROW_SECTION, 0},
        {"Skip the cutscene now", ROW_ACTION, 0},
        {"Auto-skip cutscenes", ROW_TOGGLE, 0},
        {"Fast-forward the opening", ROW_TOGGLE, 0},
        {"Mission (pause menu commands)", ROW_SECTION, 0},
        {"Skip mission stage", ROW_ACTION, 0},
        {"Restart mission stage", ROW_ACTION, 0},
        {"Restart mission", ROW_ACTION, 0},
        {"Quit mission", ROW_ACTION, 0},
        {"Clock", ROW_SECTION, 0},
        {"Day cycle speed", ROW_LIST, 0, 0, cv_day_names, 0, 4, 1, 0},
    };
    menu_set_page_rows(PG_CV_STORY, "Story & Missions", story_rows, (int)(sizeof story_rows / sizeof *story_rows));
    cv.sw_char = cv_row(PG_CV_STORY, "Switch to the other character", nat_ok(N_VI_SWITCH_PLAYER_CHARACTER_ASYNC));
    cv.take = cv_row(PG_CV_STORY, "Take control of the other character",
                     nat_ok(N_VI_GET_SECONDARY_PLAYER_PED) && nat_ok(N_VI_CHANGE_PLAYER_PED));
    cv.to_other = cv_row(PG_CV_STORY, "Teleport to the other character", nat_ok(N_VI_GET_SECONDARY_PLAYER_PED));
    cv.lookalike = cv_row(PG_CV_STORY, "Spawn the other character here (a look-alike)",
                          nat_ok(N_VI_GET_SECONDARY_PLAYER_PED) && nat_ok(N_VI_CREATE_PED_ASYNC));
    cv.cs_skip = cv_row(PG_CV_STORY, "Skip the cutscene now", eg_on(EG_SCENES));
    cv.cs_auto = cv_row(PG_CV_STORY, "Auto-skip cutscenes", eg_on(EG_SCENES));
    cv.cs_open = cv_row(PG_CV_STORY, "Fast-forward the opening", eg_on(EG_SCENES));
    static const char *const mis_labels[4] = {"Skip mission stage", "Restart mission stage", "Restart mission", "Quit mission"};
    for (int i = 0; i < 4; i++) cv.mis[i] = cv_row(PG_CV_STORY, mis_labels[i], eg_on(EG_MISSION));
    cv.day = cv_row(PG_CV_STORY, "Day cycle speed", eg_on(EG_CLOCK));
    cv_init_engine_pages();
}

/* ---- Player Actions ---- */
static void cv_skydive(nat_ref ped) {
    vec3 p = coords_of(ped), f = cv_flat_forward(ped);
    put_at(ped, (vec3){p.x, p.y, p.z + 180.0f});
    set_velocity(ped, (vec3){f.x * 14.0f, f.y * 14.0f, -3.5f});
}
static void cv_scenario(nat_ref ped) {
    uint64_t a[10] = {ped.a, ped.b, 0, 0, cv_f(35.0f), (uint64_t)(int64_t)-1, 1, 0, 0, 0};
    cv_vec(&a[2], coords_of(ped));
    nat_call(N_TASK_USE_NEAREST_SCENARIO_TO_COORD, a, 10, NULL);
}
static void cv_time_scale_back(void) {
    int s = menu_get(PG_MOVE, r.slowmo);
    if (!s) s = menu_get(PG_FUN, r.fn_slowmo);
    set_float(N_SET_TIME_SCALE, slowmo_scales[s >= 0 && s < 4 ? s : 0]);
}

/* ---- Crowd Control ---- */
static void cv_release(void) {
    nat_ref p = cvs.cuffed;
    cvs.cuffed = (nat_ref){0, 0};
    if (!exists(p)) return;
    nat_call(N_SET_ENABLE_HANDCUFFS, (uint64_t[4]){p.a, p.b, 0, 0}, 4, NULL);
    nat_call(N_SET_ENABLE_BOUND_ANKLES, (uint64_t[3]){p.a, p.b, 0}, 3, NULL);
    nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){p.a, p.b, 0}, 3, NULL);
    nat_call(N_CLEAR_PED_TASKS, (uint64_t[4]){p.a, p.b, 1, 1}, 4, NULL);
}

/* ---- Vehicle Extras ---- */
static void cv_factory_version(nat_ref ped, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!v.a) {
        _snprintf_s(note, n, _TRUNCATE, "Get in a car first");
        return;
    }
    __declspec(align(16)) uint64_t buf[8] = {0};
    nat_call(N_GET_POSSIBLE_PRESETS_FOR_VEHICLE, (uint64_t[3]){v.a, v.b, (uint64_t)(uintptr_t)buf}, 3, NULL);
    uint64_t head[3] = {0};
    uint32_t presets[64];
    int count = 0;
    if (buf[0] && mem_read((uintptr_t)buf[0], head, sizeof head) && head[2] > 0 && head[2] <= 64 &&
        mem_read((uintptr_t)buf[0] + 0x28, presets, (size_t)head[2] * 4))
        for (int i = 0; i < (int)head[2]; i++)
            if (presets[i]) presets[count++] = presets[i];
    if (!count) {
        _snprintf_s(note, n, _TRUNCATE, "This car has no other factory version");
        return;
    }
    static int next;
    int k = next++ % count;
    nat_call(N_VI_APPLY_VEHICLE_STYLE, (uint64_t[3]){v.a, v.b, presets[k]}, 3, NULL);
    log_printf("chiev: factory version %d of %d (preset %08x)", k + 1, count, presets[k]);
    _snprintf_s(note, n, _TRUNCATE, "Version %d of %d", k + 1, count);
}
static void cv_police_spawn(char *note, size_t n) {
    int i = menu_get(PG_CV_VEHICLE, cv.police);
    if (i < 0 || i >= CV_POLICE_N) return;
    int idx = -1;
    for (int k = 0; k < VEHICLE_COUNT; k++)
        if (vehicles[k].model == cv_police[i].model) idx = k;
    if (idx < 0) {
        _snprintf_s(note, n, _TRUNCATE, "%s isn't in the spawn list", cv_police[i].name);
        return;
    }
    int count = 0;
    while (count < 6 && cv_police[i].presets[count]) count++;
    vs_preset = cv_police[i].presets[cv_police_next[i]++ % count];
    vehicle_spawn(idx, note, n);
}
static void cv_into_train(nat_ref ped, char *note, size_t n) {
    nat_ref list[64];
    int cnt = nearby(ped, 1, list, 64);
    for (int i = 0; i < cnt; i++) {
        if (!(nat_call(N_IS_THIS_MODEL_A_TRAIN, (uint64_t[1]){model_of(list[i])}, 1, NULL) & 1)) continue;
        for (int seat = -1; seat < 12; seat++) {
            nat_ref v = list[i];
            if (!(nat_call(N_IS_VEHICLE_SEAT_FREE, (uint64_t[3]){v.a, v.b, (uint64_t)(int64_t)seat}, 3, NULL) & 1)) continue;
            nat_call(N_SET_PED_INTO_VEHICLE, (uint64_t[5]){ped.a, ped.b, v.a, v.b, (uint64_t)(int64_t)seat}, 5, NULL);
            _snprintf_s(note, n, _TRUNCATE, "Into the train");
            return;
        }
        _snprintf_s(note, n, _TRUNCATE, "The nearest train has no free seat");
        return;
    }
    _snprintf_s(note, n, _TRUNCATE, "No train nearby");
}

/* ---- Story ---- */
static void cv_place_take(void) {
    nat_ref o = cvs.take;
    nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){o.a, o.b, 0}, 3, NULL);
    nat_call(N_SET_ENTITY_COLLISION, (uint64_t[5]){o.a, o.b, 1, 1, 0}, 5, NULL);
    nat_call(N_CLEAR_PED_TASKS_IMMEDIATELY, (uint64_t[4]){o.a, o.b, 0, 0}, 4, NULL);
    put_at(o, cvs.take_to);
    nat_call(N_SET_ENTITY_HEADING, (uint64_t[3]){o.a, o.b, cv_f(cvs.take_heading)}, 3, NULL);
}

/* ---- engine rows: helpers ---- */
static uint32_t cv_scope(void) { /* the played character's stat scope, 0 for neither */
    uint32_t me = cv_character();
    return me == CV_JASON ? joaat("charjason") : me == CV_LUCIA ? joaat("charlucia") : 0;
}
static char cv_who(void) {
    uint32_t me = cv_character();
    return me == CV_JASON ? 'M' : me == CV_LUCIA ? 'F' : 0;
}
static void cv_queue(uint32_t item, int stack, const char *done) {
    if (cvs.qn >= (int)(sizeof cvs.q / sizeof *cvs.q)) return;
    cvs.q[cvs.qn].item = item, cvs.q[cvs.qn].stack = stack, cvs.qn++;
    _snprintf_s(cvs.q_done, sizeof cvs.q_done, _TRUNCATE, "%s", done);
}
static void cv_wear_item(char who, uint32_t item, int stack, const char *name, char *note, size_t n) {
    char me = cv_who();
    if (who != 'U' && me && who != me) {
        _snprintf_s(note, n, _TRUNCATE, "That's %s's: switch character first", who == 'M' ? "Jason" : "Lucia");
        return;
    }
    if (cvs.qn) {
        strcpy(note, "Wait for the last item to go on");
        return;
    }
    cv_queue(item, stack, "Item on");
    _snprintf_s(note, n, _TRUNCATE, "Putting on %s...", name);
}
static void cv_outfit(nat_ref ped, uint32_t hash, char *note, size_t n) {
    static ULONGLONG last;
    ULONGLONG now = GetTickCount64();
    if (last && now - last < 1000) { /* Menyoo: switching outfits quickly froze the game */
        strcpy(note, "Wait a second between two outfits");
        return;
    }
    int r = eg_outfit(ped, hash, 1);
    if (r == 1) last = now;
    _snprintf_s(note, n, _TRUNCATE, "%s", r == 1 ? (hash ? "Outfit on" : "Random outfit on")
                                         : r == 0 ? "That outfit isn't one of this character's"
                                                  : "Outfits aren't available here");
}
static void cv_waypoint_ahead(nat_ref ped, float dist, char *note, size_t n) {
    vec3 p = coords_of(ped), f = cv_flat_forward(ped);
    int r = eg_waypoint(p.x + f.x * dist, p.y + f.y * dist, 0.0f);
    _snprintf_s(note, n, _TRUNCATE, r == 1 ? "Waypoint set %.0f m ahead" : "Waypoint isn't available here", dist);
}
static void cv_money_note(char *note, size_t n) {
    int64_t v[4];
    for (int i = 0; i < 4; i++) v[i] = eg_balance(i);
    if (v[0] == INT64_MIN) {
        strcpy(note, "Balances aren't available here");
        return;
    }
    _snprintf_s(note, n, _TRUNCATE, "Cash $%lld, bank $%lld, stash $%lld", (long long)v[0], (long long)v[1],
                (long long)v[2]);
}
static void cv_gym_read(char *note, size_t n) {
    uint32_t scope = cv_scope();
    if (!scope) {
        strcpy(note, "Gym levels: play as Jason or Lucia");
        return;
    }
    static const uint32_t tracks[4] = {0x9c0e774cu, 0xba36579au, 0x151fa137u, 0xe391e9e5u};
    int got[4];
    for (int k = 0; k < 4; k++) {
        int64_t v = eg_stat_get(0x29bf0deeu, tracks[k], scope);
        got[k] = v == INT64_MIN ? -1 : (int)v;
        if (got[k] >= 1 && got[k] <= 5 && cv.gym[k] >= 0) menu_set(PG_CV_WARDROBE, cv.gym[k], got[k]);
        cvs.gym_read[k] = cv.gym[k] >= 0 ? menu_get(PG_CV_WARDROBE, cv.gym[k]) : -1;
    }
    cvs.gym_scope = scope;
    _snprintf_s(note, n, _TRUNCATE, "Gym: weight %d, muscle %d, cardio %d, focus %d", got[0], got[1], got[2], got[3]);
}
static void cv_gym_apply(char *note, size_t n) {
    uint32_t scope = cv_scope();
    static const uint32_t tracks[4] = {0x9c0e774cu, 0xba36579au, 0x151fa137u, 0xe391e9e5u};
    if (!scope) {
        strcpy(note, "Gym levels: play as Jason or Lucia");
        return;
    }
    if (scope != cvs.gym_scope) { /* only after a read for this character: a row's default isn't a level */
        strcpy(note, "Read the gym levels first");
        return;
    }
    int done = 0, wanted = 0, gated = 0;
    for (int k = 0; k < 4; k++) {
        int v = cv.gym[k] >= 0 ? menu_get(PG_CV_WARDROBE, cv.gym[k]) : cvs.gym_read[k];
        if (v < 1 || v > 5 || v == cvs.gym_read[k]) continue;
        wanted++;
        int r = eg_stat_set(0x29bf0deeu, tracks[k], scope, v);
        if (r == 1) done++, cvs.gym_read[k] = v;
        gated |= r == -2;
    }
    if (!wanted) strcpy(note, "Gym: nothing changed");
    else if (gated && !done) strcpy(note, "The game doesn't take stat writes now; try again later");
    else _snprintf_s(note, n, _TRUNCATE, "Gym: %d of %d written", done, wanted);
}
static void cv_mission_go(nat_ref ped, char *note, size_t n) {
    int i = cv.p_mission >= 0 ? menu_get(PG_CV_PLACES, cv.p_mission) : -1;
    if (i < 0 || i >= CVD_MISSIONS) return;
    const cvd_place *m = &cvd_missions[i];
    uint64_t a[10] = {nat_call(N_GET_PLAYER_INDEX, NULL, 0, NULL)};
    cv_vec(a + 1, (vec3){m->x, m->y, m->z});
    a[3] = cv_f(entity_heading(ped) / 57.2957795f); /* GET_ENTITY_HEADING is radians in this build */
    a[4] = my_vehicle(ped).a != 0;
    nat_call(N_START_PLAYER_TELEPORT, a, 10, NULL);
    _snprintf_s(note, n, _TRUNCATE, "Going to the start of %s (it starts when the story has it open)", m->name);
}

/* Emergency lights (chiev-vi ElsRun): 0 lights on / off silent, 1 sound on / off, 2 next light pattern. The state is
 * kept here (IS_VEHICLE_SIREN_ON's name is only inferred in this build). */
static void cv_els_set(nat_ref v, int on) {
    nat_call(N_SET_VEHICLE_HAS_MUTED_SIRENS, (uint64_t[3]){v.a, v.b, (uint64_t)cvs.els_muted}, 3, NULL);
    nat_call(N_SIREN_LIGHTS_1B91, (uint64_t[3]){v.a, v.b, (uint64_t)on}, 3, NULL);
    if (on && cvs.els_pattern != 1 && nat_ok(N_SET_EMERGENCY_VEHICLE_SIREN_STATE))
        nat_call(N_SET_EMERGENCY_VEHICLE_SIREN_STATE, (uint64_t[5]){v.a, v.b, (uint64_t)cvs.els_pattern, 0, 0}, 5, NULL);
    cvs.els_on = on;
}
static void cv_els(nat_ref v, int cmd, char *note, size_t n) {
    static const uint32_t patterns[5] = {0, 0x4033cb99u, 0xd3e033b7u, 0x30a142f2u, 0x4b149ea1u};
    if (!v.a) {
        strcpy(note, "Get in a police or emergency vehicle first");
        return;
    }
    if (v.a != cvs.els_car.a || v.b != cvs.els_car.b) {
        cvs.els_car = v, cvs.els_on = 0, cvs.els_muted = 0, cvs.els_pattern = 1, cvs.els_avail = 0;
    }
    if (!cvs.els_avail)
        for (int p = 1; p <= 4; p++)
            if (nat_call(N_HAS_SIREN_PATTERN_FC9D, (uint64_t[3]){v.a, v.b, patterns[p]}, 3, NULL) & 1) cvs.els_avail |= 1 << p;
    if (!cvs.els_avail) {
        strcpy(note, "This vehicle has no lightbar");
        return;
    }
    if (cmd == 0) {
        if (cvs.els_on) cv_els_set(v, 0), strcpy(note, "Lights off");
        else cvs.els_muted = 1, cv_els_set(v, 1), strcpy(note, "Lights on (silent)");
    } else if (cmd == 1) {
        if (!cvs.els_on) cvs.els_muted = 0, cv_els_set(v, 1), strcpy(note, "Siren on");
        else {
            cvs.els_muted = !cvs.els_muted;
            nat_call(N_SET_VEHICLE_HAS_MUTED_SIRENS, (uint64_t[3]){v.a, v.b, (uint64_t)cvs.els_muted}, 3, NULL);
            strcpy(note, cvs.els_muted ? "Siren muted" : "Siren sound on");
        }
    } else {
        for (int i = 0; i < 5; i++) {
            cvs.els_pattern = cvs.els_pattern % 4 + 1;
            if (cvs.els_avail & (1 << cvs.els_pattern)) break;
        }
        if (cvs.els_on)
            nat_call(N_SET_EMERGENCY_VEHICLE_SIREN_STATE, (uint64_t[5]){v.a, v.b, (uint64_t)cvs.els_pattern, 0, 0}, 5, NULL);
        _snprintf_s(note, n, _TRUNCATE, "Light pattern %d", cvs.els_pattern);
    }
}

static int cv_engine_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_CV_PLAYER) {
        if (e->row == cv.fast && !e->value && cvs.fast_on) {
            cvs.fast_on = 0;
            eg_time_max(0);
            cv_time_scale_back();
        } else if (e->row != cv.fast && e->row != cv.scale) {
            return 0;
        }
        return 1;
    }
    if (e->page == PG_CV_CROWD) {
        if (e->row == cv.sq_attacker) {
            cv_squad_queue(CV_ATTACKER, 1, 0), strcpy(note, "Spawning an attacker...");
        } else if (e->row == cv.sq_gangwar) {
            cv_squad_queue(CV_GUARD, 3, 0), cv_squad_queue(CV_ATTACKER, 3, 0), strcpy(note, "Spawning 6 peds...");
        } else if (e->row == cv.sq_waves) {
            if (!e->value) { /* only the waves' own peds still queued are dropped */
                int k = 0;
                for (int i = 0; i < sq.qn; i++)
                    if (!sq.q_wave[i]) sq.q[k] = sq.q[i], sq.q_wave[k++] = 0;
                sq.qn = k, sq.wave = 0;
            }
        } else if (e->row == cv.sq_delete) {
            int k = sq.n;
            for (int i = 0; i < sq.n; i++) delete_ped(sq.ped[i]);
            sq.n = sq.qn = 0;
            _snprintf_s(note, n, _TRUNCATE, "Deleted %d squad peds", k);
        } else if (e->row == cv.sea) {
            int r = eg_water((float)e->value);
            if (r != 1) strcpy(note, "Sea level: no water loaded here");
        } else if (e->row != cv.lod) {
            return 0;
        }
        return 1;
    }
    if (e->page == PG_CV_WEAPON) {
        if (e->row == cv.nowear && !e->value && cvs.nowear_on) {
            cvs.nowear_on = 0;
            nat_call(N_WEAPON_NO_WEAR_778A, (uint64_t[3]){ped.a, ped.b, 0}, 3, NULL);
        } else if (e->row == cv.clean) {
            ped_float(N_WEAPON_SOOT_1327, ped, 0.0f);
            ped_float(N_WEAPON_DIRT_7340, ped, 0.0f);
            ped_float(N_WEAPON_RUST_D24B, ped, 0.0f);
            strcpy(note, "Weapon cleaned");
        } else if (e->row == cv.jam) {
            if (!eg_jam(e->value)) strcpy(note, "Jam: the game's ammo code didn't match");
            cvs.jam_on = e->value;
        } else if (e->row != cv.nowear) {
            return 0;
        }
        return 1;
    }
    if (e->page == PG_CV_VEHICLE) {
        nat_ref v = my_vehicle(ped);
        if (e->row == cv.lights) {
            if (!v.a) strcpy(note, "Get in a vehicle first");
            else if (eg_engine_set(v, 1, (float)e->value / 10.0f) != 1) strcpy(note, "Lights brightness isn't available here");
        } else if (e->row == cv.vgrav_hold && !e->value && cvs.vgrav_on) {
            cvs.vgrav_on = 0;
            if (v.a) eg_engine_set(v, 3, 0.0f);
        } else if (e->row == cv.smoke) {
            if (!v.a) strcpy(note, "Get in a vehicle first");
            else if (!eg_vehicle_has_extras(v)) strcpy(note, "This vehicle has no tyre smoke");
            else {
                uint32_t rgb = cv_smoke_rgb[e->value >= 0 && e->value < 12 ? e->value : 0];
                nat_call(N_TYRE_SMOKE_1B9C, (uint64_t[5]){v.a, v.b, cv_f((float)(rgb >> 16 & 0xff) / 255.0f),
                                                          cv_f((float)(rgb >> 8 & 0xff) / 255.0f), cv_f((float)(rgb & 0xff) / 255.0f)},
                         5, NULL);
                nat_call(N_TOGGLE_MOD_AA47, (uint64_t[3]){v.a, v.b, 26}, 3, NULL);
                eg_vehicle_apply_variation(v);
                _snprintf_s(note, n, _TRUNCATE, "Tyre smoke: %s", cv_smoke_names[e->value >= 0 && e->value < 12 ? e->value : 0]);
            }
        } else if (e->row == cv.els_lights || e->row == cv.els_sound || e->row == cv.els_pattern) {
            cv_els(v, e->row == cv.els_lights ? 0 : e->row == cv.els_sound ? 1 : 2, note, n);
        } else if (e->row != cv.vgrav && e->row != cv.vgrav_hold) {
            return 0;
        }
        return 1;
    }
    if (e->page == PG_CV_STORY) {
        if (e->row == cv.cs_skip) {
            int k = eg_skip_cutscenes(), playing = eg_cutscenes_playing();
            if (k > 0) _snprintf_s(note, n, _TRUNCATE, "Skipped %d cutscene(s)", k);
            else strcpy(note, playing > 0 ? "This cutscene can't be skipped yet" : "No cutscene playing");
        } else if (e->row == cv.cs_open) {
            cvs.cs_open_on = e->value;
            eg_opening(e->value ? 1 : 0);
        } else if (e->row == cv.day) {
            int64_t now = eg_clock(0);
            if (now <= 0) {
                strcpy(note, "Day cycle speed isn't available");
                return 1;
            }
            if (!cvs.day_want || (uint32_t)now != cvs.day_want) cvs.day_orig = (uint32_t)now;
            int opt = e->value >= 0 && e->value < 5 ? e->value : 0;
            uint32_t want = opt ? cv_day_ms[opt] : cvs.day_orig;
            cvs.day_want = opt ? want : 0;
            int64_t r = eg_clock(want);
            _snprintf_s(note, n, _TRUNCATE, "A game minute now lasts %.2f s", (double)r / 1000.0);
        } else if (e->row != cv.cs_auto) {
            for (int i = 0; i < 4; i++) {
                if (e->row != cv.mis[i]) continue;
                int r = eg_mission(i);
                _snprintf_s(note, n, _TRUNCATE, "%s", r == 1   ? "Sent to the game (it acts only during a mission)"
                                                      : r == 0 ? "The game refused it"
                                                               : "Not available now");
                return 1;
            }
            return 0;
        }
        return 1;
    }
    if (e->page == PG_CV_MONEY) {
        if (e->row == cv.mo_show) {
            cv_money_note(note, n);
        } else if (e->row == cv.mo_stash) {
            int i = e->value >= 0 && e->value < 6 ? e->value : 0;
            int r = eg_stash_set(cv_stash_amounts[i]);
            static const char *const why[] = {"", "not available", "no player", "inventory not ready", "no stash item",
                                              "a stash item failed its checks", "", "the game faulted"};
            if (r == 0) _snprintf_s(note, n, _TRUNCATE, "Stash set to %s", cv_stash_names[i]);
            else _snprintf_s(note, n, _TRUNCATE, "Stash not set: %s", why[r >= 0 && r < 8 ? r : 1]);
            cvs.money_at = 0;
        } else if (e->row == cv.mo_nolimit) {
            int r = eg_wallet_limit(e->value ? 1 : 0);
            cvs.nolimit_on = e->value;
            if (e->value) strcpy(note, r == 1 ? "Wallet limit lifted until the game restarts" : "Wallet limit not found");
            else strcpy(note, r == 0 ? "Wallet limit back to $20,000" : "Wallet limit not found");
        }
        return 1;
    }
    if (e->page == PG_CV_WARDROBE) {
        if (e->row == cv.w_random) cv_outfit(ped, 0, note, n);
        else if (e->row == cv.w_under) cv_outfit(ped, 0x0b06cc3au, note, n);
        else if (e->row == cv.w_default) cv_outfit(ped, 0x2f6863ddu, note, n);
        else if (e->row == cv.w_strip) {
            int k = eg_strip(ped);
            if (k < 0) {
                strcpy(note, "Undress isn't available here");
                return 1;
            }
            /* clothes hide parts of the body: the bare upper, lower and (for a woman) chest parts go back on */
            for (int part = 0; part < 3; part++) {
                uint32_t it = eg_base_body_item(ped, part);
                if (it) cv_queue(it, 1, "Undressed");
            }
            if (!cvs.qn) strcpy(note, k ? "Undressed" : "Nothing to take off");
            else strcpy(note, "Undressing...");
        } else if (e->row == cv.w_tatoff) {
            uint32_t cats[64];
            int k = 0;
            for (int i = 0; i < CVD_TAT && k < 64; i++) {
                int seen = 0;
                for (int j = 0; j < k && !seen; j++) seen = cats[j] == cvd_tat[i].category;
                if (!seen) cats[k++] = cvd_tat[i].category;
            }
            strcpy(note, eg_remove_categories(ped, cats, k, 1) == 1 ? "Tattoos removed" : "Tattoos aren't available here");
        } else if (e->row == cv.w_bagoff) {
            static const uint32_t bags[3] = {0x36f78b53u, 0xa0d27180u, 0x9ee0c21au};
            strcpy(note, eg_remove_categories(ped, bags, 3, 1) == 1 ? "Bags off" : "Bags aren't available here");
        } else if (e->row == cv.gym_read) cv_gym_read(note, n);
        else if (e->row == cv.gym_apply) cv_gym_apply(note, n);
        return 1;
    }
    if (e->page == PG_CV_BODY) {
        if (e->row == cv.body_reset) {
            eg_body(ped, 0, 0.0f, 2);
            for (int i = 0; i < CVD_MORPHS; i++) {
                cvs.body_set[i] = 0;
                if (cv.body[i] >= 0) menu_set(PG_CV_BODY, cv.body[i], 0);
            }
            cvs.body_at = cvs.body_until = 0;
            strcpy(note, "Body shape back to the model's");
            return 1;
        }
        for (int i = 0; i < CVD_MORPHS; i++) {
            if (e->row != cv.body[i]) continue;
            if (ped.a != cvs.body_ped.a || ped.b != cvs.body_ped.b) memset(cvs.body_set, 0, sizeof cvs.body_set);
            cvs.body_ped = ped;
            cvs.body_val[i] = (float)e->value / 10.0f, cvs.body_set[i] = 1, cvs.body_first = i;
            cvs.body_at = GetTickCount64() + 250; /* let the slider settle */
        }
        return 1;
    }
    if (e->page == PG_CV_OUTFITS) {
        int w = e->value / CVD_OUTFITS, i = e->value % CVD_OUTFITS;
        if (w < 0 || w > 1 || i < 0 || i >= cv_outfit_n[w]) return 1;
        char me = cv_who();
        if ((w == 0 && me == 'F') || (w == 1 && me == 'M')) {
            strcpy(note, w ? "Switch to Lucia to wear Lucia's outfits" : "Switch to Jason to wear Jason's outfits");
            return 1;
        }
        cv_outfit(ped, cvd_outfits[cv_outfit_idx[w][i]].hash, note, n);
        return 1;
    }
    if (e->page == PG_CV_TATTOOS) {
        if (e->value >= 0 && e->value < CVD_TAT)
            cv_wear_item(cvd_tat[e->value].who, cvd_tat[e->value].item, 1, cvd_tat_names[e->value], note, n);
        return 1;
    }
    if (e->page == PG_CV_WARD_ITEMS) {
        /* worn alone (not stacked) an item replaced the whole look in chiev-vi's test: stacked here */
        if (e->value >= 0 && e->value < CVD_WARD)
            cv_wear_item(cvd_ward[e->value].who, cvd_ward[e->value].item, 1, cvd_ward_names[e->value], note, n);
        return 1;
    }
    if (e->page == PG_CV_PLACES) {
        if (e->row == cv.p_ahead) cv_waypoint_ahead(ped, 500.0f, note, n);
        else if (e->row == cv.p_far) cv_waypoint_ahead(ped, 2000.0f, note, n);
        else if (e->row == cv.p_go) cv_mission_go(ped, note, n);
        else if (e->row == cv.p_mark) {
            int i = cv.p_mission >= 0 ? menu_get(PG_CV_PLACES, cv.p_mission) : -1;
            if (i >= 0 && i < CVD_MISSIONS)
                strcpy(note, eg_waypoint(cvd_missions[i].x, cvd_missions[i].y, cvd_missions[i].z) == 1
                                 ? "Waypoint set"
                                 : "Waypoint isn't available here");
        } else if (e->row == cv.p_unlock && !e->value) {
            cvs.place_next = 0;
        }
        return 1;
    }
    return 0;
}

static void cv_engine_tick(nat_ref ped, ULONGLONG now, int every) {
    if (cv.scale >= 0) {
        int s = menu_get(PG_CV_PLAYER, cv.scale);
        if (s && s != 100) eg_scale(ped, (float)s / 100.0f);
    }
    if (cv.fast >= 0 && menu_get(PG_CV_PLAYER, cv.fast) && (every || !cvs.fast_on)) {
        cvs.fast_on = 1;
        eg_time_max(1);
        set_float(N_SET_TIME_SCALE, 2.0f);
    }
    if (cv.lod >= 0) {
        int l = menu_get(PG_CV_CROWD, cv.lod);
        if (l && l != 10) eg_lod((float)l / 10.0f);
    }
    if (every && cv.nowear >= 0 && menu_get(PG_CV_WEAPON, cv.nowear)) {
        cvs.nowear_on = 1;
        nat_call(N_WEAPON_NO_WEAR_778A, (uint64_t[3]){ped.a, ped.b, 1}, 3, NULL);
    }
    if (cv.vgrav_hold >= 0 && menu_get(PG_CV_VEHICLE, cv.vgrav_hold) && every) {
        nat_ref v = my_vehicle(ped);
        if (v.a) eg_engine_set(v, 2, (float)menu_get(PG_CV_VEHICLE, cv.vgrav)), cvs.vgrav_on = 1;
    }
    cv_squad_tick(ped, now);
    if (cvs.jam_on) eg_jam_refresh();
    /* Body shape (Menyoo's method): the last part written, rebound and written again, then the others written; all
     * written again for 2 s after, since a late rebind puts the model's values back. */
    if (cvs.body_at && now >= cvs.body_at && ped.a == cvs.body_ped.a && ped.b == cvs.body_ped.b) {
        int f = cvs.body_first;
        if (eg_body(ped, cvd_morphs[f].expression, cvs.body_val[f], 1) != 1) menu_note("Body shape isn't available here");
        for (int i = 0; i < CVD_MORPHS; i++)
            if (cvs.body_set[i] && i != f) eg_body(ped, cvd_morphs[i].expression, cvs.body_val[i], 0);
        cvs.body_at = 0, cvs.body_until = now + 2000;
    } else if (cvs.body_until && now < cvs.body_until && every) {
        for (int i = 0; i < CVD_MORPHS; i++)
            if (cvs.body_set[i]) eg_body(ped, cvd_morphs[i].expression, cvs.body_val[i], 0);
    }
    if (every && cvs.nolimit_on) eg_wallet_limit(1);
    if (cv.cs_auto >= 0 && menu_get(PG_CV_STORY, cv.cs_auto) && now - cvs.cs_at >= 500) {
        cvs.cs_at = now;
        eg_skip_cutscenes();
    }
    if (every && cvs.cs_open_on) eg_opening(1);
    if (every && cvs.day_want) { /* the game sets its own speed at times: hold the chosen one */
        int64_t v = eg_clock(0);
        if (v > 0 && (uint32_t)v != cvs.day_want) cvs.day_orig = (uint32_t)v, eg_clock(cvs.day_want);
    }
    if (menu_current_page() == PG_CV_MONEY && now - cvs.money_at >= 2000) {
        cvs.money_at = now;
        for (int i = 0; i < 4; i++) {
            if (cv.mo_bal[i] < 0) continue;
            int64_t v = eg_balance(i);
            char b[32];
            if (v == INT64_MIN) strcpy(b, "-");
            else _snprintf_s(b, sizeof b, _TRUNCATE, "$%lld", (long long)v);
            menu_set_info(PG_CV_MONEY, cv.mo_bal[i], b);
        }
    }
    /* Unlock all story places: a pass every 20 s, 40 places a tick (chiev-vi, after Open All Interiors) */
    if (cv.p_unlock >= 0 && menu_get(PG_CV_PLACES, cv.p_unlock) && (cvs.place_next || now >= cvs.place_at)) {
        int last = cvs.place_next + 40 < CVD_PLACES ? cvs.place_next + 40 : CVD_PLACES;
        for (int i = cvs.place_next; i < last; i++)
            nat_call(N_PLACE_UNAVAILABLE_4FE6, (uint64_t[2]){cvd_places[i], 0}, 2, NULL);
        cvs.place_next = last >= CVD_PLACES ? 0 : last;
        if (!cvs.place_next) cvs.place_at = now + 20000;
    }
    /* MetaPed items: one at a time, polled every 100 ms while the game streams it (22 polls) */
    if (cvs.qn && now - cvs.item_at >= 100) {
        cvs.item_at = now;
        int r = eg_item(ped, cvs.q[0].item, EG_DEFAULT_VARIATION, 1, cvs.q[0].stack);
        if (r == 2 && ++cvs.q_wait < 22) return;
        if (r != 1) {
            log_printf("chiev: MetaPed item %08x not fitted (%d)", cvs.q[0].item, r);
            if (cvs.qn == 1)
                _snprintf_s(cvs.q_done, sizeof cvs.q_done, _TRUNCATE, "%s",
                            r == 2 ? "The item didn't load in time: try again"
                            : r == 0 ? "That item isn't one of this character's"
                                     : "Not available here");
        }
        memmove(cvs.q, cvs.q + 1, sizeof cvs.q[0] * (size_t)(cvs.qn - 1));
        cvs.qn--, cvs.q_wait = 0;
        if (!cvs.qn) menu_note(cvs.q_done);
    }
}

static int cv_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (cv_engine_event(ped, e, note, n)) return 1;
    nat_ref none = {0, 0};
    if (e->page == PG_CV_PLAYER) {
        if (e->row == cv.handsup) cv_hands_up(ped, 15000, none), strcpy(note, "Hands up");
        else if (e->row == cv.cower) nat_call(N_TASK_COWER, (uint64_t[6]){ped.a, ped.b, 10000, 0, 0, 0}, 6, NULL), strcpy(note, "Cowering");
        else if (e->row == cv.stop) nat_call(N_CLEAR_PED_TASKS, (uint64_t[4]){ped.a, ped.b, 1, 1}, 4, NULL);
        else if (e->row == cv.scenario) cv_scenario(ped);
        else if (e->row == cv.skydive) cv_skydive(ped);
        else if (e->row == cv.shockwave) cv_push_away(ped, 44.0f, 26.0f, 26.0f * 0.45f, 16);
        else if (e->row == cv.wet && !e->value) ped_only(N_CLEAR_PED_WETNESS, ped);
        else if (e->row == cv.sixstar) {
            set_max_wanted(6);
            raise_wanted(ped, 6);
            strcpy(note, "Six stars");
        } else if (e->row == cv.bullet && !e->value && cvs.bullet_on) {
            cvs.bullet_on = 0;
            cv_time_scale_back();
        }
        return 1;
    }
    if (e->page == PG_CV_CROWD) {
        if (e->row == cv.cuff) {
            cv_release();
            nat_ref p = cv_nearest_person(ped, 14.0f);
            if (!p.a) {
                strcpy(note, "No living person within 14 m");
                return 1;
            }
            cvs.cuffed = p;
            cv_hands_up(p, 60000, ped);
            nat_call(N_SET_ENABLE_HANDCUFFS, (uint64_t[4]){p.a, p.b, 1, 1}, 4, NULL);
            nat_call(N_SET_ENABLE_BOUND_ANKLES, (uint64_t[3]){p.a, p.b, 1}, 3, NULL);
            nat_call(N_FREEZE_ENTITY_POSITION, (uint64_t[3]){p.a, p.b, 1}, 3, NULL);
            strcpy(note, "Handcuffed");
        } else if (e->row == cv.uncuff) {
            strcpy(note, cvs.cuffed.a ? "Released" : "Nobody is handcuffed");
            cv_release();
        } else if (e->row == cv.surrender) {
            nat_ref list[64];
            int cnt = nearby(ped, 0, list, 64), k = 0;
            for (int i = 0; i < cnt && k < 16; i++)
                if (!same(list[i], ped) && cv_alive_human(list[i])) cv_hands_up(list[i], 15000, ped), k++;
            _snprintf_s(note, n, _TRUNCATE, "%d surrendered", k);
        } else if (e->row == cv.n_handsup || e->row == cv.n_attack) {
            nat_ref p = cv_nearest_person(ped, 20.0f);
            if (!p.a) strcpy(note, "No living person within 20 m");
            else if (e->row == cv.n_handsup) cv_hands_up(p, 20000, ped);
            else {
                nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){p.a, p.b, ped.a, ped.b, 0, 16, 0, 0}, 8, NULL);
                nat_call(N_SET_PED_KEEP_TASK, (uint64_t[3]){p.a, p.b, 1}, 3, NULL);
            }
        } else if (e->row == cv.noboats && !e->value && cvs.boats_off) {
            cvs.boats_off = 0;
            nat_call(N_SET_RANDOM_BOATS, (uint64_t[1]){1}, 1, NULL);
        } else if (e->row == cv.notrains && !e->value && cvs.trains_off) {
            cvs.trains_off = 0;
            nat_call(N_SET_RANDOM_TRAINS, (uint64_t[1]){1}, 1, NULL);
        } else if (e->row == cv.radio) {
            nat_call(N_SKIP_RADIO_FORWARD, NULL, 0, NULL);
        }
        return 1;
    }
    if (e->page == PG_CV_WEAPON) {
        if (e->row == cv.keepdead) nat_call(N_SET_PED_DROPS_WEAPONS_WHEN_DEAD, (uint64_t[4]){ped.a, ped.b, 0, !e->value}, 4, NULL);
        else if (e->row == cv.hide && e->value) nat_call(N_HIDE_PED_WEAPONS, (uint64_t[4]){ped.a, ped.b, 2, 1}, 4, NULL);
        return 1;
    }
    if (e->page == PG_CV_VEHICLE) {
        if (e->row == cv.factory) cv_factory_version(ped, note, n);
        else if (e->row == cv.police_go) cv_police_spawn(note, n);
        else if (e->row == cv.sidejump && !cv_vehicle_kick(ped, 10.0f, 18.0f, 12.0f)) strcpy(note, "Get in a vehicle first");
        else if (e->row == cv.dash && !cv_vehicle_kick(ped, 36.0f, 0.0f, 1.5f)) strcpy(note, "Get in a vehicle first");
        else if (e->row == cv.train) cv_into_train(ped, note, n);
        return 1;
    }
    if (e->page == PG_CV_STORY) {
        if (e->row == cv.sw_char) {
            uint32_t me = cv_character();
            if (me != CV_JASON && me != CV_LUCIA) {
                strcpy(note, "Go back to Jason or Lucia first");
                return 1;
            }
            uint32_t to = me == CV_JASON ? CV_LUCIA : CV_JASON;
            uint64_t r = nat_call(N_VI_SWITCH_PLAYER_CHARACTER_ASYNC, (uint64_t[6]){to, 0, 0, 0, 0, 0}, 6, NULL);
            log_printf("chiev: story switch %08x -> %08x (answer %llx)", me, to, (unsigned long long)r);
            _snprintf_s(note, n, _TRUNCATE, "Switching to %s...", to == CV_JASON ? "Jason" : "Lucia");
        } else if (e->row == cv.take) {
            nat_ref o = cv_other_character(ped);
            if (!o.a) {
                strcpy(note, "No other character right now");
                return 1;
            }
            vec3 p = coords_of(ped), f = cv_flat_forward(ped);
            cvs.take = o;
            cvs.take_to = (vec3){p.x + f.x * 2.0f, p.y + f.y * 2.0f, p.z};
            cvs.take_heading = entity_heading(ped);
            cvs.take_tries = 0;
            cv_place_take();
            nat_call(N_SET_ENTITY_VISIBLE, (uint64_t[4]){o.a, o.b, 1, 0}, 4, NULL);
            cvs.take_at = GetTickCount64() + 150; /* never in the same tick as placing (chiev-vi: that closed the game once) */
            strcpy(note, "Bringing the other character...");
        } else if (e->row == cv.lookalike) {
            nat_ref o = cv_other_character(ped);
            if (!o.a) {
                strcpy(note, "No other character right now");
                return 1;
            }
            sq.look_model = model_of(o);
            cv_squad_queue(CV_LOOKALIKE, 1, 0);
            strcpy(note, "Spawning a look-alike of the other character...");
        } else if (e->row == cv.to_other) {
            nat_ref o = cv_other_character(ped);
            vec3 q = o.a ? coords_of(o) : (vec3){0, 0, 0};
            if (!o.a) strcpy(note, "No other character right now");
            else if (q.z > 2000.0f) strcpy(note, "The other character is parked off-world");
            else put_at(ped, (vec3){q.x + 1.0f, q.y, q.z});
        }
        return 1;
    }
    return 0;
}

static void cv_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    static ULONGLONG slow;
    int every = now - slow >= 1000;
    if (every) slow = now;
    cv_engine_tick(ped, now, every);
    if (cv.wet >= 0 && menu_get(PG_CV_PLAYER, cv.wet)) {
        ped_only(N_SET_PED_WETNESS_ENABLED_THIS_FRAME, ped);
        nat_call(N_SET_PED_WETNESS_HEIGHT, (uint64_t[3]){ped.a, ped.b, cv_f(2.0f)}, 3, NULL);
    }
    if (cv.bullet >= 0 && menu_get(PG_CV_PLAYER, cv.bullet)) {
        uint64_t idx = nat_call(N_GET_PLAYER_INDEX, NULL, 0, NULL);
        int aiming = (int)(nat_call(N_IS_PLAYER_FREE_AIMING, (uint64_t[1]){idx}, 1, NULL) & 1);
        if (aiming != cvs.bullet_on) {
            cvs.bullet_on = aiming;
            if (aiming) set_float(N_SET_TIME_SCALE, 0.35f);
            else cv_time_scale_back();
        }
    }
    if (every && cv.noboats >= 0 && menu_get(PG_CV_CROWD, cv.noboats)) {
        cvs.boats_off = 1;
        nat_call(N_SET_RANDOM_BOATS, (uint64_t[1]){0}, 1, NULL);
    }
    if (every && cv.notrains >= 0 && menu_get(PG_CV_CROWD, cv.notrains)) {
        cvs.trains_off = 1;
        nat_call(N_SET_RANDOM_TRAINS, (uint64_t[1]){0}, 1, NULL);
    }
    if (every && cv.hide >= 0 && menu_get(PG_CV_WEAPON, cv.hide))
        nat_call(N_HIDE_PED_WEAPONS, (uint64_t[4]){ped.a, ped.b, 2, 1}, 4, NULL);
    if (every && cv.keepdead >= 0 && menu_get(PG_CV_WEAPON, cv.keepdead))
        nat_call(N_SET_PED_DROPS_WEAPONS_WHEN_DEAD, (uint64_t[4]){ped.a, ped.b, 0, 0}, 4, NULL);
    /* Take control of the other character: bring them (a story script can pull them back; up to 6 times), then
     * hand control over (chiev-vi, after VISE 0.3.2). */
    if (cvs.take_at && now >= cvs.take_at) {
        cvs.take_at = 0;
        nat_ref o = cvs.take;
        if (exists(o)) {
            vec3 p = coords_of(o);
            float dx = p.x - cvs.take_to.x, dy = p.y - cvs.take_to.y, dz = p.z - cvs.take_to.z;
            if (dx * dx + dy * dy + dz * dz > 100.0f && ++cvs.take_tries <= 6) {
                cv_place_take();
                cvs.take_at = now + 100;
            } else {
                uint64_t idx = nat_call(N_GET_PLAYER_INDEX, NULL, 0, NULL);
                uint64_t r = nat_call(N_VI_CHANGE_PLAYER_PED, (uint64_t[6]){idx, o.a, o.b, 0, 0, 0}, 6, NULL);
                log_printf("chiev: take control of the other character -> %llu", (unsigned long long)(r & 1));
                cvs.take_check = now + 2000;
            }
        }
    }
    if (cvs.take_check && now >= cvs.take_check) {
        cvs.take_check = 0;
        uint32_t me = cv_character();
        menu_note(me == CV_JASON ? "Playing Jason" : me == CV_LUCIA ? "Playing Lucia" : "The game kept your character");
    }
}
