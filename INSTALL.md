# Mango Menu 1.1.0-beta.4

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

## Upgrading from an earlier beta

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

## Car Hack

Open **F11 → Vehicles → Car Hack** and press Enter. The same switch appears in Spawn Vehicle. It replaces Auto Unlock and No Key Needed. The public beta defaults to off, including on upgrade. Mango remembers the switch in its own settings.

When enabled, Mango applies access to the car you enter, checks again in the driver’s seat and handles new spawns. It works independently of the Chapter 3 unlock. It leaves the story, inventory and original Key Cloner mini-game alone. Switch it off to cancel pending checks and stop automatic access. Cars already unlocked stay unlocked. **Unlock Current Vehicle** is a one-time manual action.

## Layout

Open **Settings → Move & Resize**. Move with the arrows or D-pad. Hold Shift to nudge by one pixel. PgUp and PgDn change the scale by 5% between 75% and 150%. Tab cycles the corners and center. Home resets the draft. Press Enter to save or Backspace to cancel. Closing with F11 discards the draft. Long pages adapt the number of visible rows to fit.

**Settings → Appearance** also has Menu Scale, Menu Width, Previews and Reload Themes. Active theme edits reload automatically. Use Reload Themes after adding a new file.

## Player shortcuts

Use **Player → Outfits** with the active story character. The seven looks are Robbery, Suit, Vacation, Night Ride, Track Day, Ocean Drive and After Hours. Restore Outfit recalls the clothes from before the first preset for that character in this session. Keep a separate save before changing clothes. The story wardrobe may retain items.

**Player → Player Care** has a one-time Freshen Up action. No Dirt clears dirt and blood. No Sweat and Stay Dry clear moisture. No Tired Face clears idle expression overrides while the gameplay camera is active. No Fatigue shares Infinite Stamina. These options leave story sleep and odor stats alone.

## Vehicle loading and local previews

**Vehicles → Spawn Vehicle → Search All Vehicles** opens an alphabetical list. Search by model or kit name. Aircraft combines planes and helicopters, including the P-996 LAZER. Special Builds lists alternate kit presets. **Right** on any base model opens all of its versions. Counts depend on the models accepted by the game.

Category covers use lowercase letters only, for example `gallery/hd/groups/melee.png` and `gallery/hd/groups/planes.png`. When exact inventory art is missing, Mango checks `gallery/hd/variants/<8-digit-hash>.png` and then the category. Similar, Category and Base Model labels identify representative images.


Vehicle Preload is on by default. It requests one validated vehicle after 180 ms on a row. Changing rows releases unused requests. Toggle it in Settings if background streaming competes with the game. Vehicle creation still depends on the game and available space.

Use your own PNGs in `MangoMenu/gallery/cars/<model>.png` or `MangoMenu/gallery/items/<8-digit-hash>.png`. Use lowercase model names, uppercase hex hashes and a 20:11 aspect ratio. Transparent cutouts at 480 × 264 or 960 × 528 get a studio background, soft shadows and surface detail. Opaque artwork keeps its own colors. For finished previews, put a matching file in `gallery/hd/cars/` or `gallery/hd/items/` up to 1920 × 1056. HD takes precedence and skips the lighting pass. Restart the game after replacing images. No gallery is bundled.

## Troubleshooting and removal

If the menu stays closed, check the native mod setting and look for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log`. Check for a second loader or a conflicting hotkey. Pressing F11 in the launcher itself does nothing.

To uninstall, close the game and move `MangoMenu.asi` and the `MangoMenu` folder out of `mods`. Remove ViceHook only if you installed it for Mango alone. Restore any earlier files from your backup. Removing the plugin does not undo changes made to a save.
