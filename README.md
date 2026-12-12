# Florida for Xbox GTA VI

**Florida** is an unofficial Xbox (Series) GTA VI mod menu ported from the PS5
Leonida v0.5b menu, running on PC through [larp](https://git.larpcity.xyz/larpcity/larp).

The menu is a Windows DLL that larp loads as a mod. It draws its own panel on
the game's HUD and works through the game's own script functions, like the
original does on the PS5.

## Status

- All unimplemented and PS5-only menu items have been removed from the menu.
- 519 items are ported and pass their self-tests (345 with effects verified in
  game, 174 checked to run without errors), plus 20 Stance rows and 9 ported
  rows without a dedicated test.
- Row-by-row status: [docs/FEATURES.md](docs/FEATURES.md).
- Port notes and removed items: [docs/PORT.md](docs/PORT.md#what-isnt-ported).

## Quick start

You need larp already set up and running the game. Then:

```bash
cp config.example.env config.env     # set LARP_DIR to your larp folder
scripts/install.sh                # builds the menu and adds it to larp's mods
```

Start the game with larp as usual. Open the menu with **F4**, or **RB + D-pad
right** on a pad.

Full instructions: [docs/SETUP.md](docs/SETUP.md).

## Folders

| Folder | What's in it |
|---|---|
| `src/core`, `src/ui` | Loading, natives and game access; the menu, drawing and input |
| `src/features` | The features, in folders by menu area (player, vehicles, world, menu), plus the self-tests |
| `src/data` | Tables made from the PS5 menu: pages, vehicles, outfits, props, animations |
| `scripts` | Build, install, headless test runner, checklist generator |
| `docs` | Setup, how the port works, the feature checklist, developer notes |
| `tests` | Latest self-test results and logs |

## Credits

Original PS5 menu (Leonida v0.5b) by its original authors; Xbox port (Florida)
by DiM. Native names come from scripthook-vi's nativedb (CC BY 4.0).
