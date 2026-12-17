# About the port

Leonida v0.5b is a PS5 mod menu for GTA VI: a loader that injects a menu
payload into the game. This project ports the menu to the Xbox (Series) build
of the game, run on a PC through larp. Every feature was rebuilt from the PS5
menu's code and matched to the Xbox game's code.

The PS5 binaries and decompiled PS5 code aren't part of this project. What
came across is data: the menu's pages and labels, and lists such as vehicle,
outfit, prop and animation names. It's all in `src/data/`.

## How it works

1. **Loading.** larp loads `florida.dll` from its mods folder (`larp.c`). The
   DLL finds the game in memory by its file's PE timestamp and size, hooks
   larp's keyboard and pad input, and starts the menu.
2. **Checking the game.** Before using anything, the menu checks it matches
   what it expects:
   - **Script functions ("natives").** The Xbox game has no table of native
     names, so each one's handler is found by address and confirmed by the
     native hash embedded in its code (`natives.c`). There are 308; any that
     don't match are switched off.
   - **Game code and data.** Features that read game memory or call game
     functions directly first compare the bytes they depend on. If those
     differ, the feature turns itself off and logs why.
3. **Running.** The menu hooks the game's `PLAYER_PED_ID` native, so it runs
   once per game script tick on the script thread, where natives are safe to
   call (`features/base/script_hook.c`, `features/base/tick.c`).
4. **Drawing.** The panel is drawn in the game's own HUD (a Scaleform movie)
   through a hook on its update (`hud.c`, `ui.c`), using the game's fonts and
   textures, so it looks like the PS5 version.
5. **Input.** While the menu is open, the game gets neutral input, and stays
   that way until all buttons are let go after closing (`input.c`).

### Source layout

```
src/
  florida.c       DLL entry
  florida.rc      builds data/anims.bin into the DLL
  core/           larp.c (finding the game), natives.c (native table and checks),
                  game.c (game addresses), hook.c, log.c
  ui/             menu.c (pages, rows, values, saved settings, translation),
                  ui.c / hud.c / gfx.c (drawing on the game's HUD), input.c
  debug/          scan.c, prof.c: diagnostics, off unless asked for
  data/           tables made once from the PS5 menu: pages, vehicles,
                  outfits, props, animations
  features/
    features.c    includes every piece below in a fixed order (one compile unit)
    base/         shared helpers (common.c), the per-tick loop (tick.c),
                  the script hook (script_hook.c)
    player/       Self, Player Model, Animations, Weapons
    vehicles/     Spawn, Handling, Paint, Stance, Customize
    world/        World, Entities, Teleport, ESP, Fun
    menu/         Settings, screen effects and View & Camera, side panel pictures
    selftest/     the self-tests
```

`features.c` builds all of `features/` as one unit because the pieces share
hundreds of small helpers. Each piece notes at the top what it holds.

## What changed from v0.5b

Most rows behave exactly as on the PS5. These work, but differently:

| Row | Difference |
|---|---|
| FOV, Driving camera | v0.5b hooks the camera update. The port runs its own camera that copies the game's every frame, then applies v0.5b's FOV and driving offsets. It can trail the real camera by about a frame. |
| Customize (rims) | The rim type filter (Street, Muscle, Off-Road, Retro) isn't ported; the rim slots list all rims. |
| Max out nearby cars | v0.5b skips certain cars by a flag that isn't mapped on Xbox, so every car in range is maxed. |
| Make personal vehicle | Jason only (the game's vehicle service for Lucia isn't mapped). Replacing the car can take the previous one out of Jason's garage. |
| Personal vehicles | The list shows the menu's own slots, which nothing fills any more. |
| Soft swap | The model's voice isn't copied. A swap left on can't be undone after the menu is reloaded. |
| Lock outfit | Recognises the stored look by the worn items rather than the body components. |
| Animal attack | Targets that have no attack animation aren't pushed, and the attack modes no row sets aren't ported. |
| No recoil, No sway | The held weapon's own two recoil records aren't reached, so recoil may be reduced less than on the PS5. |
| Put moved weapons back | v0.5b's automatic put-back after giving weapons isn't wired. |
| Consumables | Ammo boxes are given as items, not used as ammo refills. |
| Sounds page | Plays the 68 game sounds as on the PS5 (it never changed the menu's sounds). |
| Blips, Images, Animated | Texture browsers, as on the PS5. The menu's header art doesn't change. |
| Water level | Assumes the PS5's number of water surfaces; if the game has a different number, only the level is set. |
| ESP: Object model hashes | Gathers objects over 4 frames before showing them, so labels don't flicker. |

## What isn't ported

### Left out: PS5-only (6 rows)

These worked through the PS5 loader or PS5 hardware. On a PC, larp's own
settings (F10) cover resolution, aspect ratio and frame rate.

| Row | Why |
|---|---|
| VI-Patches > FPS | Frame-pacing values written through the PS5 loader. |
| VI-Patches > Resolution | A render-scale patch the PS5 loader applies before the game starts. The menu starts after the game has booted. |
| VI-Patches > PS5 Pro preset | PS5 Pro hardware settings. |
| VI-Patches > Ultrawide | A patch applied before the game starts, and one of its two places in the game wasn't found. |
| VI-Patches > Skip intro logos | A patch applied before the logos play; the menu starts after they have. |
| VI-Patches > Close game fix | Changes a call into the PS5's system library. |

### Removed (not ported to Xbox)

These rows were omitted/removed from the Florida Xbox menu:

| Row | What's missing |
|---|---|
| Manage Entity Database > Edit entity: Scale % | v0.5b rewrites the object's physics data. Its layout on Xbox couldn't be confirmed, and guessing would write into the game's physics memory. |
| Radio Menu | The game's radio is found on Xbox, but the station details and the tune and skip calls aren't matched. v0.5b's AirPlay receiver and Leonida Player were PS5 loader features. |
| View & Camera > First person in vehicles | The game's vehicle view-mode record is found, but the fields v0.5b sets aren't confirmed on Xbox. |
| ESP > Anchor to the world | The Xbox menu draws ESP on its own HUD layer, not through the game's draw lists, so there's nothing to anchor to the world. |
| VI-Patches > Weather fix | v0.5b inserts code into the game's weather selector; that code wasn't matched on Xbox. |
| VI-Patches > Lucia replaced by | About 1.6 KB of inserted code calling a dozen game functions not mapped on Xbox. |
| VI-Patches > No clothing | About 2 KB of inserted code in the outfit system, same reason. |
| Layout > Row icons | v0.5b's row icons are pictures its PS5 loader provides; nothing links them to the game's own textures. |
| Layout > Blur | Needs a copy of the game's frame behind the menu; the HUD layer can't read it, and no screen-blur function was found. |
| Vehicle Menu > Alarm, Fun > Set off car alarms | SET_VEHICLE_ALARM only sets a general flag in this build and START_VEHICLE_ALARM isn't in it, so neither row made an alarm sound (chiev-vi found the same in game). |

### Rows added from chiev-vi: limits

The pages 0xe9-0xf6 (from [chiev-vi](https://github.com/Lechefdev/chiev-vi)) call game code chiev-vi found for this build. Each part
checks the game's code bytes at start-up and stays off if they differ. None of it is tested in game yet.

| Row | Limit |
|---|---|
| Player size | Visual only: collision keeps the normal size, and the game puts the size back every frame, so the menu sets it every frame. |
| Draw distance | Lasts one frame, so the menu sets it every frame while the slider isn't 10. |
| Sea level | Moves the water that is loaded; water loaded later moves when the slider changes again. 0 puts it back. |
| Fast motion | Uses the game's own switch that lets the time scale go above 1; the game also sets and clears it itself. |
| Gym levels, Apply | Writes the character's stats: changes the save. Only after Read, and only when the game takes stat writes. |
| No wallet limit | Changes the cash item's limit in memory until the game restarts; not the save. |
| Set the stash | Changes the stash's cash stacks directly (as Kerosene does); 1 to 999,999,999. |
| Mission commands | Sent like the pause menu's own; the game only acts on them during a mission. |
| Mission starts | Moves you to the start; the mission only starts if the story has it open. |
| Wardrobe items, tattoos, bags | One at a time; an item still loading is retried for about 2 seconds. Another character's items are refused. |
| Outfits | One a second (Menyoo found switching quickly froze the game). |
| Jam everyone else's guns | Hooks the game's two ammo setters the first time it's switched on; they stay in place (passing calls through) until the game closes. |
| Squads | Spawned peds are copies of the player's model, as in chiev-vi. |
| Jetpack, Go inside | Not added: the menu's No clip and the Teleport interiors already cover them. |
| Story character spawn | Not added: chiev-vi found the story-character natives give no handle in free roam. |

### Known issues

- **Stance:** one value (Ride height at 0, on some cars) is replaced by a
  different suspension part after it's fitted. The menu does what v0.5b
  does; the game swaps the part.
- **Spawn customized:** some random part picks lose to parts the game queues
  for the same slot or mount point. v0.5b picks in the same order, so it should
  behave the same.
- Some tests only pass when the test spot suits them (a clear line of fire,
  a free car nearby): rapid fire, Shoot anywhere, aimbot and giving weapons by
  type have each failed in some runs and passed in others.
- **The game sometimes crashes during test runs**, inside the game's own code.
  On the last day of testing that happened twice at startup and once a few
  seconds after spawning bodyguards. The same tests passed when run again, and
  none of the three crashes had the menu's code on the stack. It isn't known
  whether the menu makes these crashes more likely.
- **Refill armour** and **Infinite focus** can't be checked by the
  self-tests. The test character wears no armour, and nothing drains focus.

## Testing

The menu has a built-in self-test for nearly every row (`src/features/selftest/`).
`scripts/autotest.sh` starts the game in a hidden window, runs the tests, and
prints the results. `scripts/gen_checklist.py` turns the results into
[FEATURES.md](FEATURES.md).

The last full run (`tests/logs/run13.log`) passed 136 of 143 tests. A rerun
of the 7 failures (`run14.log`) passed all but Stance.

For how each feature was matched to the Xbox game, with addresses and offsets,
see [DEV_NOTES.md](DEV_NOTES.md).
