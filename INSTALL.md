# Mango Menu 1.1.0-beta.1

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

## Troubleshooting and removal

If the menu stays closed, check the native mod setting and look for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log`. Check for a second loader or a conflicting hotkey. Pressing F11 in the launcher itself does nothing.

To uninstall, close the game and move `MangoMenu.asi` and the `MangoMenu` folder out of `mods`. Remove ViceHook only if you installed it for Mango alone. Restore any earlier files from your backup. Removing the plugin does not undo changes made to a save.
