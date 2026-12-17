# Setup

## What you need

- **larp or PengVIn, already working.** The menu is a mod for larp (a
  Windows DLL) or for PengVIn (a native Linux library). Set the runner up
  first, following its own instructions, and make sure the game runs. For
  PengVIn, see [PengVIn](#pengvin) below.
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
   scripts/install.sh
   ```

   This builds `build/florida.dll` and links larp's mods folder
   (`target/x86_64-pc-windows-msvc/release/mods`) to `build`, so every
   rebuild is picked up without copying.

3. Start the game with larp as usual. larp's log should say
   `Mod florida loaded`.

## PengVIn

PengVIn runs the game natively on Linux. Florida is a native mod there
(`florida.so`, PengVIn mod ABI v1), which needs PengVIn's **unstable** branch or
newer: the stable release has no mod loader. All it needs to build is `clang`;
no Windows SDK.

1. Build and install:

   ```bash
   scripts/install_pengvin.sh
   ```

   This builds `build/pengvin/florida.so` and copies it, with a `mod.toml`, to
   `~/.local/share/PengVIn/mods/florida/`, switched on in that folder's
   `.pengvin/state.toml`. Set `PENGVIN_MODS` in `config.env` for another mods
   folder. Release builds ship the same package as `florida-pengvin.zip`:
   unzip it into the mods folder and switch it on in the launcher.

2. Point PengVIn at the mods folder: pick it in the launcher's Mods tab, set
   `mods = "<folder>"` under `[title]` in `~/.config/PengVIn/config.toml`, or
   run `pengvin run --set title.mods=<folder>`.

3. Start the game. PengVIn's log says `mods: loaded native mod mod_id="florida"`.
   The menu's own log and files are in `<mods>/.pengvin/data/florida/`, not
   in `build/`.

## Using the menu

| | Keyboard | Pad |
|---|---|---|
| Open / close | F4 | RB + D-pad right |
| Move | Arrow keys | D-pad |
| Select | Enter | A |
| Back | Backspace or Esc | B |

The open buttons can be changed in the menu's Settings.

## Files the menu writes

Under larp they go next to the DLL, in `build/`; under PengVIn they go in
`<mods>/.pengvin/data/florida/`:

| File | What it is |
|---|---|
| `florida.log` | The menu's log. Look here first when something doesn't work. |
| `florida_boot.log` | The steps before the log opens: finding the game in memory. |
| `florida_settings.txt` | Saved menu settings (Settings > Save settings). |
| `florida_outfits.txt` | Saved outfit presets. |
| `language.json` | Optional: put a translation here (same format as the PS5 menu's). |

## Updating

- **After changing the source:** run `scripts/build.sh`, or `scripts/install.sh`
  again, then restart the game.
- **PengVIn:** run `scripts/install_pengvin.sh` again; it replaces the copy in
  the mods folder.
- **After updating or re-cloning larp:** run `scripts/install.sh` again. A
  fresh larp clone or `cargo clean` deletes larp's build folder, and the
  mods link with it.

## Troubleshooting

**The menu doesn't open.**
- Check larp's log for `Mod florida loaded`. If it's missing, run
  `scripts/install.sh` again.
- Check `build/florida_boot.log`: it should end with
  `victory_mod_init returned 0`.

**`florida.log` says something like `natives: 0 of 308 verified`.**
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

- `scripts/check.sh`: compiles everything without writing a DLL. It's safe while
  the game is running.
- `scripts/build.sh`: builds the DLL. Don't rebuild while the game is running
  from it.
- `scripts/autotest.sh [tests...]`: runs the menu's self-tests in a
  headless game (needs `sway`). With no arguments it runs all of them, which
  takes about 15 minutes.
- `scripts/headless.sh`: starts, drives and stops that headless game by
  hand.
- `scripts/gen_checklist.py tests/logs/*.log`: rebuilds
  `docs/FEATURES.md` from the self-test logs.

To keep a test run's log, copy `build/florida.log` into `tests/logs/`
before the next run.
