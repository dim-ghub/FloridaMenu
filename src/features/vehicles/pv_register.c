/* Make personal vehicle: makes the car you are in Jason's personal vehicle through the game's own story vehicle
 * service, the same script function the dealership uses. Register vehicle: marks the car as the player's own.
 *
 * Ported from chiev-vi (Lechefdev/chiev-vi, GPL-3.0): samples/trainer/trainer.hpp "Replace Jason's personal vehicle"
 * (StepRegistration, EquippedVehicleSerial, GarageItemSerial) and src/games/gta6/gta6_profile.cpp (script_call,
 * JasonVehicleService, JasonVehicleItemSerial, script heap enter/leave). Xbox 1.0.2.1 (ts 1794606036) only.
 *
 * Script functions can only be called on a script thread between the VM's own calls, so script_call is detoured:
 * after the game's outermost call on the main story thread returns, a pending registration takes one step. */

#define SCR_MAIN_STORY 0x5b5eeffeu
#define SCR_JASON 0x072b3ff4u /* VI_GET_PLAYER_CHARACTER_HASH for Jason */
#define SCR_SERIAL_DECOR 0x45eebd7du

typedef int64_t (TITLE_ABI *scr_call_fn)(void *thread, void *fnref, uint32_t argc, const void *args, void *ret, uint32_t retc);
typedef struct {
    uint32_t offset, pad;
    uintptr_t program;
} scr_fnref;

static scr_call_fn scr_orig;
static __declspec(thread) int scr_depth;
static __declspec(thread) uintptr_t scr_thread; /* main story thread while a step runs */
static volatile LONG scr_busy;

static struct {
    volatile LONG want; /* set by the menu row, cleared when the step machine finishes */
    nat_ref veh;
    ULONGLONG start, checked, grant;
    uint32_t serial, previous;
    int sent, finalized;
} reg;

static int scr_rd(uintptr_t at, void *out, size_t n) {
    PV_TRY {
        memcpy(out, (const void *)at, n);
        return 1;
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    } PV_END
}
static uintptr_t scr_ptr(uintptr_t at) {
    uintptr_t v = 0;
    return scr_rd(at, &v, 8) ? v : 0;
}
static uint32_t scr_u32(uintptr_t at) {
    uint32_t v = 0;
    return scr_rd(at, &v, 4) ? v : 0;
}

/* Program layout (resource version 111): +0x10 name hash, +0x18 u16 version, +0x2c type count, +0x30 types,
 * +0x144 import count, +0x148 imports (24 bytes: +0 program*, +8 name hash, +0xc static offset). */
static int scr_prog_ok(uintptr_t p, uint32_t hash) {
    uint16_t ver = 0;
    return p && scr_rd(p + 0x18, &ver, 2) && ver == 111 && scr_u32(p + 0x10) == hash;
}
static uintptr_t scr_import(uintptr_t prog, uint32_t hash) {
    uint32_t n = scr_u32(prog + 0x144);
    uintptr_t t = scr_ptr(prog + 0x148);
    if (!t || !n || n > 4096) return 0;
    if (scr_u32(prog + 0x10) == hash) return t;
    uint32_t lo = 1, hi = n;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        uint32_t h = scr_u32(t + 24ull * mid + 8);
        if (h == hash) return t + 24ull * mid;
        if (h < hash) lo = mid + 1;
        else hi = mid;
    }
    return 0;
}
/* The program by name: imported by the thread's root, or by one of the root's imports. */
static uintptr_t scr_program(uintptr_t thread, uint32_t hash) {
    uintptr_t root = scr_ptr(thread + 0x20);
    if (!root) return 0;
    uintptr_t e = scr_import(root, hash);
    if (e) {
        uintptr_t p = scr_ptr(e);
        return scr_prog_ok(p, hash) ? p : 0;
    }
    uint32_t n = scr_u32(root + 0x144);
    uintptr_t t = scr_ptr(root + 0x148);
    for (uint32_t i = 1; t && i < n && i < 4096; i++) {
        uintptr_t sub = scr_ptr(t + 24ull * i);
        if (!sub || sub == root) continue;
        uintptr_t se = scr_import(sub, hash);
        uintptr_t p = se ? scr_ptr(se) : 0;
        if (scr_prog_ok(p, hash)) return p;
    }
    return 0;
}
/* Field `field` of module `hash`'s statics in `thread` (thread +0x18 statics, root's import entry +0xc). */
static uintptr_t scr_static(uintptr_t thread, uint32_t hash, uint32_t field) {
    uintptr_t statics = scr_ptr(thread + 0x18), root = scr_ptr(thread + 0x20);
    if (!statics || !root) return 0;
    uintptr_t e = scr_import(root, hash);
    return e ? statics + scr_u32(e + 0xc) + field : 0;
}
/* A script object of program `hash`'s type `idx` (object +0 type, type +0x50 owner, owner +0x30 types, 136 each). */
static int scr_is_obj(uintptr_t obj, uint32_t hash, uint32_t idx) {
    uintptr_t type = obj ? scr_ptr(obj) : 0;
    uintptr_t owner = type ? scr_ptr(type + 0x50) : 0;
    if (!owner || scr_u32(owner + 0x10) != hash || scr_u32(owner + 0x2c) <= idx) return 0;
    return type == scr_ptr(owner + 0x30) + idx * 136ull;
}

/* Runs script function `offset` of program `hash` on the current main story thread, under script heap 2 (the heap
 * chiev-vi uses by default: the pooled types these functions allocate have regions there). */
static int scr_call(uint32_t hash, uint32_t offset, const uint64_t *args, uint32_t argc, uint64_t *ret, uint32_t retc) {
    uintptr_t t = scr_thread;
    uintptr_t prog = t ? scr_program(t, hash) : 0;
    if (!prog) {
        log_printf("pv_reg: program %08x not found from the story thread", hash);
        return 0;
    }
    scr_fnref ref = {offset, 0, prog};
    __declspec(align(16)) uint32_t saved[16] = {0};
    int entered = 0, ok = 1;
    PV_TRY {
        ((uint32_t * (TITLE_ABI *)(uint32_t *, uint32_t))(g_image_base + SCRIPT_HEAP_ENTER_RVA))(saved, 2);
        entered = 1;
        *(uint8_t *)(t + 0x10) = 1; /* running: a call made while it is 2 (returned) does nothing */
        scr_orig((void *)t, &ref, argc, args, ret, retc);
    } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    } PV_END
    if (entered) {
        PV_TRY {
            ((int64_t(TITLE_ABI *)(uint32_t *))(g_image_base + SCRIPT_HEAP_LEAVE_RVA))(saved);
        } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
            ok = 0;
        } PV_END
    }
    if (!ok) log_printf("pv_reg: script call %08x+0x%x faulted", hash, offset);
    return ok;
}

/* Jason's vehicle manager: 08D17348 static 0x4868 -> services (C3607FD5 type 0x41A) +0x58 -> manager
 * (0E8E47D1 type 0x4D1) whose +0x124 is Jason. */
static uintptr_t scr_vehicle_service(void) {
    uintptr_t cell = scr_static(scr_thread, 0x08d17348u, 0x4868);
    uintptr_t services = cell ? scr_ptr(cell) : 0;
    if (!scr_is_obj(services, 0xc3607fd5u, 0x41a)) return 0;
    uintptr_t manager = scr_ptr(services + 0x58);
    if (!scr_is_obj(manager, 0x0e8e47d1u, 0x4d1)) return 0;
    return scr_u32(manager + 0x124) == SCR_JASON ? manager : 0;
}
/* Serial of a vehicle inventory detail (48391B87 type 0x972): Jason's and flag bit 11, else 0. */
static uint32_t scr_item_serial(uintptr_t item) {
    if (!scr_is_obj(item, 0x48391b87u, 0x972)) return 0;
    uint32_t d[8];
    if (!scr_rd(item + 8, d, sizeof d)) return 0;
    return d[2] == SCR_JASON && (d[7] & (1u << 11)) ? d[3] : 0;
}
static uint32_t garage_item_serial(uint64_t inventory, const uint64_t *guid) {
    if (!guid[0] && !guid[1]) return 0;
    uint64_t item = 0, valid = 0, detail = 0;
    uint64_t lookup[4] = {inventory, guid[0], guid[1], (uint64_t)(uintptr_t)&item};
    if (!scr_call(0x08d17348u, 0x6f19f, lookup, 4, &valid, 1) || !(uint32_t)valid || !item) return 0;
    if (!scr_call(0x08d17348u, 0x2756b9, &item, 1, &detail, 1) || !detail) return 0;
    return scr_item_serial((uintptr_t)detail);
}
static int equipped_vehicle_serial(uint64_t manager, uint64_t guid[2], uint32_t *serial) {
    __declspec(align(16)) uint64_t inventory = 0, ready = 0;
    uint64_t lookup[4] = {manager, SCR_JASON, (uint64_t)(uintptr_t)&inventory, 0};
    if (!scr_call(0x0e8e47d1u, 0x4c5b7, lookup, 4, &ready, 1) || !(uint32_t)ready || !inventory) return 0;
    if (!scr_call(0x08d17348u, 0x6e0bd, &inventory, 1, guid, 2)) return 0;
    *serial = garage_item_serial(inventory, guid);
    if (*serial) return 1;
    /* After loading a save the cached GUID can still name a demoted car: walk the owned-item list. */
    uint64_t list = 0, count = 0;
    uint64_t owned[2] = {inventory, (uint64_t)(uintptr_t)&list};
    if (!scr_call(0x08d17348u, 0x612cd5, owned, 2, &ready, 1) || !list ||
        !scr_call(0xb6cb0cebu, 0x81050, &list, 1, &count, 1))
        return 0;
    for (uint32_t i = 0; i < (uint32_t)count && i < 512; i++) {
        uint64_t row[8] = {0};
        uint64_t index[2] = {list, i};
        if (!scr_call(0xb6cb0cebu, 0x810a2, index, 2, row, 8)) return 0;
        *serial = garage_item_serial(inventory, row);
        if (*serial) {
            guid[0] = row[0];
            guid[1] = row[1];
            return 1;
        }
    }
    return !(guid[0] || guid[1]); /* an unreadable cached car is not an empty garage */
}

static uint32_t player_character(void) {
    uint64_t idx = nat_call(N_GET_PLAYER_INDEX, NULL, 0, NULL);
    return (uint32_t)nat_call(N_VI_GET_PLAYER_CHARACTER_HASH, (uint64_t[1]){idx}, 1, NULL);
}
static uint32_t veh_serial(nat_ref v) {
    return (uint32_t)nat_call(N_DECOR_GET_INT, (uint64_t[3]){v.a, v.b, SCR_SERIAL_DECOR}, 3, NULL);
}

static void reg_finish(const char *msg) {
    log_printf("pv_reg: %s", msg);
    menu_note(msg);
    InterlockedExchange(&reg.want, 0);
}

static void reg_step(void) {
    ULONGLONG now = GetTickCount64();
    nat_ref ped = nat_player_ped();
    if (!reg.sent && (!same(my_vehicle(ped), reg.veh) || player_character() != SCR_JASON)) {
        reg_finish("Stay in the vehicle as Jason");
        return;
    }
    if (now - reg.start >= 10000) {
        reg_finish(reg.sent ? "Game did not confirm the swap" : "Vehicle service unavailable");
        return;
    }
    if (reg.sent && now - reg.checked < 200) return;
    uint64_t manager = scr_vehicle_service();
    if (!manager) {
        if (!reg.sent) reg_finish("Vehicle service unavailable");
        return;
    }
    reg.checked = now;
    /* A car without a serial gets one during the game's registration. */
    if (!reg.serial && exists(reg.veh)) reg.serial = veh_serial(reg.veh);
    uint32_t equipped = 0;
    __declspec(align(16)) uint64_t guid[2] = {0, 0};
    if (!equipped_vehicle_serial(manager, guid, &equipped)) {
        if (!reg.sent) reg_finish("Could not read Jason's garage");
        return;
    }
    uint64_t lookup[2] = {manager, SCR_JASON}, result = 0;
    if (!scr_call(0x0e8e47d1u, 0x2373f9, lookup, 2, &result, 1)) {
        if (!reg.sent) reg_finish("Could not read Jason's personal vehicle");
        return;
    }
    uint32_t tracked = (uint32_t)result;
    if (!reg.sent) reg.previous = tracked;
    if (reg.serial && reg.serial != UINT32_MAX && reg.serial == equipped) {
        if (tracked == equipped) {
            reg_finish(reg.sent ? "Now your personal vehicle" : "Already your personal vehicle");
            return;
        }
        if (reg.finalized || (reg.sent && now - reg.grant < 1000)) return;
        /* The garage grant can finish before its tracking callback: resume it once with the equipped GUID. */
        if (tracked && tracked != UINT32_MAX && tracked != reg.previous) {
            reg_finish("Personal vehicle changed meanwhile");
            return;
        }
        if (player_character() != SCR_JASON || !exists(reg.veh) || veh_serial(reg.veh) != equipped) return;
        uint32_t prev = tracked == UINT32_MAX ? 0 : tracked;
        uint64_t fin[9] = {manager, reg.veh.a, reg.veh.b, 1, equipped, guid[0], guid[1], prev, prev ? 1u : 0u};
        reg.finalized = reg.sent = 1;
        if (!scr_call(0x0e8e47d1u, 0x3a1a82, fin, 9, NULL, 0)) reg_finish("Game could not finish the swap");
        return;
    }
    if (reg.sent) return;
    reg.sent = 1;
    reg.grant = now;
    log_printf("pv_reg: registering %016llx:%016llx (serial %08x, equipped %08x, tracked %08x)",
               (unsigned long long)reg.veh.a, (unsigned long long)reg.veh.b, reg.serial, equipped, tracked);
    /* Same service as the shop, with the story grant cost. */
    uint64_t args[14] = {manager, reg.veh.a, reg.veh.b, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0x8ddd3e99u};
    if (!scr_call(0x0e8e47d1u, 0x3b079c, args, 14, NULL, 0)) reg_finish("Game refused the swap");
}

static TITLE_ABI int64_t scr_call_hook(void *thread, void *fnref, uint32_t argc, const void *args, void *ret, uint32_t retc) {
    scr_depth++;
    int64_t r = scr_orig(thread, fnref, argc, args, ret, retc);
    if (--scr_depth == 0 && reg.want && !scr_thread) {
        uintptr_t root = scr_ptr((uintptr_t)thread + 0x20);
        if (root && scr_u32(root + 0x10) == SCR_MAIN_STORY && InterlockedCompareExchange(&scr_busy, 1, 0) == 0) {
            scr_thread = (uintptr_t)thread;
            uint8_t state = *(volatile uint8_t *)((uintptr_t)thread + 0x10);
            PV_TRY {
                reg_step();
            } PV_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {
                log_printf("pv_reg: fault in the registration step");
                InterlockedExchange(&reg.want, 0);
                menu_note("Personal vehicle swap failed");
            } PV_END
            *(volatile uint8_t *)((uintptr_t)thread + 0x10) = state; /* give the game its thread back as it left it */
            scr_thread = 0;
            InterlockedExchange(&scr_busy, 0);
        }
    }
    return r;
}

static void pv_register_install(void) {
    static const uint8_t head[14] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x30};
    if (!nat_ok(N_DECOR_GET_INT) || !nat_ok(N_GET_PLAYER_INDEX) || !nat_ok(N_VI_GET_PLAYER_CHARACTER_HASH)) {
        log_printf("pv_reg: natives missing; Make personal vehicle stays off");
        return;
    }
    scr_orig = (scr_call_fn)hook_code(g_image_base + SCRIPT_CALL_RVA, head, sizeof head, (const void *)scr_call_hook);
    log_printf("pv_reg: script_call %s", scr_orig ? "hooked" : "NOT hooked; Make personal vehicle stays off");
}

/* Make personal vehicle row: starts the swap; the main story thread carries it out. */
static void pv_make(nat_ref ped, char *note, size_t n) {
    if (!scr_orig) {
        _snprintf_s(note, n, _TRUNCATE, "Not available on this game build");
        return;
    }
    if (reg.want) {
        _snprintf_s(note, n, _TRUNCATE, "Already working on it...");
        return;
    }
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) {
        _snprintf_s(note, n, _TRUNCATE, "Get in a vehicle first");
        return;
    }
    if (player_character() != SCR_JASON) {
        _snprintf_s(note, n, _TRUNCATE, "Only works as Jason");
        return;
    }
    reg.veh = v;
    reg.start = GetTickCount64();
    reg.checked = reg.grant = 0;
    reg.serial = reg.previous = 0;
    reg.sent = reg.finalized = 0;
    InterlockedExchange(&reg.want, 1);
    _snprintf_s(note, n, _TRUNCATE, "Making it your personal vehicle...");
}

/* Register vehicle row: the car becomes the player's own (owned, not stolen, no tracker or immobilizer, no alarm)
 * without touching the garage. */
static void veh_register(nat_ref ped, char *note, size_t n) {
    nat_ref v = my_vehicle(ped);
    if (!exists(v)) v = last_vehicle();
    if (!exists(v)) {
        _snprintf_s(note, n, _TRUNCATE, "Get in a vehicle first");
        return;
    }
    nat_call(N_SET_ENTITY_AS_MISSION_ENTITY, (uint64_t[4]){v.a, v.b, 1, 1}, 4, NULL);
    nat_call(N_PV_OWNED_12C6, (uint64_t[3]){v.a, v.b, 1}, 3, NULL); /* SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER */
    nat_call(N_PV_FLAG_200D, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);  /* SET_VEHICLE_IS_STOLEN */
    if (nat_ok(N_SET_VEHICLE_ALARM)) nat_call(N_SET_VEHICLE_ALARM, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_REMOVE_TRACKER)) nat_call(N_VI_REMOVE_TRACKER, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_A)) nat_call(N_VI_VEH_IMMOBILIZER_A, (uint64_t[3]){v.a, v.b, 0}, 3, NULL);
    if (nat_ok(N_VI_VEH_IMMOBILIZER_B)) nat_call(N_VI_VEH_IMMOBILIZER_B, (uint64_t[3]){v.a, v.b, 1}, 3, NULL);
    log_printf("veh_register: %016llx:%016llx marked owned, not stolen", (unsigned long long)v.a, (unsigned long long)v.b);
    _snprintf_s(note, n, _TRUNCATE, "Vehicle registered");
}
