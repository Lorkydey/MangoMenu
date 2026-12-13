# Mango Menu 1.1.0-beta.2

For **offline story mode**, Windows x64, GTA VI Xbox Series build **1.0.2.1** and VODKA with native mods enabled. Bring your own game and runtime. This beta has been tested with a simulated menu. In-game behavior can vary.

## Install

1. Close the game. Back up your saves or start a separate story profile. Money, inventory and character changes can persist.
2. Extract the release ZIP. In VODKA use **Mods → Open folder** or find the `mods` folder next to `vodka.exe`.
3. Back up any existing ViceHook or trainer installation outside the mods folder. Avoid loading duplicate copies of ViceHook, Kerosene or Mango. Copy the **contents** of the ZIP's `mods` folder into VODKA's `mods` folder.

```text
mods/
  ViceHook.dll
  MangoMenu.asi
  MangoMenu/
    settings.ini
    themes/
    ...
```

4. Start your game normally with native mods enabled. Once you control your character, press **F11**.

## Upgrading from beta 1

With the game closed, back up your existing mod folder. Replace both `ViceHook.dll` and `MangoMenu.asi` from this ZIP to enable the gallery renderer. Keep your current `MangoMenu/settings.ini` and `MangoMenu/gallery/`. New preferences use defaults until you save them.

## Controls

| Key | Action |
| --- | --- |
| F11 | Open or close Mango |
| Arrow keys | Move or adjust |
| Enter / Backspace | Select / return |
| F4 | Toggle flight |
| WASD or ZQSD | Fly |
| Space / Ctrl | Rise / descend |
| Shift / Alt | Speed up / slow down |

Land before turning flight off. **Settings → Detailed Help** expands hints. **EXP** means experimental. Confirm a cash removal twice within four seconds. Leave at least $1 in your wallet.

## Layout

Open **Settings → Move & Resize**. Move with the arrows or D-pad. Hold Shift to nudge by one pixel. PgUp and PgDn change the scale by 5% between 75% and 150%. Tab cycles the corners and center. Home resets the draft. Press Enter to save or Backspace to cancel. Closing with F11 discards the draft. Long pages adapt the number of visible rows to fit.

**Settings → Appearance** also has Menu Scale, Menu Width, Previews and Reload Themes. Active theme edits reload automatically. Use Reload Themes after adding a new file.

## Vehicle loading and local previews

Vehicle Preload is on by default. It requests one validated vehicle after 180 ms on a row. Changing rows releases unused requests. Toggle it in Settings if background streaming competes with the game. Vehicle creation still depends on the game and available space.

Use your own PNGs in `MangoMenu/gallery/cars/<model>.png` or `MangoMenu/gallery/items/<8-digit-hash>.png`. Use lowercase model names, uppercase hex hashes and a 20:11 aspect ratio. Transparent cutouts at 480 × 264 or 960 × 528 get a studio background, soft shadows and surface detail. Opaque artwork keeps its own colors. For finished previews, put a matching file in `gallery/hd/cars/` or `gallery/hd/items/` up to 1920 × 1056. HD takes precedence and skips the lighting pass. Restart the game after replacing images. No gallery is bundled.

## Troubleshooting and removal

If the menu stays closed, check the native mod setting and look for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log`. Check for a second loader or a conflicting hotkey. Pressing F11 in the launcher itself does nothing.

To uninstall, close the game and move `MangoMenu.asi` and the `MangoMenu` folder out of `mods`. Remove ViceHook only if you installed it for Mango alone. Restore any earlier files from your backup. Removing the plugin does not undo changes made to a save.
