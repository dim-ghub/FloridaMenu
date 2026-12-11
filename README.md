# Leonida for Xbox GTA VI

An unofficial port of the **Leonida v0.5b** mod menu from the PS5 to the Xbox
(Series) version of GTA VI, run on a PC through [larp](https://git.larpcity.xyz/larpcity/larp).

The menu is a Windows DLL that larp loads as a mod. It draws its own panel on
the game's HUD and works through the game's own script functions, like the
original does on the PS5.

## Status

- v0.5b has 563 menu rows. 6 only make sense on a PS5 and were left out,
  which leaves 557.
- 519 of those are ported and pass their self-tests: 345 with the effect
  checked in game, 174 checked to run without errors.
- 20 more (Stance) are ported, but one value doesn't always hold, and 9 are
  ported but not covered by a test.
- 9 rows couldn't be ported yet. See [docs/PORT.md](docs/PORT.md#what-isnt-ported).
- Row-by-row status: [docs/FEATURES.md](docs/FEATURES.md).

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

Leonida is by its original authors; this project only ports it to the Xbox
version. Native names come from scripthook-vi's nativedb (CC BY 4.0).
