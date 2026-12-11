/* Part of features.c, compiled only through it: includes, page ids, rows (r, find_rows), natives wrappers, shared helpers. */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <math.h>
#include <intrin.h>
#include <string.h>
#include "core/larp.h"
#include "features/features.h"
#include "core/hook.h"
#include "ui/input.h"
#include "ui/ui.h"
#include "core/log.h"
#include "ui/menu.h"
#include "core/natives.h"
#include "data/model_data.h"
#include "data/spawn_data.h"
#include "data/page_data.h"
#include "data/preview_data.h"
#include "core/game.h"

enum {
    PG_PREVIEW = 0x04,
    PG_PREVIEW_SUB = 0x05,
    PG_TELEPORT = 0x0b,
    PG_MODELS = 0x12,
    PG_MODEL = 0x13,
    PG_NOTIFY = 0x15,
    PG_ESP = 0x1c,
    PG_WORLD = 0x1d,
    PG_WEATHER = 0x1e,
    PG_TIME = 0x20,
    PG_MISC = 0x21,
    PG_POSTFX = 0x22,
    PG_WATER = 0x24,
    PG_PLACE_CATS = 0x0c,
    PG_PLACE_LIST = 0x0d,
    PG_SECRET_CATS = 0x0e,
    PG_SECRET_LIST = 0x0f,
    PG_VEHICLE = 0x25,
    PG_SPAWN_CATS = 0x26,
    PG_SPAWN_LIST = 0x27,
    PG_PAINT = 0x2a,
    PG_WEAPON = 0x2e,
    PG_GIVE_CATS = 0x2f,
    PG_GIVE_LIST = 0x30,
    PG_SELF = 0x31,
    PG_STATS = 0x32,
    PG_WANTED = 0x33,
    PG_LAYOUT = 0x3c,
    PG_HOTKEYS = 0x3d,
    PG_OUTFIT_PRE = 0x3e,
    PG_ANIM = 0x3f,
    PG_BODYGUARD = 0x42,
    PG_FUN = 0x4e,
    PG_CLEAR = 0x56,
    PG_TP_VEH = 0x58,
    PG_TP_MOVE = 0x59,
    PG_SPAWN_OPT = 0x5a,
    PG_SPAWN_ENT = 0x5b,
    PG_REM_ENT = 0x5c,
    PG_EXTRAS = 0x5d,
    PG_ENT_SET = 0x5e,
    PG_VIEW = 0x60,
    PG_SCREENFX = 0x61,
    PG_CONS = 0x63,
    PG_CONS_FOOD = 0x66,
    PG_CONS_DRINKS = 0x67,
    PG_CONS_MED = 0x68,
    PG_CONS_OTHER = 0x6a,
    PG_STANCE = 0x6e,
    PG_ALIEN = 0xbe,
    PG_VIPATCH = 0xc0,
    PG_HEALTH = 0xcd,
    PG_MOVE = 0xce,
    PG_STEALTH = 0xcf,
    PG_POSSESS = 0xd0,
    PG_CHAOS = 0xd1,
    PG_NEARBY = 0xd2,
    PG_INSANITY = 0xd3,
    PG_WORLDSKY = 0xd4,
    PG_SOFTSWAP = 0xd5,
    PG_WEAP_INV = 0xdc,
    PG_AIMBOT = 0xdd,
    PG_BULLETS = 0xde,
    PG_FUNGUNS = 0xdf,
};

static uintptr_t game_base;

/* All 76 consumable item hashes from PS5 menu_embedded.elf (0x8af90):
 * 0..21 = Food (0x66), 22..58 = Drinks (0x67), 59..66 = Medical & armor (0x68), 67..75 = Other (0x6a). */
static const uint32_t cons_hashes[76] = {
    0x9323dac4u, 0xef98fd0eu, 0x9acf60dcu, 0x016f1802u, 0x306775f6u, 0x8c89f165u, 0x36e74621u, 0x590ff684u,
    0xc2af49a0u, 0xf3b3957bu, 0x1bfbee46u, 0xe4679774u, 0xa73aaf14u, 0xb8399391u, 0x835296ddu, 0x2beda44au,
    0xfb46c2fdu, 0xf7680b7au, 0x342c6fb4u, 0x5cfd3336u, 0x084e4017u, 0xb34b51f9u,
    0x9a004546u, 0xa3e67035u, 0xa8b4c17au, 0x1b00d542u, 0x367de062u, 0x644970a6u, 0xf6267653u, 0xbd76596eu,
    0x6ce9804cu, 0xa97b9828u, 0x0c6e5db4u, 0xaef4a2d2u, 0xe7db948fu, 0x1b91fbfbu, 0x5377ebc6u, 0x559c7b9fu,
    0x507f402du, 0xdd0ac33au, 0xeb2f2d22u, 0x08c43c79u, 0xf6f998e4u, 0x422829a1u, 0x980a7e5eu, 0xd36b5c2bu,
    0xf1141769u, 0x258b0101u, 0x24e8ffc5u, 0xb6332257u, 0xc16ec68au, 0x74d97430u, 0x3f9c09b6u, 0x140fb29au,
    0xaa685f49u, 0x40e3c482u, 0x69bc5388u, 0x2a91a3b2u, 0x2e232a99u,
    0xd2801c3fu, 0x5d2bdb2eu, 0x11b52f05u, 0x2d06662eu, 0x71368dcfu, 0x06210773u, 0x38586be1u, 0xa4d3299cu,
    0xbfd0c5c4u, 0x083e46a4u, 0x3c9c3511u, 0x2c9435b6u, 0xdbeca8c0u, 0xa1de5a95u, 0x86c4f67du, 0x98c9086du,
    0xa6d437afu,
};

/* The PS5 menu's weathers, in row order from "Sunny" (its table at
 * menu_embedded.elf 0x61ea0: label, joaat hash of the name). */
#define N_WEATHERS 14
static const struct {
    const char *name;
    uint32_t hash;
} weathers[N_WEATHERS] = {
    {"SUNNY", 0x614a1f91},   {"CLEAR", 0x36a83d84},        {"CLOUDS", 0x30fdaf5c}, {"OVERCAST", 0xbb898d2d},
    {"OVERCASTDARK", 0x19d4f1d9}, {"MISTY", 0x5974e8e5},   {"FOG", 0xd61bde01},    {"DRIZZLE", 0x995c7f44},
    {"SHOWER", 0xe72679d5},  {"RAIN", 0x54a69840},         {"THUNDER", 0xb677829f}, {"THUNDERSTORM", 0x7c1c4a13},
    {"HURRICANE", 0x320d0951}, {"SANDSTORM", 0xb17f6111},
};

static struct {
    int god, heal, armour, first_person;
    int wanted_info, police_info, set_stars, clear_wanted, never_wanted, freeze_wanted, police_ignore, max_wanted,
        police_diff;
    int sync_clock, console_time, hour, minute, freeze, plus_hour, minus_hour;
    int preset[7];
    int no_ragdoll, breath, suicide, stamina, clean, lock_sweat, sweat;
    int super_run, run_speed, slowmo;
    int ignore_me, invisible, alpha;
    int inf_ammo, no_reload, max_ammo, refill_clip;
    int natural, hold_weather, weather0;
    int inf_health, focus, super_jump, jump_height, noclip, noclip_speed, walls, undetectable, forcefield;
    int possess_radius, possess_nearest, possess_return, possess_hold;
    int v_repair, v_engine, v_flip, v_wash, v_god, v_nodamage, v_tyres, v_autoflip, v_lock, v_boost, v_dirt, v_lights,
        v_doors, v_alarm, v_kill, v_burst, v_destroy, v_explode;
    int v_nocontact, v_nitro, v_infnitro, v_jump, v_fly, v_flyspeed, v_nospeedcap, v_r2boost, v_stick, v_air, v_water,
        v_speedo, v_maxperf, v_neon;
    int tp_save, tp_load;
    int tp_near_veh, tp_near_min, tp_last_veh, tp_launch_veh;
    int tp_fwd, tp_fwd_dist, tp_up, tp_up_alt, tp_space, tp_fow;
    int blackout;
    int clr_radius, clr_veh, clr_peds, clr_animals, clr_objs, clr_go;
    int nb_radius, nb_kill_peds, nb_explode_peds, nb_sky_peds, nb_knock_peds, nb_fire_peds, nb_flee,
        nb_explode_vehs, nb_launch_vehs, nb_kill_eng, nb_burst_tyres, nb_alarms, nb_disco;
    int cons_amt, cons_spawn, cons_hand;
    int st_rel, st_rel_pts, st_lucia0, st_jason0;
    int pv_t1, pv_t2, pv_s1, pv_s2, pv_s3, pv_l1, pv_act, pv_info, pv_reset, pv_sub_t, pv_sub_d;
    int w_waves, w_clouds, wt_level, wt_look, wt_wave;
    int fn_drunk, fn_slowmo;
    int ch_chaos, ch_every, ch_ped, ch_light_aim, ch_light_storm;
    int in_launch, in_launch_loop, in_traffic, in_magnet, in_pinball, in_gore;
    int ws_nograv, ws_meteor, ws_fireworks, ws_money, ws_bh, ws_bh_str, ws_bh_aim;
    int al_clear, pf_clear;
    int ab_on, ab_silent, ab_mode, ab_at, ab_anim, ab_pol, ab_veh, ab_norecoil, ab_nosway;
    int bl_exp, bl_oneshot, bl_rapid;
    int fg_tp, fg_grav, fg_bh, fg_bh_str, fg_any, fg_spunch, fg_ppow, fg_epunch, fg_ohk;
    int ms_menutime, vw_fov, vw_rfov, vw_dcam, vw_fpveh;
    int sf_vig, sf_dof, sf_dark, sf_flare;
    int nt_help, nt_help10, nt_tick, nt_toast, nt_skinny, nt_spec, nt_banner, nt_central, nt_obj, nt_clear;
    int tp_wp, tp_autowp, tp_obj, tp_near_type;
    int an_play, an_rad, an_type, an_ftype, an_loop, an_blend, an_stop, an_sync;
    int ly_reset;
    int hk_on, hk_fp, hk_boost, hk_noclip, hk_god, hk_wp;
    int pt_col, pt_fin, pt_rb, pt_rbspd;
    int so_in, so_delprev, so_rand, so_cust, so_dellast;
    int re_last, re_all, re_anim, re_blips, es_freeze, es_map;
    int crimes_no_stars, v_notracker, v_notracker_nb;
    int bg_spawn, bg_del, bg_kill, bg_stop, bg_revive, bg_inv, bg_follow, bg_attack, bg_count, bg_weap, bg_form, bg_space;
    int st_add_cash, st_add_bank, st_rem_cash, st_rem_bank;
    int clone_self, clone_del;
    int ch_zombie, ch_zombies;
    int ex_cash, ex_bag, ex_animal, ex_spawn_an, ex_rain, ex_rain_max;
    int fg_shoot_veh, fg_shoot_ped, al_fly_ufo;
    int v_spawn_name, v_fuel_refill, v_fuel_inf, v_fuel_empty, v_max_nb, v_allparts, v_make_pv;
    int stn_reset;
    int wi_giveall, wi_putback, wi_remall, w_typename, ch_arm_nb, bg_give_w, bg_type_m, bg_type_w;
    int md_type, md_back, md_keepw, md_anim, md_lock;
    int nb_strip1, nb_strip_nb, nb_strip_all, al_cattle, al_back, of_naked;
    int se_obj, se_ped, vp_fp, vp_freecam;
    int esp_on, esp_pnames, esp_vnames, esp_snap, esp_box, esp_skel, esp_head, esp_csnap, esp_cbox, esp_cskel;
    int esp_thick, esp_animals, esp_dead, esp_onscreen, esp_dist, esp_lag;
    int esp_ohash; /* ESP "Object model hashes" (entity pool block) */
} r;

static const struct {
    const char *label;
    int hour;
} presets[7] = {{"Midnight 00:00", 0}, {"Dawn 05:00", 5},    {"Morning 08:00", 8}, {"Noon 12:00", 12},
                {"Afternoon 16:00", 16}, {"Sunset 19:00", 19}, {"Night 22:00", 22}};

static int find(int pg, const char *label) {
    int i = menu_row(pg, label);
    if (i < 0) log_printf("features: no row \"%s\" on page 0x%x", label, pg);
    else menu_mark_live(pg, i);
    return i;
}

/* A row the Xbox build doesn't act on yet (or whose old handler did the
 * wrong thing): looked up but left "not ported yet", so it sends no events. */
static int stub(int pg, const char *label) {
    int i = menu_row(pg, label);
    if (i < 0) log_printf("features: no row \"%s\" on page 0x%x", label, pg);
    return i;
}

/* ---- PS5 start values of rows (one table, applied at init) ----
 * menu_pages.h gives every row value 0. The PS5 starts these variables at
 * their .data values (read from the original PS5 menu: segment 0x9f000 at
 * file 0xa0000, each row's variable, never assigned in the menu's code),
 * so a slider sat at 0 below its minimum until the first key press moved
 * every unset slider to its minimum (Line thickness 1, not 2; Teleport up 200 m, not 1000 m ...). The signed Stance sliders
 * (PS5 0x1da030.., bss: 0) went to their minimum on that key press, and
 * vp_stance_tick, which acts on a change, then fitted "lower 30" etc. to the
 * car: they start at 0 here. Water level (0x1b9cc0, bss) likewise.
 * Layout (0x3c) and FOV (0x60) have their own (layout_defaults,
 * vx_find_rows). Also the ESP look rows, the option lists and the toggles
 * the PS5 starts other than 0. `skip`: rows after the first row with that
 * label. */
static void ps5_start_values(void) {
    static const struct {
        int pg;
        const char *label;
        int skip, value;
    } t[] = {
        {0x04, "Int slider", 0, 50},                /* DAT_0019fab8 (preview page) */
        {0x04, "Float slider", 0, 25},              /* DAT_0019fabc */
        {0x04, "Signed slider", 0, 0},              /* DAT_0019fac0 */
        {0x1c, "Line thickness (px)", 0, 2},        /* DAT_0019fa98 */
        {0x1c, "Max distance (m)", 0, 100},         /* DAT_0019f980 */
        {0x1c, "Lag compensation (frames)", 0, 10}, /* DAT_0019fa74 */
        {0x1c, "Snap lines", 0, 1},                 /* DAT_0019fa84 */
        {0x1c, "Box", 0, 1},                        /* DAT_0019fa88 */
        {0x1c, "Skeleton", 0, 1},                   /* DAT_0019fa90 */
        {0x1c, "Head circle", 0, 1},                /* DAT_0019fa94 */
        {0x1c, "Box colour", 0, 1},                 /* DAT_0019fa8c: Red */
        {0x1c, "Only NPCs on screen", 0, 1},        /* DAT_0019fa80 */
        {0x24, "Water level (m)", 0, 0},            /* DAT_001b9cc0 (bss) */
        {0x25, "Flying top speed", 0, 200},         /* DAT_0019fad8 */
        {0x2a, "Colour", 1, 20},                    /* DAT_0019f988 (row 0 is the heading) */
        {0x2a, "Rainbow speed", 0, 3},              /* DAT_0019f990 */
        {0x32, "Add cash", 0, 2},                   /* DAT_0019f6c0: $100,000 (one variable for the four) */
        {0x32, "Add bank", 0, 2},
        {0x32, "Remove cash", 0, 2},
        {0x32, "Remove bank", 0, 2},
        {0x3e, "Slot", 0, 1},                       /* DAT_0019f014 */
        {0x3f, "Radius (m)", 0, 15},                /* DAT_0019fa70 */
        {0x42, "Count", 0, 2},                      /* DAT_0019f904 */
        {0x42, "Spacing (m)", 0, 2},                /* DAT_0019f958 */
        {0x56, "Radius (m)", 0, 50},                /* DAT_0019f970 */
        {0x56, "Vehicles", 0, 1},                   /* DAT_0019f968 */
        {0x56, "Peds", 0, 1},                       /* DAT_0019f96c */
        {0x59, "Forward distance (m)", 0, 25},      /* DAT_0019f00c */
        {0x59, "Teleport up altitude (m)", 0, 1000}, /* DAT_0019f974 */
        {0x5d, "Cash in bag", 0, 10000},            /* DAT_0019f144 */
        {0x5d, "Rain max count", 0, 16},            /* DAT_0019f148 */
        {0x63, "Amount", 0, 1},                     /* DAT_0019f6e0 */
        {0x6e, "Ride height", 0, 0},                /* DAT_001da030.. (bss): all 18 stance sliders */
        {0x6e, "Ride height front", 0, 0},
        {0x6e, "Ride height rear", 0, 0},
        {0x6e, "Camber", 0, 0},
        {0x6e, "Camber front", 0, 0},
        {0x6e, "Camber rear", 0, 0},
        {0x6e, "Track width", 0, 0},
        {0x6e, "Track width front", 0, 0},
        {0x6e, "Track width rear", 0, 0},
        {0x6e, "Rim size", 0, 0},
        {0x6e, "Rim size front", 0, 0},
        {0x6e, "Rim size rear", 0, 0},
        {0x6e, "Wheel size", 0, 0},
        {0x6e, "Wheel size front", 0, 0},
        {0x6e, "Wheel size rear", 0, 0},
        {0x6e, "Wheel width", 0, 0},
        {0x6e, "Wheel width front", 0, 0},
        {0x6e, "Wheel width rear", 0, 0},
        {0xce, "Jump height", 0, 5},                /* DAT_0019f6d0 */
        {0xce, "Run speed", 0, 1},                  /* DAT_0019f6cc: x3 */
        {0xce, "No clip speed", 0, 1},              /* DAT_0019f960: Normal */
        {0xd0, "Possess radius (m)", 0, 150},       /* DAT_0019f95c */
        {0xd1, "Chaos every (s)", 0, 20},           /* DAT_0019f978 */
        {0xd1, "Zombie mode", 1, 10},               /* DAT_0019f97c "Zombies" (row 7 is a heading of that name) */
        {0xd2, "Nearby radius (m)", 0, 40},         /* DAT_0019f018 */
        {0xd4, "Black hole strength", 0, 5},        /* DAT_0019fa1c */
        {0xdf, "Black hole strength", 0, 5},        /* DAT_0019fa1c */
        {0xdf, "Punch power", 0, 3},                /* DAT_0019fa20 */
        /* toggles / lists the PS5 starts on (self-tests that need them off
         * set them and selftest_tick puts them back after each test) */
        {0x13, "Animal attack (R2)", 0, 1},         /* DAT_0019f8fc */
        {0x1e, "Hold the picked weather", 0, 1},    /* DAT_0019f0a4 */
        {0x25, "Remove tracker (no police)", 0, 1}, /* DAT_0019fa10: notracker_tick */
        {0x5a, "Delete previous spawn", 0, 1},      /* DAT_0019f0f8 */
        {0x5e, "Show spawned on map", 0, 1},        /* DAT_0019f6a0 */
        {0x42, "Invincible", 0, 1},                 /* DAT_0019f908 */
        {0x42, "Follow me", 0, 1},                  /* DAT_0019f90c */
        {0x42, "Attack my target", 0, 1},           /* DAT_0019f94c */
        {0x42, "Weapon", 0, 4},                     /* DAT_0019f900: Duke 556 */
        {0xdd, "Target animals", 0, 1},             /* DAT_0019f6d4 */
        {0xdd, "Target police", 0, 1},              /* DAT_0019f6dc */
        {0xdd, "Target people in vehicles", 0, 1},  /* DAT_0019f6d8 */
    };
    int n = 0;
    for (int i = 0; i < (int)(sizeof t / sizeof t[0]); i++) {
        int row = menu_row(t[i].pg, t[i].label);
        if (row < 0) {
            log_printf("features: start values: no row \"%s\" on page 0x%x", t[i].label, t[i].pg);
            continue;
        }
        menu_set_default(t[i].pg, row + t[i].skip, t[i].value);
        n++;
    }
    log_printf("features: start values: %d rows set to the PS5's", n);
}

static void populate_dynamic_pages(void);
static void vx_find_rows(void); /* View & Camera / Screen Effects / VI-Patches look rows */

static void find_rows(void) {
    r.god = find(PG_SELF, "God mode");
    r.heal = find(PG_SELF, "Full heal");
    r.armour = find(PG_SELF, "Refill armour");
    r.first_person = find(PG_SELF, "First person (on foot)");
    /* "Wanted level" is both an info row and a section heading: the info row comes first. */
    r.wanted_info = menu_row(PG_WANTED, "Wanted level");
    r.police_info = menu_row(PG_WANTED, "Police");
    r.set_stars = find(PG_WANTED, "Set wanted stars");
    r.clear_wanted = find(PG_WANTED, "Clear wanted level");
    r.never_wanted = find(PG_WANTED, "Never wanted");
    r.freeze_wanted = find(PG_WANTED, "Freeze wanted level");
    r.police_ignore = find(PG_WANTED, "Police ignore me");
    r.max_wanted = find(PG_WANTED, "Max wanted level");
    r.police_diff = find(PG_WANTED, "Police difficulty");
    r.sync_clock = find(PG_TIME, "Sync with console clock");
    r.console_time = menu_row(PG_TIME, "Console time");
    r.hour = find(PG_TIME, "Hour");
    r.minute = find(PG_TIME, "Minute");
    /* these follow the game clock; restoring them would rewind it */
    menu_no_save(PG_TIME, r.hour);
    menu_no_save(PG_TIME, r.minute);
    menu_no_save(PG_PREVIEW, -1); /* Preview: the menu's own widget demo */
    r.freeze = find(PG_TIME, "Freeze time");
    r.plus_hour = find(PG_TIME, "+1 hour");
    r.minus_hour = find(PG_TIME, "-1 hour");
    for (int i = 0; i < 7; i++) r.preset[i] = find(PG_TIME, presets[i].label);
    r.no_ragdoll = find(PG_HEALTH, "No ragdoll");
    r.breath = find(PG_HEALTH, "Infinite breath");
    r.suicide = find(PG_HEALTH, "Suicide");
    r.stamina = find(PG_HEALTH, "Infinite stamina");
    r.clean = find(PG_HEALTH, "Clean player");
    r.lock_sweat = find(PG_HEALTH, "Lock sweat");
    r.sweat = find(PG_HEALTH, "Sweat (%)");
    r.super_run = find(PG_MOVE, "Super run");
    r.run_speed = find(PG_MOVE, "Run speed");
    r.slowmo = find(PG_MOVE, "Slow motion");
    r.ignore_me = find(PG_STEALTH, "Everyone ignores you");
    /* "Invisible" is a section heading first, then the toggle. */
    r.invisible = menu_row(PG_STEALTH, "Invisible alpha (%)") - 1;
    if (r.invisible >= 0) menu_mark_live(PG_STEALTH, r.invisible);
    r.alpha = find(PG_STEALTH, "Invisible alpha (%)");
    r.inf_ammo = find(PG_WEAPON, "Infinite ammo");
    r.no_reload = find(PG_WEAPON, "No reload");
    r.max_ammo = find(PG_WEAPON, "Max ammo");
    r.refill_clip = find(PG_WEAPON, "Refill clip");
    r.natural = find(PG_WEATHER, "Natural weather");
    r.hold_weather = find(PG_WEATHER, "Hold the picked weather");
    r.weather0 = find(PG_WEATHER, "Sunny");
    if (r.weather0 >= 0)
        for (int i = 1; i < N_WEATHERS; i++) menu_mark_live(PG_WEATHER, r.weather0 + i);
    r.inf_health = find(PG_HEALTH, "Infinite health (ragdoll)");
    r.focus = find(PG_HEALTH, "Infinite focus");
    r.super_jump = find(PG_MOVE, "Super jump");
    r.jump_height = find(PG_MOVE, "Jump height");
    r.noclip = find(PG_MOVE, "No clip (L1/R1 down/up, L3 fast)");
    r.noclip_speed = find(PG_MOVE, "No clip speed");
    r.walls = find(PG_MOVE, "Walk through walls");
    r.undetectable = find(PG_STEALTH, "Undetectable (NPCs and police can't see you)");
    r.forcefield = find(PG_POSSESS, "Forcefield");
    r.possess_radius = find(PG_POSSESS, "Possess radius (m)");
    r.possess_nearest = find(PG_POSSESS, "Possess nearest ped");
    r.possess_return = find(PG_POSSESS, "Return to my character");
    r.possess_hold = find(PG_POSSESS, "Hold Square to possess");
    r.v_repair = find(PG_VEHICLE, "Repair vehicle");
    r.v_engine = find(PG_VEHICLE, "Fix engine");
    r.v_flip = find(PG_VEHICLE, "Flip upright");
    r.v_wash = find(PG_VEHICLE, "Wash");
    r.v_god = find(PG_VEHICLE, "God mode");
    r.v_nodamage = find(PG_VEHICLE, "No visual damage");
    r.v_tyres = find(PG_VEHICLE, "Bulletproof tyres");
    r.v_autoflip = find(PG_VEHICLE, "Auto flip");
    r.v_lock = find(PG_VEHICLE, "Lock doors");
    r.v_boost = find(PG_VEHICLE, "Boost now");
    r.v_dirt = find(PG_VEHICLE, "Dirt (%)");
    r.v_lights = find(PG_VEHICLE, "Lights");
    r.v_doors = find(PG_VEHICLE, "Open doors");
    r.v_alarm = find(PG_VEHICLE, "Alarm");
    r.v_kill = find(PG_VEHICLE, "Kill engine");
    r.v_burst = find(PG_VEHICLE, "Burst tyres");
    r.v_destroy = find(PG_VEHICLE, "Destroy body");
    r.v_explode = find(PG_VEHICLE, "Explode vehicle");
    r.tp_save = find(PG_TELEPORT, "Save current position");
    r.tp_load = find(PG_TELEPORT, "Teleport to saved position");
    r.tp_near_veh = find(PG_TP_VEH, "Nearest vehicle");
    r.tp_near_min = find(PG_TP_VEH, "Nearest: not closer than (m)");
    r.tp_last_veh = find(PG_TP_VEH, "Last used vehicle");
    r.tp_launch_veh = find(PG_TP_VEH, "Launch vehicle up");
    r.tp_fwd = find(PG_TP_MOVE, "Teleport forward");
    r.tp_fwd_dist = find(PG_TP_MOVE, "Forward distance (m)");
    r.tp_up = find(PG_TP_MOVE, "Teleport up");
    r.tp_up_alt = find(PG_TP_MOVE, "Teleport up altitude (m)");
    r.tp_space = find(PG_TP_MOVE, "Teleport to space (4 km)");
    r.tp_fow = find(PG_TP_MOVE, "Reveal map (fog of war)");
    r.blackout = find(PG_WORLD, "Blackout");
    r.clr_radius = find(PG_CLEAR, "Radius (m)");
    r.clr_veh = find(PG_CLEAR, "Vehicles");
    r.clr_peds = find(PG_CLEAR, "Peds");
    r.clr_animals = find(PG_CLEAR, "Animals");
    r.clr_objs = find(PG_CLEAR, "Objects"); /* entity pool block */
    r.clr_go = find(PG_CLEAR, "Clear area");
    r.nb_radius = find(PG_NEARBY, "Nearby radius (m)");
    r.nb_kill_peds = find(PG_NEARBY, "Kill nearby peds");
    r.nb_explode_peds = find(PG_NEARBY, "Explode nearby peds");
    r.nb_sky_peds = find(PG_NEARBY, "Nearby peds into the sky");
    r.nb_knock_peds = find(PG_NEARBY, "Knock down nearby peds");
    r.nb_fire_peds = find(PG_NEARBY, "Set nearby peds on fire");
    r.nb_flee = find(PG_NEARBY, "Everyone flees");
    r.nb_explode_vehs = find(PG_NEARBY, "Explode nearby vehicles");
    r.nb_launch_vehs = find(PG_NEARBY, "Launch nearby vehicles");
    r.nb_kill_eng = find(PG_NEARBY, "Kill nearby engines");
    r.nb_burst_tyres = find(PG_NEARBY, "Burst nearby tyres");
    r.nb_alarms = find(PG_NEARBY, "Set off car alarms");
    r.nb_disco = find(PG_NEARBY, "Disco lights");
    r.v_nocontact = find(PG_VEHICLE, "No contact (pass through cars)");
    r.v_nitro = find(PG_VEHICLE, "Nitro (fire with L3)");
    r.v_infnitro = find(PG_VEHICLE, "Infinite nitro");
    r.v_jump = find(PG_VEHICLE, "Jump (L3)");
    r.v_fly = find(PG_VEHICLE, "Flying car (R1 up, R1 twice glides down)");
    r.v_flyspeed = find(PG_VEHICLE, "Flying top speed");
    r.v_nospeedcap = find(PG_VEHICLE, "No speed cap (over 335 mph)");
    r.v_r2boost = find(PG_VEHICLE, "R2 boost to (km/h, 0 = off)");
    r.v_stick = find(PG_VEHICLE, "Stick to ground");
    r.v_air = find(PG_VEHICLE, "Drive in air");
    r.v_water = find(PG_VEHICLE, "Drive on water");
    r.v_speedo = find(PG_VEHICLE, "Speedometer");
    r.v_maxperf = find(PG_VEHICLE, "Max performance");
    r.v_neon = find(PG_VEHICLE, "Neon underglow");
    r.cons_amt = find(PG_CONS, "Amount");
    r.cons_spawn = find(PG_CONS, "Spawn to"); /* cs_give */
    r.cons_hand = find(PG_CONS, "Hand");      /* cs_use / carry */
    /* Food / Drinks / Medical / Other (0x66-0x6a) give through the game's
     * inventory like the PS5 (game_3afc1e0 = Xbox image+0x2ec47e0, see
     * inv_give), then the PS5's use step / carry (cs_give, cs_tick). */
    r.st_rel = find(PG_STATS, "Relationship");
    r.st_rel_pts = find(PG_STATS, "Relationship points");
    r.st_lucia0 = menu_row(PG_STATS, "Lucia") + 1;
    r.st_jason0 = menu_row(PG_STATS, "Jason") + 1;
    if (r.st_lucia0 > 0) for (int i = 0; i < 7; i++) menu_mark_live(PG_STATS, r.st_lucia0 + i);
    if (r.st_jason0 > 0) for (int i = 0; i < 7; i++) menu_mark_live(PG_STATS, r.st_jason0 + i);
    r.pv_t1 = find(PG_PREVIEW, "Toggle");
    r.pv_t2 = find(PG_PREVIEW, "Toggle (on by default)");
    r.pv_s1 = find(PG_PREVIEW, "Int slider");
    r.pv_s2 = find(PG_PREVIEW, "Float slider");
    r.pv_s3 = find(PG_PREVIEW, "Signed slider");
    r.pv_l1 = find(PG_PREVIEW, "List");
    r.pv_act = find(PG_PREVIEW, "Action (plays a sound)");
    r.pv_info = menu_row(PG_PREVIEW, "Info");
    r.pv_reset = find(PG_PREVIEW, "Reset preview values");
    r.pv_sub_t = find(PG_PREVIEW_SUB, "Nested toggle");
    r.pv_sub_d = menu_row(PG_PREVIEW_SUB, "Depth");
    r.w_waves = find(PG_WEATHER, "Waves & wind");
    r.w_clouds = find(PG_WEATHER, "Clouds");
    r.wt_level = find(PG_WATER, "Water level (m)"); /* water block */
    r.wt_look = find(PG_WATER, "Water look"); /* water block */
    r.wt_wave = find(PG_WATER, "Wave height");
    r.fn_drunk = find(PG_FUN, "Drunk mode");
    r.fn_slowmo = find(PG_FUN, "Slow motion");
    r.ch_chaos = find(PG_CHAOS, "Chaos mode");
    r.ch_every = find(PG_CHAOS, "Chaos every (s)");
    r.ch_ped = find(PG_CHAOS, "Ped chaos");
    r.ch_light_aim = find(PG_CHAOS, "Lightning strike (aim)");
    r.ch_light_storm = find(PG_CHAOS, "Lightning storm");
    r.in_launch = find(PG_INSANITY, "Launch everything into the sky");
    r.in_launch_loop = find(PG_INSANITY, "Launch everything (loop)");
    r.in_traffic = find(PG_INSANITY, "Crazy traffic");
    r.in_magnet = find(PG_INSANITY, "Magnet mode");
    r.in_pinball = find(PG_INSANITY, "Pinball mode");
    r.in_gore = find(PG_INSANITY, "Blood & gore"); /* blood & gore block */
    r.ws_nograv = find(PG_WORLDSKY, "No gravity (nearby)");
    r.ws_meteor = find(PG_WORLDSKY, "Meteor shower");
    r.ws_fireworks = find(PG_WORLDSKY, "Fireworks");
    r.ws_money = find(PG_WORLDSKY, "Money rain"); /* cash bags, cb_tick */
    r.ws_bh = menu_row(PG_WORLDSKY, "Black hole strength") - 1;
    if (r.ws_bh >= 0) menu_mark_live(PG_WORLDSKY, r.ws_bh);
    r.ws_bh_str = find(PG_WORLDSKY, "Black hole strength");
    r.ws_bh_aim = find(PG_WORLDSKY, "Black hole follows aim");
    r.al_clear = find(PG_ALIEN, "Clear effect");
    r.pf_clear = find(PG_POSTFX, "Clear effect");
    r.ab_on = find(PG_AIMBOT, "Aimbot (hold L2)");
    r.ab_silent = find(PG_AIMBOT, "Silent aim");
    r.ab_mode = find(PG_AIMBOT, "Silent aim mode");
    r.ab_at = find(PG_AIMBOT, "Aim at");
    r.ab_anim = find(PG_AIMBOT, "Target animals");
    r.ab_pol = find(PG_AIMBOT, "Target police");
    r.ab_veh = find(PG_AIMBOT, "Target people in vehicles");
    r.ab_norecoil = find(PG_AIMBOT, "No recoil");
    r.ab_nosway = find(PG_AIMBOT, "No sway");
    r.bl_exp = find(PG_BULLETS, "Explosive bullets");
    r.bl_oneshot = find(PG_BULLETS, "One shot kill");
    r.bl_rapid = find(PG_BULLETS, "Rapid fire (hold R2)");
    r.fg_tp = find(PG_FUNGUNS, "Teleport gun");
    r.fg_grav = find(PG_FUNGUNS, "Gravity gun (hold R2)");
    r.fg_bh = find(PG_FUNGUNS, "Black hole");
    r.fg_bh_str = find(PG_FUNGUNS, "Black hole strength");
    r.fg_any = find(PG_FUNGUNS, "Shoot anywhere");
    r.fg_spunch = find(PG_FUNGUNS, "Super punch");
    r.fg_ppow = find(PG_FUNGUNS, "Punch power");
    r.fg_epunch = find(PG_FUNGUNS, "Explosive punch");
    r.fg_ohk = find(PG_FUNGUNS, "One hit kill (melee)");
    r.ms_menutime = find(PG_MISC, "Time while menu is open");
    r.vw_fov = stub(PG_VIEW, "FOV (50 = game)");
    r.vw_rfov = stub(PG_VIEW, "Reset FOV");
    r.vw_dcam = stub(PG_VIEW, "Driving camera");
    r.vw_fpveh = stub(PG_VIEW, "First person in vehicles (?)");
    r.sf_vig = stub(PG_SCREENFX, "No vignette");
    r.sf_dof = stub(PG_SCREENFX, "No depth of field");
    r.sf_dark = stub(PG_SCREENFX, "No dark edges");
    r.sf_flare = stub(PG_SCREENFX, "No lens flare");
    r.nt_help = find(PG_NOTIFY, "Help text");
    r.nt_help10 = find(PG_NOTIFY, "Help text, timed 10 s");
    r.nt_tick = find(PG_NOTIFY, "Ticker");
    r.nt_toast = find(PG_NOTIFY, "Toast");
    r.nt_skinny = find(PG_NOTIFY, "Toast, skinny");
    r.nt_spec = find(PG_NOTIFY, "Toast, special");
    r.nt_banner = find(PG_NOTIFY, "Game update banner");
    r.nt_central = find(PG_NOTIFY, "Central message");
    r.nt_obj = find(PG_NOTIFY, "Objective text");
    r.nt_clear = find(PG_NOTIFY, "Clear help and objective");
    r.tp_wp = find(PG_TELEPORT, "Teleport to waypoint");
    r.tp_autowp = find(PG_TELEPORT, "Auto teleport to waypoint");
    r.tp_obj = find(PG_TELEPORT, "Teleport to objective");
    r.tp_near_type = find(PG_TP_VEH, "Nearest: type");
    r.an_play = find(PG_ANIM, "Play on");
    r.an_rad = find(PG_ANIM, "Radius (m)");
    r.an_type = find(PG_ANIM, "Type animation (dict clip)");
    r.an_ftype = find(PG_ANIM, "Type facial animation (dict clip)");
    r.an_loop = find(PG_ANIM, "Loop");
    r.an_blend = find(PG_ANIM, "Blend (smooth loop)");
    r.an_stop = find(PG_ANIM, "Stop animation");
    r.an_sync = stub(PG_ANIM, "Sync with partner (?)");
    r.ly_reset = find(PG_LAYOUT, "Reset layout");
    r.hk_on = find(PG_HOTKEYS, "Hotkeys (R3 + button)");
    r.hk_fp = find(PG_HOTKEYS, "First person");
    r.hk_boost = find(PG_HOTKEYS, "Vehicle boost");
    r.hk_noclip = find(PG_HOTKEYS, "No clip");
    r.hk_god = find(PG_HOTKEYS, "God mode");
    r.hk_wp = find(PG_HOTKEYS, "Teleport to waypoint");
    r.pt_col = stub(PG_PAINT, "Finish") - 1; /* "Colour", no handler yet */
    r.pt_fin = stub(PG_PAINT, "Finish");
    r.pt_rb = stub(PG_PAINT, "Rainbow paint");
    r.pt_rbspd = stub(PG_PAINT, "Rainbow speed");
    r.so_in = find(PG_SPAWN_OPT, "Spawn inside");
    r.so_delprev = find(PG_SPAWN_OPT, "Delete previous spawn");
    r.so_rand = stub(PG_SPAWN_OPT, "Random style");
    r.so_cust = stub(PG_SPAWN_OPT, "Spawn customized");
    r.so_dellast = find(PG_SPAWN_OPT, "Delete last spawned");
    menu_set(PG_SPAWN_OPT, r.so_in, 1); /* the port always seated you before the row was live */
    /* PS5 defaults (0x19fadc..): Hotkeys Off; First person R3 + Triangle,
     * Vehicle boost R3 + Up, No clip R3 + Left, God mode R3 + Down,
     * Teleport to waypoint R3 + Square. */
    menu_set(PG_HOTKEYS, r.hk_on, 1);
    menu_set(PG_HOTKEYS, r.hk_fp, 5);
    menu_set(PG_HOTKEYS, r.hk_boost, 0);
    menu_set(PG_HOTKEYS, r.hk_noclip, 2);
    menu_set(PG_HOTKEYS, r.hk_god, 1);
    menu_set(PG_HOTKEYS, r.hk_wp, 4);
    r.re_last = find(PG_REM_ENT, "Delete last object");
    r.re_all = find(PG_REM_ENT, "Delete all objects");
    r.re_anim = find(PG_REM_ENT, "Delete spawned animals");
    r.re_blips = find(PG_REM_ENT, "Remove leftover map icons (50 m)");
    r.es_freeze = find(PG_ENT_SET, "Freeze spawned objects");
    r.es_map = find(PG_ENT_SET, "Show spawned on map");
    r.crimes_no_stars = find(PG_WANTED, "Crimes add no stars");
    r.v_notracker = find(PG_VEHICLE, "Remove tracker (no police)");
    r.v_notracker_nb = find(PG_VEHICLE, "Remove trackers on nearby cars");
    r.bg_del = find(PG_BODYGUARD, "Delete all bodyguards");
    r.bg_kill = find(PG_BODYGUARD, "Kill all bodyguards");
    r.bg_stop = find(PG_BODYGUARD, "Stop animation");
    r.bg_revive = find(PG_BODYGUARD, "Revive dead ped next to me");
    r.bg_inv = find(PG_BODYGUARD, "Invincible");
    r.bg_follow = find(PG_BODYGUARD, "Follow me");
    r.bg_attack = find(PG_BODYGUARD, "Attack my target");
    r.bg_count = find(PG_BODYGUARD, "Count");
    r.bg_weap = find(PG_BODYGUARD, "Weapon");
    r.bg_form = find(PG_BODYGUARD, "Formation");
    r.bg_space = find(PG_BODYGUARD, "Spacing (m)");
    r.bg_spawn = find(PG_BODYGUARD, "Spawn bodyguard(s)");
    r.st_add_cash = find(PG_STATS, "Add cash");
    r.st_add_bank = find(PG_STATS, "Add bank");
    r.st_rem_cash = find(PG_STATS, "Remove cash");
    r.st_rem_bank = find(PG_STATS, "Remove bank");
    r.clone_self = find(PG_POSSESS, "Clone yourself");
    r.clone_del = find(PG_POSSESS, "Delete clones");
    r.ch_zombie = find(PG_CHAOS, "Zombie mode");
    r.ch_zombies = find(PG_CHAOS, "Zombie mode") + 1;
    if (r.ch_zombies > 0) menu_mark_live(PG_CHAOS, r.ch_zombies);
    r.ex_cash = find(PG_EXTRAS, "Cash in bag");    /* cash bags, cb_event */
    r.ex_bag = find(PG_EXTRAS, "Drop stash bag"); /* cash bags, cb_event */
    r.ex_animal = find(PG_EXTRAS, "Animal");
    r.ex_spawn_an = find(PG_EXTRAS, "Spawn animal");
    r.ex_rain = find(PG_EXTRAS, "Raining animals");
    r.ex_rain_max = find(PG_EXTRAS, "Rain max count");
    r.fg_shoot_veh = find(PG_FUNGUNS, "Shoot vehicles");
    r.fg_shoot_ped = find(PG_FUNGUNS, "Shoot peds");
    r.al_fly_ufo = find(PG_ALIEN, "Fly UFO"); /* Fly UFO block */
    r.v_spawn_name = find(PG_VEHICLE, "Spawn by name (type it)");
    r.v_fuel_refill = find(PG_VEHICLE, "Refill fuel & charger");
    r.v_fuel_inf = find(PG_VEHICLE, "Infinite fuel");
    r.v_fuel_empty = find(PG_VEHICLE, "Empty fuel");
    r.v_max_nb = stub(PG_VEHICLE, "Max out nearby cars (chrome)");
    r.v_allparts = stub(PG_VEHICLE, "All parts (modded)");
    r.v_make_pv = find(PG_VEHICLE, "Make personal vehicle");
    r.stn_reset = find(PG_STANCE, "Reset to stock");
    r.wi_giveall = find(PG_WEAP_INV, "Give all weapons");
    r.wi_putback = find(PG_WEAP_INV, "Put moved weapons back");
    r.wi_remall = find(PG_WEAP_INV, "Remove all weapons (reset owned)");
    r.w_typename = find(PG_WEAPON, "Type weapon name");
    r.ch_arm_nb = find(PG_CHAOS, "Arm nearby peds");
    r.bg_give_w = find(PG_BODYGUARD, "Give weapon to guards");
    r.bg_type_m = find(PG_BODYGUARD, "Type model name");
    r.bg_type_w = find(PG_BODYGUARD, "Type weapon name for guards");
    r.md_type = find(PG_MODEL, "Type model name");
    {
        /* keyboard rows: selecting one starts typing (menu_set_text_row) */
        const int tp[][2] = {{PG_MODEL, r.md_type}, {PG_BODYGUARD, r.bg_type_m}, {PG_BODYGUARD, r.bg_type_w},
                             {PG_WEAPON, r.w_typename}, {PG_VEHICLE, r.v_spawn_name},
                             {PG_ANIM, r.an_type},  {PG_ANIM, r.an_ftype}};
        for (size_t i = 0; i < sizeof tp / sizeof *tp; i++)
            if (tp[i][1] >= 0) menu_set_text_row(tp[i][0], tp[i][1]);
    }
    r.md_back = find(PG_MODEL, "Back to my character");
    r.md_keepw = find(PG_MODEL, "Keep weapons on model change");
    r.md_anim = stub(PG_MODEL, "Animal attack (R2)");
    r.md_lock = stub(PG_MODEL, "Lock outfit");
    r.nb_strip1 = find(PG_NEARBY, "Strip nearest ped (30 m)");
    r.nb_strip_nb = find(PG_NEARBY, "Strip nearby peds");
    r.nb_strip_all = find(PG_NEARBY, "Strip everyone (loop)");
    r.of_naked = find(PG_OUTFIT_PRE, "Naked (take off all clothes)");
    r.al_cattle = find(PG_ALIEN, "Ufo Abduction Cattle");
    r.al_back = find(PG_ALIEN, "Back to my character");
    r.se_obj = find(PG_SPAWN_ENT, "Type object name");
    r.se_ped = find(PG_SPAWN_ENT, "Type ped / animal name");
    if (r.se_obj >= 0) menu_set_text_row(PG_SPAWN_ENT, r.se_obj);
    if (r.se_ped >= 0) menu_set_text_row(PG_SPAWN_ENT, r.se_ped);
    r.vp_fp = find(PG_VIPATCH, "First person");
    r.vp_freecam = find(PG_VIPATCH, "Freecam (R3 + Left)");
    vx_find_rows(); /* View & Camera, Screen Effects, VI-Patches look rows */
    r.esp_on = find(PG_ESP, "NPC ESP");
    r.esp_pnames = find(PG_ESP, "Ped model names");
    r.esp_vnames = find(PG_ESP, "Vehicle names");
    r.esp_ohash = find(PG_ESP, "Object model hashes"); /* entity pool block */
    r.esp_snap = find(PG_ESP, "Snap lines");
    r.esp_box = find(PG_ESP, "Box");
    r.esp_skel = find(PG_ESP, "Skeleton");
    r.esp_head = find(PG_ESP, "Head circle");
    r.esp_csnap = find(PG_ESP, "Snap line colour");
    r.esp_cbox = find(PG_ESP, "Box colour");
    r.esp_cskel = find(PG_ESP, "Skeleton colour");
    r.esp_thick = find(PG_ESP, "Line thickness (px)");
    r.esp_animals = find(PG_ESP, "Animals too");
    r.esp_dead = find(PG_ESP, "Dead NPCs too");
    r.esp_onscreen = find(PG_ESP, "Only NPCs on screen");
    r.esp_dist = find(PG_ESP, "Max distance (m)");
    stub(PG_ESP, "Anchor to the world"); /* PS5 binds its ESP draw-list entries to the world-marker buffer;
                                          * ours draws on the HUD movie (no draw entries): see XBOX_NOTES */
    r.esp_lag = find(PG_ESP, "Lag compensation (frames)");
    ps5_start_values(); /* PS5 .data start values of sliders and lists */
    populate_dynamic_pages();
}

/* --- natives with their argument layouts ---------------------------------- */

/* The last cell of the VI_*_ASYNC natives is the script type of the object
 * the game allocates for the task's result (0x192d3c0): a positive id is
 * looked up in the *calling script program's* type table, so 0 picked some
 * random script type whose size didn't fit what the task writes, and the
 * write ran over the next object's header in the script heap (the crash in
 * the heap sweep 0x558f170). A negative id (bit 31) is one of the game's
 * builtin types at 0xabc3cb0 (0x88 bytes each): 0x19 is a plain 128-byte
 * value type (no fields, no pointers), big enough for any result. */
#define ASYNC_RESULT_TYPE 0x80000019ull

static int ped_ok(nat_ref p) { return p.a != 0; }

static void set_invincible(nat_ref p, int on) {
    uint64_t a[3] = {p.a, p.b, (uint64_t)!!on};
    nat_call(N_SET_ENTITY_INVINCIBLE, a, 3, NULL);
}

static void full_heal(nat_ref p) {
    uint64_t a[7] = {p.a, p.b, 0};
    int max = (int)nat_call(N_GET_ENTITY_MAX_HEALTH, a, 3, NULL);
    if (max <= 0) return;
    /* entity, health, instigator entity (none), two flags */
    uint64_t s[7] = {p.a, p.b, (uint64_t)(uint32_t)max, 0, 0, 0, 0};
    nat_call(N_SET_ENTITY_HEALTH, s, 7, NULL);
    uint64_t b[2] = {p.a, p.b};
    nat_call(N_CLEAR_PED_BLOOD_DAMAGE, b, 2, NULL);
}

static int wanted_level(nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    return (int)nat_call(N_GET_PLAYER_WANTED_LEVEL, a, 2, NULL);
}

/* PS5 FUN_00142e21 (menu_main.c ~2715, state 2), run for the player and the
 * other protagonist:
 *   inc = 0xC6083B9E(ped, 0, 1)             the ped's police incident
 *   0xA69A47FF(ped, 0x11ca4541, 0, 0)
 *   0x26C0FED0(ped)
 *   CLEAR_PLAYER_WANTED_LEVEL(ped)
 *   end the incident: 0x2BEDDB95(inc, 0) true -> 0x9551F511(inc)
 *   (the PS5 also ends every other incident of the ped that is in state 1,
 *   walking the incident pool at 0xd174880; not mapped on Xbox)
 *   0x0E31A388(ped, 0)
 *   VI_RAISE_PLAYER_WANTED_LEVEL(ped, 0)    (FUN_00142f94: level 0)
 * CLEAR_PLAYER_WANTED_LEVEL alone left one star while the incident ran. */
static void raise_wanted(nat_ref p, int n);
static void clear_wanted_one(nat_ref p) {
    if (!p.a) return;
    int inc = (int)nat_call(N_WANTED_PLAYER_INCIDENT, (uint64_t[4]){p.a, p.b, 0, 1}, 4, NULL);
    nat_call(N_WANTED_CLEAR_STEP_A, (uint64_t[5]){p.a, p.b, 0x11ca4541u, 0, 0}, 5, NULL);
    nat_call(N_WANTED_CLEAR_STEP_B, (uint64_t[2]){p.a, p.b}, 2, NULL);
    nat_call(N_CLEAR_PLAYER_WANTED_LEVEL, (uint64_t[2]){p.a, p.b}, 2, NULL);
    if (inc != -1 && (nat_call(N_INCIDENT_IS_ACTIVE, (uint64_t[2]){(uint64_t)(int64_t)inc, 0}, 2, NULL) & 1))
        nat_call(N_INCIDENT_END, (uint64_t[1]){(uint64_t)(int64_t)inc}, 1, NULL);
    nat_call(N_WANTED_CLEAR_STEP_C, (uint64_t[3]){p.a, p.b, 0}, 3, NULL);
    raise_wanted(p, 0);
}

static void clear_wanted(nat_ref p) {
    clear_wanted_one(p);
    uint64_t sr[4] = {0};
    nat_call(N_VI_GET_SECONDARY_PLAYER_PED, NULL, 0, sr);
    nat_ref sec = {sr[0], sr[1]};
    if (sec.a && !(sec.a == p.a && sec.b == p.b) &&
        (nat_call(N_DOES_ENTITY_EXIST, (uint64_t[2]){sec.a, sec.b}, 2, NULL) & 1))
        clear_wanted_one(sec);
}

static void police_ignore(nat_ref p, int on) {
    uint64_t a[3] = {p.a, p.b, (uint64_t)!!on};
    nat_call(N_SET_POLICE_IGNORE_PLAYER, a, 3, NULL);
}

static void set_max_wanted(int n) {
    uint64_t a[1] = {(uint64_t)(uint32_t)n};
    nat_call(N_SET_MAX_WANTED_LEVEL, a, 1, NULL);
}

static void set_clock(int h, int m) {
    uint64_t a[4] = {(uint64_t)h, (uint64_t)m, 0, 0};
    nat_call(N_SET_CLOCK_TIME, a, 4, NULL);
}

static void add_clock(int h) {
    uint64_t a[3] = {(uint64_t)(int64_t)h, 0, 0};
    nat_call(N_ADD_TO_CLOCK_TIME, a, 3, NULL);
}

static void pause_clock(int on) {
    uint64_t a[2] = {(uint64_t)!!on, 0};
    nat_call(N_PAUSE_CLOCK, a, 2, NULL);
}

static void ped_bool(enum nat_id id, nat_ref p, int on) {
    uint64_t a[3] = {p.a, p.b, (uint64_t)!!on};
    nat_call(id, a, 3, NULL);
}

static void ped_float(enum nat_id id, nat_ref p, float f) {
    uint64_t a[3] = {p.a, p.b, 0};
    memcpy(&a[2], &f, 4);
    nat_call(id, a, 3, NULL);
}

static void ped_only(enum nat_id id, nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    nat_call(id, a, 2, NULL);
}

static float ped_get_float(enum nat_id id, nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    uint64_t r0 = nat_call(id, a, 2, NULL);
    float f;
    memcpy(&f, &r0, 4);
    return f;
}

static void set_float(enum nat_id id, float f) {
    uint64_t a[1] = {0};
    memcpy(a, &f, 4);
    nat_call(id, a, 1, NULL);
}

static void set_alpha(nat_ref p, int alpha) {
    uint64_t a[4] = {p.a, p.b, (uint64_t)(uint32_t)alpha, 0};
    nat_call(N_SET_ENTITY_ALPHA, a, 4, NULL);
}

static int get_alpha(nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    return (int)nat_call(N_GET_ENTITY_ALPHA, a, 2, NULL);
}

static int is_visible(nat_ref p) {
    uint64_t a[2] = {p.a, p.b};
    return (int)(nat_call(N_IS_ENTITY_VISIBLE, a, 2, NULL) & 0xff);
}

/* The held weapon's hash, 0 when none (unarmed reads as a hash too). */
static uint32_t current_weapon(nat_ref p) {
    uint32_t h = 0;
    uint64_t a[5] = {p.a, p.b, (uint64_t)(uintptr_t)&h, 0, 1};
    if (!(nat_call(N_GET_CURRENT_PED_WEAPON, a, 5, NULL) & 0xff)) return 0;
    return h;
}

/* SET_AMMO_IN_CLIP here takes a pointer to a weapon reference (handler
 * 0x4a8e1c0 hands cell 2 to 0x10ff7b0, which reads 16 bytes from it), not
 * a hash: passing the hash crashed. REFILL_AMMO_IN_CURRENT_PED_WEAPON fills
 * the clip of the gun in hand. */
/* Max ammo (PS5 FUN_00142cf6, action 0x29 value 1): the weapon's ammo type
 * (0xCD94608B), its max (0x85DF36CC writes it through a pointer), then set
 * that much of the type (0xEE189281). Returns the max, 0 if nothing set. */
static int ammo_type_of(nat_ref p, uint32_t w) {
    return (int)nat_call(N_GET_PED_AMMO_TYPE_FROM_WEAPON, (uint64_t[3]){p.a, p.b, w}, 3, NULL);
}

static int ammo_max_of(nat_ref p, uint32_t w) {
    int32_t mx = 0;
    nat_call(N_GET_MAX_AMMO, (uint64_t[4]){p.a, p.b, (uint64_t)(uintptr_t)&mx, w}, 4, NULL);
    return mx;
}

static int max_ammo(nat_ref p, uint32_t w) {
    if (!w || w == 0xa2719263u || w == 0x5595784fu) return 0;
    int type = ammo_type_of(p, w), mx = ammo_max_of(p, w);
    if (!type || mx <= 0) return 0;
    nat_call(N_SET_PED_AMMO_BY_TYPE, (uint64_t[5]){p.a, p.b, (uint32_t)type, (uint32_t)mx, 0}, 5, NULL);
    return mx;
}

static void refill_clip(nat_ref p) {
    if (!current_weapon(p)) return;
    nat_call(N_REFILL_AMMO_IN_CURRENT_PED_WEAPON, (uint64_t[2]){p.a, p.b}, 2, NULL);
}

static void set_weather(uint32_t hash) {
    /* hash, three flags, transition seconds, two flags (the handler reads
     * cells 0..6 as int, bool, bool, bool, float, bool, bool) */
    uint64_t a[7] = {hash, 1, 1, 0, 0, 0, 0};
    nat_call(N_SET_WEATHER_TYPE, a, 7, NULL);
}

static void natural_weather(void) {
    nat_call(N_SET_WEATHER_TYPE_FROZEN, (uint64_t[1]){0}, 1, NULL);
    nat_call(N_CLEAR_OVERRIDE_WEATHER, NULL, 0, NULL);
    nat_call(N_CLEAR_WEATHER_TYPE_PERSIST, NULL, 0, NULL);
}

static uint32_t weather_now(void) {
    uint32_t a = 0, b = 0;
    float pct[4] = {0};
    uint64_t c[3] = {(uint64_t)(uintptr_t)&a, (uint64_t)(uintptr_t)&b, (uint64_t)(uintptr_t)pct};
    nat_call(N_GET_CURR_WEATHER_STATE, c, 3, NULL);
    return pct[0] >= 0.5f ? b : a;
}

/* --- vehicles: a vehicle is a 2-cell ref like a ped. Vehicle health is set
 * on the old 0..1000 scale but reads back as 0..1, a frame later. Rotations
 * are in radians. --- */
#define VEH_FULL 1000.0f

static nat_ref my_vehicle(nat_ref p) {
    uint64_t a[3] = {p.a, p.b, 0}, ret[4] = {0};
    nat_call(N_GET_VEHICLE_PED_IS_USING, a, 3, ret);
    nat_ref v = {ret[0], ret[1]};
    return v;
}

static void veh_only(enum nat_id id, nat_ref v) { ped_only(id, v); }
static void veh_bool(enum nat_id id, nat_ref v, int on) { ped_bool(id, v, on); }
static void veh_float(enum nat_id id, nat_ref v, float f) { ped_float(id, v, f); }
static float veh_get_float(enum nat_id id, nat_ref v) { return ped_get_float(id, v); }

static void veh_int(enum nat_id id, nat_ref v, int n) {
    uint64_t a[3] = {v.a, v.b, (uint64_t)(uint32_t)n};
    nat_call(id, a, 3, NULL);
}

static int veh_get_int(enum nat_id id, nat_ref v) {
    uint64_t a[2] = {v.a, v.b};
    return (int)nat_call(id, a, 2, NULL);
}

static void get_rotation(nat_ref e, float out[3]) {
    uint64_t a[3] = {e.a, e.b, 2}, ret[4] = {0};
    nat_call(N_GET_ENTITY_ROTATION, a, 3, ret);
    memcpy(out, ret, 12);
}

static void set_rotation(nat_ref e, float x, float y, float z) {
    float v[4] = {x, y, z, 0};
    uint64_t a[6] = {e.a, e.b, 0, 0, 2, 1};
    memcpy(&a[2], v, 16);
    nat_call(N_SET_ENTITY_ROTATION, a, 6, NULL);
}

static void flip_upright(nat_ref v) {
    float rot[3];
    get_rotation(v, rot);
    set_rotation(v, 0, 0, rot[2]);
    uint64_t a[5] = {v.a, v.b, 0, 0, 0};
    nat_call(N_SET_VEHICLE_ON_GROUND_PROPERLY, a, 5, NULL);
}

static nat_ref repair_again; /* set full health again on a later tick */
static unsigned repair_tick;

static void repair(nat_ref v) {
    repair_again = v;
    repair_tick = 3;
    veh_only(N_SET_VEHICLE_FIXED, v);
    veh_float(N_SET_VEHICLE_ENGINE_HEALTH, v, VEH_FULL);
    veh_float(N_SET_VEHICLE_BODY_HEALTH, v, VEH_FULL);
    veh_float(N_SET_VEHICLE_PETROL_TANK_HEALTH, v, VEH_FULL);
    veh_float(N_SET_VEHICLE_DIRT_LEVEL, v, 0.0f);
}

static void burst_tyres(nat_ref v) {
    veh_bool(N_SET_VEHICLE_TYRES_CAN_BURST, v, 1);
    for (int i = 0; i < 8; i++) {
        uint64_t a[5] = {v.a, v.b, (uint64_t)i, 1, 0};
        float dmg = 1000.0f;
        memcpy(&a[4], &dmg, 4);
        nat_call(N_SET_VEHICLE_TYRE_BURST, a, 5, NULL);
    }
}

static int tyre_burst(nat_ref v, int i) {
    uint64_t a[4] = {v.a, v.b, (uint64_t)i, 0};
    return (int)(nat_call(N_IS_VEHICLE_TYRE_BURST, a, 4, NULL) & 0xff);
}

static void doors(nat_ref v, int open) {
    if (!open) {
        veh_bool(N_SET_VEHICLE_DOORS_SHUT, v, 0);
        return;
    }
    for (int d = 0; d < 6; d++) {
        uint64_t a[5] = {v.a, v.b, (uint64_t)d, 0, 0};
        nat_call(N_SET_VEHICLE_DOOR_OPEN, a, 5, NULL);
    }
}

static void boost(nat_ref v) {
    float sp = veh_get_float(N_GET_ENTITY_SPEED, v);
    uint64_t a[4] = {v.a, v.b, 0, 0};
    float f = sp + 30.0f;
    memcpy(&a[2], &f, 4);
    nat_call(N_SET_VEHICLE_FORWARD_SPEED, a, 4, NULL);
}

static void engine_on(nat_ref v, int on) {
    uint64_t a[5] = {v.a, v.b, (uint64_t)!!on, 1, (uint64_t)!on};
    nat_call(N_SET_VEHICLE_ENGINE_ON, a, 5, NULL);
}

static void explode(nat_ref v) {
    uint64_t a[6] = {v.a, v.b, 1, 0, 0, 0};
    nat_call(N_EXPLODE_VEHICLE, a, 6, NULL);
}

static int driveable(nat_ref v) {
    uint64_t a[4] = {v.a, v.b, 0, 0};
    return (int)(nat_call(N_IS_VEHICLE_DRIVEABLE, a, 4, NULL) & 0xff);
}

static void vehicle_protect(nat_ref v) {
    if (menu_get(PG_VEHICLE, r.v_god)) set_invincible(v, 1);
    if (menu_get(PG_VEHICLE, r.v_nodamage)) veh_bool(N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, v, 0);
    if (menu_get(PG_VEHICLE, r.v_tyres)) veh_bool(N_SET_VEHICLE_TYRES_CAN_BURST, v, 0);
}

/* --- moving the player ourselves: No clip, Walk through walls, Super jump --- */

typedef struct vec3 {
    float x, y, z;
} vec3;

static vec3 coords_of(nat_ref e) {
    uint64_t a[3] = {e.a, e.b, 0}, ret[4] = {0};
    nat_call(N_GET_ENTITY_COORDS, a, 3, ret);
    vec3 v;
    memcpy(&v, ret, 12);
    return v;
}

static void put_at(nat_ref e, vec3 p) {
    float v[4] = {p.x, p.y, p.z, 0};
    uint64_t a[8] = {e.a, e.b, 0, 0, 0, 0, 0, 0};
    memcpy(&a[2], v, 16);
    nat_call(N_SET_ENTITY_COORDS_NO_OFFSET, a, 8, NULL);
}

static void set_velocity(nat_ref e, vec3 v3) {
    float v[4] = {v3.x, v3.y, v3.z, 0};
    uint64_t a[4] = {e.a, e.b, 0, 0};
    memcpy(&a[2], v, 16);
    nat_call(N_SET_ENTITY_VELOCITY, a, 4, NULL);
}

static void collision(nat_ref e, int on) {
    /* (entity, b1, toggle, keepPhysics): b1 and toggle both set */
    uint64_t a[5] = {e.a, e.b, (uint64_t)!!on, (uint64_t)!!on, 1};
    nat_call(N_SET_ENTITY_COLLISION, a, 5, NULL);
}

/* The camera's yaw in radians. */
static float cam_yaw(void) {
    uint64_t a[1] = {2}, ret[4] = {0};
    nat_call(N_GET_GAMEPLAY_CAM_ROT, a, 1, ret);
    float r3[3];
    memcpy(r3, ret, 12);
    float z = r3[2];
    if (z > 6.3f || z < -6.3f) z *= 3.14159265f / 180.0f; /* degrees */
    return z;
}

/* The camera's pitch in radians (up positive). */
static float cam_pitch(void) {
    uint64_t a[1] = {2}, ret[4] = {0};
    nat_call(N_GET_GAMEPLAY_CAM_ROT, a, 1, ret);
    float r3[3];
    memcpy(r3, ret, 12);
    float x = r3[0];
    if (x > 6.3f || x < -6.3f) x *= 3.14159265f / 180.0f;
    return x;
}

static void set_health(nat_ref p, int h);

/* GET_PED_NEARBY_PEDS / _VEHICLES write a pointer to a game-made script
 * array into their out cell: +8 count (u32), elements from +0x28, each a
 * 16-byte entity ref. Up to `max` refs go into `out`; returns how many. */
static int nearby(nat_ref ped, int vehicles, nat_ref *out, int max) {
    uint64_t cell[2] = {0};
    uint64_t a[4] = {ped.a, ped.b, (uint64_t)(uintptr_t)cell, (uint64_t)(int64_t)-1};
    nat_call(vehicles ? N_GET_PED_NEARBY_VEHICLES : N_GET_PED_NEARBY_PEDS, a, vehicles ? 3 : 4, NULL);
    const uint8_t *arr = (const uint8_t *)(uintptr_t)cell[0];
    if (!arr) return 0;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(arr, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return 0;
    uint32_t n;
    memcpy(&n, arr + 8, 4);
    if (n > 256) return 0;
    int k = 0;
    for (uint32_t i = 0; i < n && k < max; i++) {
        memcpy(&out[k], arr + 0x28 + 16 * i, 16);
        if (out[k].a) k++;
    }
    return k;
}

static void push_away(nat_ref e, vec3 from, float strength, int is_vehicle) {
    vec3 p = coords_of(e);
    float dx = p.x - from.x, dy = p.y - from.y, d = sqrtf(dx * dx + dy * dy);
    if (d < 0.1f) d = 0.1f;
    vec3 v = {dx / d * strength, dy / d * strength, strength * 0.3f};
    if (is_vehicle) {
        set_velocity(e, v);
        return;
    }
    float f[4] = {v.x, v.y, v.z, 0}, off[4] = {0, 0, 0, 0};
    uint64_t a[13] = {e.a, e.b, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1};
    memcpy(&a[3], f, 16);
    memcpy(&a[5], off, 16);
    nat_call(N_APPLY_FORCE_TO_ENTITY, a, 13, NULL);
}

/* --- armour, first person, possess, teleport, world, nearby --------------- */

static float get_vital(nat_ref p, int slot) {
    /* the float comes back in the result cell (like the camera getters) */
    uint64_t a[3] = {p.a, p.b, (uint64_t)slot}, ret[4] = {0};
    nat_call(N_VI_GET_PED_VITAL, a, 3, ret);
    float f;
    memcpy(&f, ret, 4);
    return f;
}

static float get_vital_max(nat_ref p, int slot) {
    /* the float comes back in the result cell (like the camera getters) */
    uint64_t a[3] = {p.a, p.b, (uint64_t)slot}, ret[4] = {0};
    nat_call(N_VI_GET_PED_VITAL_MAX, a, 3, ret);
    float f;
    memcpy(&f, ret, 4);
    return f;
}

static void set_vital(nat_ref p, int slot, float val) {
    uint64_t a[4] = {p.a, p.b, 0, (uint64_t)slot};
    memcpy(&a[2], &val, 4);
    nat_call(N_VI_SET_PED_VITAL, a, 4, NULL);
}

static int ptr_ok(const void *p) {
    if (!p || (uintptr_t)p < 0x10000) return 0;
    MEMORY_BASIC_INFORMATION mbi;
    return VirtualQuery(p, &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
           !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}

static uint64_t item_give(nat_ref ped, uint32_t h, uint32_t count);

/* --- the game's inventory, driven as the PS5 menu drives it ----------------
 * Inventory: PS5 FUN_0014083e = [game_1edff60(cped+0x9c) + 0x18]; Xbox
 * image+0x4dd470 does both (SET_PED_AMMO_BY_TYPE: PS5 handler 0x6d7a720 calls
 * 0x1edff60 on cped+0x9c, the Xbox command 0x5bebe90 calls 0x4dd470).
 * Give: PS5 game_3afc1e0(&out, inv, item, count, reason, 0) is Xbox
 * image+0x2ec47e0(inv, &out, item, count, reason, &flag byte): both are what
 * SET_PED_AMMO_BY_TYPE calls for a positive delta (PS5 0x6d7a8ca; Xbox
 * 0x1de49a3 -> 0x11fc930, which tail-jumps to 0x2ec47e0 when count > 0), the
 * game passing [inv+0x198]. out = the transaction id, or [image+0xab3cd80]
 * (PS5 g_db96260) when refused: begin (0x2ec2410) failed or no place was found
 * for the item (0x8f8c70, PS5 game_24d8740).
 * Count: PS5 game_834a90(inv+0x190, item) = Xbox image+0xd15860 (same call
 * in both SET_PED_AMMO_BY_TYPE paths).
 * Items to take: PS5 game_5ac4210(inv, item, amount, &list, reg, 0) = Xbox
 * image+0x2ec22c0 (native 0xB5861D31A27F7772: PS5 0x6be514e, Xbox 0x3eafe41),
 * reg = image+0x3338d40(hash) + 8 (the walk over the 0xe0edb10 registry's
 * +0xb0 table the PS5 menu inlines at ~4470). */
#define INV_CPED_RVA 0x526e340u
#define INV_OF_RVA 0x4dd470u
#define INV_GIVE_RVA 0x2ec47e0u
#define INV_COUNT_RVA 0xd15860u
#define INV_FIND_RVA 0x2ec22c0u
#define INV_REG_RVA 0x3338d40u
#define INV_REFUSED_RVA 0xab3cd80u
#define INV_REASON 0xbc9403c8u /* the PS5 menu's reason for gives */

static int inv_fns_ok(void) {
    static int ok = -1;
    static const struct {
        uint32_t rva;
        int n;
        uint8_t b[12];
    } fn[] = {
        {INV_CPED_RVA, 6, {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8}},
        {INV_OF_RVA, 5, {0x48, 0x83, 0xec, 0x28, 0xe8}},
        {INV_GIVE_RVA, 12, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53}},
        {INV_COUNT_RVA, 9, {0x56, 0x57, 0x48, 0x81, 0xec, 0xf8, 0x00, 0x00, 0x00}},
        {INV_FIND_RVA, 12, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec}},
        {INV_REG_RVA, 4, {0x56, 0x48, 0x8b, 0x05}},
    };
    if (ok < 0) {
        ok = g_image_base != 0;
        for (size_t i = 0; ok && i < sizeof fn / sizeof *fn; i++) {
            const uint8_t *c = (const uint8_t *)(g_image_base + fn[i].rva);
            ok = ptr_ok(c) && !memcmp(c, fn[i].b, (size_t)fn[i].n);
            if (!ok) log_printf("features: inventory: image+0x%x isn't the expected function", fn[i].rva);
        }
    }
    return ok;
}

/* The ped's inventory (PS5 FUN_0014083e) and the pointer the game hands the
 * give / take functions ([inv+0x198], inv itself if that isn't readable). */
static uintptr_t inv_of(nat_ref ped, uintptr_t *owner) {
    if (!ped.a || !inv_fns_ok()) return 0;
    __declspec(align(16)) uint64_t h[2] = {ped.a, ped.b};
    uint8_t *c = ((uint8_t * (*)(void *))(g_image_base + INV_CPED_RVA))(h);
    if (!ptr_ok(c)) return 0;
    uintptr_t inv = (uintptr_t)((void *(*)(uint32_t))(g_image_base + INV_OF_RVA))(*(uint32_t *)(c + 0x9c));
    if (!ptr_ok((void *)inv) || !ptr_ok((void *)(inv + 0x198))) return 0;
    uintptr_t own = *(uintptr_t *)(inv + 0x198);
    if (owner) *owner = ptr_ok((void *)own) ? own : inv;
    return inv;
}

static uint32_t inv_refused(void) {
    const void *p = (const void *)(g_image_base + INV_REFUSED_RVA);
    return g_image_base && ptr_ok(p) ? *(const uint32_t *)p : 0;
}

/* How many of the item the inventory holds (PS5 game_834a90). */
static int inv_have(uintptr_t inv, uint32_t h) {
    if (!inv) return -1;
    return ((int (*)(void *, uint32_t))(g_image_base + INV_COUNT_RVA))((void *)(inv + 0x190), h);
}

/* PS5 game_3afc1e0 for the ped: 1 given, 0 refused, -1 not available. */
static int inv_give(nat_ref ped, uint32_t h, int count) {
    uintptr_t own = 0, inv = inv_of(ped, &own);
    if (!inv || count <= 0) return -1;
    __declspec(align(16)) uint32_t out[8] = {0};
    uint8_t flag = 0;
    int before = inv_have(inv, h);
    ((void (*)(void *, uint32_t *, uint32_t, int64_t, uint32_t, uint8_t *))(g_image_base + INV_GIVE_RVA))(
        (void *)own, out, h, (int64_t)count, INV_REASON, &flag);
    uint32_t refused = inv_refused();
    int ok = out[0] != 0 && out[0] != refused;
    log_printf("features: inv give %08x x%d: txn %x%s, have %d -> %d (inv %p, [+0x198] %p)", h, count, out[0],
               ok ? "" : " (refused)", before, inv_have(inv, h), (void *)inv, (void *)own);
    if (!ok) {
        /* Why: 0x8f8c70 (the place search in the give) first looks the item
         * up in the item database ([image+0xabb75a0], 0xb1ed80, a binary
         * search over 0x68-byte entries); no entry = the item doesn't exist
         * in this build, otherwise the inventory had no place for it. */
        static const uint8_t lk[12] = {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x89, 0xd6, 0x48, 0x89, 0xcf, 0xe8};
        const uint8_t *f = (const uint8_t *)(g_image_base + 0xb1ed80u);
        const uintptr_t *db = (const uintptr_t *)(g_image_base + 0xabb75a0u);
        if (ptr_ok(f) && !memcmp(f, lk, sizeof lk) && ptr_ok(db) && ptr_ok((void *)*db)) {
            void *def = ((void *(*)(void *, uint32_t))f)((void *)*db, h);
            log_printf("features: inv give %08x: item database entry %p (%s)", h, def,
                       def ? "known item, the inventory had no place for it" : "no such item in this build");
        }
    }
    return ok;
}

/* Money (PS5 FUN_001408ac -> game_24d8e20, menu_main.c ~4560): one grant of
 * the cash item 0x64c35a35 (label 0xe9458527) or the bank item 0x5a4bcfc9
 * (label 0x42b5aa6a), at most 100000 / 300000 per transaction. On Xbox
 * through native 0xD164F9540BA81328 (handler 0x3e89b20 -> 0x3eabfc0, which
 * converts the script record of op 0xc2c570759322ba5b with 0x1a2c0e0 into
 * the object game_24d8e20 takes, PS5 converter 0x3877c90 / vtable 0xa647ff0,
 * and submits it with 0x1bdfa40 = PS5 game_24d8e20). Script record: +0 the
 * op descriptor (hash at +0x10), +8 reason, +0xc u64 0, +0x14 label, +0x18
 * a script array of {item, float amount, u8} (count +8, capacity +0xc,
 * stride +0x10, items from +0x28), +0x20 a second array (none).
 * Returns the dollars added. */
static uint32_t inv_last_money_txn;
static int inv_money_add(nat_ref ped, int bank, int amount) {
    static uint8_t desc[32], rec[0x28];
    static __declspec(align(16)) uint8_t arr[0x40];
    uint32_t id = (uint32_t)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    uint32_t refused = inv_refused();
    int added = 0;
    while (amount > 0) {
        int chunk = amount < (bank ? 300000 : 100000) ? amount : bank ? 300000 : 100000;
        uint64_t op = 0xc2c570759322ba5bull;
        float f = (float)chunk;
        memset(desc, 0, sizeof desc);
        memcpy(desc + 0x10, &op, 8);
        memset(arr, 0, sizeof arr);
        *(uint32_t *)(arr + 8) = 1;
        *(uint32_t *)(arr + 0xc) = 1;
        *(uint32_t *)(arr + 0x10) = 0xc;
        *(uint32_t *)(arr + 0x28) = bank ? 0x5a4bcfc9u : 0x64c35a35u;
        memcpy(arr + 0x2c, &f, 4);
        memset(rec, 0, sizeof rec);
        *(uint64_t *)rec = (uint64_t)(uintptr_t)desc;
        *(uint32_t *)(rec + 8) = INV_REASON;
        *(uint32_t *)(rec + 0x14) = bank ? 0x42b5aa6au : 0xe9458527u;
        *(uint64_t *)(rec + 0x18) = (uint64_t)(uintptr_t)arr;
        uint32_t t = (uint32_t)nat_call(N_INVENTORY_APPLY_DELTA, (uint64_t[2]){id, (uint64_t)(uintptr_t)rec}, 2, NULL);
        inv_last_money_txn = t;
        log_printf("features: money add %s $%d (inventory %u): txn %x%s", bank ? "bank" : "cash", chunk, id, t,
                   t && t != refused ? "" : " (refused)");
        if (!t || t == refused) break;
        added += chunk;
        amount -= chunk;
    }
    return added;
}

/* Remove bank / cash (PS5 menu_main.c ~4460): the stacks of item 0x7c407083
 * of the bank (0x545aa73a) or cash (0x96f2de61) kind that cover the amount
 * (game_5ac4210, list entries of 0x38 bytes: +0, +8, +0x10 / +0x18 the stack
 * GUID, +0x20 count, +0x30 non-zero), then one transaction (reason 0x518e5c1c)
 * with a remove op per stack. The PS5 builds the op objects itself (vtable
 * 0xa65d680); here they go through the transaction natives as the Weapon
 * Editor's removes do (op 0x5c1d1191fbc36cf7, wed_tx_remove; the native's
 * converter 0x3eaca50 reads the GUID as script words, each 64-bit half with
 * its 32-bit words swapped, 0x10ff7b0), item at +0x14, count at +0x28.
 * The game's own "take N" (PS5 0x36fc680) builds its removes from the same
 * list fields. Returns the dollars taken. */
static int inv_money_take(nat_ref ped, int bank, int amount) {
    static struct {
        uint32_t cap, cnt;
        uint8_t *data;
        __declspec(align(16)) uint8_t inl[16 * 0x38];
    } L;
    static uint8_t buf[0x50], d_remove[32];
    uintptr_t own = 0, inv = inv_of(ped, &own);
    if (!inv || amount <= 0) return 0;
    void *reg = ((void *(*)(uint32_t))(g_image_base + INV_REG_RVA))(bank ? 0x545aa73au : 0x96f2de61u);
    if (!reg) {
        log_printf("features: money take: no registry entry for %s", bank ? "bank" : "cash");
        return 0;
    }
    memset(&L, 0, sizeof L);
    L.cap = 16;
    L.data = L.inl;
    uint8_t found = ((uint8_t (*)(void *, uint32_t, int64_t, void *, void *, uint64_t))(g_image_base + INV_FIND_RVA))(
        (void *)own, 0x7c407083u, (int64_t)amount, &L, reg, 0);
    if (L.data != L.inl) log_printf("features: money take: the game grew the list to %u entries", L.cnt);
    if (!found || !L.cnt || L.data != L.inl) {
        log_printf("features: money take %s $%d: nothing to take (found %d, %u stacks)", bank ? "bank" : "cash",
                   amount, found, L.cnt);
        return 0;
    }
    uint32_t id = (uint32_t)nat_call(N_INVENTORY_ID_FROM_PED, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
    uint64_t t = nat_call(N_INVENTORY_TX_BEGIN, (uint64_t[3]){id, 0x518e5c1c, (uint64_t)-1}, 3, NULL);
    if (t >= 0xf) {
        log_printf("features: money take: transaction refused (%llx)", (unsigned long long)t);
        return 0;
    }
    uint64_t rm_op = 0x5c1d1191fbc36cf7ull; /* wed_tx_remove's op */
    memset(d_remove, 0, sizeof d_remove);
    memcpy(d_remove + 0x10, &rm_op, 8);
    int64_t taken = 0;
    int ops = 0;
    for (uint32_t i = 0; i < L.cnt && i < 16; i++) {
        const uint8_t *e = L.inl + 0x38 * i;
        uint64_t g0 = *(const uint64_t *)(e + 0x10), g1 = *(const uint64_t *)(e + 0x18);
        int64_t n = *(const int64_t *)(e + 0x20);
        if (!*(const uint32_t *)(e + 0x30) || !*(const uint64_t *)e || !*(const uint64_t *)(e + 8) || n <= 0 ||
            !g0 || !g1)
            continue;
        uint32_t w[4] = {(uint32_t)(g0 >> 32), (uint32_t)g0, (uint32_t)(g1 >> 32), (uint32_t)g1};
        memset(buf, 0, sizeof buf);
        *(uint64_t *)buf = (uint64_t)(uintptr_t)d_remove;
        *(uint32_t *)(buf + 8) = 0x518e5c1cu;
        *(uint32_t *)(buf + 0x14) = 0x7c407083u;
        memcpy(buf + 0x18, w, 16);
        *(int64_t *)(buf + 0x28) = n;
        if ((int32_t)nat_call(N_INVENTORY_TX_ADD, (uint64_t[3]){t, (uint64_t)(uintptr_t)buf, 0}, 3, NULL) >= 0)
            taken += n, ops++;
    }
    if (!ops) {
        nat_call(N_INVENTORY_TX_CANCEL, (uint64_t[3]){t, 0, 0}, 3, NULL);
        log_printf("features: money take %s $%d: no stack taken (%u listed)", bank ? "bank" : "cash", amount, L.cnt);
        return 0;
    }
    nat_call(N_INVENTORY_TX_COMMIT, (uint64_t[3]){t, 0, 0}, 3, NULL);
    log_printf("features: money take %s $%d: %d stacks, %lld taken", bank ? "bank" : "cash", amount, ops,
               (long long)taken);
    return (int)taken;
}

/* Dollars of the bank (0x545aa73a) or cash (0x96f2de61) kind: the money item
 * 0x7c407083's stacks of that kind, listed by the same game search the take
 * uses (0x2ec22c0, asked for more than anyone holds so it lists them all),
 * summed from the entries' counts (+0x20). The plain item count (0xd15860 on
 * inv+0x190) doesn't see bank money: run6 counted 0 after +bank $1000 while
 * -bank then found and took a $1000 stack. -1 if unreadable. */
static int64_t inv_money_count(nat_ref ped, int bank) {
    static struct {
        uint32_t cap, cnt;
        uint8_t *data;
        __declspec(align(16)) uint8_t inl[16 * 0x38];
    } L;
    uintptr_t own = 0, inv = inv_of(ped, &own);
    if (!inv) return -1;
    void *reg = ((void *(*)(uint32_t))(g_image_base + INV_REG_RVA))(bank ? 0x545aa73au : 0x96f2de61u);
    if (!reg) return -1;
    memset(&L, 0, sizeof L);
    L.cap = 16;
    L.data = L.inl;
    ((uint8_t (*)(void *, uint32_t, int64_t, void *, void *, uint64_t))(g_image_base + INV_FIND_RVA))(
        (void *)own, 0x7c407083u, (int64_t)1 << 40, &L, reg, 0);
    if (!L.data || L.cnt > 4096 || !ptr_ok(L.data)) return -1;
    int64_t sum = 0;
    for (uint32_t i = 0; i < L.cnt; i++) {
        const uint8_t *e = L.data + 0x38 * i;
        int64_t n = *(const int64_t *)(e + 0x20);
        if (*(const uint32_t *)(e + 0x30) && n > 0) sum += n;
    }
    return sum;
}

/* Gives an inventory item (food, drink, armour...) the PS5 way (inv_give,
 * game_3afc1e0); falls back to VI_GIVE_ITEM_TO_PED_ASYNC when the game
 * functions aren't the expected ones. 1 if the game took it. */
static int give_inventory_item(nat_ref ped, uint32_t item_hash, int count) {
    if (!ped.a || count <= 0) return 0;
    int g = inv_give(ped, item_hash, count);
    if (g >= 0) return g;
    uint64_t r = item_give(ped, item_hash, (uint32_t)count);
    log_printf("features: give item %08x x%d (async native) -> %llx", item_hash, count, (unsigned long long)r);
    return r != 0;
}

/* In degrees, as every caller takes it. GET_ENTITY_HEADING gives radians in
 * this build (0..2 pi: it matches GET_GAMEPLAY_CAM_ROT z, and cam z minus
 * it is GET_GAMEPLAY_CAM_RELATIVE_HEADING in the freecam logs), so "in front"
 * (heading * pi/180) pointed ~1 degree per radian, off to the side: ESP's ped
 * and car 6-10 m "in front" were off screen at heading 1.93. Callers that
 * hand it to a spawn as is convert back (their old, radian, behaviour). */
static float entity_heading(nat_ref e) {
    return ped_get_float(N_GET_ENTITY_HEADING, e) * 57.2957795f;
}

/* A line of sight probe (PS5 FUN_0013b65e): START_SHAPE_TEST_LOS_PROBE from
 * -> to with the flags, ignoring `skip`, then GET_SHAPE_TEST_RESULT; 1 and
 * the hit point when it hit something. */
static nat_ref ray_last_ent; /* the entity the last ray_hit hit (0 none / a miss) */
static int ray_hit(vec3 from, vec3 to, uint32_t flags, nat_ref skip, vec3 *hit) {
    ray_last_ent = (nat_ref){0, 0};
    float f[4] = {from.x, from.y, from.z, 0}, t[4] = {to.x, to.y, to.z, 0};
    uint64_t a[8] = {0, 0, 0, 0, flags, skip.a, skip.b, 0};
    memcpy(&a[0], f, 16);
    memcpy(&a[2], t, 16);
    uint64_t h = nat_call(N_START_SHAPE_TEST_LOS_PROBE, a, 8, NULL);
    int got = 0;
    float end[8] = {0}, nrm[8] = {0};
    uint64_t ent[4] = {0};
    uint64_t q[6] = {h, (uint64_t)(uintptr_t)&got, (uint64_t)(uintptr_t)end, (uint64_t)(uintptr_t)nrm,
                     (uint64_t)(uintptr_t)ent, 0};
    uint64_t st4 = nat_call(N_GET_SHAPE_TEST_RESULT, q, 6, NULL);
    if ((int)st4 != 2 || !got) return 0;
    if (hit) *hit = (vec3){end[0], end[1], end[2]};
    ray_last_ent = (nat_ref){ent[0], ent[1]}; /* 16 bytes, as the PS5's FUN_0013b65e reads it */
    return 1;
}

static vec3 cam_forward(void) {
    float yaw = cam_yaw(), pitch = cam_pitch();
    return (vec3){-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
}

static int exists(nat_ref e);
static int health(nat_ref p);
static void set_health(nat_ref p, int h);

static uint64_t model_of(nat_ref p) { return nat_call(N_GET_ENTITY_MODEL, (uint64_t[2]){p.a, p.b}, 2, NULL); }

static void model_request(uint64_t hash) { nat_call(N_REQUEST_MODEL, (uint64_t[2]){hash, 0}, 2, NULL); }

static int same(nat_ref x, nat_ref y) { return x.a == y.a && x.b == y.b; }

static int exists(nat_ref e) { return e.a && (nat_call(N_DOES_ENTITY_EXIST, (uint64_t[2]){e.a, e.b}, 2, NULL) & 1); }

static void delete_ped(nat_ref p) {
    if (!exists(p)) return;
    nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){p.a, p.b, 1, 1}, 4, NULL);
    nat_ref tmp = p;
    nat_call(N_DELETE_ENTITY, (uint64_t[1]){(uint64_t)(uintptr_t)&tmp}, 1, NULL);
}

static int has_weapon(nat_ref ped, uint32_t hash) {
    return (int)(nat_call(N_HAS_PED_GOT_WEAPON, (uint64_t[5]){ped.a, ped.b, hash, 0, 0}, 5, NULL) & 1);
}

static int mem_read(uintptr_t at, void *out, size_t n) {
    SIZE_T got = 0;
    return at && ReadProcessMemory(GetCurrentProcess(), (const void *)at, out, n, &got) && got == n;
}

static unsigned ticks;
static uint64_t spawn_ped_async(uint64_t model, vec3 pos, float heading) {
    if (!model) return 0;
    uint64_t rq[2] = {model, 0};
    nat_call(N_REQUEST_MODEL, rq, 2, NULL);
    float pv[4] = {pos.x, pos.y, pos.z, 0};
    uint64_t a[14] = {0};
    a[0] = model;
    memcpy(&a[1], pv, 16);
    memcpy(&a[3], &heading, 4);
    a[5] = 1; /* bScriptHostPed */
    a[13] = ASYNC_RESULT_TYPE;
    return nat_call(N_VI_CREATE_PED_ASYNC, a, 14, NULL);
}

static uint64_t spawn_veh_async(uint64_t model, vec3 pos) {
    if (!model) return 0;
    uint64_t rq[2] = {model, 0};
    nat_call(N_REQUEST_MODEL, rq, 2, NULL);
    uint64_t a[14] = {0};
    a[0] = model;
    float pv[4] = {pos.x, pos.y, pos.z, 0};
    memcpy(&a[4], pv, 16); /* rdi+0x20 = coords */
    a[13] = ASYNC_RESULT_TYPE;
    return nat_call(N_VI_CREATE_VEHICLE_ASYNC, a, 14, NULL);
}

static int get_ped_money(nat_ref ped) {
    uint64_t a[2] = {ped.a, ped.b};
    return (int)nat_call(N_GET_PED_MONEY, a, 2, NULL);
}

static void set_ped_money(nat_ref ped, int amt) {
    if (amt < 0) amt = 0;
    uint64_t a[3] = {ped.a, ped.b, (uint64_t)(uint32_t)amt};
    nat_call(N_SET_PED_MONEY, a, 3, NULL);
}

/* Jenkins one-at-a-time over lower-cased text, continuing from h (the PS5's
 * FUN_0014108b), and its finish. */
static uint32_t joaat_part(uint32_t h, const char *s) {
    for (; *s; s++) {
        h += (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
        h += h << 10;
        h ^= h >> 6;
    }
    return h;
}
static uint32_t joaat_end(uint32_t h) {
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
static uint32_t joaat(const char *s) { return joaat_end(joaat_part(0, s)); }

static uint64_t rotl64(uint64_t x, int r) { return x << r | x >> (64 - r); }
static uint64_t fmix64(uint64_t k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdull;
    k ^= k >> 33;
    k *= 0xc4ceb9fe1a85ec53ull;
    return k ^ k >> 33;
}
/* MurmurHash3 x64_128, seed 0: the first half (h1). */
static uint64_t murmur3_h1(const uint8_t *d, size_t n) {
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    uint64_t h1 = 0, h2 = 0, k1, k2;
    size_t nb = n / 16;
    for (size_t i = 0; i < nb; i++) {
        memcpy(&k1, d + i * 16, 8);
        memcpy(&k2, d + i * 16 + 8, 8);
        k1 *= c1, k1 = rotl64(k1, 31), k1 *= c2, h1 ^= k1;
        h1 = rotl64(h1, 27), h1 += h2, h1 = h1 * 5 + 0x52dce729;
        k2 *= c2, k2 = rotl64(k2, 33), k2 *= c1, h2 ^= k2;
        h2 = rotl64(h2, 31), h2 += h1, h2 = h2 * 5 + 0x38495ab5;
    }
    const uint8_t *t = d + nb * 16;
    size_t rem = n & 15;
    k1 = k2 = 0;
    for (size_t i = rem; i > 8; i--) k2 ^= (uint64_t)t[i - 1] << ((i - 9) * 8);
    if (rem > 8) k2 *= c2, k2 = rotl64(k2, 33), k2 *= c1, h2 ^= k2;
    for (size_t i = rem < 8 ? rem : 8; i > 0; i--) k1 ^= (uint64_t)t[i - 1] << ((i - 1) * 8);
    if (rem) k1 *= c1, k1 = rotl64(k1, 31), k1 *= c2, h1 ^= k1;
    h1 ^= n, h2 ^= n;
    h1 += h2, h2 += h1;
    h1 = fmix64(h1), h2 = fmix64(h2);
    return h1 + h2;
}

/* A VI model key from a name (the PS5's FUN_00140e72): prefix + name,
 * lower-cased, '\' as '/'. */
static uint64_t model_key(const char *prefix, const char *name) {
    char buf[128];
    size_t n = 0;
    for (const char *s = prefix; *s && n < sizeof buf; s++) buf[n++] = *s;
    for (const char *s = name; *s && n < sizeof buf; s++) {
        char c = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s;
        buf[n++] = c == '\\' ? '/' : c;
    }
    return murmur3_h1((const uint8_t *)buf, n);
}

static int model_valid(uint64_t h) { return h && (nat_call(N_IS_MODEL_VALID, (uint64_t[1]){h}, 1, NULL) & 1); }

/* "0x..." as a number, else 0. */
static uint64_t typed_hex(const char *t) {
    if (t[0] != '0' || (t[1] | 32) != 'x' || !t[2]) return 0;
    uint64_t v = 0;
    for (const char *s = t + 2; *s; s++) {
        int c = *s | 32, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return 0;
        v = v << 4 | (uint64_t)d;
    }
    return v;
}

static int same_text(const char *a, const char *b) {
    for (; *a && *b; a++, b++)
        if ((*a | 32) != (*b | 32)) return 0;
    return !*a && !*b;
}
static int has_text(const char *hay, const char *needle) {
    for (; *hay; hay++) {
        const char *h = hay, *n = needle;
        while (*h && *n && (*h | 32) == (*n | 32)) h++, n++;
        if (!*n) return 1;
    }
    return 0;
}
