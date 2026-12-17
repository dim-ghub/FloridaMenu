/* Embedded Lua 5.4 scripting engine (standalone feature module). */
#ifndef FLORIDA_LUA_ENGINE_H
#define FLORIDA_LUA_ENGINE_H

#include <stddef.h>
#include "core/natives.h"
#include "ui/menu.h"

void lua_feat_init(void);
void lua_feat_shutdown(void);
int lua_feat_event(nat_ref ped, const menu_event *e, char *note, size_t n);
void lua_feat_tick(nat_ref ped, unsigned ticks);

#endif /* FLORIDA_LUA_ENGINE_H */
