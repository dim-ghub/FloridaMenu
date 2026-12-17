# Florida for Xbox GTA VI

**Florida** is an unofficial Xbox (Series) GTA VI mod menu built on a port of
the PS5 Leonida v0.5b menu, extended with features from
[ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene), running on PC through
[larp](https://git.larpcity.xyz/larpcity/larp) / Vodka, or natively on Linux
through PengVIn (Radicle `rad:z2K8fticzSEZb5PF9YDFk2GHY3V3b`, no Wine).

The menu is a Windows DLL loaded as a mod under larp, and a native Linux
library (`florida.so`) loaded as a mod under PengVIn; both come from the same
source. It draws its own panel directly on
the game's HUD and operates through the game's script natives (with a `.pdata`
auto-resolver for runtime-verified native hashes) and verified 1.0.2.1 memory
hooks.

## Features & Status

- **Leonida v0.5b Xbox port**: 519 items ported and passing self-tests, with
  all unimplemented and PS5-only items removed (see [docs/FEATURES.md](docs/FEATURES.md)
  and [docs/PORT.md](docs/PORT.md#what-isnt-ported)).
- **Kerosene additions**:
  - **Player & Wanted**: Fast health regeneration, Armour vest + readout,
    Refill focus, Jump forward (45°), Freeze player, Bring other protagonist,
    Cash/Relationship/Criminal Profile locks, **Heat** submenu (Clear heat,
    Clear identification, Clothing/Appearance/Vehicle icon toggles), **First
    person in vehicles**, Phone guard (auto-restore), Fight like your
    character, and Copy nearest NPC.
  - **Vehicles**: **Auto Drive** (waypoint & cruise around), **Saved Vehicles**
    (1:1 model + parts in `florida_vehicles.ini`), Police siren on any vehicle,
    No key needed / Unlock (immobilizer clear), Auto repair (when damaged),
    Fix tyres, Brake power & Instant stop, Grip downforce, Vehicle jump height,
    Delete current vehicle, and Peak speed readout.
  - **Weapons, Teleport & World**: Weapon Loadouts, Delete gun, Force gun, Drop
    current weapon, Remove all ammo; Undo last teleport, Go to coordinates
    (`X Y Z`), Current position readout, **Saved Bookmarks**
    (`florida_bookmarks.txt`); Keep area clear, Spare story missions, Freeze
    traffic & peds, Traffic/Pedestrian density (with true `None`), No random
    police, World gravity, Snow day, and Force mission fail.
  - **Director, Bodyguards & Visuals**: **NPC Inspector** (scan, select, 3D
    marker, Actions & Tasks), Bodyguard Recruit/Hold/Bring/Ride/Defend, Ghost
    observer mode, Move player to camera, Clean recording mode, Crosshair, Info
    panel, Waypoint 3D marker, and Game minimap blips.

## Releases & Versioning

- The version number shown in the menu HUD and logs is derived automatically
  from the latest git tag at build time (`FLORIDA_VERSION`).
- Pushing a `v*` tag or running the **Release** GitHub Actions workflow
  (`.github/workflows/release.yml`) builds `florida.dll` and `florida.so`, generates menu-diff
  release notes via `scripts/gen_release_notes.py` (listing added, adjusted,
  and removed menu items), and publishes a GitHub Release with `florida.dll`,
  `florida-pengvin.zip` (the PengVIn mod package) and `SHA256SUMS.txt`.

## Quick start

You need larp already set up and running the game. Then:

```bash
cp config.example.env config.env     # set LARP_DIR to your larp folder
scripts/install.sh                # builds the menu and adds it to larp's mods
```

Start the game with larp as usual. Open the menu with **F4**, or **RB + D-pad
right** on a pad.

**PengVIn** (unstable branch or newer, which has the native mod loader):

```bash
scripts/install_pengvin.sh        # builds florida.so and adds it to PengVIn's mods folder, switched on
```

Then point PengVIn at that folder (`~/.local/share/PengVIn/mods` by default) in
the launcher's Mods tab, or run with `--set title.mods=<folder>`.

Full instructions: [docs/SETUP.md](docs/SETUP.md).

## Folders

| Folder | What's in it |
|---|---|
| `src/core`, `src/ui` | Loading, natives and game access; the menu, drawing and input |
| `src/platform/pengvin` | The PengVIn mod entry and the Windows functions the menu uses, done on Linux |
| `src/features` | The features, in folders by menu area (player, vehicles, world, menu), plus the self-tests |
| `src/data` | Tables made from the PS5 menu: pages, vehicles, outfits, props, animations |
| `scripts` | Build, install, headless test runner, checklist generator |
| `docs` | Setup, how the port works, the feature checklist, developer notes |
| `tests` | Latest self-test results and logs |

## Credits

- Original PS5 menu (Leonida v0.5b) by its original authors.
- Additional features and 1.0.2.1 research ported from
  [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) (MIT) and its
  contributors.
- Xbox port and integration (Florida) by DiM.
- Native names from scripthook-vi's nativedb (CC BY 4.0).
