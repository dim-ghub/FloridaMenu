# Setup

## What you need

- **larp, already working.** The menu is a mod for larp. Set up larp first,
  following its own instructions, and make sure the game runs.
- **The supported game build.** The menu checks the game's code when it
  starts and switches off whatever doesn't match. It was made for the
  `game_scarlett_master.exe` with PE timestamp `0x6af783d4` (image size
  `0xb06d000`). A game update will likely turn most of it off.
- **LLVM:** `clang-cl`, `lld-link` and `llvm-rc`. Most distributions ship them
  in their `clang`, `lld` and `llvm` packages.
- **The Windows SDK headers and libraries.** larp's own build downloads these
  through cargo-xwin, to `~/.cache/cargo-xwin/xwin` by default. If you've built
  larp once, you already have them.
- Optional, for the self-tests: `sway` and `python3`.

## Install

1. Copy the settings file and point it at your larp folder:

   ```bash
   cp config.example.env config.env
   ```

   Edit `config.env` and set `LARP_DIR` to the folder you cloned larp into.
   If your Windows SDK files aren't in the default place, set `XWIN_DIR` too.

2. Build and install:

   ```bash
   tools/xbox/install.sh
   ```

   This builds `xbox/build/leonida.dll` and links larp's mods folder
   (`target/x86_64-pc-windows-msvc/release/mods`) to `xbox/build`, so every
   rebuild is picked up without copying.

3. Start the game with larp as usual. larp's log should say
   `Mod leonida loaded`.

## Using the menu

| | Keyboard | Pad |
|---|---|---|
| Open / close | F4 | RB + D-pad right |
| Move | Arrow keys | D-pad |
| Select | Enter | A |
| Back | Backspace or Esc | B |

The open buttons can be changed in the menu's Settings.

## Files the menu writes

They all go next to the DLL, in `xbox/build/`:

| File | What it is |
|---|---|
| `leonida.log` | The menu's log. Look here first when something doesn't work. |
| `leonida_boot.log` | The steps before the log opens: finding the game in memory. |
| `leonida_settings.txt` | Saved menu settings (Settings > Save settings). |
| `leonida_outfits.txt` | Saved outfit presets. |
| `language.json` | Optional: put a translation here (same format as the PS5 menu's). |

## Updating

- **After changing the source:** run `xbox/build.sh`, or `tools/xbox/install.sh`
  again, then restart the game.
- **After updating or re-cloning larp:** run `tools/xbox/install.sh` again. A
  fresh larp clone or `cargo clean` deletes larp's build folder, and the
  mods link with it.

## Troubleshooting

**The menu doesn't open.**
- Check larp's log for `Mod leonida loaded`. If it's missing, run
  `tools/xbox/install.sh` again.
- Check `xbox/build/leonida_boot.log`: it should end with
  `victory_mod_init returned 0`.

**`leonida.log` says something like `natives: 0 of 308 verified`.**
The game's code doesn't match what the menu expects. Usually that means a
different game build. Features that depend on unmatched code switch themselves
off and say why in the log, instead of calling into code that isn't there.

**The game crashes after spawning a lot of things.**
Check larp's streaming budget (`stream_budget` in its settings, or F10). A
value below the game's own 3977 MB can run the game out of streaming memory.
larp recommends leaving it at `default`.

**The game crashes on start on an AMD card.**
That's a larp issue, not the menu's: see larp's own troubleshooting.

## Developing

- `xbox/check.sh`: compiles everything without writing a DLL. It's safe while
  the game is running.
- `xbox/build.sh`: builds the DLL. Don't rebuild while the game is running
  from it.
- `tools/xbox/autotest.sh [tests...]`: runs the menu's self-tests in a
  headless game (needs `sway`). With no arguments it runs all of them, which
  takes about 15 minutes.
- `tools/xbox/headless.sh`: starts, drives and stops that headless game by
  hand.
- `tools/xbox/gen_checklist.py tests/logs/*.log`: rebuilds
  `docs/FEATURES.md` from the self-test logs.

To keep a test run's log, copy `xbox/build/leonida.log` into `tests/logs/`
before the next run.
