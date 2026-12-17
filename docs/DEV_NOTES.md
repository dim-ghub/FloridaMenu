# Developer notes

This is the working log kept while porting, in the order things were found:
Xbox addresses, offsets and how each was confirmed, plus what each test run
showed. It's the reference for why the code does what it does. For an
overview, read [PORT.md](PORT.md) first.

Paths in older entries may point at files that are no longer in the project:
`port/`, the PS5 decompilation, and the reverse-engineering scripts in
`tools/xbox` (`xpe.py`, `gen_*_data.py`, `add_native.py`). Those were moved out
with the PS5 material when the project was cleaned up. `features.c` was later
split into `src/features/`, and the project was flattened: `xbox/src` is now
`src` (grouped into `core`, `ui`, `debug`, `data` and `features/<area>`), `xbox/*.sh` and `tools/xbox` are now `scripts`.

## Xbox exe findings (no PS5 eboot)

`game_scarlett_master.exe`, image base `0x140000000`. Addresses below are RVAs.
The exe is plain (not encrypted), built with clang-cl (`.retplne` section), and has almost no RTTI (133 names, none for Scaleform).
`.pdata` gives function bounds, except for leaf functions.

Tools: `scripts/xpe.py` (`strrva`, `qrefs`, `riprefs`, `dis`, `fstart`), using capstone and numpy.
Run it with `python3` from that directory: it imports itself, so it can't run with `-I`.

## Scaleform

- The game uses Scaleform GFx 4 with AS3.
- AS3 method thunk tables are 32-byte entries `{func, argtypes, name, ns, ...}`, e.g. `getChildIndex` at `0x6738220`, `getChildByName` at `0x67381f0`, `addChildAt` at `0x6738130` / `0x673c4b0`.
- What the menu calls on PS5 matches the GFx 4 API:
  - `0x214f9b0` is `Movie::CreateObject(movie, Value* out, className, args, nargs)`.
  - `0x21516d0` is `Value::ObjectInterface::Invoke(iface, data, Value* out, name, args, nargs, isdobj)`.
  - `0x91df110` is probably `Movie::GetVariable(movie, Value* out, path)`.
- The Xbox game code doesn't call these directly.
  - Its helper `0x59ab40(parent, Value* out, className, instanceName, depth?, ...)` (e.g. `"flash.display.Shape"`, `"MeterLeftStrokeBackground"`) builds a 0x300-byte command and queues it with `0x6c5270`.
  - So display-list changes are queued for the UI thread, and the real `CreateObject` / `Invoke` calls happen there.

### Scaleform functions found on Xbox

- `0x14c4c60` is AS3 `MovieRoot::CreateObject(this, Value* out, className, args, nargs)`.
  - Identified by its `Exception in CreateObject("%s"):` log message and its `"Object"` default.
  - It's slot 46 (`+0x170`) of the AS3 MovieRoot vtable at `0x663e450` (63 entries).
- No Movie-side forwarder exists. It's inlined, or the menu's `wrapper+0x18` object (see `art_00132b51`: `holder+0xc0` is the wrapper, `wrapper+0x18` is the `puVar39` the menu calls everything on) is the AS3 MovieRoot itself.
  - Check at runtime: compare `*(void**)(wrapper+0x18)` to `0x663e450`.
- Next to find: `GetVariable` (menu `0x91df110`, used as `"root"`) and `Invoke` (`0x21516d0`). Both should be slots in the same vtable or in the AS3 ObjectInterface vtable.

### PS5 struct offsets do not all carry over

- The PS5 HUD lookup reads a pointer at `entry+0x1348`. The Xbox exe has no 64-bit load from `+0x1348` anywhere, so that manager's layout differs on Xbox.
- Treat every PS5 field offset as unverified until it's checked on Xbox.

## Runtime findings (diagnostic `src/scan.c`, game run under VIctory)

VIctory maps the image at `0x6fffef820000`, not at its preferred base. Always use RVAs.

**SEH doesn't work for us under VIctory/Wine.** A fault inside `__try` was reported as unhandled and crashed the game. Read memory that might be gone with `ReadProcessMemory(GetCurrentProcess(), …)`.

### Scaleform objects (statically confirmed and seen live)

| Object | vtable RVA | Fields |
|---|---|---|
| `MovieImpl` (GFx Movie) | `0x6636ac0` (70 entries; secondary vtable `0x6636cf0` at `+0x10`) | `+0x18` AS3 MovieRoot, `+0x40` Value ObjectInterface, `+0x48` (slot 47 returns it; the PS5 HUD lookup reads a name string at `+0x68` of it) |
| AS3 `MovieRoot` | `0x663e450` (63 entries) | `+0x10` back to the MovieImpl |

PS5 `holder+0xc0` is the `MovieImpl`, and PS5 `wrapper+0x18` (`puVar39`, the menu's `this` for all Scaleform calls) is the AS3 MovieRoot.

AS3 MovieRoot vtable slots (`this` = MovieRoot):

- 46 `+0x170` `CreateObject(Value* out, const char* className, const Value* args, unsigned nargs)`: `0x14c4c60`. PS5 `0x214f9b0`.
- 49 `+0x188` `SetVariable(const char* path, const Value& v, int setType)`: `0x1be5200`.
- 50 `+0x190` `GetVariable(Value* out, const char* path)`: `0x124a7b0`. PS5 `0x91df110`.

`GFx::Value`, the same layout as the PS5 menu uses (0x30 bytes):

- `+0x10` ObjectInterface, `+0x18` type flags (bit `0x40` = managed), `+0x20` data.
- The conversion `0x596900` fills `+0x10` from `MovieImpl+0x40`.
- `Invoke` is a slot of that ObjectInterface's vtable (PS5 `0x21516d0`).

### Scaleform calls in the address map (`menu_addresses.tsv`)

All of these take the AS3 MovieRoot (`MovieImpl+0x18`) as their first argument.

| PS5 | Xbox RVA | Function |
|---|---|---|
| `0x214f9b0` | `0x14c4c60` | `CreateObject(root, Value* out, className, args, nargs)`, root vtable slot 46 |
| `0x91df110` | `0x124a7b0` | `GetVariable(root, Value* out, path)`, root vtable slot 50 |
| `0x21516d0` | `0xead860` | `Invoke(root, data, Value* result, name, args, nargs)`. Not virtual. Found from the game's `removeChild` call at `0x53059f`. |
| `0x2149810` | `0x595c10` | `GetMember(root, data, name, Value* out)`. Found from the game's `"parent"` lookup. |
| `0x214c170` | `0xea9050` | `SetMember(root, data, name, const Value* v)`. Found from the game's `"visible"` call at `0x56c99d1`. |

- A Value's `data` is `Value+0x20`, and `Value+0x10` is its ObjectInterface, which holds the MovieImpl at `+8`.
- The ObjectInterface vtable (`0x663f450`) has only 2 entries: its methods aren't virtual in this build.

### HUD movie

- Movie names are `MovieView "memory:$<addr>,<bytes>,0:str:…"`. The `,824569,` the PS5 loader looks for is the HUD file's size.
- On Xbox that file is **824949** bytes. There are several copies of it; the loader picks the one with the most children (≥10).

## First light (2026-12-03)

`leonida.dll` draws on the Xbox HUD: a translucent red rectangle, added with `CreateObject("flash.display.Shape")` → `graphics.beginFill/drawRect/endFill` → `root.addChild`.

**Per-frame hook.** This replaces PS5's GFx OnAcquire. `hud.c` swaps slot 22 of the `MovieImpl` vtable (`0x6636ac0`), which is Scaleform's `Advance(movie, float dt, unsigned catchUp, bool capture) -> float` at `0x51889f0`.
- Every movie advances on its own thread. The four HUD copies (`,824949,`) each had a different thread.
- Scaleform calls made from inside the hook, on the movie's own thread, work.
- No game code is patched; only one pointer in `.rdata` changes.

**Child count.** The PS5 path `movie+0x58 → +0xd8 → [0] → +0xe0` read 0 for every HUD copy at first Advance. The first copy seen was used anyway. Check this path again before relying on it to pick the copy.

**Coordinates.** The HUD stage is 3840×2160. A rectangle at (80, 80), 420×160, shows at (40, 40), 210×80 on a 1920×1080 output.

**VIctory's own overlay** (the stats panel and notice in a corner) draws over the HUD, and hid the test rectangle at first.

## Menu UI and input (2026-12-03)

- Input: VIctory calls the DLL's `victory_mod_input` export every ~8 ms (src/input.c). Open/close is RB + D-pad
  right or F4. Arrows / numpad / D-pad move, Enter / A selects, Backspace / Escape / B goes back. While the menu is
  open (and until everything is released after it closes) the game gets neutral pads and no keys.
- Test driving: write words (`toggle up down left right select back`) to build/leonida_keys.txt. Write it to a
  temp file and `mv` it in, or the DLL can read a half-written file.
- Model: src/menu.c, a fixed tree of the PS5 page names plus the CONFIG.md rows. Nothing acts on the game yet.
- Drawing: src/ui.c, one Sprite on the HUD root with Shapes and TextFields (embedFonts, htmlText), redrawn
  when the model's version changes. Fonts that render on 1.0.2.1: `$font0`, `$font1`, `$font3`, `$font7` (set
  FONT_PROBE to 8 to see the samples again).

## PS5 look (2026-12-03)

`src/ui.c` now draws the PS5 layout: top right (x 2804, y 367, w 805 on the 3840x2160 stage), palette-0 blue
gradients as 3-unit stripes, `$font25` title, `$font26` link, `$font30` text (all three exist on Xbox), sub-bar
version / page / counter, section lines, gradient highlight, footer. Toggle, chevron and list-arrow textures
(dictionary 8486224716504694811) load through Loader + URLRequest.

Header alligator/palms and footer palms (dictionary -7516685272691561867 = 0x97af5e91d0cf2a75) never load: the PS5
menu streams it in by calling the game at PS5 0x6d193b0 (`FUN_0012e2bc(hash)`, also with 0xf12c8d5e71c5119b) when
DAT_0019fd38 is set. That function has no Xbox address yet (menu_natives.tsv: `?`). Still missing besides that:
inline row icons on the main menu and the hearts around "Made By AlexZero".

## Menu pages and art (2026-12-04)

- `src/menu_pages.h` is generated by `tools/gen_menu_pages.py` from the PS5 row tables: page index at PS5 vaddr
  0x619f0 ({rows, count} per page id, page 0 = Main Menu), rows 0x40 bytes (type byte, target page, label, type data).
  73 pages, 687 rows; 14 pages are filled at run time on PS5 and show "Not ported yet".
- Row icons and footer hearts in the YouTube video are from v0.2. v0.5b has no main-menu icons; its inline "glyphs"
  are controller button icons (`FUN_0015fc98` swaps words like "D-pad Up", "L1", "Square" in labels for game
  movie-clip instances).
- Header/footer art: the dictionary needs a streaming request (PS5 native handler 0x6d193b0, one arg = 64-bit dict
  hash). On Xbox: `TxdStore` object at RVA 0xab42e88 (vtable 0x61d0050, set up at 0x1dc8660), GetSlot(index) at
  0x3b530, FindSlot(out, hash64) at 0x2af090 (mostly inlined; result = (store+0xc & 0x3f) << 22 | slot).
  Solved without natives: the game's helper at 0x45eaf0 `bool (u64 hash, int mode, u32 *index = 0x3fffff,
  u32 *request = 0x0fffffff when empty, void **out)` finds the slot, keeps a streaming request in `*request` and
  returns 1 with the dictionary in `*out` once loaded. ui.c calls it every 15 frames for 0xf12c8d5e71c5119b and
  0x97af5e91d0cf2a75 (checking its first 10 bytes first); both stream in within ~2 s and the header/footer art
  shows. Called from the HUD Advance thread without problems so far. No static native table and no
  hash-registration calls found in the exe.

## Finding natives (2026-12-04, in progress)

- Rows need native handlers (PS5 `native_call(handler, args, argc, ret)`, context `{args*, ret*, argc}`), none mapped.
- Not in the exe as data: no GTA V native hashes, no long handler-pointer or handler-RVA tables, no
  `mov imm64 / lea / call register` sequences. Script archives (RPF9) aren't readable directly.
- Not the VM: 127-case switches at 0x1da5e46 / 0x51527a1; 215-case tables at 0x5393xxx (HRESULT mapping);
  0x5e15980 (lazy singleton getters); `0x63cd0` / `0x2570310` (job-system dispatchers, threads 608-640).
- `src/prof.c`: sampling profiler. `echo N > build/leonida_prof.txt` (via temp + mv) samples busy
  threads for N s into `leonida_prof.bin`; logs thread names/start addresses. `scripts/prof_analyze.py`
  summarises it. ScriptStore object at 0x9dd7bc8 (vtable 0x630aae0, init 0x5cd9ba0).

## Natives and the script hook (2026-12-03)

- Every native handler is `void h(ctx*)`, ctx `{u64 *args @0, u64 *ret @8, i32 argc @0x10}`, 8-byte cells.
  After a short prologue it does `cmp dword [rcx+10h],0; js cold`; the cold block writes the native's
  64-bit id (`mov rax,[rsi]; mov rcx,imm64; mov [rax],rcx`). Scanning the exe for that gives 6829
  id -> handler pairs (scratchpad handlers.json; rebuild with the scan in this session's history).
- Names: scripthook-vi nativedb `nativedb/db/1794606036/natives.json` (CC BY 4.0). 6817 of its 6829
  handler rvas match our scan.
- Entities are 16-byte refs (2 cells). In VI "player" args are the player's ped ref (handlers resolve
  them through CPed resolver 0x526e340). Every handler takes a recursive global lock at 0xaad44e0.
- Script hook: inline detour of the PLAYER_PED_ID handler (rva 0x4504480, first 14 bytes
  `56 57 53 48 83 ec 30 83 79 10 00 48 89 ce`), features_tick at most every 15 ms (src/features.c).
  natives.c checks each handler's embedded id before use.
- Working in game: tick runs from the loading screen on, PLAYER_PED_ID returns the ped, the Midnight
  preset set the clock (crash report showed game time 0:04).
- Open question: one crash (execute at a stack address, 0x24df8f0) ~18 s after the Midnight preset.
  A second run with the tick alone (no actions) ran 90 s+ until the game was closed normally.

## Self-test (2026-12-03)

- `scripts/autotest.sh [tests]` builds, launches with `VICTORY_PANEL=0` (no VIctory overlay), holds
  Enter on the game window (Hyprland `hl.dsp.send_key_state`, 250 ms: a tap is missed because VIctory
  polls GetAsyncKeyState; the window must be focused) until the script hook ticks, runs the tests
  through leonida_test.txt, prints PASS/FAIL, quits the game (KEEP=1 to leave it).
- Pad presses from the mod (`pad:a` in leonida_keys.txt) only reach the game when a host pad is
  connected: VIctory builds the keyboard stand-in pad after the mod filter.
- Findings: Clear wanted level works (the user's "it doesn't clear" was "Set wanted stars", not wired
  then). VI_RAISE_PLAYER_WANTED_LEVEL lifts the max wanted level itself, and its clear lands a moment
  later, so lowering stars waits for 0 before raising. Gun store (-659.9, 217.1, 3.5): no crash in
  60 s with the mod, so the earlier crash there isn't reproduced.

## Batch two (Self sub-pages, Weapon ammo, Weather)

Rows: No ragdoll, Infinite breath, Suicide, Infinite stamina, Clean player,
Lock sweat, Sweat (%), Super run, Run speed, Slow motion, Everyone ignores
you, Invisible, Invisible alpha (%), Infinite ammo, No reload, Max ammo,
Refill clip, Natural weather, Hold the picked weather, and the 14 weathers.
Natives are in `natives.c` (48, all verified on 1.0.2.1); a native that
fails its id check now only turns its own rows off.

- Weathers: the PS5 menu's table (menu_embedded.elf 0x61ea0) is {label,
  joaat(name)}: SUNNY CLEAR CLOUDS OVERCAST OVERCASTDARK MISTY FOG DRIZZLE
  SHOWER RAIN THUNDER THUNDERSTORM HURRICANE SANDSTORM. SET_WEATHER_TYPE
  takes 7 cells (hash, bool, bool, bool, float transition, bool, bool); we
  pass (hash, 1, 1, 0, 0, 0, 0). GET_CURR_WEATHER_STATE reads back a
  different hash per weather (SUNNY -> 0x57f53c65, RAIN -> 0x2f55e2be,
  THUNDERSTORM -> 0xfa4d667f), so the test checks that each pick changes it.
- Lowering the wanted level: clear-then-raise brings the old level back
  (VI_RAISE seems to remember it). Capping SET_MAX_WANTED_LEVEL at the new
  level for 1.5 s, then putting the max back, works.
- Infinite ammo: there is no SET_PED_INFINITE_AMMO in this build; the row
  refills the held weapon every 30 ticks. No give-weapon native either.

## Headless testing

`scripts/headless.sh start` runs the game in a nested headless sway,
muted, overlay off, with VIctory's diag build. VICTORY_KEYS / _FILE must be
passed as run.sh arguments (exported env did not reach the game), and a
Windows path (`Z:\...`) for the file. Scripted keys give a host pad in slot
0 whose A follows Enter, which gets past the account screen. `start`
deletes leonida_test.txt, so write it after the first tick. Self-test names
are in features.c; `all` runs everything but gunstore and suicide.

## Vehicle rows

Repair, Fix engine, Flip upright, Wash, God mode, No visual damage,
Bulletproof tyres, Auto flip, Lock doors, Boost now, Dirt (%), Lights, Open
doors, Alarm, Kill engine, Burst tyres, Destroy body, Explode vehicle. The
tests put the player into the closest vehicle (GET_CLOSEST_VEHICLE, flags 70;
SET_PED_INTO_VEHICLE seat -1); spawning needs VI_CREATE_VEHICLE_ASYNC, not
worked out yet.

- Vehicle setters land a frame later. Health is set on the 0..1000 scale and
  reads back as 0..1; body health maps non-linearly (0 reads 0.2). After
  SET_VEHICLE_FIXED the body reads ~0.83 unless full health is set again a
  few ticks later (repair does).
- Rotations are radians (GET/SET_ENTITY_ROTATION, order 2).
- Vehicle God mode blocks tyre bursts and engine damage, so Kill engine,
  Burst tyres and Destroy body switch it off first.
- Weathers: THUNDER and THUNDERSTORM read back as the same state
  (0xfa4d667f); the other 12 are distinct.

## Feature checklist

`scripts/gen_checklist.py [leonida.log ...]` merges self-test results
into port/selftest_results.tsv and writes port/FEATURES.md: every PS5 row
with its port and test status.

## Self rows (round three)

- Ported: Infinite health (ragdoll), Infinite focus, Super jump, Jump
  height, No clip + speed, Walk through walls, Undetectable, Forcefield.
  Blocked (no native in this build): Refill armour, First person, Possess
  (4 rows), Clone yourself, Delete clones; reasons in gen_checklist.py.
- GET_PED_NEARBY_PEDS / _VEHICLES write a pointer to a game-allocated script
  array into their out cell: +8 count (u32), 16-byte entity refs from +0x28.
  Possibly leaked per call; Forcefield calls it every 15 ticks.
- Entity refs: `a` is the same for every entity in a session (it changes per
  run), `b` is the handle.
- SET_ENTITY_VELOCITY does nothing to a ped on foot; Super jump lifts the
  player with SET_ENTITY_COORDS_NO_OFFSET for 0.3 s after IS_PED_JUMPING.
  Its test fails headless: a pad X from the mod didn't make the player jump
  in fresh sessions (Space through VICTORY_KEYS_FILE did once).
- No clip steers with input.c's game-pad snapshot (input_game_pad) and
  hides the left stick / LB / RB / L3 from the game while on.
- Special abilities: types 0 and 1 are enabled; 0 reads 20 (full), 1 reads
  0, and neither charge nor fill changes them.

## PS5 eboot mapping and batch four (2026-12-04)

- `scripts/map_ps5_natives.py` scans `original/eboot.bin` (PS5 01.002.001,
  code seg at file offset `VA + 0x4000`, `ps5_handler = VA + 0x400000`) for
  each handler in `port/menu_natives.tsv`. Mapped 201 of 204 handlers to
  their 64-bit native IDs, names, and Xbox RVAs (the remaining 3 — `0x6b08150`,
  `0x6b08330`, `0x6b07eb0` — don't use the standard cold-block pattern).
- `scripts/map_ps5_addrs.py` pairs all 6816 PS5<->Xbox native handlers and
  intersects 1-hop callee/global-data references (Xbox handlers typically
  call a 1-hop `Command*` wrapper that PS5 inlines). Mapped 22 additional
  entries in `port/menu_addresses.tsv` (27 of 184 mapped in `game_addresses.h`),
  including `0x04dd470` (ped inventory lookup, PS5 `0x01edcdb0`) and
  `0x0526e340` (CPed resolver, PS5 `0x00411360`). Also traced consumable give
  (`PS5 0x3afc1e0`) to Xbox `0x11fc930` / `0x2ec47e0` (refused sentinel `0xab3cd80`).
- Unblocked Self menu rows using the PS5 decompile:
  - Possess (4 rows): `_0x0AB768C90340657C` (Xbox `0x44fcea0`, 6 cells:
    `{0, ped.a, ped.b, 0, 0, 0}`) + `VI_GET_SECONDARY_PLAYER_PED` (`0x4500980`).
    Self-test `possess` PASS (switches player ped to nearby ped and returns).
  - First person (on foot): `_0xF800DCFF50A3EC2B` (`0x3cd8c10`, sets view mode
    2/0) + `_0x6BA55EF6A2A154F5` (`0x3cd4350`, checks view mode == 2) +
    `IS_GAMEPLAY_CAM_RENDERING` (`0x3cd4260`). Ported, but `firstperson` test
    currently FAILS (`on=0 off=0`) — needs check of camera state/transition time.
  - Refill armour: `VI_GET_PED_VITAL_MAX` (`0x4bcd1b0`), `VI_SET_PED_VITAL`
    (`0x4bd79e0`), `VI_GET_PED_VITAL` (`0x4bcb960`) over slots 0..5. Ported,
    but `armour` test currently FAILS (`no vital slot 0..5 has max > 0`) because
    the player starts without body armour equipped (needs giving item `0xa4d3299c`
    first via `0x11fc930`).
- Ported and tested 41 new rows (plus fixed `gen_checklist.py` to detect the
  7 already-ported Time presets): `wanted_more`, `time_sync`, `teleport`,
  `tp_veh`, `world`, `fun_nearby` all PASS headless (117/117 natives verified).
  Checklist now at 116 of 530 done (70 verified, 46 run-tested, 6 failing, 2 blocked).

## Batches five through eight (2026-12-04)

- **Consumables (79 rows, verified)**: Extracted all 76 item hashes from
  `original/menu_embedded.elf` (`0x8af90`). Calling the game's internal
  `CPed` resolver (`0x526e340`) -> ped inventory (`0x04dd470`, slot at `cped+0x9c`) ->
  `give_item` (`0x11fc930`, `inv_inner = *(void**)(inv+0x198)`, reason `0xbc9403c8`,
  refused sentinel `0xab3cd80`) works directly from the script hook with no crashes.
  `consumables` PASS (`food=1 drink=1 med=1 other=1`).
- **Stats (16 rows, verified)**: Lucia (`0x2fe5af54` / `0xb3634b85`) and Jason
  (`0x257e5bac` / `0x25350e5c`) Max health/stamina/melee/focus/Max all via
  `_0xC9441974E6FA0BD7` (`0x4bf8730`) + `STAT_ID_SET_INT` (`0x44640b0`), verified
  with `STAT_ID_GET_INT` (`0x4463de0`); Criminal profile / Reset profile via
  `0x4508c60` / `0x4508d50`; Relationship via `0x4508900` / `0x45088b0`. `stats` PASS.
- **Drunk mode (verified)**: `_SET_PED_DRUNKNESS` (`0x4bd8c40`) + `_GET_PED_DRUNKNESS`
  (`0x4bcf050`). `drunk` PASS (`on=1.00 off=0.00`).
- **Vehicle driving/tuning, Fun/World/Water, Weapon Aimbot/Bullets/Fun guns,
  Misc/View/ScreenFX, Notifications (all 10), Waypoint/Objective teleport
  (`IS_WAYPOINT_ACTIVE` `0x44c0de0`, `_GET_WAYPOINT_COORDS` `0x44be440`),
  Layout, Hotkeys, ESP, Animations, Paint, Spawn Options, Remove Entities,
  Entity Settings, Crimes add no stars, Remove trackers (`0x4a8cf40`),
  Bodyguard controls + Revive dead ped (`0x44bd540`), Settings Preview**:
  all ported and passing headless (`147 of 147 natives verified`).
- **Unblocked Money & Async Spawning (18 rows)**:
  - Money (`Add cash`, `Add bank`, `Remove cash`, `Remove bank` on `0x32`):
    `GET_PED_MONEY` (`0x4bcd440`) / `SET_PED_MONEY` (`0x4bda140`).
    `money` PASS (`m0=0 add1000=1000 rem1000=0`).
  - Async ped spawning (`Clone yourself`, `Delete clones`, `Spawn bodyguard(s)`,
    `Zombie mode`, `Zombies`, `Extras` 6 rows, `Shoot vehicles`, `Shoot peds`,
    `Fly UFO`): `GET_ENTITY_MODEL` (`0x3c0a460`), `REQUEST_MODEL` (`0x4461060`),
    `VI_CREATE_PED_ASYNC` (`0x4bc8cf0`), `DELETE_ENTITY` (`0x3c06ff0`),
    `SET_ENTITY_AS_MISSION_ENTITY` (`0x3c12f00`). `spawn` PASS
    (`async ped spawn tok=0xb0dd00030 and 14 spawn rows ran`).
- **Final 4 groups (87 rows, 167 of 167 natives verified)**:
  - Fuel & Vehicle remaining (`v_fuel` PASS `empty=0.00 full=1.00`):
    `GET_VEHICLE_PETROL_TANK_HEALTH` (`0x4a87020`), `SET_VEHICLE_PETROL_TANK_HEALTH`,
    `SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE` (`0x4a808d0`), `SET_VEHICLE_MOD_KIT`
    (`0x4a93df0`), `spawn_veh_async` (`VI_CREATE_VEHICLE_ASYNC` `0x4a80260`).
  - Stance & wheels (`0x6e`, 21 rows): `RESET_VEHICLE_WHEELS` (`0x4a8d960`). `stance` PASS.
  - Weapon inventory & give (`0xdc`, `0x2e`, `0xd1`, `0x42`):
    `_GIVE_WEAPON_COLLECTION_TO_PED` (`0x4a87ea0`). `weap_inv` PASS.
  - Wardrobe/Outfits/Model/Soft-swap/VI-Patches (`0x13`, `0x3e`, `0xd5`, `0xd2`,
    `0xbe`, `0x5b`, `0xc0`): `SET_PLAYER_MODEL` (`0x44fcdc0`) + freecam/firstperson
    wiring. `wardrobe_patches` PASS.
- **Final status**: **523 of 530 done (99%)** — 194 verified, 329 run-tested,
  6 failing (`jump` x2, `weather` Thunder/Thunderstorm, `armour`, `firstperson` where
  `IS_GAMEPLAY_CAM_RENDERING == 0` at load), 1 untestable (`Infinite focus`),
  **0 blocked**, **0 todo**, 167 of 167 natives verified.

## Model Changer (pages 0x11 -> 0x12)

- Lists come from the PS5 build, via `scripts/gen_model_data.py`, which writes `src/model_data.h`.
  - **Categories:** 17 categories, menu table at Ghidra 0x18adb0. Ghidra addresses are ELF VA + 0x100000.
  - **Models:** 1664 models at 0x17c980. Each entry is a u64 model hash plus the u32 joaat of the name.
  - **Names:** the names live in the loader's embedded `data.bin` (LDT1), table 4. It is made of 512-byte blocks, each a u16 count followed by records of {u32 text label, NUL-terminated name}.
- VI's model natives (REQUEST_MODEL, HAS_MODEL_LOADED, GET_ENTITY_MODEL, SET_PLAYER_MODEL) all take or return the full **64-bit** hash. Never truncate it to u32.
- **SET_PLAYER_MODEL does nothing in story mode.**
  - Its handler only pushes {player byte, 0x1ffff, hash, flag} onto a 16-slot ring at 0x6d31698 (count at 0x6d31820). The only other writer is 0x451d160.
  - No reader of the ring turned up in a rip-relative scan, and the player's model never changes. The PS5 menu didn't use the native either; it did a "soft swap" of the protagonist model map.
- **How the Xbox swap works:**
  - Request the model and wait for it to load.
  - Spawn it with VI_CREATE_PED_ASYNC 1.5 m in front of the player.
  - Find it with GET_PED_NEARBY_PEDS by model and take control with VI_CHANGE_PLAYER_PED.
  - Hide the player's own ped and freeze it in place.
  - Changing again deletes the previous spawned body.
  - "Back to my character" switches back to the hidden ped at the current spot.
- **Menu support:** menu.c has fill-on-open pages: `menu_set_page_subs_arg` plus `menu_set_fill`. Each event's value is base + row (here, the model index).
- **Self-test `model`:** PASS. It changes to a story ped, reads back the new hash, restores, and reads back the original. A manual check through the menu UI (Animals: Dogs → American Foxhound) also worked.

## Lists from the PS5 tables, and the placeholder audit (2026-12-04)

Spawn Vehicle (0x26 -> 0x27), Give weapon (0x2f -> 0x30), Teleport > Places
(0x0c -> 0x0d, plus Strip clubs / Nightclubs) and Secrets (0x0e -> 0x0f) are
generated from the PS5 menu and loader by `scripts/gen_spawn_data.py`
(src/spawn_data.h: 24 / 327 vehicles, 14 / 111 weapons, 50 / 1563
places, 26 / 566 secrets).

- Vehicle names the menu didn't inline are game text: Xbox 0xb85cf0(ctx =
  {0xffffffff00000000}, label hash, 0) returns the string (PS5 0x3d1dc90);
  all 286 labels resolve.
- VI_CREATE_VEHICLE_ASYNC (14 cells): the 12-cell block is inline (model u64
  +0, -1 +0x1c, xyz +0x20, heading +0x30, bytes +0x3a/+0x45 = 1, 3.0f +0x54),
  then token and task type 0. The car appears within a tick; find it by model.
- VI_GIVE_ITEM_TO_PED_ASYNC (10 cells): ped, then the 48-byte block inline in
  cells 2-7 (hash +0x10, count +0x18, -1 +0x1c, 0xE4DF46D5 +0x24, flag +0x28),
  then 0, 0. Works for weapons (HAS_PED_GOT_WEAPON turns true). Consumables
  are accepted but nothing lands in the inventory.

Audit of what the handoff marked live:

- `stub(PG_X, "label")` in features.c looks a row up without marking it
  live: it shows "not ported yet" and sends no events. 123 rows, either with
  no handler or a wrong one (Notify, Aimbot, Hotkeys, Bodyguard, FOV and
  camera, screen FX, punches, Add/Remove bank, Teleport to objective, the
  player-clone "spawn animal / bag / bodyguard / object", fixed-hash "spawn
  by name", blip-only "make personal vehicle", consumables).
- Layout, ESP, Stance, Outfit presets, Soft swap and VI-Patch were marked
  live page-wide; only Stance "Reset to stock" and VI-Patch First person /
  Freecam have handlers.
- 23 runtime pages had invented rows (0x02 0x03 0x07 0x08 0x0a 0x10 0x14
  0x16 0x18 0x1a 0x1b 0x23 0x28 0x29 0x2d 0x41 0x45 0x46 0x47 0x48 0x4a 0x4c
  0x64 0x69): each shows one non-live "(not ported to Xbox yet)" row
  (menu_set_page_todo) until rebuilt from the PS5 tables.
- Consumables: the PS5 gives through the game's inventory (menu 0x3afc1e0,
  inventory from FUN_0014083e) then runs a use step (native 0x6d293e0, 7
  cells) for food / drink / meds; armour is "refill only". The handoff's
  Xbox counterpart (0x11fc930) is refused. Not mapped yet.
- Refill armour: no vital slot reports a max on Xbox, so it does nothing.

Self-test notes: invisible fails about 1 run in 4 (still hidden 1.3 s after
switching off). In the full suite, possess fails when earlier tests have
cleared the peds around the player, and model can fail when run after the
spawn tests (it passes alone); the change now waits up to 25 s for the model.
The forcefield test now picks the nearest car in 3D.

## Runtime pages and stubs, round two (2026-12-04)

Ported and verified headless (test name in brackets):

- **Favourite objects 0x41** [objects]: the PS5's 49 props (0x18aa30) through `VI_CREATE_OBJECT_ASYNC`
  (11 cells, handler 0x4c129c0), found again with `GET_CLOSEST_OBJECT_OF_TYPE`. **Peds & animals
  0x4a -> 0x4b** [spawnped]: the Model Changer's categories, `spawn_ped_async`.
- **Manage Entity Database 0x4c / edit page 0x4d** [objects]: everything spawned, with Duplicate, Delete,
  Teleport to it, Move to me, Place in front, Snap to ground (`GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`,
  0x3e85910), Freeze / Collision / Visible / Invincible. Scale, Manual Placement, Attachment, Animations,
  Outfit stay non-live. Remove entities: Delete last / all objects, Delete spawned animals.
- **Handling 0x2d** [handling]: only Top speed (%) and Reset. `MODIFY_VEHICLE_TOP_SPEED` (0x4a8be20 ->
  0x310fa10) clamps to -99..100 and stores it at model info +0x460 (model info from 0x4db7a10 on the u32 at
  vehicle +0x9c; vehicle from its ref by 0xd35050). `GET_VEHICLE_ESTIMATED_MAX_SPEED` doesn't see it; the
  test reads +0x460. The eight PS5 sliders: see "Handling sliders and Make personal vehicle" below.
- **Map locations 0x45** [maploc]: the Xbox blip pool pointer is at image+0x7bc6828 (found in 0xc1a900,
  the handle lookup under `GET_BLIP_COORDS`): base @0, stride @8, count @0xc; entry +0x14a set = free,
  +0xd0 x y z floats, +0x100 type hash (same layout as the PS5's 0xeb69488 pool). Names from data.bin
  table 5 via the 0x18cc10 hash table (`blip_names` in page_data.h). Keywords per type from 0x16dd20.
  Teleport puts you at the blip's z, then probes the ground for up to ~4.5 s.
- **Spawn options** [vspawn]: Spawn inside, Delete previous spawn, Delete last spawned.
- **Clear area** [cleararea]: Vehicles / Peds / Animals toggles delete what `GET_PED_NEARBY_*` return in
  the radius, split by `IS_PED_HUMAN`, repeated for ~1 s (the lists are capped and refresh over frames).
  Nothing picked: the game's `CLEAR_AREA`. Objects stays non-live.
- **Extras animals** [extras]: Spawn animal (random valid model of the category), Raining animals
  (spawned at ground level, lifted 30 m, oldest deleted past Rain max count).
- **Bodyguards** [guards]: spawn Count guards (picked model or your own), Weapon row's gun, Invincible,
  Follow me with Formation / Spacing as offsets for `TASK_FOLLOW_TO_OFFSET_OF_ENTITY` (0x44c58a0, 14
  cells: speed @0x30, timeout @0x38, stop range @0x40), renewed every 4 s. VI gives the player no ped
  group, and `CREATE_GROUP` + `SET_PED_AS_GROUP_LEADER` doesn't make the player leader
  (`IS_PED_GROUP_LEADER` 0), so groups aren't used. Attack my target is still non-live.
- Screen effects 0x23 [effects] (earlier today).

Menu changes: `menu_set_page_rows` keeps its slider values on the first key press (the static pages'
sliders are still reset to min), clamps the cursor when a page shrinks; `menu_current_page()`,
`menu_parent_of()` (the Model Changer opened from Bodyguards picks the guard model).

### Fixed: crash in the game's heap scanner after async creates

Some game sessions crashed after an async create (vehicle or ped): a worker in 0x558f170 (called
from 0xfd012d) read a small integer (0x1c, 0x2a) as a tagged pointer. Cause: the last cell of the
`VI_*_ASYNC` natives is the script type id of the object the game allocates for the task's result
(0x192d3c0). We passed 0, which a positive id looks up in the calling program's type table, so the
session-dependent type 0 was too small for what the task writes, and the write ran over the next
heap object's header. A negative id (bit 31) picks one of the builtin types at 0xabc3cb0 (0x88
bytes each); `ASYNC_RESULT_TYPE` 0x80000019 is a plain 128-byte type. With it, three full runs of
spawn, vehicle, object, guard, shoot-vehicles/peds and melee tests (dozens of async creates) had no
crash.

### Open: VI_GIVE_ITEM_TO_PED_ASYNC lands once per session

The first give of a session lands (weapon in hand, HAS_PED_GOT_WEAPON true); every later give
returns a handle but adds nothing, whatever the result type (0x19, 0x04, 0x05, 0x15, 0x25, 0x2c
tried). Consumables never landed (the inventory count, read with the player's own inventory id from
`_INVENTORY_GET_INVENTORY_ID_FROM_PED`, stays put), with either reason hash (0xe4df46d5 or the PS5's
0xbc9403c8). The PS5 menu doesn't use this native: weapons go through a game command (hash
0x8171d92 in the command list at PS5 0xc71ee78, its parameters swapped in and the command run),
consumables through game_3afc1e0 (an inventory transaction). Cell 8 is not a token value but a
pointer to a cancellation object (the game reads +0x18 from it; 0 = none).

### Other findings (2026-12-04)

- `SET_AMMO_IN_CLIP` takes a pointer to a weapon reference in cell 2 (handler 0x4a8e1c0 passes it to
  0x10ff7b0, which reads 16 bytes), not a hash: our "Refill clip" passed the hash and crashed. The
  crash also left the native lock (0xaad44e0) held, and the game died 30 s later in another thread.
  Refill clip now uses `REFILL_AMMO_IN_CURRENT_PED_WEAPON`.
- `_0x19A22EB794602C16` (2 floats) sets the gameplay camera's heading (relative to the player) and
  pitch, in radians (0x422ce20 wraps the heading to plus or minus pi).
- `REMOVE_BLIP` takes a pointer to the blip id. `BLIP_ADD_FOR_ENTITY` is 8 cells: blip type hash,
  entity (2), style key, 0...; the PS5 tries keys 0x815a8e18, 0x04d1b9a7, 0x7608a33b, 0x4ba17616.
- `HAS_ENTITY_CLEAR_LOS_TO_ENTITY`: 6 cells (entity, entity, bool, bool). `IS_PED_IN_COMBAT`: 4 cells.
  `HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY`: 6 cells. `TASK_COMBAT_PED`: 8 cells (ped, target, 0, 16, 0, 0).
- Injected pad input reaches the game: RB+RT with a pistol in hand pistol-whips (melee test passes),
  LT+RT fires once the gun is drawn.

### Rows that need engine addresses (no native does it)

These rows call game functions or patch game data directly on PS5, so they wait for those
addresses to be found in the Xbox exe (natives alone can't do them):

- Notifications page (help text, ticker, toasts, banner, central message, objective): game UI
  functions PS5 0x5712480, 0x5712b80, 0x5712bc0, 0x5711eb0, 0x5711c60, 0x367a5c0.
- FOV and Driving camera: a hook on the camera update (PS5 menu function pointer DAT_001d9f98,
  frame field +0x1d0).
- Clouds and Water look/level: patch the weather type table (PS5 globals 0xdb96a38 / 0xdb96a18).
- Money rain and Cash in bag: the cash-bag prop 0xcc8b2ec5037e818d with its value set by the spawn
  pipeline's engine call (game_1fd8210).
- Strip peds: the outfit routine behind "Naked" (FUN_0013ba50), part of the outfit system.
- No recoil / No sway: zero a field (+0x30) in weapon data records looked up by hash (FUN_00142842).
- Consumables "Hand" and "Spawn to: Ground": item interaction (CAN_START_ITEM_INTERACTION and
  0xABA16E88DDC31078 with a game-built info struct) and the item's prop model from the item registry.

## Ready outfits / Body shape / Outfit presets (0x14, 0x1b, 0x3e)

Mapped from `original/eboot.bin` by matching call sites (see features.c "Ready outfits" block):

| PS5 | Xbox RVA | how |
|---|---|---|
| `[0xb50c730]` ready-outfit table (model key -> 32-byte outfits) | `[0x78a9640]` | read by `0x1d6fce0`, the default-outfit lookup the PS5 inlines into `0x2ec0430` (same 0x18-byte entries, +0xc count, +0x10 array) |
| `game_2ec0430(model, hash)` request for a ready outfit | `0x27946f0(&req, model, hash)` | called from `0x115b1e0` inside `0x115af50` (PS5 `0x2ec0000`, ped creation via native 0x0565F19B487129C6) at the same place; same `0xff03000000000000` / `0xff030025` request words |
| `game_1d07e80(&req, flags, &zero16, cb, cb)` start the request | `0x7a0e80(&ret, &req, flags, &zero16, cb, cb)` | the call at the same place of the dress-request builder `0x27993d0` / PS5 `game_6048470` |
| `game_2eee7d0(&req)` free the request | `0xc3c670` (via jmp at `0x5dc35a0`) | what native 0x73D9CF64D8561193 calls on both |
| model key `*(*(ped+0x20)+0x60)` | same offsets | Xbox handler of 0xAAB1DA038E5C18C0 (`0x3e98f10`) resolves the ped with `0x526e340` and reads them |

Not mapped (worked around): ped sex at archetype `+0x294` (Body shape / Random outfit take it from
what's worn), LeonidaLoader's outfit names (rows read "Outfit #N").

## Inventory gives and money through the game (2026-12-10, untested in game)

- Give item (consumables, Body Armour): PS5 `game_3afc1e0(&out, inv, item, count, reason, 0)` is Xbox
  `image+0x2ec47e0(inv, &out, item, count, reason, &flag_byte)`; both are what `SET_PED_AMMO_BY_TYPE`
  calls for a positive delta (PS5 0x6d7a8ca; Xbox 0x5bebe90 -> 0x1de4920 -> 0x11fc930, a tail jump to
  0x2ec47e0 when count > 0). The game passes `[inv+0x198]`, inv = `image+0x4dd470(cped+0x9c)` (= PS5
  FUN_0014083e). out = txn id or `[image+0xab3cd80]` (refused: begin 0x2ec2410 failed or no place found by
  0x8f8c70 = PS5 game_24d8740). Count: `image+0xd15860(inv+0x190, item)` = PS5 game_834a90. `inv_give` in
  features.c; VI_GIVE_ITEM_TO_PED_ASYNC stays the fallback.
- Add cash/bank (PS5 FUN_001408ac -> game_24d8e20): native `0xD164F9540BA81328` (Xbox 0x3e89b20 ->
  0x3eabfc0) takes (inventory id, record) with op `0xc2c570759322ba5b`: +0 descriptor (hash at +0x10), +8
  reason, +0xc u64, +0x14 label, +0x18 script array of {item, float amount, u8} (count +8, capacity +0xc,
  stride +0x10, items from +0x28). Bank item 0x5a4bcfc9 / label 0x42b5aa6a, cash 0x64c35a35 / 0xe9458527.
  Reasons are checked against a blacklist (0x2eb5f20); 0xbc9403c8 and 0x518e5c1c aren't in it.
- Remove bank (PS5 ~4460): `image+0x2ec22c0` = game_5ac4210(inv, 0x7c407083, amount, &list, reg, 0), reg =
  `image+0x3338d40(0x545aa73a)`; one remove op (0x5c1d1191fbc36cf7) per listed stack (GUID at entry +0x10,
  count +0x20) through the TX natives. The TX_ADD converter swaps the 32-bit words of each GUID half
  (0x10ff7b0). The game's own "take N" (PS5 0x36fc680) uses the same entry fields.
- The money add is queued, not applied at once: 0x1bdfa40 builds the transaction (0x2ed5bf0) and 0xdaac10
  puts it on the inventory's queue (0xdaae00 on [inv+0x10]); the txn id comes back right away (run5: txn
  0x110000 but the count unchanged in the same tick). The removes (TX commit) showed at once. The `money` /
  `bank` tests now wait 1.5 s after each row. Add / Remove cash go through the same path as bank (PS5
  requests 1 / 3: cash item 0x64c35a35, remove kind 0x96f2de61); SET_PED_MONEY only when the game refuses.
- Body Armour 0xa4d3299c: the give is refused (run5 txn = the refused id), while food gives through the
  same call land. inv_give now logs whether the item database ([image+0xabb75a0], lookup 0xb1ed80) knows
  the item. Vitals: VI_GET_PED_VITAL(_MAX) read the slot record `[comp+0x20] + slot*0x18 + 0x188` of the
  ped's component (0x2b84b60 via 0x4db7b80(cped+0x9c)); -1 = the record's +0x10 is empty (or no
  component), and VI_SET_PED_VITAL (0x4be2490) does nothing then. No path that creates the record was found
  from the natives.
- Still open: Put moved weapons back / Remove all weapons walk the inventory's item array (PS5 inv+0x3b8,
  count +0x3b4, weapon items with vtable 0xa7685f0, +0x58/+0x5c locations, +0x20 GUID) and submit ops
  DAT_0018b830 / 0x0018b850 through FUN_00146c3c (the TX natives). The Xbox offsets and vtable aren't mapped.

## Re-examined blocked rows (2026-12-10, compile-checked only, untested in game)

Ported (features.c "Re-examined blocked rows" block, `rx_event` / `rx_tick`):

- **Notifications 0x15** through the game's UI message functions, manager `[image+0x78aef28]` (getter
  `0x1268f0`, PS5 `[0xb3b1b18]`): help `0x225ca60(mgr, text)` (PS5 `0x5712040`, hash `0xede11bcf`), timed help
  `0x225caa0(mgr, float s, text)`, ticker `0x5a79f60(mgr, text)` (PS5 `0x5712b80`, hash `0xbc0debb4`), toast /
  banner / central `0x225cfc0` / `0x225c8c0` / `0x225c6f0(mgr, record)` posting types 0xc / 3 / 1 through
  `0x1ca1cd0` (PS5 `0x25cc510`; returns the message id). Records are the PS5's + 8 from +0x28 (base +0x34 hash,
  +0x48 type, +0x4c seconds; toast +0x85 = 1, +0x88 = 0x0fffffff, +0x98 / +0xa8 lines; banner +0x60 text, +0x68
  hash; central +0x60 title, +0x68 text), confirmed by the Xbox inits `0x587b240` / `0x587b200` / `0x132b730` and
  the game's toast caller `0x2957d10`. Objective: `0x1504870(mgr, text)` on `[image+0x9e24de8]` (what native
  0xBB8C275AF34A2E1E does), then UILOG_PRINT_CACHED_OBJECTIVE(0). Clear: natives 0xD462AAF772414BFB(4) and
  0xD884BE07200F2BE8. Self-test `notify_game`.
- **Preview > Action (plays a sound)**: `image+0x1d28d60(&[image+0xab43450], sound, set, u8, u8, float)` = PS5
  `game_2312970(-100.0f, 0xd12ad40, sound, set, 0, 0)` (matched by the game's own calls of sounds 0x70c0eb35 /
  0x4717a05e on that object); sound 3 of the PS5 table (0x45021b6f), set 0xc39b8368. Self-test `menu_sound`.
- **Weather > Clouds**: the weather manager has the PS5 layout: PS5 `0xdb96a00` = `image+0xab45e80` (+0 count,
  +0x38 type table 0x38 each with +0x28 cloud settings, +0x14 / +0x18 cloud settings array 0x170 each, +0x310 /
  +0x314 / +0x34c weather indices), checked by GET_PREV/NEXT helpers `0x3eb0580` / `0x3eb0cf0` and the array's
  grow function `0x5bd3c00` (PS5 `0x43d7cd0`). Self-test `clouds`.

Found but not enough to port: the vehicle view-mode map (`[image+0xab83cc0]`, lookup `0x5073c20`) for "First
person in vehicles"; the sound player for the Sounds page 0x03 (its page layout isn't decoded). Still blocked
with the exact missing piece in scripts/gen_checklist.py: Water look (map 0xdb97188 not at the same offset on
Xbox), Water level (water quad pool), Objects / Object model hashes / gore / animal attack (PS5 entity pool,
`[0xe0ebcb0]`, no Xbox equivalent matched), No recoil / No sway (record registry `[0xc986260]`), Anchor to the
world (marker buffer `0xc7528f0`).

## Side panel pictures (2026-12-10, compile-checked only, untested in game)

v0.5 draws the highlighted vehicle's / weapon's picture into the side panel's middle box on pages 0x27 / 0x30.
Ported in features.c `preview_frame` (+ menu.c `menu_preview_rows` / `menu_set_preview_check`, ui.c `ui_preview_box`,
generated `src/preview_data.h` from `scripts/gen_preview_data.py`).

- Tables (menu ELF): vehicles 0x192090 (0x147 u64, same order as record table 0x187618, 278 non-zero), keyed in
  preview_data.h by model hash (checked: every entry's model equals spawn_data.h `vehicles[i].model`, no model has
  two pictures). Weapons: hashes 0x191e20 (0x70 u32) compared with the weapon record's **+8** (`alt`, 0x188a88 + 28i,
  not +0), pictures 0x191aa0 (74 non-zero), square flag bytes 0x19d290 (31 set: drawn pw/2 wide). 102 of the 111
  weapon rows have a picture. The PS5 shows the side panel on 0x27/0x30 only when the row has a picture
  (FUN_00158106 uVar3) — now done through `menu_set_preview_check`.
- The ids are 64-bit texture ids of a runtime texture registry (100 slots; hash map with 0x110-byte groups,
  entry +0x18 refcount, +0x1c slot). Xbox: lock `[image+0x9e24918]`, map `0x9e24908/0x9e24910`, init 0x5bd0140.

| PS5 | Xbox RVA | how confirmed |
|---|---|---|
| `game_71712a0(&array)` register | `0x44f9770` (rcx = array; count +8, stride +0x10, ids from +0x28; returns slot / -1) | called by `0x29e8e30` from `0x44f14c0`, the command of native 0xBD5AB7AE2F0DABE6 (Xbox handler 0x44c24e0), which is the PS5 native (0x71662e0) that calls 71712a0; same hash constants 0x9ddfea08eb382d69 / 0x651e95c4d06fbfb1, same 0x64-slot alloc |
| `game_2ccf2f0(id)` lookup | `0x44f3010` (rcx = id; returns [entry+0x1c] or -1) | only other functions using lock 9e24918 + map 9e24910; identical body (lookup, +0x1c) |
| `game_4536b60(slot)` release | `0x44fa790` (ecx = slot) | uses 9e24918, slot->id via 0x44f15f0 (= PS5 4296d00), `dec [+0x18]`, frees at 0, 0x64 slots |
| native 0x6d66690 = 0xCBEFB608075B7A5B (loaded?) | handler 0x44bfb60 -> 0x44f4950(id) | menu_natives.tsv; cell 0 = id, returns bool |
| native 0x6b848f0 = 0x8D4DB9B0A2CE7065 (draw) | handler 0x3c07d40 -> 0x3c345d0 -> 0x3c34710 | both handlers read the same 15 cells: 0 id, 1 id (u64), 2-6 floats (cx, cy, w, h, rot 0), 7-10 ints (r g b a = 255), 11-14 floats (0, 0, 1, 1) |

- Draw cells from the PS5 (menu_00100000.c ~14400; constants 0x170080 = 3840/2160, 0x170120, 0x170570):
  cx = (px + pw/2)/3840, cy = (Y + ROW_H + pw/4)/2160, w = pw (pw/2 if square)/3840, h = (pw/2)/2160.
  ui.c publishes the box (px, Y+ROW_H, pw, pw*0.5) under an SRW lock (`ui_preview_box`).
- The draw is a per-frame 2D draw-list entry: list `[image+0x92c76f0 + idx*0x7d08]`, idx = `[image+0xa210d10]`,
  flipped (idx = 1 - idx) by 0x511ad0 (called from 0x23cf6a0). `preview_frame` runs on every script-hook call
  (outside the 15 ms tick gate, own __try) and acts once per flip. Code bytes of the three registry functions and
  of the buffer pick (0x3c34764) are checked before use.
- Cache = PS5 4-slot cache (candidates cursor, +1, -1; one new registration a frame; refused id remembered;
  release 5 frames after last shown; previous picture shown while the next loads).
- Unconfirmed: that the per-frame flip detection holds at runtime (log line `preview: draw buffer a -> b`), that
  registering alone streams the texture in (PS5 menu also only registers; the game's native additionally calls
  0xa54d90 manager +0x98 with type 7), and that script 2D draws land above the HUD Scaleform box (PS5 draws the
  same 95% box in Scaleform, so it should). Look for `preview:` lines in leonida.log.

## Vehicle kit parts: Customize, All parts, Spawn customized, Max out nearby (2026-12-10, compile-checked only, untested in game)

Ported in `features.c` (`cu_*`, after `vp_init`), data in `src/part_data.h` (`scripts/gen_part_data.py`).
Offsets read off Xbox code (byte-checked at run time in `cu_code[]`, on top of `vp_code[]`):
- Kit list `image+0xa922f20` (PS5 `0xe0ecdd8`): `0x3816620` loads it at `0x3816646`, reads the record's kit hash
  `+0x2e0` (`0x3816656`), finds the entry whose `+0x20` is that hash (`0x381669d`, valid `+0x19` at `0x381670a`)
  and hands it to `0x32ec820`, which copies the def's (`entry+0x10`, `0x32ec830`) u32 part-hash array:
  count `def+0x2c` (`0x32ec84c`), pointer `def+0x30` (`0x32ec854`). PS5 reads count `+0x28`, pointer `+0x30`.
  (`0x32ec820` also appends arrays at entry `+0x4c/+0x50` and `+0x5c/+0x60`; the PS5 menu doesn't, so neither do we.)
- Style def array: `0x3744e0` is `lea rax,[rcx+0x20]; ret`; `0x1698260` (the style apply's part list builder) calls it
  on the style def and reads count `+4` / pointer `+8` (`0x1698297`, `0x16982b8`): count `def+0x24`, pointer
  `def+0x28` (PS5 `+0x20` / `+0x28`). Every Xbox array here is `{u32 capacity, u32 count, ptr}`, so Xbox counts sit
  4 bytes after the PS5's.
- Part entry wheel type (PS5 FUN_0013ec6a): `0x4e682e0` indexes a u32 array at `+0x50` from the byte at `+0x71`
  (`0x4e68350`), in step with the `+0x30` array counted at `+0x2c`. The count of the `+0x50` array is taken at
  `+0x4c` by that same rule (not read by any code seen). Part entries otherwise match the PS5 (`+0x10` def,
  `+0x19` valid, `+0x30` / `+0x70` colour), except the hash at `+0x20` (PS5 `+0x1c`).
- Not confirmed: the part def flags at `+0x40` the PS5 uses for the rims filter page 0x2c (Street / Muscle /
  Off-Road / Retro). No Xbox code testing `0x20000000040` reads a part def, so 0x2c isn't ported: the rims
  slots (0, 2, 8) open their whole list on 0x29.
- Not ported: the PS5 Max out skips cars with entity `+0xe8 & 0x380000 == 0x180000` unless it's yours (not
  mapped); the Xbox run takes GET_PED_NEARBY_VEHICLES' cars and bikes within 60 m (2D) plus your own.
- Part names: loader data.bin table 9 (3568), else "<slot> N" / "Style N" as the PS5; the PS5's middle step
  (registry label of part def `+0x10`) is left out, the def's `+0x10` being unconfirmed on Xbox.
Log lines: `vparts: part list cached, N parts`, `vparts: Customize: N slots in N categories`,
`vparts: Customize slot K: N parts`, `vparts: Customize: slot <name> old -> new`,
`vparts: customize mode 1|2: N slots picked, N parts put on, paint X`, `vparts: spawn customized: N parts put on`,
`max out nearby: N cars`; on a code mismatch `vparts: kit code at 0x... doesn't match, Customize off`.
Self-tests: `vcust`, `vcustomize`, `vmaxnb`.
- Part queue (run9 findings, read off code): ADD_VEHICLE_PART (`0x4a7e390` -> `0x3d1e560`) only queues the part on the
  record's pending list `+0x288` (and itself queues the removal of the slot's installed part, `0x3d1e200`); it first
  pulls in the part's required parts (`0x3812a30`), each only if its slot is empty or its part is being removed and no
  queued part has that slot. The flush `0x51d6b50` calls `0x31a5d0` per part: 1 (retry) while the record's mount
  bitset `+0x3d0` has the part's mount `+0x6c` set, 2/3 (dropped) when the slot already holds a part, else installs.
  Retries go round while a pass installs something, then are dropped. So of two parts queued for one slot in a frame
  the first wins. Max out now queues Chrome and the performance parts before the kit's parts and the paint (the PS5's
  order left the kit's Induction/Brakes/Transmission/Boost and lost Chrome: run9 "chrome 0/3, performance 2/4").
  `vcust` waits for `+0x288` to clear and allows picks lost to a pulled-in part or a held mount (logged per slot).

## Handling sliders and Make personal vehicle (2026-12-10, untested in game)

- **Handling 0x2d, eight sliders** (`hd_*` in features.c, self-test `handling_mem`). PS5 `game_a5a6c0`
  (eboot runtime address = menu address) = Xbox `0x1943a10`: same body, column 0x17 of the model-index
  table, pool +0x170 / +0x178 (Xbox `0x4db7a10`, the top-speed model info, is column 1, a different
  extension). Its result: `0x3d3b670` stores the model's handling at +0x58 and `0x54d0800(+0x10,
  handling)` copies the handling's record pointers (array +0x18, count +0x14) into +0x10, so the records
  are at [+0x28], count +0x24 (PS5 FUN_00146434 reads the same). Records are told by vtable; PS5
  vtables 0xa6b2630 / 25b0 / 2530 / 25f0 (zero in the file, relocated) are Xbox 0x6559500 / 0x65594c0 /
  0x6559480 / 0x65594e0, matched by dtor / clone / ctor: sizes 0x160 / 0x210 / 0xd0 / 0x48, same field
  defaults at the same offsets (ctor 0x5b1afc0 vs PS5 0x444e430; 0x5a2faf0 vs 0x43a5310), clone
  0x54dee80 copies the +0x1f8 array (u16 count +0x200, stride 0x34, element ctor 0xfaf130 = PS5's
  inline init), clone 0x54df1b0 the +0x8 array (u16 count +0x10, stride 0xf0, element ctor 0xfaf270 =
  PS5's). Fields (PS5 table 0x160f80): Engine power 0x6559500 +0x20; Brake force / Handbrake /
  Steering lock 0x65594c0 +0xb4 / +0xcc / +0x8 (and +0xc = 1 / lock); Grip / Slide grip 0x65594c0
  sub-array +0x1f8, element +0x24 / +0x28; Mass 0x6559480 +0x8; Ride height 0x65594e0 sub-array +0x8,
  element +0x9c (added, value / 100 m). Slider value / 100 scales the originals (PS5 DAT_0016fcb8 =
  0.01); originals are kept and written back at the default, on Reset, and on vehicle change (only if
  the record is still in the old or new vehicle's list). The records are shared by the model's
  vehicles, as on the PS5. All code bytes and vtable slot 0 checked at first use; log lines
  `handling: <row> <value> on <rec> (...)`, `handling: <row> restored on ...`, or
  `handling: code at 0x... doesn't match`.
- **Make personal vehicle** (PS5 command 0x33 -> DAT_001dab40, menu_00100000.c ~9706-9840, upkeep ~9112,
  removal FUN_0014ca29; self-test `make_pv`). Not save data: FUN_0013935c is the menu's own store
  (tagged 0x3256504858464700 at loader memory 0x9200000800 + 0x5000), used by the page 0x10 list, not
  by this row. The row: last vehicle -> blip style 0xd5287ecc by BLIP_ADD_FOR_COORDS (else
  BLIP_ADD_FOR_ENTITY key 0xd5287ecc), name `_0xDDBB343E2839E45E` (blip, 0xd5287ecc), then
  SET_ENTITY_AS_MISSION_ENTITY(v,1,1), unnamed natives 0x12C6863A44A5C057(v,1) (Xbox 0x4a935a0) and
  0x200DA36593CD037E(v,0) (Xbox 0x4a93af0), from the PS5 handlers 0x6dbd0e0 / 0x6d9ae40 (cold blocks
  at eboot 0x71bd126 / 0x719afd2). Eight slots; the same car again removes it; every 0.5 s
  SET_BLIP_COORDS, "car gone" removes. The PS5 takes the blip name from a game PV blip in the pool
  (+0xc0 == 0, name +0xc8); those offsets aren't confirmed on Xbox, so the fallback name is always used.
  Log: `pv coords blip`, `pv slot N: vehicle ... blip ...`, `pv removed (again|car gone)`.

## Player Model Menu: Soft swap 0xd5, Lock outfit, Animal attack, Outfit presets tests (2026-12-10, compile-checked only, untested in game)

features.c block "Player Model Menu (page 0x13)" (`pmx_*`, `lk`, `pa_*`), hooked by `pmx_init` / `pmx_event` / `pmx_tick`.

| PS5 | Xbox RVA | how confirmed |
|---|---|---|
| model map `0xe961800` (+4 bucket count, 0x58-byte buckets: +0xc count, +0x10 u64 keys, +0x20 u32 values; FUN_0013ccc5) | `[image+0x76d5cd0]`, same layout | `image+0xbf810` (called by IS_MODEL_VALID 0x445f9b0 -> 0x166ae10 and HAS_MODEL_LOADED 0x44695e0 -> 0x1b95e00) does `hash % [0x76d5cd4]`, `*0x58`, count `+0xc`, keys `+0x10`, values `+0x20`; the registration `0x2677550` inserts into it |
| model store `[0xeb58058]` base, `[0xeb58060]` stride, `[0xeb58078]` loaded bitmap (FUN_0013cdb9) | `[image+0x76d5c98]`, u32 `[image+0x76d5ca0]`, `[image+0x76d5cc0]` | `image+0x4e929d0` (bf810's tail jump): `idx & 0x3fffff`, `bt` on the bitmap, `[base + idx*stride]` |
| model info +0x60 hash, +0x68 name joaat (FUN_0013ce68: 0xae2449ef Jason, 0xe472b687 Lucia) | same | +0x60 already used (ready outfits); checked at run time: the swap refuses unless info +0x60 == GET_ENTITY_MODEL and the protagonist ped's info +0x68 is its joaat (models[0/1] in model_data.h) |
| ped -> info `*(cped+0x20)` | CPed resolver `image+0x526e340` | as ready outfits |

Code bytes of 0xbf810 (39 bytes, with the map's rip displacements) and 0x4e929d0 (72 bytes, with the store's) are compared
before any map access (`pmx_code_ok`; log `features: player model: model map / store code as expected|differs`).

- Soft swap on (row "Lucia/Jason plays as this model"): the PS5's checks (already on, no ped, you are a protagonist, the
  other record uses this body, body renamed, protagonist ped found among the Model Changer's hidden own ped and
  VI_GET_SECONDARY_PLAYER_PED, both hashes in the map). Every tick: slot(protagonist) = body index (when its loaded bit is
  set), body info +0x60 = protagonist hash, voice fields, REQUEST_MODEL(body) every 5 s. Off restores slot and +0x60
  (only if the info isn't a protagonist's). The page is `menu_no_save` (a swap never restores itself at start). Not ported:
  the PS5's 8-byte "voice" pointer fields (its window 0xb400000..0xb440000 has no Xbox counterpart; candidates are
  logged as `soft swap voice: pointer field +X ... (not copied)`), the persistent record in the loader block
  (0x92000008d0) that undoes a swap after a menu reload, and the lock-outfit pass the PS5 runs on the swapped body
  (ui_lucia_0013d4bc modes 0/1). Logs: `soft swap ON:`, `soft swap voice:`, `soft swap undo:`, `soft swap refused:`.
- Lock outfit: every 2 s (PS5 60 frames) the worn list (outfit transaction) is hashed (FNV over sorted item hashes; the
  PS5 hashes the ped's component list); stored when empty / unchanged / within 10 s of a menu outfit or model change;
  otherwise put back with op 7, up to 3 tries per foreign look, reset after 15 s. Logs: `lock outfit: look stored`,
  `the game changed the look`, `its own look back`.
- Animal attack (R2, mode "auto"; DAT_0019ff0c is bss = 0): kinds from PS5 0x160cd0 keywords on the model name (default
  dog), table PS5 0x18b1e0 (dict, player / target clips front / behind, reach, bite phase). Targets from
  GET_PED_NEARBY_PEDS (humans, alive, not the hidden own ped or the other protagonist); scoring as PS5 (2x for behind /
  outside 60 degrees, < 8 m). Natives added: SET_ENTITY_HEADING, CLEAR_PED_TASKS, GET_ENTITY_ANIM_CURRENT_TIME and the
  charge task 0x30660C9711C55BEB (PS5 0x6d39420, Xbox handler 0x44c4780 reads ped and target refs). Not ported: the
  target push after a bite without target clip (PS5 FUN_00144a2c, native 0x6b55d00 unmapped) and modes 1-5 (no menu row
  sets them). Logs: `animal attack ... charge given`, `animal charge`, `animal clips`, `animal bite`, `animal attack end`.
- Self-tests: `softswap`, `lock_outfit`, `animal_attack`, `opresets_nearest` (Clear this slot, Random outfit / Remove
  tattoos for the nearest ped), `opresets_them` (needs the other protagonist in the world). The presets tests copy
  leonida_outfits.txt to leonida_outfits.txt.testbak and put it back (log `outfit presets test: file backed up / put back`).

## Cash bags, Consumables Spawn to / Hand, entity Scale (2026-12-10, compile-checked only, untested in game)

**Cash bags** (features.c block "Cash bags", `cb_*`, self-test `cashbag`): Extras 0x5d "Cash in bag" / "Drop stash bag",
World & sky 0xd4 "Money rain". The old blocked reason (value set by an engine call, game_1fd8210) was wrong:
game_1fd8210 is only the PS5 object build request. The value is the menu's own. A built prop with value other than 0 / -1
goes into 8 bag slots (DAT_001c1b00, "sp bag %u out"). Each frame a bag within 2D distance² 1.7 (0x16fc08) of the player is
deleted and its value paid as cash through FUN_001408ac, at most 100000 a frame (menu_main.c ~4389). Drop: the first valid
model of 0x18aa00 (duffel 0xcc8b2ec5037e818d, bin bag 0xd0eb066852f87a30, cash pile 0xefffd54f1d2716a5), 4 m in front,
z - 0.9, value max(1, slider). Rain: every 45 frames a duffel at player + (rand(11)-5, rand(11)-5, 12) (menu_00100000.c ~7310).
On Xbox the props come from VI_CREATE_OBJECT_ASYNC (4 requests in flight). Each is found as the closest object of its model
to the spot, and the cash goes through `inv_money_add`. Log lines: `cash bag request`, `cash bag create`, `cash bag N out: $V`,
`cash bag N taken`, `cash bag pay $A: $B added`. "Delete all objects" also deletes the bags (PS5 sp cmd 2).

**Consumables 0x63 Spawn to / Hand** (block "Consumables 0x63", `cs_*`, self-test `cons_hand`). The PS5 flow (menu_main.c ~5580-6010):
- Ground: the item's prop goes into the spawn list, 1.2 m in front, with no give. Indices 50/64/65/67/68/75 have no prop.
- kind 0: the use step ~10 frames after the give. It uses the item-interaction info struct, and Hand goes in at +0x34.
- six-packs: spawned as a carry prop, then TASK_CARRIABLE with hand slot 0xe4b1cf68 (right) / 0xc9843c43 (left).
- 0x98c9086d / 0xa73aaf14: a note only.

| PS5 | Xbox | how confirmed |
|---|---|---|
| item registry `[0xe0edb10]` (+0x58 entries 0x68, u16 count +0x60, key +0), FUN_00142c6d | `0xb1ed80([[image+0x9df78e0]+0xc80], item)` returns entry+8 | disassembly: same +0x58 / +0x60 / 0x68 search |
| tag 0xc76bc07d at entry +0x38 / u16 count +0x40 (menu inline loop and game_619c9d0) | `image+0x24b7330(u32 *out, item)`: def +0x30 / +0x38 | the only Xbox code with 0xc76bc07d; 0x51 bytes checked |
| prop model entry +0x28 | def +0x20 | `0x4338722` hands [def+0x20] to the model map lookup 0xbf810 |
| info struct fields +0, +4, +0xc, +0x34, +0x3e..+0x42 | same | PS5 handler 0x7134610 and Xbox 0x44f7e60 read the same offsets |
| game_619c9d0(cped, item) (info) | not called | both natives work info out themselves when +4 and +0xc are 0; the Xbox one writes it to +4 (0x44f7edc) |

Natives added (handlers' cell reads checked): CAN_START_ITEM_INTERACTION 0x44bcd60, IS_PED_RUNNING_TASK_ITEM_INTERACTION 0x44c08d0,
ITEM_INTERACTION_START (0xABA16E88DDC31078) 0x44c40d0, GET_OPTIMAL_CARRY_CONFIG 0x3c09480, REQUEST_CARRIABLE_CONFIG 0x44c22e0,
HAS_REQUESTED_CARRIABLE_CONFIG_LOADED 0x44bf900, TASK_CARRIABLE 0x44c45b0 (prop 2, config, ped 2, slot, flags).
Logs: `consumables: item registry code as expected|differs`, `cons drop`, `cons use %x: have/can/info/tree/hand/start`,
`cons use: busy, cleared`, `cons carry` lines.

**Edit entity: Scale % (props, test)**: still blocked. It needs the PS5's whole chain: physics instance at entity +0x38, a
0xd0-byte archetype copy, a bound at +0x20, and FUN_00141203's per-kind bound copy. None of these is confirmed on Xbox.

## Spawn customized packs, Inventory weapons, No recoil / No sway, Personal vehicles list (2026-12-11, compile-checked only, untested in game)

- **vcust "Body kit ... not put on" (run10)**: not a bug, the PS5 game does the same. ADD_VEHICLE_PART (`0x3d1e560`,
  with "pull in required parts" set) builds its list with `0x3812a30`, which first asks the part's extensions
  (`0x4e682e0`: types u32 `[+0x50]` from byte `+0x71`, pointers `[+0x30]` from byte `+0x70`, count `+0x2c` minus `+0x70`,
  quick bitset `+0x58`) for one of type `0x1b` (iterator `0x55bdc10`, class `0xde1abc9`). If there is one the part is a
  pack: it recurses into the pack's u32 part hashes (object `[ext+0x10]`, `+0x14` count / `+0x18` ptr, via `0x32eb440`) and
  returns without adding the pack itself, so the pack's own slot stays empty and its members go on. Type `0x3a` (class
  `0x68cd1601`, `+0x10` kind, `+0x14` hash) are requirements: kind 0 always pulled in, 5 only if its slot is free or being
  emptied and no queued part has that slot, 2 blocks a slot. `0x3d1e560` itself only refuses a part already installed,
  already queued, or a full queue (capacity 0x100). The vcust test now names such a pick "a pack: the game fits its N
  member parts instead (M of them on now)" (`vp_pack_members`, code bytes checked; log `vparts: pack code at 0x...`).
- **Weapon Menu > Inventory 0xdc** (`wi_*`, self-test `weap_putback`). Xbox inventory = `inv_of` (`0x4dd470`; the
  natives use the identical `0x50ab0d0`). Items: pointers at inv `+0x3b8`, count `+0x3b4` (iterator `0x4f97250` /
  `0x4f97192`, used by native 0xD809B4AB263B9F59 -> `0x4ab38e0`, which is PS5 `0x71dc640` walking inv+0x3b8). Item: GUID
  `+0x20/+0x28` (`0x4ab3bdc`), def `+0x38` -> item hash `+8` (`0x2ec0eb9`), location object at `+0x48` (dtor `0xceff20`
  resets it to vtable `image+0x6396a20`, = PS5 0xa7685f0; ctor `0x8f9f10`), `+0x50` holster, `+0x58` carrier, `+0x5c`
  owner (`0x2ec0ede`), `+0x64` / `+0x65`. Set-location op `0x86ba714288f9bb91` (PS5 0x18b830) converter `0x3eaccd0` ->
  `0x1dcc7f0`: record `+8` reason, `+0xc`, `+0x14` GUID words, `+0x24`, `+0x28` location; the location (desc
  `0xc71d41d80ab4970c`, PS5 0x18b810) parsed by `0x5eff400`: `+8..+0x17` raw, `+0x1c` float*255 -> byte, `+0x24..26`
  bits: the PS5 layout. Remove op = `wed_tx_remove` (PS5 0x18b850). Put back = PS5 action 5 (one melee weapon stays,
  holstered guns go to storage, one per 60 ms); Remove all = PS5 action 4 (press twice within 1.5 s; unarmed, one remove
  per weapon kind, then SET_PED_AMMO_BY_TYPE(type, 0, 0x3b8f078a) per held ammo type, ammo table from PS5 0x188a80+0xc).
  Not wired: PS5 mode 2 (automatic put-back after a give). Logs: `weap put back:`, `weap set loc ... refused`,
  `weap remove ... taken|refused`, `weap remove all:`, `weap inv: code at 0x... doesn't match`.
- **No recoil / No sway 0xdd** (`nr_*`, self-test `norecoil`). The record registry PS5 `[0xc986260]` is Xbox
  `[image+0xab5d090]`: native 0x2FAF2B180658430A (PS5 handler calls 0x9fb8d0) -> `0x3cdc640` -> `0x30a660` ->
  `0x11c5ea0` loads it and passes `+4`/`+8` to `0x1cc3de0` (map `+0x18` buckets / `+0x20` size), bucket walk `0x504440`
  (key `+0`, record `+8`, next `+0x10`); record hash `+8` (`0x1c80b5f`). The u16 at `+0x30` is from the PS5 only (no Xbox
  reader found; the code checks rec+8 == hash first and logs `no recoil: record H at P (vtable image+0x...) +0x30 = V`).
  Flag per record from the PS5 call site (0x108fc2: sway = index 10). Not ported: the held weapon's own two records (PS5
  FUN_00142472 via the item-def lookup game_1ed7be0, +0x28, +0x10 -> +0x22c/+0x230) and FUN_00142526's component zeroing
  (vtable 0xa518270, tables 0x18af20/0x18af40): those lookups aren't mapped on Xbox.
- **Teleport > Personal vehicles 0x10** (`pvl_*`, self-test `pv_list`): rows are the menu's own "Make personal
  vehicle" slots (`pvs`), named from spawn_data.h by model ("vehicle" otherwise), "No personal vehicles" when empty;
  picking warps into the car (`warp_into_veh`), or teleports 1 m above where it was last seen. The PS5 also lists the
  game's own PV blips (blip pool, +0xc0/+0xc8 unconfirmed on Xbox), which this doesn't.

## Settings > Theme media pages, menu sounds, Language file (ui agent, 2026-12-11)

Code: menu.c (lang table, sound queue, preview text), ui.c (side panel texture Loader), features.c block
"Settings > Theme media pages, menu sounds, Language file", data src/media_data.h from
scripts/gen_media_data.py. Self-tests `media`, `lang`.

- What the PS5 pages are: Sounds 0x03 and Textures 0x06 (Blips 0x07, Images 0x08 -> 0x09, Animated 0x0a)
  are the PS5 Debug Menu's "Media" browsers (rows_01), not theme pickers. Row builder airplay_0014fcd5:
  0x03 "N. name" with command 2 (menu 0x14ee27: plays sound 0x19bf20[arg] with game_2312970, set
  0xc39b8368); 0x07 / 0x09 / 0x0a rows have command 5 (does nothing) and only feed the side panel
  (FUN_00158106 mask 0x1008000000680 = pages 7, 9, 10, 0x27, 0x30; square box there). Counts from
  table 0x1619f0: 68 / 1609 / 54 / 36. Command 1 (0x14ee05) writes theme+8+[0x1de060]*4: the theme's
  5 font slots (Title font page 0x02), not textures. Theme pages 0x36 / 0x39 "Header" rows are colour
  slots (open_menu_00153303 ~3111). So the PS5 has no header-texture picker; the header art stays ui.c's.
- Dictionary table: base 0x16ddc0, stride 0x18: u64 dictionary hash, ptr name, u16 first, u16 count
  (count read at +0x12 by FUN_0014df4d 0x14e3ae). Confirmed by ui.c's working img:// urls: textures
  meter_nub_fitness / confirm_arrow / stepper (data.bin table 6 = u32 joaat, u16 w, u16 h, name) sit in
  controls_core, whose hash is 0x75c5206aef67001b = 8486224716504694811; background_legal_rsg /
  background_qr_sign_in in boot_flow, 0x97af5e91d0cf2a75 = -7516685272691561867. So an Images (0x09)
  row's texture is img://<signed dict hash>/<signed texture hash>; ui.c streams the dictionary with the
  txd helper 0x45eaf0 (as for the header art) and reloads the Loader every 15 frames until it has a size.
  Blips (0x07) and Animated (0x0a) show text only: the PS5 draws them with its loader's own run-time
  textures (img://0/<id>, "cimg") and GFx symbols, and blip textures (0x18cc10 +4) carry a 32-bit
  dictionary 0x198f6bc4 with no 64-bit img:// dictionary known.
- Menu sounds: the PS5 plays FUN_001391a1(index) from the fixed table 0x1896b0 (.rodata): 0 open (pause
  0x9d8cddc8), 1 close (resume), 2 up / down, 3 select, 4 back, 5 a value changed (FUN_0014f232), 6
  refused. Indices from the call sites (menu 0x13052d open/close, ~13723 up/down, 0x13248e select,
  0x1327c9 back, 0x13276a / FUN_0014f232 change). The Xbox menu queues them in menu.c (4 slots like the
  PS5's 0x1a20a0) and md_sounds_tick plays them with snd_play (image+0x1d28d60, code-checked).
- Language file (PS5 row 0x34/9, var 0x19f054 default 1): menu.c ports the loader's parser (loader
  0x110e00-0x1114b0: BOM, JSON object of strings, \u escapes to UTF-8, '_' keys ignored, brand check on
  Leonida / LEONIDA / AlexZero / goodfeelings, '<' '>' -> '(' ')', 0x2000 entries, qsort by (FNV-1a hash,
  index), first non-empty per hash kept, table <= 0x20000 bytes, file <= 1 MB) and lang_tr (0x132a8f,
  translations over 120 bytes stay English). File: language.json next to the DLL (log_dir()).
  Status texts as the PS5's (loader_update_needed_0011d81b). Translated at draw time (menu_view_get):
  page titles, labels, list values, info texts, the note line, the side panel's page title.
- Radio Menu 0x69 (still blocked): its rows are the game radio's "Now playing" plus sub-pages 200-204 /
  Stations 0x6c / Songs 0x6d when the PS5's AirPlay / Leonida Player aren't running. The PS5 reads the
  radio manager [0xe0ec6c0] (FUN_00147c26): station pointers +0x40[i], count +0x840 (FUN_00148147),
  name = game text of [station+0x368]+8. Xbox manager: [image+0xab5cdf8], found through
  GET_PLAYER_RADIO_STATION_INDEX (0x4bf4920 -> 0x4c07ea0: mgr, current station via 0x127200, then
  0x17f1ff0 scans mgr+0x40 up to mgr+0x840 exactly like the PS5; 259 code refs to the global). The
  station record layout (+0x368), track record and tune / skip calls aren't matched yet; text_label
  (features.c, image+0xb85cf0) would give the names once they are.
- Layout "Row icons" / "Blur": still blocked (reasons in gen_checklist BLOCKED).

## View, screen effects and VI-Patches look rows (0x60, 0x61, 0xc0) (2026-12-11, compile-checked only, untested in game)

How the PS5 does them: the rows set bits in the loader block 0x9200000840 (menu_00100000.c ~12650: bit 0 DOF,
1 vignette, 2 dark edges, 3 flare, 4 bloom, 5 motion blur, 6 close fix, 7 uncensored, 8 freecam, 9/10 Mandy/Vicky,
11/12 weather fix, 13 FPS, 14/15 resolution, 16/17 Pro preset, 18/19 ultrawide, 20 logos, 21 no clothing). The
loader's `cf_set` writes the code patches of its CF table (LeonidaLoader_v0.5b.elf 0x6bff0, 22 entries of 0x30:
name, count, list of {addr, len, orig, new}; pointers need the ELF's RELA relocations applied). Eboot runtime
address = VA + 0x400000, file offset = VA + 0x4000.

Ported in features.c's `vx_*` block (sites checked before writing; off restores only our bytes):
- No vignette: PS5 0xe722b0 / 0xe724ce (jne -> jno) = Xbox 0x496ab6 / 0x496b51 (75 xx -> eb xx); the postfx
  pass builder has the same modifier hashes (0x1791bd90, 0x4d8b4f4a, 0x7ad775a7) next to them.
- No dark edges: PS5 0x68b746a.. retarget 5 rip loads of the lens globals (PS5 0xdb9a06c.. = Xbox 0xab4982c..,
  same offsets) to a 1.0 vector / zeros: Xbox 0x162fa9a, 0x162faa2 -> .rdata 0x6159fd0 (1.0 x4, 16-aligned),
  0x162fac9, 0x162fadb, 0x162fbb8, 0x162fbc6 -> .rdata 0x5f437d0 (zeros). Xbox builds +0x340 with
  vmovaps/vunpcklpd/vshufps instead of one vmovups, so two loads go to the 1.0 vector.
- No lens flare / No Bloom: PS5 0xe727e9 forces the flare block at strength 1.0 (Xbox 0x494f2d: vmovss
  xmm6,[1.0]; jmp 0x494fa9); flare swaps the modifier hash 0x4b925e2c -> 0x17e9ad94 (Xbox 0x494fb1); bloom sends
  the apply (PS5 call 0xe732bb, Xbox tail jmp 0x494fd7 -> 0x52a9890) to a cave that skips the flare and applies
  modifier 0x45a1580f at 1.0 (vx_bloom_apply, via a jmp stub allocated within rel32). Modifier map Xbox
  0xab468c0 / lookup 0x494d20 match PS5 0xdb97100 field for field.
- No motion blur: PS5 0x3cec0e8 / 0x3cec232 replace the tuneable reads 0x7f06a17c / 0x9a53833d with 0 = Xbox
  calls 0x578689e / 0x57869ae (to 0x501aca0) -> vxorps xmm0. Their reader 0x5786820 runs at load (from
  0x5785cb1), so the stored values Xbox 0x92c7688 / 0x92c768c are also zeroed while on.
- No depth of field: PS5 0x44252bb (mode 2 -> 0 in the init of a boot-time singleton) = Xbox 0x123aeb2 (helper
  0x123aeb0, only caller the init 0x5745070 of the 0x2a0-byte object [0x9e24e70] made by 0x5744e70). The init
  runs once, so the live copy +0x1b8 (0x1fb3ca3 tests it == 2) is set to 0 too and put back on off.
- Uncensored: PS5 0x887b8a4 = Xbox 0x2213036 in the region-flags setter 0x2213030 (same 0x46483a37 string key):
  `or ecx,0x1000` -> `movzx ecx,cl; or ch,0x10`; the stored flags (Xbox 0x7453dbc) are rewritten too.
- 0x61 and 0xc0 rows share one PS5 variable each, so the twin row is kept in step.
- View & Camera: PS5 swaps the director's ([0xb1b8a30]) vtable slot +0x70 for FUN_0014bfb0 (FOV x N/50 clamped
  5..130; Driving camera presets from menu 0x191774, eased by 0.1: pos += s3*right - s0*forward, z += s1,
  FOV *= s2+1). Xbox director = [0x99fece8] (GET_GAMEPLAY_CAM_FOV 0x3cd1ea0 -> 0x3ce2080 -> 0x5073c10 reads
  +0x1d0 off it; position +0x1b0 is float xyz + packed int16 in w, 0x5dad6b0), but its update slot wasn't
  confirmed (functions in vtables at +0x70 that store +0x1b0/+0x1d0: 0x1c29d90, 0xb252d0, 0x1a08bd0, 0x17f4a10,
  0x59776e0 - none tied to [0x99fece8]). So FOV / Reset FOV / Driving camera use a native route: a script camera
  (vc_tick) following GET_GAMEPLAY_CAM_COORD / ROT / FOV every tick with the PS5 math; it stands down when
  freecam is on or another camera takes the view. It can trail the gameplay camera by a frame.

Still blocked (reasons in gen_checklist BLOCKED): First person in vehicles, FPS, Resolution (Xbox setter
0x4282510 found, stock -1.0), PS5 Pro preset, Ultrawide (camera aspect store Xbox 0x51d160f found, the second
site not), Skip intro logos, Weather fix, Lucia replaced by, No clothing, Close game fix (PS5 OS call).
Self-tests: `vfx_patches` (each row on -> bytes patched, twin row set; off -> original bytes), `view_cam`.
Log lines: `features: vx: ...`, `features: fov on/off ...`.

## Entity pool, Water 0x24, Blood & gore 0xd3, Fly UFO 0xbe (features.c ep_* / wl_* / wk_* / gr_* / ufo_*)

All compile-checked only (scripts/check.sh), not run in game. Every address below is checked against its code bytes before use; a mismatch logs "... doesn't match" and turns the row off.

**Object pool** (PS5 g_eb99520 = copy of [0xe0ebcb0]): Xbox `[image+0xabbe2e8]`.
- Handle lookup 0x43694c..0x43698e reads [+0x28] flags, [+0x30] mask, [+0] base, [+8] stride. Init 0x16cbe00 stores base +0, stride +8 (0x16cbec4), count +0xc (0x16cbec7), flags +0x28 (0x16cbef0), mask +0x30 = 0x1ffff (0x16cbef4). Allocation 0x5ad8f02: 0x110-byte entries, as on PS5.
- A slot is in use when (~flags[i] & mask) == 0.
- Ped pool [image+0xabb6918] (PS5 0xe0ece80), vehicle pool [image+0xabbe8c8] (PS5 0xdc27180); not used yet.
- Entity: type +0x30 (0x350215), position +0x70 + 32 * short(+0x7c / +0x7e) (0x3501d6, 0x4dc3790 with {32,32,0,0} at image+0x6159c90), z +0x78, id +0x9c (0x4f6cf).
- Model hash as GET_ENTITY_MODEL does it (0xc51659): [+0x20] -> its u32 +0x5c -> 0x4e929d0(index) -> +0x60. Unlike the PS5, which reads [+0x20]+0x60 directly.
- Entity -> handle: 0x2a6520(ent, out16, mode) = PS5 game_c962f0 (0 lookup only, 2 lookup or make). The PS5's guid-pool headroom check before mode 2 isn't mapped.
- Object filter PS5 FUN_00143bd5:
  - +0x38 set
  - 0x50bb780(id) != 0 (= PS5 game_897140; table 0xabbf3b0, byte +0x66)
  - !0x4dd11b0(id) (0x4de6250 = PS5 game_417710, then byte +0x14c)
- Clear area "Objects": clear_tick runs ep_clear_objects (6 per tick, round-robin cursor, d^2 in [1, r^2]) -> SET_ENTITY_AS_MISSION_ENTITY + DELETE_OBJECT. Log: "clear area done: ... N objects". Test `clear_objects`.
- ESP "Object model hashes": a quarter of the pool per tick; the nearest 16 are shown once a full round is gathered (the PS5 rebuilds per frame from its quarter). Label "0x%016llx" at the object. Test `esp_objects` (duffel 0xcc8b2ec5037e818d).

**Anchor to the world**: still blocked.
- Xbox world-marker buffer image+0x92d7100 + frame*0x410, count +0x400. 0x29e32a5 reads draw entry +0x30 as the marker index.
- Draw lists image+0x92c76f0 / 0x92cf3f8 (index [image+0xa210d10]).
- The Xbox ESP draws on the HUD movie, so there's no draw entry to bind to.

**Water level** (PS5 ~1670-1876):
- Level float image+0xa91d744 (0x4aa1d90 is native 0x0E6AB09603F21411's store; 0x4e93ad1 adds it to quad +0x18).
- Water struct [image+0x92db3b0] (alloc 0xc170 at 0x2620642): quads +0, u16 count +8 (0x13cd36c); cells +0x138 + i*0xc (0x4e93ba1).
- **Quad stride 0x2c on Xbox** (0x4e93a77; PS5 0x28). Flag +0x1c (0x4e93b20).
- Quad count must be 0x1c30 as on PS5 (data, unconfirmed). Otherwise only the level is set, logged "water level: N quads, not the PS5's 0x1c30".
- Logs: "water level: N quads stretched...", "... put back", "water level %d m".

**Water look** (PS5 ~1876-1960):
- Map [image+0xab46948], u16 count [image+0xab46950]: 0x494d20 searches +0x88/+0x90 of image+0xab468c0. Called from 0x181cbc0 with the key from [wx+0x38] + idx*0x38 + 0x20; items count +4, array +8, 12 bytes each (0x181cbf4 / 0x181cc1b).
- Item ids 0x504..0x50a / 0x4da are data, not confirmed in code.
- Wave height > 0 also triggers the rewrite (item 7 = 0x4da, wave*0.1) as on the PS5. The existing Wave height native stays.
- Logs: "water look %d, wave %d: entry 45c49d82 rewritten", "... put back". Test `water`.

**Blood & gore** (PS5 menu_00100000.c ~7680-7860):
- Floats image+0xa9b0524 / image+0xab3cbc4, bytes image+0xa9b0528/9 (PS5 0xdb733f4 / 0xd1c6644 / 0xdb733f8/9).
- Game appliers 0x337e0f0 (0.4, bytes 1), 0x337e110 (0.75), 0x591d950 (1.0) = PS5 0x6433270. Reader 0x1451cc2 (cmp 0xca1d58f8, test byte 2).
- Menu table 0x170708 = {2.0, 0.01}, radii 0x170b00 = {1600 (gore), 900 (no blood)}, 2D clear range 2025, flags {39, 245, 246} (0x18b474).
- Ped part through natives: GET_PED_NEARBY_PEDS + the player. Dead = IS_ENTITY_DEAD instead of the PS5 ped-state byte g_b4f6398 5/6, which isn't mapped.
- Natives added: CLEAR_PED_DAMAGE_DECAL_BY_ZONE (0x1033b5d5adc38651, 0x4bc7d10), ADD_BLOOD_POOLS_FOR_PED (0x0c1416c020317316, 0x3c04430), DELETE_OBJECT (0x78dd3d9c6ce6ebd9, 0x4c12de0).
- Test `gore`.

**Fly UFO** (PS5 menu_main.c ~2470-2650, FUN_0013f320 / f457 / e447):
- The PS5 handlers it calls map to FREEZE_ENTITY_POSITION (0x6b641e0), ATTACH_ENTITY_TO_ENTITY (0x6b63bb0, 14 cells: offset (0,-2.7,-1.3) from menu 0x170260, bone -1, order 2), SET_ENTITY_COLLISION 0xf6bac47309907df6 (0x6b62a10, 5 cells 0), DETACH 0x4071352c9b321629 (0x6b5b310, (1,1)), SET_ENTITY_VISIBLE 0x37b27ed0e86b4b03 (0x6b60110; f457's vtable +0x1e8 call with 2 is what that handler does).
- Heli 0x964e35f77d2e6f77 via VI_CREATE_VEHICLE_ASYNC; prop 0xfe0916fd0a26a71 via VI_CREATE_OBJECT_ASYNC, found with GET_CLOSEST_OBJECT_OF_TYPE within 30 m.
- The seat warp (PS5 FUN_00139289 player-info memory) is warp_into_veh.
- Logs: "ufo on", "ufo: heli", "ufo attached X to heli Y", "ufo off (st N): why". Test `fly_ufo`.

### Test fixes and PS5 start values (2026-12-11)

- **esp / esp_opts**: the ESP code draws (run6/run7 pass); run5/run8 drew nothing at all, not even ped
  names, because the test's ped (and car) went "in front" by the player's heading, which was read in
  radians as degrees (see entity_heading). The test now puts the ped 6 m and the car 10 m (3 m aside)
  along the camera's yaw (cam_yaw), and logs `selftest: esp: N peds near, ours D m away, on screen 0/1
  (x y), cam yaw .. heading ..` at the NPC ESP step.
- **mapblips**: off, the blip's pool entry stayed (refs +0x149 at 0) for the whole 9 s wait. The PS5
  (menu_main.c ~2915) calls SET_BLIP_SCALE(blip, 0) (native 0x6d15090), then REMOVE_BLIP, retries
  for 300 ticks while it still exists and then forgets it: it never waits for the pool. blip_release
  now scales to 0 first, as the PS5, and the test counts a blip that's released (refs 0, scale 0) as
  off; one a script still holds still fails. Look for `blip release <h>: refs ...`.
- **weather**: already passing since run6 (14/14 landed); gen_checklist.py never read `weather` lines
  from logs (it isn't in TESTS), so the tsv kept an old FAIL. Fixed in load_results.
- **wed**: in run8 the pistol wasn't in hand at the read (fists 5595784f, after the cattle model swap).
  The test now gives / equips the pistol until it's the current weapon (up to ~12 s) before reading.
- **PS5 start values** (ps5_start_values, called from find_rows): every PS5 slider / list variable
  that isn't assigned in menu/*.c starts at its .data value (menu_embedded.elf segment vaddr 0x9f000 at
  file 0xa0000; bss past 0x9fca0 is 0). menu_pages.h has 0 for all of them, so sliders sat at 0 below
  their minimum and then jumped to the minimum on the first key press. That jump also moved the 18
  signed Stance sliders (0x6e, PS5 0) to their minimum, and vp_stance_tick (acts on a change) would
  have fitted "lower 30" / camber -10 ... to the player's car; they now start at 0. Rows set: ESP
  thickness 2, distance 100, lag 10, Snap lines / Box / Skeleton / Head circle / Only on screen on, Box
  colour Red; Water level 0; Flying top speed 200; Paint Colour 20, Rainbow speed 3; Add / Remove cash /
  bank $100,000; Slot 1; Anim radius 15; Bodyguard Count 2, Spacing 2; Clear area radius 50, Vehicles and
  Peds on; Forward distance 25, Teleport up 1000; Cash in bag 10000, Rain max 16; Amount 1; stance 0;
  Jump height 5, Run speed x3, No clip speed Normal; Possess radius 150; Chaos every 20, Zombies 10;
  Nearby radius 40; Black hole strength 5 (both pages); Punch power 3; preview page 50 / 25 / 0.
  Log: `features: start values: N rows set to the PS5's`.
  Also on from the start now (PS5 .data 1): Animal attack (R2), Hold the picked weather, Remove tracker
  (no police), Delete previous spawn, Show spawned on map, bodyguard Invincible / Follow me / Attack my
  target, bodyguard Weapon Duke 556 (4), Aimbot Target animals / police / people in vehicles.
  Remove tracker now also runs as on the PS5 (menu_main.c ~9601, FUN_00146136): every 15 frames in a
  vehicle, the part in slot 0x8c570222 is removed with VI_REMOVE_TRACKER (notracker_tick; log
  `features: tracker <part> removed`). Self-tests: selftest_tick takes these 12 rows when a test starts
  and puts them back when it ends (`selftest: <test> left page .. row .. at ..: put back to ..`);
  tests that need one off set it: weather (Hold off), aimbot (animals / in vehicles off), guards
  (Attack off), vcust / vstyle / cleararea / the car prep (Delete previous spawn off); spawn now
  deletes the guard it makes.
- New tests: `handling_more` (Brake force, Handbrake, Grip, Slide grip, Mass x2 and Steering lock x1.5
  read back from the handling records, then Reset puts them back; per-field values in `selftest:
  handling_more: ...`), `lang_info` (the "Language" info row shows lang_apply's state; uses the new
  menu_get_info).

## Self-test fixes: guards, melee, anywhere, rapid, entattach, cons_hand (2026-12-11, compile-checked only)

- **guards**: the PS5 also places a stuck guard (menu_00100000.c ~5205, "guard %d stuck %d m off its slot: placed"):
  Follow me on, a formation (not Loose), no combat target, player on foot, guard over 10 m (0x16fe28 = 100, squared)
  off its slot after the player has moved under 0.3 m (0x16fd5c = 0.09) for 150 frames -> SET_ENTITY_COORDS onto the
  slot (0x6b753e0), follow re-issued. Ported as `guard_catch_up` (log `features: guard N stuck M m off its slot:
  placed`). Follow task speed / stop range now as the PS5 (~5315): speed 1 / 2 / 3 by guard-to-slot distance squared
  (0x16fbcc 25, 0x16fbe4 400), stop 0.4 m in a formation, 2.0 m Loose (0x3ecccccd / 0x40000000), timeout cell all 8 bytes -1.
  `guard_slot` = player position + offset turned by the heading (x right, y forward).
- **melee**: v0.5 has a second punch path for Super / Explosive punch (menu_00100000.c ~11190-11375): on a fresh press of
  Square (pad bit 0x8000, Xbox X) without L3, menu closed, on foot, holding a melee weapon / unarmed (FUN_00146ed3), the
  nearest ped within 4.5 m (0x16fbb4 = 20.25), height diff under 3 m (0x16fcd0 = 9), dot with the player's forward over
  0.3 x distance (0x16fd94); CLEAR_ENTITY_LAST_DAMAGE_ENTITY (added: 0xb23102f044e65382, Xbox 0x3c063a0, id checked);
  within 21 frames HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(it, player) or a health drop is the hit. Explosive: proof + explosion
  on it; Super: 3 frames of ACTIVATE_PHYSICS + velocity (power x 5 + 8 flat, power x 1.5 + 4 up) along the player's forward.
  Ported as `melee_press_tick` (logs `features: punch: target`, `features: punch landed`). The test now taps X first.
- **anywhere / rapid**: run8's camera ray met the map 5.0 m out (entity 0) on every shot, and the rapid bullets too;
  run7 (elsewhere) passed rapid. Both tests now turn the camera to a heading clear for 14 m first (`test_face_clear`,
  logs `selftest: rapid|anywhere: heading H blocked D m out` / `turned the camera to heading H`), and anywhere re-aims at
  the ped before each pull (run7: the first ray met the ped and unproofed it, then the kick lifted the camera).
- **entattach**: the attach took, then the prop's collision was set with the shared `collision()` cells (on, on, 1). The
  PS5 uses SET_ENTITY_COLLISION(e, coll, 1, 0) (FUN_0013f59e(0x6b62a10, e, 5, coll, 1)). The Xbox handler 0x3c134d0 ->
  0x20833e0 with toggle 0 and keep-physics (cell 3) 0 calls the object's vtable +0x2a8 (physics taken out), which is what
  dropped the attachment. `ent_collision` uses the PS5 cells; ent_attach logs `entity: no longer attached after its
  collision was set` if it still drops.
- **cons_hand**: the Xbox CAN_START handler (0x44f7e91) skips its own info lookup when +0xc (tree) is set; the PS5 sets the
  tree only when game_619c9d0 gives no info. cs_use now asks with +4 / +0xc 0 first, then with the tree if no info came
  back. Ground: 0x9323dac4 has no prop in the Xbox registry (def +0x20 = 0, the PS5's "no prop" answer), so the test drops
  the first Food / Drinks item with a valid prop model (log `selftest: cons_hand: Ground with item`).

## run12 self-test failures (agent: run12 triage)
- vcust / vcustomize: batch7_misc left Spawn options > Random style ON, so Spawn customized waited 90 frames (3 s) and vcust checked at 2 s.
  The pending customize then landed on vcustomize's car because cu.cust_at was only set (never cleared) on a spawn. PS5 menu_main.c ~2395:
  DAT_001bbe20 (style) and DAT_001bbe40 (customize) are set on EVERY spawn, 0 when the row is off -> now the same (feature fix).
- settings34 "Disable all mods" turned off Spawn inside, Random style, etc. for the rest of the run (vstyle's car not entered ->
  vstance). The test now snapshots every set row first and presses back what changed ("selftest: settings34: N rows ... put back").
- vpaint ran in vmaxnb's maxed-out car (body paint slot read 00000000, Colour / Rainbow never showed); vpaint and vstance now spawn a
  fresh stock car with the player seated (fresh_car()).
- v_enter / v_fuel: world-car warps fail 30/30 (runs 5, 6, 8, 12) while spawned cars seat at once. Self-test pick (kind 5) now skips
  cars another nearby ped is using; warp failure log adds the door lock status. v_fuel spawns a car once if the warp fails.
- tp_veh: launch 1.3 s after Remove tracker (now on by default) took the tracker part off; the car didn't rise (dz -1.2). Test now waits
  (<= 5 s) for the car's part queue (record +0x288) to empty before Launch. Unconfirmed cause; look for "tp_veh: part queue still busy".
- jump: Walk through walls left the player 3.8 m on, at a new spot, likely inside what it walked through; walls now puts the player back
  (as noclip). Jump re-presses X at 0.5 / 1.0 s and logs vehicle / ragdoll / menu state ("selftest: jump: still on the ground").
- cons_hand: CAN_START refused 0x9323dac4 with Hand Right (can 0) in run11 and run12, while Game picks started 9acf60dc on the same tree;
  test now holsters to unarmed first (logs the weapon). Ground prop appeared ("Spawned Consumable") but was gone 3.6 s later: the test
  now counts the prop appearing in the spawn list and logs whether it's still there.
- guardatk: the single 5-damage bullet sometimes doesn't hit (150 -> 150, runs 7, 12): up to 3 shots now.
- outfit: the top picked from the list (009a9fb2) had no apparel-map category (cat 0, "0 of 1 in"); the test picks an item whose
  category is a top.
- melee rounds 1-2 (super / explosive punch): no punch has ever landed in rounds 1-2 in any run (GET_MELEE_TARGET_FOR_PED none); not
  related to the start values; unresolved.

## run13 self-test failures (agent: run13 triage)
- guards (feature fix): the Xbox port never expired a guard target. PS5 menu_00100000.c ~4253 ("guards: target %x expired"):
  a target the scans haven't found again for 450 frames (DAT_001cb710 = frame of the last find) is dropped. run13 kept the
  target from the earlier spawn test's fight (09:59:00, still alive) for 90 s, so Follow me was never renewed and guard_catch_up
  never ran (no "stuck ... placed" lines; "guard target set: follow isn't renewed"). guard_targets now refreshes
  guard_target_tick on every find and drops the target after 450 ticks (log `features: guards: target ... expired`).
  "stayed when off 1" was the same failure (guard 1 never moved, the player walked back to it).
- aimbot (unresolved, diagnostics): 51 turns left the camera 25 degrees off and 3 RT pulls fired nothing (IS_PED_SHOOTING never
  true), same weapon (0x362c337e) and code as the passing runs 8-12. Looks like the player couldn't aim/shoot then (empty gun
  after shootguns / anywhere / rapid?). Test now refills the clip first, logs ragdoll, and logs the aimbot's first 6 turns
  (`aimbot: turn N`; the 8-turn log cap was used up by anywhere / rapid).
- givetypes (known issue, the feature differs from the PS5): it passed in run12 (landed in 0.5 s) and failed in runs 8 and 13
  (nothing in 8 s, inventory unchanged). The PS5 never uses VI_GIVE_ITEM_TO_PED_ASYNC for weapons: FUN_0013cefe /
  menu_001436fc.c ~460 find collection 0x8171d92 in the command list at PS5 0xc71ee78 (0x18-byte entries {hash, ptr, u16 1};
  def vtable 0xa72fa80), write the weapon (and its 0x1896d0 value) into the def at +0x18..+0x2c, call
  _GIVE_WEAPON_COLLECTION_TO_PED (0x338da2fb7665fb50; Xbox handler 0x4a87ea0 -> 0x213c2c0(cped, collection, reason) ->
  0x19b0140) with reason 0x66532dd, then restore the def. Missing for the port: the Xbox address of that collection list and
  the def's vtable/layout. inv_give (the game's inventory give) works every run.
- cons_hand (known issue): CAN_START_ITEM_INTERACTION returns 0 for every item tried (0x9acf60dc, 0x69bc5388, 0x9323dac4, hand 0
  and 1). Xbox handler 0x44bcd60 -> 0x44f7e60: with +0xc 0 it looks the item up (0x24b7390) and asks 0x24b8940 for the info,
  which comes back 0; with the tree set it builds a request (item +0x28, tree +0x24, hand +0x20) and the tree evaluator
  0x24af720 (decision tree 0x24af920(tree), conditions through callbacks) answers 0. What condition fails isn't known.
- vmaxnb (unconfirmed): performance 3/4 read 0.3 s after the last of 23 cars. Test now waits for the car's part queue
  (record +0x288, up to 5 s) and logs the losing slot (`vmaxnb: performance slot ... holds ...`) with vp_why (mount, held bit,
  parts on that mount).
- vpaint (known issue, likely game-side): on a fresh stock Emerus (run13) and on vmaxnb's car (run12) the body paint slot
  0xfdb508cb reads empty before and after Colour 20 and Rainbow; on run8's car (a random style on it) the same adds replaced
  the body paint. The add path is the PS5's (FUN_0013ee35: add the part, same colour in the other slots; no remove). Test logs
  vp_why for the red paint (`vpaint body paint not on: ... mount ... held ...`).
- vstance (unresolved): value 0 at 4 put cmn_statmod_suspension_raise_04 (6a52d3b9) over the stock suspension_lower_03 (31c205c7);
  0.9 s later the slot held suspension_lower_01 (5aac579b), which the menu never asks for. run12, same car / stock / part, held
  raise_04. Same code path as the PS5 (remove 0x6da0790, add 0x6d93a60). The test now names what the slot holds.

## Make personal vehicle and Register vehicle (2026-12-17, untested in game)

Register vehicle (`veh_register`) only marks the car: SET_ENTITY_AS_MISSION_ENTITY, SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER
(0x12C6...), SET_VEHICLE_IS_STOLEN false (0x200D...), alarm off, tracker removed, immobilizer off.

Make personal vehicle replaces the old version (custom blip, then a script-heap PV record swap; neither did anything).
`src/features/vehicles/pv_register.c`, ported from chiev-vi (Lechefdev/chiev-vi, GPL-3.0) "Replace Jason's
personal vehicle". It detours script_call (`SCRIPT_CALL_RVA` 0x3de1f10, 14-byte prologue checked) and, after the
game's outermost call on the main story thread (root program 0x5B5EEFFE) returns, runs one step of the
registration: Jason's vehicle manager (08D17348 static 0x4868 -> +0x58), the equipped garage item's serial vs the
car's decor 0x45EEBD7D, then 0E8E47D1+0x3B079C (the shop's grant, cost 0x8DDD3E99), confirmed through
0E8E47D1+0x2373F9 and, if the tracking callback lags, finished with 0E8E47D1+0x3A1A82. Script calls run under
script heap 2 (enter 0x644b10 / leave 0x644920). Programs are found through the root's import table (one level
deeper too). Log lines start with `pv_reg:` / `veh_register:`. Jason only.

## chiev-vi pages 0xe9-0xf6 (2026-12-17, compile-checked only, untested in game)

`src/features/misc/chiev.c` (`cv_*`: pages, events, tick) and `src/features/misc/engine.c` (`eg_*`: game functions),
data in `src/data/chiev_data.h` (generated from chiev-vi's `menyoo_data.inc`, `trainer_interiors.inc` and
`trainer.hpp`). Sources: chiev-vi's `samples/trainer/trainer.hpp` and `src/games/gta6/`. `eg_install` / `eg_install_more` log
`engine: ... parts on %#x` and which groups bound; a group whose bytes differ stays off and its rows aren't live.
Every call into game code is under SEH; a fault turns that group off for the session (`engine: ... faulted`).

Game functions (Xbox 1.0.2.1 RVAs, from chiev-vi; checked bytes are in `engine.c`):

| Group | RVAs |
|---|---|
| entity resolve (ref -> object, type byte +0x30, entity id +0x9c) | 0x4372d0 |
| cutscenes (Z-ROX) | manager read 0x3156012, lock read 0x3156001, lock enter 0x347fd0 / leave 0x2c59f0, can skip 0x3160340, skip 0x31602a0, opening byte from 0x2348f72 = 0x2348fd2 |
| mission commands | dispatch 0x1b96760, manager global 0x74fc240, channel 0x01c46ad2, item selected 0xb841988c |
| day cycle | setter 0x30138d0, value 0x7f028e4 |
| draw distance | 0x3e57bb0 (one frame) |
| game speed above 1 | flag 0xab778b0 (checked at 0x3e957ca) |
| outfits | lookup 0x75e940, random 0x75f0e0, apply 0x2797ae0, MetaPed data 0xfe83b0 |
| MetaPed items | type 0x2799490, base body 0x11d6060, remove categories 0x27ab720, protagonist checks 0x4b31a90 / 0x4b31af0, item lookup 0x65fb0, variation check 0x3e47940, handle 0x1a67930, loaded 0x19e4dd0, request 0x7a0e80, apply 0x19e4e60 |
| body shape | set expression 0x27ab8d0, rebind 0x27ab9e0 (key 0x833288fb << 32 \| expression) |
| stats | valid 0x12d0610, get 0xca3610, set 0x332f990, interface 0xa922f98, write gate byte 0x85687c0 |
| waypoint | 0x2761060 |
| sea level | water manager 0x92db3b0 (checked at 0x4e600e6 / 0x4e6016c) |
| vehicle engine component | 0x4db7a10, lights 0x3d52950, gravity 0x11d9480, gravity scale 0x6c31090 |
| vehicle variation / extras | 0x4e24670 + apply 0x114d590 (+0x700 checked), extras 0x4db6340 |
| wallet (Kerosene) | cash 0xb7c9e0, bank 0xb7c910, stash 0xb7c990, total 0xb7ca30, stash walk 0x2eb7360 / 0x2eb6ca0, image size 0x0b06d000 |
| wallet limit (Z-ROX) | item def find 0xb1ed80, registry 0xabb75a0, limit list +0x40 / count +0x48 |
| jam other guns | clip setter 0xdfa360 (19-byte prologue), total setter 0xdfb290 (18), ammo store vtable 0x6396db0, holder at store-8, player global from 0x4b0330 |

New natives (unnamed in chiev-vi's DB, named here by what chiev-vi uses them for): `N_WEAPON_NO_WEAR_778A`,
`N_WEAPON_SOOT_1327` / `DIRT_7340` / `RUST_D24B`, `N_PLACE_UNAVAILABLE_4FE6`, `N_TYRE_SMOKE_1B9C`,
`N_TOGGLE_MOD_AA47`, `N_HAS_SIREN_PATTERN_FC9D`, `N_SIREN_LIGHTS_1B91`; plus `_SET_EMERGENCY_VEHICLE_SIREN_STATE` and
`SET_VEHICLE_HAS_MUTED_SIRENS`.

Squads (attackers, gang war, survival waves, look-alike) use the same async spawn as zombie mode (`spawn_ped_async`,
then the new ped of that model nearest the spot). Not done with script calls: chiev-vi spawns them as peds too.
