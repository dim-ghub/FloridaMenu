/*
 * Embedded Lua 5.4 scripting engine for Florida.
 * Loads all *.lua files from <dll_dir>/florida_scripts/ and exposes the
 * `florida` global API (natives, entities, memory reads, tick hooks, and
 * dynamic menu rows inside Misc -> Scripts (Lua)).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "core/game.h"
#include "core/log.h"
#include "core/natives.h"
#include "ui/menu.h"
#include "features/base/common.h"
#include "features/lua/lua_engine.h"

#define LUA_MAX_ITEMS 64
#define LUA_MAX_TICKS 32
#define LUA_BUILTIN_ROWS 3 /* 0: Reload, 1: Stop, 2: Status */

typedef struct {
    char label[64];
    int kind;   /* ROW_ACTION, ROW_TOGGLE, ROW_SECTION */
    int defval; /* initial toggle value */
    int ref;    /* Lua registry callback ref (LUA_NOREF for section) */
} lua_item;

typedef struct {
    int ref;
    int alive;
} lua_tick_cb;

static struct {
    lua_State *L;
    int inited;
    int script_count;
    int err_count;
    lua_item items[LUA_MAX_ITEMS];
    int nitems;
    lua_tick_cb ticks[LUA_MAX_TICKS];
    int nticks;
    char status[64];
    wchar_t dir[MAX_PATH];
} g_lua;

/* ---- Entity handle helpers: represented in Lua as { a = u64, b = u64 } ---- */

static void push_ent(lua_State *L, nat_ref e) {
    if (!e.a) {
        lua_pushnil(L);
        return;
    }
    lua_createtable(L, 0, 2);
    lua_pushinteger(L, (lua_Integer)e.a);
    lua_setfield(L, -2, "a");
    lua_pushinteger(L, (lua_Integer)e.b);
    lua_setfield(L, -2, "b");
}

static int check_ent(lua_State *L, int idx, nat_ref *out) {
    if (!lua_istable(L, idx)) return 0;
    lua_getfield(L, idx, "a");
    lua_getfield(L, idx, "b");
    int ok = lua_isinteger(L, -2) && lua_isinteger(L, -1);
    if (ok) {
        out->a = (uint64_t)lua_tointeger(L, -2);
        out->b = (uint64_t)lua_tointeger(L, -1);
    }
    lua_pop(L, 2);
    return ok && out->a != 0;
}

/* ---- Lua `florida.*` C bindings ---- */

static int l_log(lua_State *L) {
    const char *s = luaL_checkstring(L, 1);
    log_printf("[lua] %s", s);
    return 0;
}

static int l_notify(lua_State *L) {
    const char *s = luaL_checkstring(L, 1);
    menu_note(s);
    return 0;
}

static int l_player(lua_State *L) {
    push_ent(L, nat_player_ped());
    return 1;
}

static int l_vehicle(lua_State *L) {
    nat_ref ped;
    if (lua_gettop(L) >= 1 && !lua_isnil(L, 1)) {
        if (!check_ent(L, 1, &ped)) return luaL_argerror(L, 1, "expected entity handle");
    } else {
        ped = nat_player_ped();
    }
    if (!ped.a) {
        lua_pushnil(L);
        return 1;
    }
    push_ent(L, my_vehicle(ped));
    return 1;
}

static int l_exists(lua_State *L) {
    nat_ref e;
    lua_pushboolean(L, check_ent(L, 1, &e) && exists(e));
    return 1;
}

static int l_coords(lua_State *L) {
    nat_ref e;
    if (!check_ent(L, 1, &e)) return luaL_argerror(L, 1, "expected entity handle");
    vec3 p = coords_of(e);
    lua_pushnumber(L, p.x);
    lua_pushnumber(L, p.y);
    lua_pushnumber(L, p.z);
    return 3;
}

static int l_set_coords(lua_State *L) {
    nat_ref e;
    if (!check_ent(L, 1, &e)) return luaL_argerror(L, 1, "expected entity handle");
    vec3 p = {(float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4)};
    put_at(e, p);
    return 0;
}

static int l_heading(lua_State *L) {
    nat_ref e;
    if (!check_ent(L, 1, &e)) return luaL_argerror(L, 1, "expected entity handle");
    lua_pushnumber(L, entity_heading(e));
    return 1;
}

static int l_velocity(lua_State *L) {
    nat_ref e;
    if (!check_ent(L, 1, &e)) return luaL_argerror(L, 1, "expected entity handle");
    vec3 v = {(float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4)};
    set_velocity(e, v);
    return 0;
}

static int l_model(lua_State *L) {
    nat_ref e;
    if (!check_ent(L, 1, &e)) return luaL_argerror(L, 1, "expected entity handle");
    lua_pushinteger(L, (lua_Integer)model_of(e));
    return 1;
}

static int l_nearby(lua_State *L) {
    int vehs = lua_toboolean(L, 1);
    nat_ref ped = nat_player_ped();
    nat_ref list[64];
    int n = ped.a ? nearby(ped, vehs, list, 64) : 0;
    lua_createtable(L, n, 0);
    for (int i = 0; i < n; i++) {
        push_ent(L, list[i]);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

static int l_float(lua_State *L) {
    float f = (float)luaL_checknumber(L, 1);
    uint32_t u = 0;
    memcpy(&u, &f, 4);
    lua_pushinteger(L, (lua_Integer)(uint64_t)u);
    return 1;
}

static int l_native(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    int id = nat_find_name(name);
    if (id < 0) return luaL_error(L, "unknown or unavailable native '%s'", name);
    uint64_t args[16] = {0};
    int argc = 0;
    int top = lua_gettop(L);
    for (int i = 2; i <= top && argc < 16; i++) {
        if (lua_isboolean(L, i)) {
            args[argc++] = (uint64_t)(lua_toboolean(L, i) ? 1 : 0);
        } else if (lua_isinteger(L, i)) {
            args[argc++] = (uint64_t)lua_tointeger(L, i);
        } else if (lua_isnumber(L, i)) {
            float f = (float)lua_tonumber(L, i);
            uint32_t u = 0;
            memcpy(&u, &f, 4);
            args[argc++] = (uint64_t)u;
        } else if (lua_isstring(L, i)) {
            args[argc++] = (uint64_t)(uintptr_t)lua_tostring(L, i);
        } else if (lua_istable(L, i)) {
            nat_ref e;
            if (!check_ent(L, i, &e) || argc + 2 > 16)
                return luaL_argerror(L, i, "expected entity handle {a, b}");
            args[argc++] = e.a;
            args[argc++] = e.b;
        } else if (lua_isnil(L, i)) {
            args[argc++] = 0;
        } else {
            return luaL_argerror(L, i, "unsupported native argument type");
        }
    }
    uint64_t ret[4] = {0};
    nat_call((enum nat_id)id, args, argc, ret);
    lua_pushinteger(L, (lua_Integer)ret[0]);
    lua_pushinteger(L, (lua_Integer)ret[1]);
    return 2;
}

static int l_read_u8(lua_State *L) {
    uint64_t rva = (uint64_t)luaL_checkinteger(L, 1);
    uint8_t v = 0;
    if (!g_image_base || !mem_read(g_image_base + (uintptr_t)rva, &v, 1)) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushinteger(L, v);
    return 1;
}

static int l_read_u32(lua_State *L) {
    uint64_t rva = (uint64_t)luaL_checkinteger(L, 1);
    uint32_t v = 0;
    if (!g_image_base || !mem_read(g_image_base + (uintptr_t)rva, &v, 4)) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushinteger(L, (lua_Integer)v);
    return 1;
}

static int l_read_u64(lua_State *L) {
    uint64_t rva = (uint64_t)luaL_checkinteger(L, 1);
    uint64_t v = 0;
    if (!g_image_base || !mem_read(g_image_base + (uintptr_t)rva, &v, 8)) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushinteger(L, (lua_Integer)v);
    return 1;
}

static int l_read_f32(lua_State *L) {
    uint64_t rva = (uint64_t)luaL_checkinteger(L, 1);
    float v = 0.0f;
    if (!g_image_base || !mem_read(g_image_base + (uintptr_t)rva, &v, 4)) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, v);
    return 1;
}

static int l_on_tick(lua_State *L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    if (g_lua.nticks >= LUA_MAX_TICKS) return luaL_error(L, "too many on_tick callbacks (max %d)", LUA_MAX_TICKS);
    lua_pushvalue(L, 1);
    g_lua.ticks[g_lua.nticks].ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_lua.ticks[g_lua.nticks].alive = 1;
    g_lua.nticks++;
    return 0;
}

static int l_add_action(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    if (g_lua.nitems >= LUA_MAX_ITEMS) return luaL_error(L, "too many Lua menu items (max %d)", LUA_MAX_ITEMS);
    lua_item *it = &g_lua.items[g_lua.nitems++];
    strncpy_s(it->label, sizeof it->label, label, _TRUNCATE);
    it->kind = ROW_ACTION;
    it->defval = 0;
    lua_pushvalue(L, 2);
    it->ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

static int l_add_toggle(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    int def = lua_toboolean(L, 2);
    luaL_checktype(L, 3, LUA_TFUNCTION);
    if (g_lua.nitems >= LUA_MAX_ITEMS) return luaL_error(L, "too many Lua menu items (max %d)", LUA_MAX_ITEMS);
    lua_item *it = &g_lua.items[g_lua.nitems++];
    strncpy_s(it->label, sizeof it->label, label, _TRUNCATE);
    it->kind = ROW_TOGGLE;
    it->defval = def ? 1 : 0;
    lua_pushvalue(L, 3);
    it->ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

static int l_add_section(lua_State *L) {
    const char *label = luaL_checkstring(L, 1);
    if (g_lua.nitems >= LUA_MAX_ITEMS) return luaL_error(L, "too many Lua menu items (max %d)", LUA_MAX_ITEMS);
    lua_item *it = &g_lua.items[g_lua.nitems++];
    strncpy_s(it->label, sizeof it->label, label, _TRUNCATE);
    it->kind = ROW_SECTION;
    it->defval = 0;
    it->ref = LUA_NOREF;
    return 0;
}

static const luaL_Reg florida_lib[] = {
    {"log", l_log},
    {"notify", l_notify},
    {"player", l_player},
    {"vehicle", l_vehicle},
    {"exists", l_exists},
    {"coords", l_coords},
    {"set_coords", l_set_coords},
    {"heading", l_heading},
    {"velocity", l_velocity},
    {"model", l_model},
    {"nearby", l_nearby},
    {"float", l_float},
    {"native", l_native},
    {"read_u8", l_read_u8},
    {"read_u32", l_read_u32},
    {"read_u64", l_read_u64},
    {"read_f32", l_read_f32},
    {"on_tick", l_on_tick},
    {"add_action", l_add_action},
    {"add_toggle", l_add_toggle},
    {"add_section", l_add_section},
    {NULL, NULL},
};

/* ---- VM lifecycle & menu page rebuild ---- */

static void lua_rebuild_page(void) {
    menu_rowdef defs[LUA_BUILTIN_ROWS + LUA_MAX_ITEMS];
    int n = 0;
    defs[n++] = (menu_rowdef){"Reload all scripts", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0};
    defs[n++] = (menu_rowdef){"Stop all scripts", ROW_ACTION, 1, 0, NULL, 0, 0, 0, 0, 0};
    defs[n++] = (menu_rowdef){"Status", ROW_INFO, 0, 0, NULL, 0, 0, 0, 0, 0};
    for (int i = 0; i < g_lua.nitems; i++) {
        lua_item *it = &g_lua.items[i];
        defs[n++] = (menu_rowdef){it->label, it->kind, it->kind != ROW_SECTION ? 1 : 0, 0, NULL, 0, 0, 0, it->defval, i};
    }
    menu_set_page_rows(PG_LUA_SCRIPTS, "Scripts (Lua)", defs, n);
    menu_no_save(PG_LUA_SCRIPTS, -1);
    menu_set_info(PG_LUA_SCRIPTS, 2, g_lua.status);
}

static void lua_resolve_dir(void) {
#ifdef FLORIDA_PENGVIN
    /* The mod's data folder, where the log and settings go too. */
    _snwprintf_s(g_lua.dir, MAX_PATH, _TRUNCATE, L"%sflorida_scripts", log_dir());
    CreateDirectoryW(g_lua.dir, NULL);
    return;
#endif
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(uintptr_t)lua_resolve_dir, &self);
    wchar_t path[MAX_PATH] = {0};
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    while (n > 0 && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    path[n] = 0;
    _snwprintf_s(g_lua.dir, MAX_PATH, _TRUNCATE, L"%sflorida_scripts", path);
    CreateDirectoryW(g_lua.dir, NULL);
}

void lua_feat_shutdown(void) {
    if (g_lua.L) {
        lua_close(g_lua.L);
        g_lua.L = NULL;
    }
    g_lua.script_count = 0;
    g_lua.err_count = 0;
    g_lua.nitems = 0;
    g_lua.nticks = 0;
    _snprintf_s(g_lua.status, sizeof g_lua.status, _TRUNCATE, "Stopped (florida_scripts/)");
    if (g_lua.inited) lua_rebuild_page();
}

static void lua_open_safe_libs(lua_State *L) {
    /* Open safe standard libraries (omit io/os/debug/package to keep scripts sandboxed). */
    luaL_requiref(L, "_G", luaopen_base, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_pop(L, 1);
    luaL_newlib(L, florida_lib);
    lua_pushstring(L, FLORIDA_VERSION);
    lua_setfield(L, -2, "version");
    lua_setglobal(L, "florida");
}

static void lua_load_all(void) {
    lua_feat_shutdown();
    if (!g_lua.dir[0]) lua_resolve_dir();
    lua_State *L = luaL_newstate();
    if (!L) {
        _snprintf_s(g_lua.status, sizeof g_lua.status, _TRUNCATE, "Failed to create Lua VM");
        lua_rebuild_page();
        return;
    }
    lua_open_safe_libs(L);
    g_lua.L = L;

    wchar_t pattern[MAX_PATH];
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*.lua", g_lua.dir);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(pattern, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            wchar_t fullw[MAX_PATH];
            _snwprintf_s(fullw, MAX_PATH, _TRUNCATE, L"%s\\%s", g_lua.dir, fd.cFileName);
            char fullu8[MAX_PATH * 2] = {0}, nameu8[MAX_PATH] = {0};
            WideCharToMultiByte(CP_UTF8, 0, fullw, -1, fullu8, (int)sizeof fullu8, NULL, NULL);
            WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, nameu8, (int)sizeof nameu8, NULL, NULL);
            if (luaL_dofile(L, fullu8) != LUA_OK) {
                const char *err = lua_tostring(L, -1);
                log_printf("lua: error loading %s: %s", nameu8, err ? err : "(unknown)");
                lua_pop(L, 1);
                g_lua.err_count++;
            } else {
                log_printf("lua: loaded %s", nameu8);
                g_lua.script_count++;
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    if (g_lua.script_count == 0 && g_lua.err_count == 0)
        _snprintf_s(g_lua.status, sizeof g_lua.status, _TRUNCATE, "No .lua files in florida_scripts/");
    else if (g_lua.err_count)
        _snprintf_s(g_lua.status, sizeof g_lua.status, _TRUNCATE, "%d loaded, %d error(s)", g_lua.script_count,
                    g_lua.err_count);
    else
        _snprintf_s(g_lua.status, sizeof g_lua.status, _TRUNCATE, "%d script(s), %d row(s)", g_lua.script_count,
                    g_lua.nitems);
    lua_rebuild_page();
}

void lua_feat_init(void) {
    if (g_lua.inited) return;
    g_lua.inited = 1;
    lua_load_all();
}

int lua_feat_event(nat_ref ped, const menu_event *e, char *note, size_t n) {
    (void)ped;
    if (e->page != PG_LUA_SCRIPTS) return 0;
    if (e->row == 0) {
        lua_load_all();
        _snprintf_s(note, n, _TRUNCATE, "Lua: %s", g_lua.status);
        return 1;
    }
    if (e->row == 1) {
        lua_feat_shutdown();
        _snprintf_s(note, n, _TRUNCATE, "Lua: all scripts stopped");
        return 1;
    }
    int idx = e->row - LUA_BUILTIN_ROWS;
    if (!g_lua.L || idx < 0 || idx >= g_lua.nitems) return 1;
    lua_item *it = &g_lua.items[idx];
    if (it->ref == LUA_NOREF) return 1;
    lua_rawgeti(g_lua.L, LUA_REGISTRYINDEX, it->ref);
    int nargs = 0;
    if (it->kind == ROW_TOGGLE) {
        lua_pushboolean(g_lua.L, e->value != 0);
        nargs = 1;
    }
    if (lua_pcall(g_lua.L, nargs, 0, 0) != LUA_OK) {
        const char *err = lua_tostring(g_lua.L, -1);
        log_printf("lua: error in '%s': %s", it->label, err ? err : "(unknown)");
        _snprintf_s(note, n, _TRUNCATE, "Lua error in %s (see florida.log)", it->label);
        lua_pop(g_lua.L, 1);
    }
    return 1;
}

void lua_feat_tick(nat_ref ped, unsigned ticks) {
    (void)ped;
    if (!g_lua.L || g_lua.nticks == 0) return;
    for (int i = 0; i < g_lua.nticks; i++) {
        if (!g_lua.ticks[i].alive) continue;
        lua_rawgeti(g_lua.L, LUA_REGISTRYINDEX, g_lua.ticks[i].ref);
        lua_pushinteger(g_lua.L, (lua_Integer)ticks);
        if (lua_pcall(g_lua.L, 1, 0, 0) != LUA_OK) {
            const char *err = lua_tostring(g_lua.L, -1);
            log_printf("lua: on_tick[%d] error (disabled): %s", i, err ? err : "(unknown)");
            lua_pop(g_lua.L, 1);
            g_lua.ticks[i].alive = 0;
        }
    }
}
