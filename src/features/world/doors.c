/*
 * World doors: CDoorComponent (CObject ECS comp 0x05) -> CDoorSystemData* (+0x40).
 * CDoorSystemData has 13 priority layers at +0x40..+0xa0 (layer 12 = highest priority,
 * overrides scripts). ApplyStateRequest (0x1360120) and ClearLayer (0x1219100) recompute
 * [dsd+0x34] and apply the physics latch/unlatch to the live CDoorComponent.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "core/game.h"
#include "core/log.h"
#include "core/offsets.h"
#include "features/base/common.h"
#include "features/world/doors.h"

#define DOOR_LAYER     12u
#define DOOR_LOCK_MASK 0x00380001u /* bit 0 = locked, bits 19-21 = force-unlock/conditional overrides */

typedef void(__fastcall *door_apply_fn)(uintptr_t dsd, uint16_t layer, const uint32_t req[3], uint8_t clear_first);
typedef void(__fastcall *door_clear_fn)(uintptr_t dsd, uint16_t layer);

static int door_check(void) {
    static const uint8_t p_apply[16] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                        0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x58};
    static const uint8_t p_clear[13] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30,
                                        0x48, 0x89, 0xce, 0x0f, 0xb7, 0xda};
    static int ok = -1;
    if (ok < 0) {
        uint8_t b0[16], b1[13];
        ok = g_image_base != 0 &&
             mem_read(g_image_base + DOOR_APPLY_REQ_RVA, b0, sizeof b0) && !memcmp(b0, p_apply, sizeof b0) &&
             mem_read(g_image_base + DOOR_CLEAR_LYR_RVA, b1, sizeof b1) && !memcmp(b1, p_clear, sizeof b1);
        if (!ok) log_printf("features: doors: code signature mismatch; door toggles off");
    }
    return ok;
}

/* mode: 1 = force lock, 0 = force unlock, -1 = clear our layer-12 override */
static int doors_apply(nat_ref ped, int mode, float radius) {
    ep_hdr h;
    if (!door_check() || !ep_header(&h)) return 0;
    uint32_t ncomp = 0;
    uintptr_t idx_tbl = 0, comp_mgr = 0, pbase5 = 0;
    uint64_t esize5 = 0;
    if (!mem_read(g_image_base + DOOR_ECS_NCOMP_RVA, &ncomp, 4) || ncomp <= 5 || ncomp > 32 ||
        !mem_read(g_image_base + DOOR_ECS_INDEX_RVA, &idx_tbl, 8) || !idx_tbl ||
        !mem_read(g_image_base + DOOR_ECS_MGR_RVA, &comp_mgr, 8) || !comp_mgr ||
        !mem_read(comp_mgr + 5 * 0x10, &pbase5, 8) || !pbase5 ||
        !mem_read(comp_mgr + 5 * 0x10 + 8, &esize5, 8) || esize5 < 0xa0)
        return 0;
    door_apply_fn fn_apply = (door_apply_fn)(g_image_base + DOOR_APPLY_REQ_RVA);
    door_clear_fn fn_clear = (door_clear_fn)(g_image_base + DOOR_CLEAR_LYR_RVA);
    vec3 me = coords_of(ped);
    float r2 = radius * radius;
    int changed = 0;
    uint32_t fl[256];
    for (uint32_t i0 = 0; i0 < h.count; i0 += 256) {
        uint32_t chunk = h.count - i0 < 256 ? h.count - i0 : 256;
        if (!mem_read(h.flags + (uintptr_t)i0 * 4, fl, (size_t)chunk * 4)) continue;
        for (uint32_t j = 0; j < chunk; j++) {
            ep_ent e;
            if (!ep_slot(&h, i0 + j, fl[j], 4, &e)) continue;
            float dx = e.p.x - me.x, dy = e.p.y - me.y, dz = e.p.z - me.z;
            if (dx * dx + dy * dy + dz * dz > r2) continue;
            uint32_t so = e.id & 0x1ffffu;
            uint16_t cs = 0xffff;
            if (!mem_read(idx_tbl + ((uintptr_t)so * ncomp + 5) * 2, &cs, 2) || cs == 0xffff) continue;
            uintptr_t c5 = pbase5 + (uintptr_t)cs * (size_t)esize5;
            uintptr_t dsd = 0;
            if (!mem_read(c5 + 0x40, &dsd, 8) || !dsd) continue;
            uint32_t lyr[2] = {0, 0};
            if (!mem_read(dsd + 0x40 + DOOR_LAYER * 8, lyr, 8)) continue;
            if (mode < 0) {
                if (lyr[0] || lyr[1]) {
                    fn_clear(dsd, DOOR_LAYER);
                    changed++;
                }
            } else {
                uint32_t want_val = mode ? 1u : 0u;
                if ((lyr[0] & DOOR_LOCK_MASK) != DOOR_LOCK_MASK || (lyr[1] & DOOR_LOCK_MASK) != want_val) {
                    uint32_t req[3] = {DOOR_LOCK_MASK, want_val, 0u};
                    fn_apply(dsd, DOOR_LAYER, req, 0);
                    changed++;
                }
            }
        }
    }
    return changed;
}

void doors_tick(nat_ref ped, unsigned ticks) {
    if (ticks % 10) return;
    int unlock_on = r.w_door_unlock >= 0 && menu_get(PG_WORLD, r.w_door_unlock);
    int lock_on = r.w_door_lock >= 0 && menu_get(PG_WORLD, r.w_door_lock);
    if (unlock_on)
        doors_apply(ped, 0, 25.0f);
    else if (lock_on)
        doors_apply(ped, 1, 15.0f);
}

int doors_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    if (e->page == PG_WORLD && e->row == r.w_door_unlock && r.w_door_unlock >= 0) {
        if (e->value) {
            if (r.w_door_lock >= 0 && menu_get(PG_WORLD, r.w_door_lock)) menu_set(PG_WORLD, r.w_door_lock, 0);
            int c = doors_apply(ped, 0, 25.0f);
            _snprintf_s(note, n, _TRUNCATE, "Keep doors unlocked ON (%d doors)", c);
        } else {
            int c = doors_apply(ped, -1, 35.0f);
            _snprintf_s(note, n, _TRUNCATE, "Keep doors unlocked OFF (%d restored)", c);
        }
        return 1;
    }
    if (e->page == PG_WORLD && e->row == r.w_door_lock && r.w_door_lock >= 0) {
        if (e->value) {
            if (r.w_door_unlock >= 0 && menu_get(PG_WORLD, r.w_door_unlock)) menu_set(PG_WORLD, r.w_door_unlock, 0);
            int c = doors_apply(ped, 1, 15.0f);
            _snprintf_s(note, n, _TRUNCATE, "Lock nearby doors ON (%d locked)", c);
        } else {
            int c = doors_apply(ped, -1, 35.0f);
            _snprintf_s(note, n, _TRUNCATE, "Lock nearby doors OFF (%d restored)", c);
        }
        return 1;
    }
    return 0;
}
