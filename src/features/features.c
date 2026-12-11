/* Menu rows that act on the game, run on a game script thread.
 *
 * The script hook: the PLAYER_PED_ID native's handler gets a jump to
 * script_hook below (vicehook does the same). Game scripts call it many times
 * a frame, from the script thread, so at most once every 15 ms it runs
 * features_tick, which reads the menu's changes and calls natives.
 *
 * Rows done so far (by PS5 page):
 *   Self:   God mode, Full heal
 *   Wanted: Wanted level (info), Set wanted stars, Clear wanted level, Never wanted,
 *           Police ignore me, Max wanted level
 *   Time:   Hour, Minute, Freeze time, +1 hour, -1 hour, presets
 *   Health & body: No ragdoll, Infinite breath, Suicide, Infinite stamina,
 *           Clean player, Lock sweat, Sweat (%)
 *   Movement: Super run, Run speed, Slow motion
 *   Stealth: Everyone ignores you, Invisible, Invisible alpha (%)
 *   Weapon: Infinite ammo, No reload, Max ammo, Refill clip
 *   Weather: Natural weather, Hold the picked weather, the 14 weathers
 *   Vehicle: Repair vehicle, Fix engine, Flip upright, Wash, God mode, No visual
 *           damage, Bulletproof tyres, Auto flip, Lock doors, Boost now, Dirt (%),
 *           Lights, Open doors, Alarm, Kill engine, Burst tyres, Destroy body,
 *           Explode vehicle
 */

/* features.c is one translation unit split over the files in the folders
 * next to it, by menu area. They share hundreds of file-static helpers and the row table r,
 * so they are #included here, in this order, rather than compiled one by one:
 * nothing has to leave file scope, and each file may use what the files
 * before it define (a few forward declarations cover the rest). build.sh and
 * check.sh skip the folders under src/features, so the pieces are compiled
 * through this file and never on their own. */
#include "base/common.c"
#include "world/entities.c"
#include "player/self.c"
#include "vehicles/vehicle.c"
#include "vehicles/vehicle_parts.c"
#include "world/teleport.c"
#include "world/world.c"
#include "player/weapons.c"
#include "player/model.c"
#include "player/anim.c"
#include "menu/settings.c"
#include "world/fun.c"
#include "menu/misc.c"
#include "world/esp.c"
#include "menu/preview.c"
#include "base/tick.c"
#include "selftest/selftest.c"
#include "selftest/selftest_steps.c"
#include "base/script_hook.c"
