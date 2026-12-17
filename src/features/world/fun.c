static void set_drunk(nat_ref p, int on) {
    float lvl = on ? 1.0f : 0.0f;
    uint64_t a[4] = {p.a, p.b, (uint64_t)!!on, 0};
    memcpy(&a[3], &lvl, 4);
    nat_call(N_SET_PED_DRUNKNESS, a, 4, NULL);
}

static float get_drunk(nat_ref p) {
    return ped_get_float(N_GET_PED_DRUNKNESS, p);
}

static void launch_everything(nat_ref ped) {
    nat_ref list[64];
    nat_ref mine = my_vehicle(ped);
    vec3 me = coords_of(ped);
    for (int veh = 0; veh < 2; veh++) {
        int n = nearby(ped, veh, list, 64);
        for (int i = 0; i < n; i++) {
            nat_ref e = list[i];
            if ((e.a == ped.a && e.b == ped.b) || (e.a == mine.a && e.b == mine.b)) continue;
            if (veh) {
                vec3 up = {0, 0, 35.0f};
                set_velocity(e, up);
            } else {
                push_away(e, me, 25.0f, 0);
            }
        }
    }
}

static struct { int on; vec3 c; } bh;
static void pull_to(nat_ref ped, vec3 center, float strength);

static void black_hole_tick(nat_ref ped, float strength) {
    vec3 me = coords_of(ped);
    if (!bh.on) {
        float yaw = cam_yaw();
        bh.c = (vec3){me.x - sinf(yaw) * 25.0f, me.y + cosf(yaw) * 25.0f, me.z + 10.0f};
        bh.on = 1;
    }
    game_pad gp;
    input_game_pad(&gp);
    int aiming = gp.lt > 0.5f && !menu_is_open();
    float k = aiming ? 1.0f : (r.ws_bh_aim >= 0 && menu_get(PG_WORLDSKY, r.ws_bh_aim)) ? 0.2f : 0.0f;
    if (k > 0.0f) {
        uint64_t ret[4] = {0};
        nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, ret);
        vec3 cam;
        memcpy(&cam, ret, 12);
        vec3 d = cam_forward(), hit;
        vec3 from = {cam.x + d.x * 0.5f, cam.y + d.y * 0.5f, cam.z + d.z * 0.5f};
        vec3 to = {cam.x + d.x * 80.0f, cam.y + d.y * 80.0f, cam.z + d.z * 80.0f};
        float dist = 80.0f;
        if (ray_hit(from, to, 0x1f, ped, &hit))
            dist = sqrtf((hit.x - cam.x) * (hit.x - cam.x) + (hit.y - cam.y) * (hit.y - cam.y) + (hit.z - cam.z) * (hit.z - cam.z));
        if (dist < 12.0f) dist = 12.0f;
        vec3 tg = {cam.x + d.x * dist, cam.y + d.y * dist, cam.z + d.z * dist + 2.0f};
        bh.c.x += k * (tg.x - bh.c.x), bh.c.y += k * (tg.y - bh.c.y), bh.c.z += k * (tg.z - bh.c.z);
    }
    pull_to(ped, bh.c, strength);
}

static void pull_to(nat_ref ped, vec3 center, float strength) {
    nat_ref list[64], mine = my_vehicle(ped);
    for (int veh = 0; veh < 2; veh++) {
        int n = nearby(ped, veh, list, 64);
        for (int i = 0; i < n; i++) {
            nat_ref e = list[i];
            if ((e.a == ped.a && e.b == ped.b) || (e.a == mine.a && e.b == mine.b)) continue;
            vec3 p = coords_of(e);
            float dx = center.x - p.x, dy = center.y - p.y, dz = center.z - p.z;
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d < 0.5f || d > 80.0f) continue;
            vec3 v = {dx / d * strength, dy / d * strength, dz / d * strength};
            if (veh) set_velocity(e, v);
            else {
                float f[4] = {v.x, v.y, v.z, 0}, off[4] = {0, 0, 0, 0};
                uint64_t a[13] = {e.a, e.b, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1};
                memcpy(&a[3], f, 16);
                memcpy(&a[5], off, 16);
                nat_call(N_APPLY_FORCE_TO_ENTITY, a, 13, NULL);
            }
        }
    }
}

static void shoot_vehicle_fire(nat_ref ped, unsigned tick_n);
static void shoot_ped_fire(nat_ref ped, unsigned tick_n, int kind);

static struct {
    nat_ref tgt;
    int hp, push;
    unsigned seen, proof_until;
    float dx, dy;
    int proofed;
} mel;
static int melee_hits;

static int mel_saved_proofs, mel_saved_dmg;

static void melee_proof(nat_ref ped, int on) {
    if (on && !mel.proofed) {
        mel_saved_proofs = (int)nat_call(N_GET_ENTITY_PROOFS, (uint64_t[2]){ped.a, ped.b}, 2, NULL);
        mel_saved_dmg = (int)(nat_call(N_GET_ENTITY_CAN_BE_DAMAGED, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1);
    }
    uint64_t a[4] = {ped.a, ped.b, on ? 0xffu : (uint32_t)mel_saved_proofs, 0};
    nat_call(N_SET_ENTITY_PROOFS, a, 4, NULL);
    uint64_t b[3] = {ped.a, ped.b, on ? 0 : (uint64_t)mel_saved_dmg};
    nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, b, 3, NULL);
}

/* Config flag 214 allows firing anywhere; 0x07ce1e61 / 0xf84fa74f are attack/aim controls. */
static struct {
    int on, saved_flag;
    nat_ref ent[8];
    int proofs[8], dmg[8], next;
    int logged;
} sa;

static void anywhere_restore(nat_ref ped) {
    nat_call(N_SET_PED_CONFIG_FLAG, (uint64_t[4]){ped.a, ped.b, 214, (uint64_t)sa.saved_flag}, 4, NULL);
    for (int i = 0; i < 8; i++) {
        if (!sa.ent[i].a && !sa.ent[i].b) continue;
        if (nat_call(N_DOES_ENTITY_EXIST, (uint64_t[2]){sa.ent[i].a, sa.ent[i].b}, 2, NULL) & 1) {
            nat_call(N_SET_ENTITY_PROOFS, (uint64_t[4]){sa.ent[i].a, sa.ent[i].b, (uint32_t)sa.proofs[i], 0}, 4, NULL);
            nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, (uint64_t[3]){sa.ent[i].a, sa.ent[i].b, (uint64_t)sa.dmg[i]}, 3, NULL);
        }
        sa.ent[i] = (nat_ref){0, 0};
    }
    sa.on = 0;
}

/* Hooks installed lazily when Shoot anywhere is first enabled:
 * - IsPosWeaponRestricted (0x5778d0): checks cached ped interior/volume restriction [rax+0x1080] + 0x5289540.
 * - FindRestrictionVolume (0x5289540): central query for all type-0x6d weapon-restriction volumes.
 * - SET_CURRENT_PED_WEAPON impl (0x4aa2e50): blocks scripts from forcing player unarmed on entry.
 * - DisableInput (0x198c8a0): blocks DISABLE_PLAYER_FIRING (0x451a430) used in safehouses/penthouses.
 * - DISABLE_CONTROL_ACTION impl (0x4bed290): blocks disabling attack/aim/melee controls in safehouses. */
typedef uint8_t (TITLE_ABI *weap_restr_fn)(const void *pos, uint32_t ped_idx, const void *mask, const void *weap_info);
typedef void *(TITLE_ABI *vol_restr_fn)(const void *query, const void *mask, uint32_t a3, const void *cb);
typedef void (TITLE_ABI *scpw_fn)(void *cped, uint32_t weap, int a3, int a4, int a5, int a6, int a7);
typedef void (TITLE_ABI *dis_in_fn)(void *mgr, const uint8_t *id, int flags);
typedef void (TITLE_ABI *dca_fn)(int group, uint32_t hash, int disable);

static struct {
    int hooks_tried;
    weap_restr_fn restr_orig;
    vol_restr_fn vol_orig;
    scpw_fn scpw_orig;
    dis_in_fn dis_in_orig;
    dca_fn dca_orig;
    void *player_cped;
} sa_hk;

static TITLE_ABI uint8_t sa_restr_hook(const void *pos, uint32_t ped_idx, const void *mask, const void *weap_info) {
    if (sa.on) return 0;
    return sa_hk.restr_orig(pos, ped_idx, mask, weap_info);
}

static TITLE_ABI void *sa_vol_hook(const void *query, const void *mask, uint32_t a3, const void *cb) {
    if (sa.on && query && *(const uint32_t *)((const uint8_t *)query + 0x58) == 0x6du) return NULL;
    return sa_hk.vol_orig(query, mask, a3, cb);
}

static TITLE_ABI void sa_scpw_hook(void *cped, uint32_t weap, int a3, int a4, int a5, int a6, int a7) {
    if (sa.on && cped && cped == sa_hk.player_cped && (weap == 0x5595784fu || weap == 0xa2719263u || weap == 0))
        return;
    sa_hk.scpw_orig(cped, weap, a3, a4, a5, a6, a7);
}

static TITLE_ABI void sa_dis_in_hook(void *mgr, const uint8_t *id, int flags) {
    if (sa.on && g_image_base) {
        uintptr_t ra = (uintptr_t)__builtin_return_address(0) - g_image_base;
        if (ra == SA_DIS_FIRE_RET_A_RVA || ra == SA_DIS_FIRE_RET_B_RVA) return;
    }
    sa_hk.dis_in_orig(mgr, id, flags);
}

static TITLE_ABI void sa_dca_hook(int group, uint32_t hash, int disable) {
    if (sa.on && group == 0 &&
        (hash == 0x07ce1e61u || hash == 0xf84fa74fu || hash == 0x31219490u || hash == 0x7f8d09b8u))
        return;
    sa_hk.dca_orig(group, hash, disable);
}

static void anywhere_install_hooks(void) {
    if (sa_hk.hooks_tried || !g_image_base) return;
    sa_hk.hooks_tried = 1;
    static const uint8_t restr_head[21] = {
        0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0xb8, 0x02, 0x00, 0x00,
        0xc5, 0xf8, 0x29, 0xb4, 0x24, 0xa0, 0x02, 0x00, 0x00
    };
    static const uint8_t vol_head[20] = {
        0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81,
        0xec, 0x28, 0x01, 0x00, 0x00, 0x48, 0x8d, 0x74, 0x24, 0x67
    };
    static const uint8_t scpw_head[15] = {
        0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x85, 0xc9
    };
    static const uint8_t di_head[16] = {
        0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x71, 0x08, 0x48, 0x89, 0xcf
    };
    static const uint8_t dca_head[14] = {
        0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x30
    };
    sa_hk.restr_orig = (weap_restr_fn)hook_code(g_image_base + SA_IS_POS_RESTR_RVA, restr_head, sizeof restr_head, (const void *)sa_restr_hook);
    sa_hk.vol_orig = (vol_restr_fn)hook_code(g_image_base + SA_FIND_VOL_RVA, vol_head, sizeof vol_head, (const void *)sa_vol_hook);
    sa_hk.scpw_orig = (scpw_fn)hook_code(g_image_base + SA_SET_CUR_WEAP_RVA, scpw_head, sizeof scpw_head, (const void *)sa_scpw_hook);
    sa_hk.dis_in_orig = (dis_in_fn)hook_code(g_image_base + SA_DISABLE_INPUT_RVA, di_head, sizeof di_head, (const void *)sa_dis_in_hook);
    sa_hk.dca_orig = (dca_fn)hook_code(g_image_base + SA_DIS_CTRL_ACT_RVA, dca_head, sizeof dca_head, (const void *)sa_dca_hook);
    log_printf("anywhere: hooks restr=%d vol=%d scpw=%d di=%d dca=%d", !!sa_hk.restr_orig, !!sa_hk.vol_orig,
               !!sa_hk.scpw_orig, !!sa_hk.dis_in_orig, !!sa_hk.dca_orig);
}

static void anywhere_tick(nat_ref ped, unsigned tick_n, nat_ref shot) {
    if (!menu_get(PG_FUNGUNS, r.fg_any)) {
        if (sa.on) anywhere_restore(ped);
        return;
    }
    anywhere_install_hooks();
    if (g_image_base) {
        typedef void *(TITLE_ABI *cped_fn)(const nat_ref *);
        sa_hk.player_cped = ((cped_fn)(g_image_base + INV_CPED_RVA))(&ped);
    }
    if (!sa.on) {
        sa.on = 1;
        sa.logged = 0;
        sa.saved_flag = (int)(nat_call(N_GET_PED_CONFIG_FLAG, (uint64_t[3]){ped.a, ped.b, 214}, 3, NULL) & 1);
        nat_call(N_SET_PED_CONFIG_FLAG, (uint64_t[4]){ped.a, ped.b, 214, 1}, 4, NULL);
    }
    if (tick_n % 30 == 3) nat_call(N_SET_PED_CONFIG_FLAG, (uint64_t[4]){ped.a, ped.b, 214, 1}, 4, NULL);
    nat_call(N_ENABLE_CONTROL_ACTION, (uint64_t[2]){0, 0x07ce1e61u}, 2, NULL);
    nat_call(N_ENABLE_CONTROL_ACTION, (uint64_t[2]){0, 0xf84fa74fu}, 2, NULL);
    if (!shot.a && !shot.b) return;
    for (int i = 0; i < 8; i++)
        if (sa.ent[i].a == shot.a && sa.ent[i].b == shot.b) return;
    int pr = (int)nat_call(N_GET_ENTITY_PROOFS, (uint64_t[2]){shot.a, shot.b}, 2, NULL);
    int dm = (int)(nat_call(N_GET_ENTITY_CAN_BE_DAMAGED, (uint64_t[2]){shot.a, shot.b}, 2, NULL) & 1);
    if (!pr && dm) return;
    int k = sa.next++ & 7;
    if (sa.ent[k].a || sa.ent[k].b) {
        nat_call(N_SET_ENTITY_PROOFS, (uint64_t[4]){sa.ent[k].a, sa.ent[k].b, (uint32_t)sa.proofs[k], 0}, 4, NULL);
        nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, (uint64_t[3]){sa.ent[k].a, sa.ent[k].b, (uint64_t)sa.dmg[k]}, 3, NULL);
    }
    sa.ent[k] = shot;
    sa.proofs[k] = pr;
    sa.dmg[k] = dm;
    nat_call(N_SET_ENTITY_PROOFS, (uint64_t[4]){shot.a, shot.b, 0, 0}, 4, NULL);
    nat_call(N_SET_ENTITY_CAN_BE_DAMAGED, (uint64_t[3]){shot.a, shot.b, 1}, 3, NULL);
}

/* Fallback punch detector: GET_MELEE_TARGET_FOR_PED stays empty in this build. */
static struct {
    nat_ref tgt;
    int hp, push, prev;
    unsigned at;
    float dx, dy;
} mpun;

static void melee_press_tick(nat_ref ped, unsigned tick_n, int sp, int ep, float p) {
    game_pad pad;
    input_game_pad(&pad);
    if (my_vehicle(ped).a) {
        mpun.tgt.a = mpun.tgt.b = 0, mpun.push = 0, mpun.prev = 0;
        return;
    }
    int down = !menu_is_open() && (pad.buttons & GP_X) && !(pad.buttons & GP_L3);
    int edge = down && !mpun.prev;
    mpun.prev = down;
    float h = entity_heading(ped) * 0.0174533f, fx = -sinf(h), fy = cosf(h);
    if (mpun.push > 0) {
        if (exists(mpun.tgt)) {
            float s = p * 5.0f + 8.0f;
            nat_call(N_ACTIVATE_PHYSICS, (uint64_t[2]){mpun.tgt.a, mpun.tgt.b}, 2, NULL);
            set_velocity(mpun.tgt, (vec3){mpun.dx * s, mpun.dy * s, p * 1.5f + 4.0f});
        }
        if (--mpun.push == 0) mpun.tgt.a = mpun.tgt.b = 0;
        return;
    }
    if (edge) {
        /* Unarmed hashes or melee weapon (weapon_flags bit 0). */
        uint32_t w = current_weapon(ped);
        int melee = !w || w == 0x5595784fu || w == 0xa2719263u;
        for (int i = 0; i < WEAPON_FLAG_COUNT && !melee; i++)
            if (weapon_flags[i].hash == w) melee = weapon_flags[i].flags & 1;
        if (!melee) return;
        nat_ref list[64], best = {0, 0};
        int n = nearby(ped, 0, list, 64);
        vec3 me = coords_of(ped);
        float bd = 20.25f;
        for (int i = 0; i < n; i++) {
            if (same(list[i], ped) || health(list[i]) <= 0) continue;
            vec3 q = coords_of(list[i]);
            float dx = q.x - me.x, dy = q.y - me.y, d2 = dx * dx + dy * dy;
            if (d2 >= bd || (q.z - me.z) * (q.z - me.z) >= 9.0f) continue;
            if (0.3f * sqrtf(d2) < fx * dx + fy * dy) bd = d2, best = list[i];
        }
        if (best.a) {
            mpun.tgt = best;
            mpun.hp = health(best);
            mpun.at = tick_n;
            nat_call(N_CLEAR_ENTITY_LAST_DAMAGE_ENTITY, (uint64_t[2]){best.a, best.b}, 2, NULL);
            log_printf("features: punch: target %.1f m in front, health %d", sqrtf(bd), mpun.hp);
        }
        return;
    }
    if (!mpun.tgt.a) return;
    if (!exists(mpun.tgt) || tick_n - mpun.at >= 21) {
        mpun.tgt.a = mpun.tgt.b = 0;
        return;
    }
    int dmg = (int)(nat_call(N_HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, (uint64_t[6]){mpun.tgt.a, mpun.tgt.b, ped.a, ped.b, 0, 0}, 6, NULL) & 1);
    int hp = health(mpun.tgt);
    if (!dmg && hp >= mpun.hp) return;
    melee_hits++;
    log_printf("features: punch landed (damaged by player %d, health %d -> %d): %s%s", dmg, mpun.hp, hp,
               ep ? "explosion " : "", sp ? "throw" : "");
    if (ep) {
        melee_proof(ped, 1);
        mel.proofed = 1;
        mel.proof_until = tick_n + 45;
        explode_at(ped, coords_of(mpun.tgt));
    }
    if (sp) {
        mpun.dx = fx, mpun.dy = fy;
        mpun.push = 3;
    } else {
        mpun.tgt.a = mpun.tgt.b = 0;
    }
}

static void melee_tick(nat_ref ped, unsigned tick_n) {
    int sp = menu_get(PG_FUNGUNS, r.fg_spunch), ep = menu_get(PG_FUNGUNS, r.fg_epunch),
        ohk = menu_get(PG_FUNGUNS, r.fg_ohk);
    if (mel.proofed && (int)(tick_n - mel.proof_until) >= 0) {
        mel.proofed = 0;
        melee_proof(ped, 0);
        if (menu_get(PG_SELF, r.god)) set_invincible(ped, 1);
    }
    if (!sp && !ep && !ohk) { mel.tgt.a = mel.tgt.b = 0; mel.push = 0; return; }
    int pw = menu_get(PG_FUNGUNS, r.fg_ppow);
    float p = pw < 1 ? 1.0f : pw > 10 ? 10.0f : (float)pw;
    if (sp || ep) melee_press_tick(ped, tick_n, sp, ep, p);
    else mpun.tgt.a = mpun.tgt.b = 0, mpun.push = 0;
    if (mel.push > 0) {
        if (exists(mel.tgt)) {
            float s = p * 4.0f + 6.0f;
            set_velocity(mel.tgt, (vec3){mel.dx * s, mel.dy * s, p + 2.0f});
        }
        if (--mel.push == 0) mel.tgt.a = mel.tgt.b = 0;
        return;
    }
    nat_ref t = {0, 0};
    uint64_t a[2] = {ped.a, ped.b};
    uint64_t ret[4] = {0};
    nat_call(N_GET_MELEE_TARGET_FOR_PED, a, 2, ret);
    t.a = ret[0];
    t.b = ret[1];
    if (t.a || t.b) {
        if (!same(t, mel.tgt)) { mel.tgt = t; mel.hp = health(t); }
        mel.seen = tick_n;
    }
    if (!(mel.tgt.a || mel.tgt.b) || !exists(mel.tgt)) { mel.tgt.a = mel.tgt.b = 0; return; }
    if (tick_n - mel.seen >= 31) { mel.tgt.a = mel.tgt.b = 0; return; }
    int h = health(mel.tgt);
    if (h >= mel.hp) { mel.hp = h; return; }
    mel.hp = h;
    melee_hits++;
    vec3 tp = coords_of(mel.tgt), me = coords_of(ped);
    uint64_t rg[2] = {mel.tgt.a, mel.tgt.b};
    if (h > 0 && (ohk || (sp && !(nat_call(N_IS_PED_RAGDOLL, rg, 2, NULL) & 1)))) set_health(mel.tgt, 0);
    if (ep) {
        melee_proof(ped, 1);
        mel.proofed = 1;
        mel.proof_until = tick_n + 45;
        explode_at(ped, tp);
    }
    if (sp) {
        float dx = tp.x - me.x, dy = tp.y - me.y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
        mel.dx = dx / d;
        mel.dy = dy / d;
        mel.push = 4;
    }
}

/* Modes: 1 Riot (0xe3410bc9), 2 Aggressive (0x4bad542c), 3 Purge (alternating 0x80ff5c4b/0xe3410bc9); skip 0x6f0783f5. */
#define PED_CHAOS_MAX 48
static struct {
    int mode, n;
    ULONGLONG next;
    struct { nat_ref p; uint32_t group; } at[PED_CHAOS_MAX];
} pc;

static void chaos_tick(nat_ref ped);
static void zombie_tick(nat_ref ped);
static void ped_chaos_tick(nat_ref ped) {
    int mode = r.ch_ped >= 0 ? menu_get(PG_CHAOS, r.ch_ped) : 0;
    if (mode != pc.mode) {
        for (int i = 0; i < pc.n; i++) {
            nat_ref q = pc.at[i].p;
            if (!exists(q)) continue;
            nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){q.a, q.b, pc.at[i].group}, 3, NULL);
            nat_call(N_VI_CLEAR_TASKS_REVIVE, (uint64_t[7]){q.a, q.b, 0, 0, 1, 1, 0}, 7, NULL);
        }
        if (pc.n) log_printf("features: ped chaos: %d peds put back", pc.n);
        pc.n = 0;
        pc.mode = mode;
    }
    if (!mode || pc.n >= PED_CHAOS_MAX) return;
    ULONGLONG now = GetTickCount64();
    if (now < pc.next) return;
    pc.next = now + 1000;
    /* Re-apply relationship group for scenario/law peds reset by the game. */
    for (int k = 0; k < pc.n; k++) {
        nat_ref q = pc.at[k].p;
        if (!exists(q)) continue;
        uint32_t ng = mode == 2 ? 0x4bad542cu : mode == 3 && !(k & 1) ? 0x80ff5c4bu : 0xe3410bc9u;
        if ((uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){q.a, q.b}, 2, NULL) != ng)
            nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){q.a, q.b, ng}, 3, NULL);
    }
    nat_ref list[64];
    int cnt = nearby(ped, 0, list, 64), took = 0;
    vec3 me = coords_of(ped);
    for (int i = 0; i < cnt && took < 8 && pc.n < PED_CHAOS_MAX; i++) {
        nat_ref q = list[i];
        if (same(q, ped) || !is_human(q)) continue;
        if (nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){q.a, q.b}, 2, NULL) & 0xff) continue;
        vec3 p = coords_of(q);
        float dx = p.x - me.x, dy = p.y - me.y;
        if (dx * dx + dy * dy >= 3600.0f) continue;
        int dup = 0;
        for (int j = 0; j < pc.n && !dup; j++) dup = same(pc.at[j].p, q);
        if (dup) continue;
        uint32_t g = (uint32_t)nat_call(N_GET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[2]){q.a, q.b}, 2, NULL);
        if (g == 0x6f0783f5u) continue;
        int k = pc.n++;
        pc.at[k].p = q, pc.at[k].group = g;
        uint32_t ng = mode == 2 ? 0x4bad542cu : mode == 3 && !(k & 1) ? 0x80ff5c4bu : 0xe3410bc9u;
        nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){q.a, q.b, ng}, 3, NULL);
        nat_ref t = {0, 0};
        if (mode == 2 || (mode == 3 && !(k & 1))) t = ped;
        else if (k > 0) t = pc.at[k - 1].p;
        if (t.a && exists(t))
            nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){q.a, q.b, t.a, t.b, 0, 0, (uint64_t)(int64_t)-1, 0}, 8, NULL);
        took++;
    }
    if (took) log_printf("features: ped chaos mode %d: %d recruited (%d in all)", mode, took, pc.n);
}

static int has_weapon(nat_ref ped, uint32_t hash);
static struct {
    uint8_t has[(WEAPON_COUNT + 7) / 8];
    int scan, give; /* give: next weapon index to restore, or -1 */
    nat_ref ped;
} kw = {.give = -1};

static void keep_weapons_tick(nat_ref ped, unsigned tick_n) {
    if (!same(ped, kw.ped)) {
        int had = kw.ped.a != 0;
        kw.ped = ped;
        kw.give = had && r.md_keepw >= 0 && menu_get(PG_MODEL, r.md_keepw) ? 0 : -1;
        if (kw.give == 0) log_printf("features: keep weapons: new body, handing weapons back");
        if (kw.give < 0) memset(kw.has, 0, sizeof kw.has), kw.scan = 0;
        return;
    }
    if (kw.give >= 0) {
        if (tick_n % 4) return;
        while (kw.give < WEAPON_COUNT && !(kw.has[kw.give >> 3] >> (kw.give & 7) & 1)) kw.give++;
        if (kw.give >= WEAPON_COUNT) {
            kw.give = -1;
            return;
        }
        uint32_t h = weapons[kw.give].hash;
        if (!has_weapon(ped, h)) {
            item_give(ped, h, 1);
            log_printf("features: keep weapons: gave %s back", weapons[kw.give].name);
        }
        kw.give++;
        return;
    }
    for (int k = 0; k < 4; k++, kw.scan = (kw.scan + 1) % WEAPON_COUNT) {
        int i = kw.scan;
        if (has_weapon(ped, weapons[i].hash)) kw.has[i >> 3] |= (uint8_t)(1 << (i & 7));
        else kw.has[i >> 3] &= (uint8_t)~(1 << (i & 7));
    }
}

static void fun_world_tick(nat_ref ped, unsigned tick_n) {
    if (menu_get(PG_CHAOS, r.ch_light_storm) && tick_n % 45 == 0)
        nat_call(N_FORCE_LIGHTNING_FLASH, NULL, 0, NULL);
    if (menu_get(PG_INSANITY, r.in_launch_loop) && tick_n % 30 == 0)
        launch_everything(ped);
    if (menu_get(PG_INSANITY, r.in_traffic) && tick_n % 15 == 0) {
        nat_ref list[32], mine = my_vehicle(ped);
        int n = nearby(ped, 1, list, 32);
        for (int i = 0; i < n; i++) {
            if (list[i].a == mine.a && list[i].b == mine.b) continue;
            boost(list[i]);
        }
    }
    if (menu_get(PG_INSANITY, r.in_magnet) && tick_n % 10 == 0) {
        float yaw = cam_yaw();
        vec3 me = coords_of(ped);
        pull_to(ped, (vec3){me.x - sinf(yaw) * 18.0f, me.y + cosf(yaw) * 18.0f, me.z + 4.0f}, 18.0f);
    }
    if (menu_get(PG_INSANITY, r.in_pinball) && tick_n % 15 == 0) {
        nat_ref list[32], mine = my_vehicle(ped);
        int n = nearby(ped, 1, list, 32);
        for (int i = 0; i < n; i++) {
            if (list[i].a == mine.a && list[i].b == mine.b) continue;
            float ang = (float)((tick_n + i * 37) % 360) * 0.0174533f;
            vec3 v = {cosf(ang) * 25.0f, sinf(ang) * 25.0f, 8.0f};
            set_velocity(list[i], v);
        }
    }
    if (menu_get(PG_WORLDSKY, r.ws_nograv) && tick_n % 20 == 0) {
        nat_ref list[32], mine = my_vehicle(ped);
        for (int veh = 0; veh < 2; veh++) {
            int n = nearby(ped, veh, list, 32);
            for (int i = 0; i < n; i++) {
                if ((list[i].a == ped.a && list[i].b == ped.b) || (list[i].a == mine.a && list[i].b == mine.b)) continue;
                ped_bool(N_SET_ENTITY_HAS_GRAVITY, list[i], 0);
            }
        }
    }
    if ((menu_get(PG_WORLDSKY, r.ws_bh) || menu_get(PG_FUNGUNS, r.fg_bh)) && tick_n % 6 == 0) {
        int s = menu_get(PG_WORLDSKY, r.ws_bh) ? menu_get(PG_WORLDSKY, r.ws_bh_str) : menu_get(PG_FUNGUNS, r.fg_bh_str);
        black_hole_tick(ped, s > 0 ? (float)s * 3.0f : 20.0f);
    } else if (!menu_get(PG_WORLDSKY, r.ws_bh) && !menu_get(PG_FUNGUNS, r.fg_bh)) {
        bh.on = 0;
    }
    if ((menu_get(PG_WORLDSKY, r.ws_meteor) || menu_get(PG_WORLDSKY, r.ws_fireworks)) && tick_n % 40 == 0) {
        vec3 me = coords_of(ped);
        float ang = (float)(tick_n % 360) * 0.0174533f;
        vec3 p = {me.x + cosf(ang) * 25.0f, me.y + sinf(ang) * 25.0f,
                  me.z + (menu_get(PG_WORLDSKY, r.ws_fireworks) ? 20.0f : 2.0f)};
        explode_at(ped, p);
    }
    melee_tick(ped, tick_n);
    int shooting = (int)(nat_call(N_IS_PED_SHOOTING, (uint64_t[2]){ped.a, ped.b}, 2, NULL) & 1);
    if (shooting && menu_get(PG_FUNGUNS, r.fg_shoot_veh) && !my_vehicle(ped).a) shoot_vehicle_fire(ped, tick_n);
    if (shooting && menu_get(PG_FUNGUNS, r.fg_shoot_ped) && !my_vehicle(ped).a)
        shoot_ped_fire(ped, tick_n, menu_get(PG_FUNGUNS, r.fg_shoot_ped));
    if (shooting && menu_get(PG_FUNGUNS, r.fg_any)) {
        /* Raycast first (free-aim native is empty unless locked on), then fall back to free-aim. */
        nat_ref tgt = {0, 0};
        uint64_t cr[4] = {0};
        nat_call(N_GET_FINAL_RENDERED_CAM_COORD, NULL, 0, cr);
        float c[3];
        memcpy(c, cr, 12);
        vec3 d = cam_forward(), hp = {0};
        int rh = ray_hit((vec3){c[0] + d.x, c[1] + d.y, c[2] + d.z},
                         (vec3){c[0] + d.x * 300.0f, c[1] + d.y * 300.0f, c[2] + d.z * 300.0f}, 0x1f, ped, &hp);
        if (rh && exists(ray_last_ent)) tgt = ray_last_ent;
        nat_ref fa = {0, 0};
        if (!tgt.a) {
            uint64_t fc[2] = {0, (uint64_t)(uintptr_t)&fa};
            if ((nat_call(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, fc, 2, NULL) & 1) && fa.a && exists(fa)) tgt = fa;
        }
        if (sa.logged < 8) {
            sa.logged++;
            log_printf("features: shoot anywhere: ray %s at %.1f m, entity %llx:%llx (exists %d), free aim %llx, using %llx",
                       rh ? "hit" : "missed",
                       rh ? sqrtf((hp.x - c[0]) * (hp.x - c[0]) + (hp.y - c[1]) * (hp.y - c[1]) + (hp.z - c[2]) * (hp.z - c[2])) : 0.0f,
                       (unsigned long long)ray_last_ent.a, (unsigned long long)ray_last_ent.b, ray_last_ent.a ? exists(ray_last_ent) : 0,
                       (unsigned long long)fa.a, (unsigned long long)tgt.a);
        }
        anywhere_tick(ped, tick_n, tgt);
    } else {
        anywhere_tick(ped, tick_n, (nat_ref){0, 0});
    }
    if (shooting || menu_get(PG_FUNGUNS, r.fg_grav)) {
        nat_ref tgt = {0, 0};
        uint64_t a[2] = {0, (uint64_t)(uintptr_t)&tgt};
        int aimed = (int)(nat_call(N_GET_ENTITY_PLAYER_IS_FREE_AIMING_AT, a, 2, NULL) & 1);
        if (aimed && tgt.a) {
            if (shooting && menu_get(PG_BULLETS, r.bl_oneshot)) set_health(tgt, 0);
            if (shooting && menu_get(PG_BULLETS, r.bl_exp)) explode_at(ped, coords_of(tgt));
            if (shooting && menu_get(PG_FUNGUNS, r.fg_tp)) put_at(ped, coords_of(tgt));
            if (menu_get(PG_FUNGUNS, r.fg_grav)) {
                float yaw = cam_yaw();
                vec3 me = coords_of(ped);
                vec3 hold = {me.x - sinf(yaw) * 8.0f, me.y + cosf(yaw) * 8.0f, me.z + 2.0f};
                put_at(tgt, hold);
            }
        }
    }
}

#define SHOT_VEH_MODEL 0xda58f0e6efc40711ull
static struct {
    nat_ref ring[6];
    int n, at;
    int pending;
    unsigned last;
    ULONGLONG deadline;
    vec3 dir;
    int fired;
    nat_ref cur;
    int push;
} sv;

static void model_request(uint64_t h);
static void vehicle_create(uint64_t model, vec3 p, float heading);
static void delete_ped(nat_ref p);

static int shot_veh_known(nat_ref v) {
    for (int i = 0; i < sv.n; i++)
        if (same(sv.ring[i], v)) return 1;
    return 0;
}

static void shoot_vehicle_fire(nat_ref ped, unsigned tick_n) {
    if (sv.pending || tick_n - sv.last < 12) return;
    if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){SHOT_VEH_MODEL}, 1, NULL) & 1)) {
        model_request(SHOT_VEH_MODEL);
        return;
    }
    float yaw = cam_yaw(), pitch = cam_pitch();
    sv.dir = (vec3){-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
    vec3 me = coords_of(ped);
    vec3 p = {me.x + sv.dir.x * 7.0f, me.y + sv.dir.y * 7.0f, me.z + 0.9f + sv.dir.z * 7.0f};
    vehicle_create(SHOT_VEH_MODEL, p, yaw * 57.29578f);
    sv.pending = 1;
    sv.last = tick_n;
    sv.deadline = GetTickCount64() + 3000;
}

static void shoot_vehicle_tick(nat_ref ped) {
    /* Preload model while enabled so single-shot weapons fire immediately. */
    static ULONGLONG ask;
    if (menu_get(PG_FUNGUNS, r.fg_shoot_veh) && GetTickCount64() >= ask) {
        ask = GetTickCount64() + 1000;
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){SHOT_VEH_MODEL}, 1, NULL) & 1)) model_request(SHOT_VEH_MODEL);
    }
    /* Re-apply velocity for a few ticks; newly spawned vehicles damp a single set. */
    if (sv.push > 0) {
        if (exists(sv.cur)) set_velocity(sv.cur, (vec3){sv.dir.x * 70.0f, sv.dir.y * 70.0f, sv.dir.z * 70.0f});
        sv.push--;
    }
    if (!sv.pending) return;
    if (GetTickCount64() > sv.deadline) { sv.pending = 0; return; }
    nat_ref list[64];
    int cnt = nearby(ped, 1, list, 64);
    vec3 me = coords_of(ped);
    for (int i = 0; i < cnt; i++) {
        if (model_of(list[i]) != SHOT_VEH_MODEL || shot_veh_known(list[i]) || same(list[i], vs.made)) continue;
        vec3 q = coords_of(list[i]);
        if ((q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y) > 15.0f * 15.0f) continue;
        set_velocity(list[i], (vec3){sv.dir.x * 70.0f, sv.dir.y * 70.0f, sv.dir.z * 70.0f});
        sv.cur = list[i];
        sv.push = 4;
        if (sv.n == 6) {
            if (exists(sv.ring[sv.at])) delete_ped(sv.ring[sv.at]);
            sv.ring[sv.at] = list[i];
            sv.at = (sv.at + 1) % 6;
        } else {
            sv.ring[sv.n++] = list[i];
        }
        sv.fired++;
        sv.pending = 0;
        return;
    }
}

static const uint64_t shot_ped_models[10] = {0, 0x0323ea959daf6d5cull, 0x90672f82474e460full, 0xe69175f200b551c1ull,
    0x1bbce74e70dfe583ull, 0x502a0dac6f986643ull, 0xd824844d21a18524ull, 0xf54fe917bd4c3602ull,
    0xd955e0d015e02b62ull, 0xf66d786383a564c6ull};
static struct {
    nat_ref ring[8], cur;
    int n, at, pending, push, fired;
    unsigned last;
    ULONGLONG deadline;
    uint64_t model;
    vec3 dir;
} sp;

static int shot_ped_known(nat_ref v) {
    for (int i = 0; i < sp.n; i++)
        if (same(sp.ring[i], v)) return 1;
    return 0;
}

static void shoot_ped_fire(nat_ref ped, unsigned tick_n, int kind) {
    if (kind < 1 || kind > 9 || sp.pending || tick_n - sp.last < 8) return;
    uint64_t m = shot_ped_models[kind];
    if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){m}, 1, NULL) & 1)) {
        model_request(m);
        return;
    }
    float yaw = cam_yaw(), pitch = cam_pitch();
    sp.dir = (vec3){-sinf(yaw) * cosf(pitch), cosf(yaw) * cosf(pitch), sinf(pitch)};
    vec3 me = coords_of(ped);
    vec3 p = {me.x + sp.dir.x * 2.5f, me.y + sp.dir.y * 2.5f, me.z + 0.4f + sp.dir.z * 2.5f};
    spawn_ped_async(m, p, yaw * 57.29578f);
    sp.model = m;
    sp.pending = 1;
    sp.last = tick_n;
    sp.deadline = GetTickCount64() + 3000;
}

static void shoot_ped_tick(nat_ref ped) {
    static ULONGLONG ask;
    int kind = menu_get(PG_FUNGUNS, r.fg_shoot_ped);
    if (kind >= 1 && kind <= 9 && GetTickCount64() >= ask) {
        ask = GetTickCount64() + 1000;
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){shot_ped_models[kind]}, 1, NULL) & 1))
            model_request(shot_ped_models[kind]);
    }
    /* Standing peds ignore set_velocity, so also step their position for 0.3 s. */
    static ULONGLONG push_last, push_until;
    if (sp.push > 0) {
        ULONGLONG now = GetTickCount64();
        if (sp.push == 3) push_until = now + 300, push_last = now;
        float dt = (float)(now - push_last) / 1000.0f;
        push_last = now;
        if (dt > 0.05f) dt = 0.05f;
        if (exists(sp.cur)) {
            vec3 v = {sp.dir.x * 35.0f, sp.dir.y * 35.0f, sp.dir.z * 35.0f + 3.0f}, q = coords_of(sp.cur);
            set_velocity(sp.cur, v);
            if (dt > 0) put_at(sp.cur, (vec3){q.x + v.x * dt, q.y + v.y * dt, q.z + v.z * dt});
        }
        if (sp.push > 1 || now >= push_until) sp.push--;
    }
    if (!sp.pending) return;
    if (GetTickCount64() > sp.deadline) { sp.pending = 0; return; }
    nat_ref list[64];
    int cnt = nearby(ped, 0, list, 64);
    vec3 me = coords_of(ped);
    for (int i = 0; i < cnt; i++) {
        if (same(list[i], ped) || model_of(list[i]) != sp.model || shot_ped_known(list[i])) continue;
        vec3 q = coords_of(list[i]);
        if ((q.x - me.x) * (q.x - me.x) + (q.y - me.y) * (q.y - me.y) > 10.0f * 10.0f) continue;
        sp.cur = list[i];
        sp.push = 3;
        if (sp.n == 8) {
            if (exists(sp.ring[sp.at])) delete_ped(sp.ring[sp.at]);
            sp.ring[sp.at] = list[i];
            sp.at = (sp.at + 1) % 8;
        } else {
            sp.ring[sp.n++] = list[i];
        }
        sp.fired++;
        sp.pending = 0;
        return;
    }
}

#define ZOMBIES_MAX 24
static const uint64_t zombie_models[3] = {0xfbc06c02c6060292ull, 0xcf33e8150110e5c8ull, 0x45ab7e764ce674a0ull};
static struct {
    int n, model, stage; /* stage: 0 idle, 1 loading model, 2 finding spawn */
    nat_ref at[ZOMBIES_MAX];
    ULONGLONG dead_since[ZOMBIES_MAX];
    ULONGLONG next, next_task, deadline;
    vec3 spot;
    uint32_t seed;
} zb;

static void zombie_drop(int i) {
    delete_ped(zb.at[i]);
    zb.at[i] = zb.at[--zb.n];
    zb.dead_since[i] = zb.dead_since[zb.n];
}

static void zombie_attack(nat_ref z, nat_ref ped) {
    nat_call(N_TASK_COMBAT_PED, (uint64_t[8]){z.a, z.b, ped.a, ped.b, 0, 0, (uint64_t)(int64_t)-1, 0}, 8, NULL);
}

static void zombie_tick(nat_ref ped) {
    int on = r.ch_zombie >= 0 && menu_get(PG_CHAOS, r.ch_zombie);
    if (!on) {
        if (zb.n) log_printf("features: zombie mode off: %d zombies deleted", zb.n);
        while (zb.n) zombie_drop(zb.n - 1);
        zb.stage = 0;
        return;
    }
    float zero = 0.0f;
    uint64_t z0[1] = {0};
    memcpy(&z0[0], &zero, 4);
    nat_call(N_ZOMBIE_DENSITY_A, z0, 1, NULL);
    nat_call(N_ZOMBIE_DENSITY_B, z0, 1, NULL);
    ULONGLONG now = GetTickCount64();
    vec3 me = coords_of(ped);
    if (now >= zb.next) {
        zb.next = now + 1000;
        int retask = now >= zb.next_task;
        if (retask) zb.next_task = now + 10000;
        for (int i = zb.n - 1; i >= 0; i--) {
            nat_ref z = zb.at[i];
            if (!exists(z)) {
                zb.at[i] = zb.at[--zb.n], zb.dead_since[i] = zb.dead_since[zb.n];
                continue;
            }
            vec3 p = coords_of(z);
            float d2 = (p.x - me.x) * (p.x - me.x) + (p.y - me.y) * (p.y - me.y);
            int dead = (int)(nat_call(N_IS_ENTITY_DEAD, (uint64_t[2]){z.a, z.b}, 2, NULL) & 0xff);
            if (dead && !zb.dead_since[i]) zb.dead_since[i] = now;
            if (d2 > 22500.0f || (dead && now - zb.dead_since[i] > 20000)) {
                zombie_drop(i);
                continue;
            }
            if (retask && !dead) zombie_attack(z, ped);
        }
    }
    int want = r.ch_zombies >= 0 ? menu_get(PG_CHAOS, r.ch_zombies) : 8;
    if (want < 1) want = 1;
    if (want > ZOMBIES_MAX) want = ZOMBIES_MAX;
    uint64_t mdl = zombie_models[zb.model];
    if (zb.stage == 0) {
        if (zb.n >= want) return;
        model_request(mdl);
        zb.stage = 1;
        zb.deadline = now + 10000;
        return;
    }
    if (zb.stage == 1) {
        if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){mdl}, 1, NULL) & 1)) {
            if (now > zb.deadline) zb.stage = 0, zb.model = (zb.model + 1) % 3;
            else model_request(mdl);
            return;
        }
        zb.seed = zb.seed * 1103515245u + 12345u + (uint32_t)now;
        float ang = (float)(zb.seed % 360) * 0.0174533f, dist = 25.0f + (float)((zb.seed >> 9) % 21);
        vec3 p = {me.x + cosf(ang) * dist, me.y + sinf(ang) * dist, me.z};
        float wh[4] = {0}, nrm[4] = {0};
        float pv[4] = {p.x, p.y, p.z + 50.0f, 0};
        uint64_t a[4] = {0, 0, (uint64_t)(uintptr_t)wh, (uint64_t)(uintptr_t)nrm};
        memcpy(&a[0], pv, 16);
        if (nat_call(N_GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, a, 4, NULL) & 1) p.z = wh[0] + 0.5f;
        zb.spot = p;
        spawn_ped_async(mdl, p, ang * 57.29578f + 180.0f);
        zb.stage = 2;
        zb.deadline = now + 5000;
        return;
    }
    nat_ref list[64], found = {0, 0};
    int cnt = nearby(ped, 0, list, 64);
    float best = 100.0f;
    for (int i = 0; i < cnt; i++) {
        if (model_of(list[i]) != mdl) continue;
        int known = same(list[i], ped);
        for (int k = 0; k < zb.n && !known; k++) known = same(zb.at[k], list[i]);
        if (known) continue;
        vec3 p = coords_of(list[i]);
        float d = (p.x - zb.spot.x) * (p.x - zb.spot.x) + (p.y - zb.spot.y) * (p.y - zb.spot.y);
        if (d < best) best = d, found = list[i];
    }
    if (found.a) {
        int k = zb.n++;
        zb.at[k] = found, zb.dead_since[k] = 0;
        nat_call(N_SET_PED_RELATIONSHIP_GROUP_HASH, (uint64_t[3]){found.a, found.b, 0x00f2bfe2u}, 3, NULL);
        zombie_attack(found, ped);
        log_printf("features: zombie %d of %d in (model %d)", zb.n, want, zb.model);
    } else if (now < zb.deadline) {
        return;
    } else {
        log_printf("features: zombie spawn of model %d not found", zb.model);
    }
    zb.model = (zb.model + 1) % 3;
    zb.stage = 0;
}

#define CB_SLOTS 8
#define CB_REQS 4
#define CB_DUFFEL 0xcc8b2ec5037e818dull
static struct {
    nat_ref ent;
    int value;
} cb_bag[CB_SLOTS];
static struct {
    uint64_t model;
    vec3 at;
    int value, stage; /* stage: 0 free, 1 loading, 2 finding spawn */
    nat_ref pre;
    ULONGLONG deadline;
} cb_req[CB_REQS];
static int64_t cb_pending;
static int64_t cb_paid;
static int cb_taken;
static int cb_outs;
static ULONGLONG cb_rain_next, cb_pay_next;
static uint32_t cb_seed = 0x2545f491u;

static uint32_t cb_rand(uint32_t n) {
    cb_seed ^= cb_seed << 13;
    cb_seed ^= cb_seed >> 17;
    cb_seed ^= cb_seed << 5;
    return n ? cb_seed % n : 0;
}

static int cb_known(nat_ref e) {
    for (int i = 0; i < CB_SLOTS; i++)
        if (same(cb_bag[i].ent, e)) return 1;
    return 0;
}

static int cb_valid(uint64_t model) { return (int)(nat_call(N_IS_MODEL_VALID, (uint64_t[1]){model}, 1, NULL) & 1); }

static int cb_queue(uint64_t model, vec3 at, int value) {
    if (!cb_valid(model)) {
        log_printf("features: cash bag: model %016llx isn't valid in this build", (unsigned long long)model);
        return 0;
    }
    for (int i = 0; i < CB_REQS; i++) {
        if (cb_req[i].stage) continue;
        cb_req[i].model = model;
        cb_req[i].at = at;
        cb_req[i].value = value;
        cb_req[i].stage = 1;
        cb_req[i].deadline = GetTickCount64() + 10000;
        cb_req[i].pre = closest_object(at, 5.0f, model);
        model_request(model);
        return 1;
    }
    log_printf("features: cash bag: spawn queue full");
    return 0;
}

static void cb_bag_out(nat_ref e, int value) {
    int s = -1;
    for (int i = 0; i < CB_SLOTS; i++)
        if (!cb_bag[i].ent.a || !exists(cb_bag[i].ent)) s = i;
    if (s < 0) {
        s = (int)(GetTickCount64() / 16 & 7);
        delete_ped(cb_bag[s].ent);
    }
    cb_bag[s].ent = e;
    cb_bag[s].value = value;
    cb_outs++;
    log_printf("features: cash bag %d out: $%d (%llx)", s, value, (unsigned long long)e.a);
}

static void cb_delete_all(void) {
    for (int i = 0; i < CB_SLOTS; i++) {
        if (cb_bag[i].ent.a && exists(cb_bag[i].ent)) delete_ped(cb_bag[i].ent);
        cb_bag[i].ent = (nat_ref){0, 0};
    }
}

static int cb_cash_value(void) { return r.ex_cash >= 0 ? menu_get(PG_EXTRAS, r.ex_cash) : 0; }

static void cb_tick(nat_ref ped) {
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < CB_REQS; i++) {
        if (!cb_req[i].stage) continue;
        if (now > cb_req[i].deadline) {
            log_printf("features: cash bag %016llx %s", (unsigned long long)cb_req[i].model,
                       cb_req[i].stage == 1 ? "never loaded" : "never appeared");
            cb_req[i].stage = 0;
            continue;
        }
        if (cb_req[i].stage == 1) {
            if (!(nat_call(N_HAS_MODEL_LOADED, (uint64_t[1]){cb_req[i].model}, 1, NULL) & 1)) {
                model_request(cb_req[i].model);
                continue;
            }
            uint64_t a[11] = {0};
            float v[4] = {cb_req[i].at.x, cb_req[i].at.y, cb_req[i].at.z, 0};
            a[0] = cb_req[i].model;
            memcpy(&a[1], v, 16);
            a[4] = 1; /* dynamic */
            a[10] = ASYNC_RESULT_TYPE;
            uint64_t res = nat_call(N_VI_CREATE_OBJECT_ASYNC, a, 11, NULL);
            log_printf("features: cash bag create %016llx -> %llx", (unsigned long long)cb_req[i].model,
                       (unsigned long long)res);
            cb_req[i].stage = 2;
            cb_req[i].deadline = now + 5000;
            continue;
        }
        nat_ref e = closest_object(cb_req[i].at, 5.0f, cb_req[i].model);
        if (!e.a || same(e, cb_req[i].pre) || cb_known(e)) continue;
        cb_bag_out(e, cb_req[i].value);
        cb_req[i].stage = 0;
    }
    if (!ped.a) return;
    if (r.ws_money >= 0 && menu_get(PG_WORLDSKY, r.ws_money) && now >= cb_rain_next) {
        cb_rain_next = now + 1500;
        vec3 p = coords_of(ped);
        p.x += (float)cb_rand(11) - 5.0f;
        p.y += (float)cb_rand(11) - 5.0f;
        p.z += 12.0f;
        int v = cb_cash_value();
        cb_queue(CB_DUFFEL, p, v < 1 ? 1000 : v);
    }
    vec3 me = coords_of(ped);
    for (int i = 0; i < CB_SLOTS; i++) {
        if (!cb_bag[i].ent.a) continue;
        if (!exists(cb_bag[i].ent)) {
            cb_bag[i].ent = (nat_ref){0, 0};
            continue;
        }
        vec3 b = coords_of(cb_bag[i].ent);
        float dx = b.x - me.x, dy = b.y - me.y;
        if (dx * dx + dy * dy < 1.7f) {
            cb_pending += cb_bag[i].value;
            cb_taken++;
            log_printf("features: cash bag %d taken: $%d", i, cb_bag[i].value);
            delete_ped(cb_bag[i].ent);
            cb_bag[i].ent = (nat_ref){0, 0};
            snd_play(0x45021b6fu);
        }
    }
    if (cb_pending > 0 && now >= cb_pay_next) {
        int amt = cb_pending < 100000 ? (int)cb_pending : 100000;
        int got = inv_money_add(ped, 0, amt);
        log_printf("features: cash bag pay $%d: $%d added", amt, got);
        if (got > 0) cb_pending -= got, cb_paid += got;
        else cb_pay_next = now + 1000; /* retry after 1 s if refused */
    }
}

static int cb_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_EXTRAS && e->row == r.ex_bag && r.ex_bag >= 0) {
        static const uint64_t models[3] = {CB_DUFFEL, 0xd0eb066852f87a30ull, 0xefffd54f1d2716a5ull};
        uint64_t m = 0;
        for (int i = 0; i < 3 && !m; i++)
            if (cb_valid(models[i])) m = models[i];
        int v = cb_cash_value();
        if (v < 1) v = 1;
        log_printf("features: cash bag request $%d model %016llx", v, (unsigned long long)m);
        vec3 p = in_front(ped, 4.0f);
        p.z -= 0.9f;
        if (!m) _snprintf_s(note, n, _TRUNCATE, "No stash bag model in this build");
        else if (!cb_queue(m, p, v)) _snprintf_s(note, n, _TRUNCATE, "Spawn queue busy: try again");
        else _snprintf_s(note, n, _TRUNCATE, "Stash bag: $%d", v);
        return 1;
    }
    if (e->page == PG_EXTRAS && e->row == r.ex_cash && r.ex_cash >= 0) return 1;
    if (e->page == PG_WORLDSKY && e->row == r.ws_money && r.ws_money >= 0) {
        cb_rain_next = 0;
        _snprintf_s(note, n, _TRUNCATE, e->value ? "Money rain on" : "Money rain off");
        return 1;
    }
    if (e->page == PG_REM_ENT && e->row == r.re_all && r.re_all >= 0) cb_delete_all();
    return 0;
}

static void press(nat_ref ped, int pg, int row, int value);

static struct {
    int on, cur; /* cur: active effect + 1, or 0 */
    ULONGLONG next;
    uint32_t seed;
} chaos;

static void chaos_set(nat_ref ped, int fx, int on) {
    switch (fx) {
    case 0: press(ped, PG_MOVE, r.super_jump, on); break;
    case 1: press(ped, PG_MOVE, r.slowmo, on ? 2 : 0); break;
    case 2: press(ped, PG_MOVE, r.super_run, on); break;
    case 3: press(ped, PG_STEALTH, r.invisible, on); break;
    case 4: press(ped, PG_CHAOS, r.ch_ped, on ? 1 : 0); break;
    case 5: press(ped, PG_CHAOS, r.ch_ped, on ? 3 : 0); break;
    case 6: press(ped, PG_CHAOS, r.ch_light_storm, on); break;
    case 7: press(ped, PG_BULLETS, r.bl_exp, on); break;
    case 8: press(ped, PG_WORLD, r.blackout, on); break;
    case 9:
        if (on) press(ped, PG_WEATHER, r.weather0 + (int)(chaos.seed % N_WEATHERS), 0);
        else press(ped, PG_WEATHER, r.natural, 0);
        break;
    }
}

static void chaos_tick(nat_ref ped) {
    static const char *const names[10] = {"Super jump", "Slow motion", "Super run", "Invisible", "Riot",
                                          "Purge", "Lightning storm", "Explosive bullets", "Blackout",
                                          "Weather change"};
    int on = r.ch_chaos >= 0 && menu_get(PG_CHAOS, r.ch_chaos);
    if (!on) {
        if (chaos.cur) chaos_set(ped, chaos.cur - 1, 0);
        chaos.cur = 0, chaos.on = 0;
        return;
    }
    ULONGLONG now = GetTickCount64();
    if (chaos.on && now < chaos.next) return;
    int secs = r.ch_every >= 0 ? menu_get(PG_CHAOS, r.ch_every) : 0;
    if (secs < 5) secs = 5;
    chaos.on = 1;
    chaos.next = now + (ULONGLONG)secs * 1000;
    if (chaos.cur) chaos_set(ped, chaos.cur - 1, 0);
    chaos.seed = chaos.seed * 1103515245u + 12345u + (uint32_t)now;
    int fx = (int)((chaos.seed >> 8) % 10);
    chaos.seed = chaos.seed * 1103515245u + 12345u;
    chaos_set(ped, fx, 1);
    chaos.cur = fx + 1;
    char note[64];
    _snprintf_s(note, sizeof note, _TRUNCATE, "Chaos: %s", names[fx]);
    menu_note(note);
    log_printf("features: %s", note);
}
