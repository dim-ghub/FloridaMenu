/* Menu page IDs and resolved row index table shared across feature modules. */
#ifndef FLORIDA_FEATURES_PAGES_H
#define FLORIDA_FEATURES_PAGES_H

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
    PG_LUA_SCRIPTS = 0xe8,
};

struct feature_rows {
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
        v_doors, v_kill, v_burst, v_destroy, v_explode;
    int v_nocontact, v_nitro, v_infnitro, v_jump, v_fly, v_flyspeed, v_nospeedcap, v_r2boost, v_stick, v_air, v_water,
        v_speedo, v_maxperf, v_neon;
    int tp_save, tp_load;
    int tp_near_veh, tp_near_min, tp_last_veh, tp_launch_veh;
    int tp_fwd, tp_fwd_dist, tp_up, tp_up_alt, tp_space, tp_fow;
    int blackout, w_door_unlock, w_door_lock;
    int clr_radius, clr_veh, clr_peds, clr_animals, clr_objs, clr_go;
    int nb_radius, nb_kill_peds, nb_explode_peds, nb_sky_peds, nb_knock_peds, nb_fire_peds, nb_flee,
        nb_explode_vehs, nb_launch_vehs, nb_kill_eng, nb_burst_tyres, nb_disco;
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
    int ms_menutime, vw_fov, vw_rfov, vw_dcam;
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
    int v_spawn_name, v_fuel_refill, v_fuel_inf, v_fuel_empty, v_max_nb, v_allparts, v_make_pv, v_register;
    int stn_reset;
    int wi_giveall, wi_putback, wi_remall, w_typename, ch_arm_nb, bg_give_w, bg_type_m, bg_type_w;
    int md_type, md_back, md_keepw, md_anim, md_lock;
    int nb_strip1, nb_strip_nb, nb_strip_all, al_cattle, al_back, of_naked;
    int se_obj, se_ped, vp_fp, vp_freecam;
    int esp_on, esp_pnames, esp_vnames, esp_snap, esp_box, esp_skel, esp_head, esp_csnap, esp_cbox, esp_cskel;
    int esp_thick, esp_animals, esp_dead, esp_onscreen, esp_dist, esp_lag;
    int esp_ohash;
};

extern struct feature_rows r;

#endif /* FLORIDA_FEATURES_PAGES_H */
