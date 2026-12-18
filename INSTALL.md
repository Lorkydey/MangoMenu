# Mango Menu 1.1.0-beta.11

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
    MangoUpdate.exe
    themes/
    ...
```

4. Start your game normally with native mods enabled. Once you control your character, press **F11**.

## Upgrading from an earlier beta

With the game closed, back up your existing mod folder. Replace `ViceHook.dll`, `MangoMenu.asi` and `MangoMenu/MangoUpdate.exe` from the same ZIP. Keep your current `MangoMenu/settings.ini` and `MangoMenu/gallery/`. New preferences use defaults until you save them.

## GitHub updates

Open **F11 → Settings → Updates**. **Check Now** contacts GitHub once. Both options start enabled on a fresh install. Mango keeps your saved preferences. Turn off **Auto Update** to get notifications only, or turn off **Check at Startup** to disable both. **Check at Startup** checks once per session. **Auto Update** also downloads newer builds on future starts and installs them after the game closes. **Install on Exit** queues a single available build. Once queued, an installation completes on exit even if you change the next session's preference.

Beta builds consider newer public betas, release candidates and stable releases. Stable builds consider only stable releases. Checks use the public GitHub Releases API for Lorkydey/MangoMenu. GitHub receives the normal HTTPS request, including your IP address. No save files, game data, account tokens or settings are uploaded. An offline PC, rate limit or missing asset can prevent an update. Try again later.

The updater verifies the exact Windows ZIP name, size, SHA-256 digest from GitHub and the menu version. It replaces only MangoMenu.asi and ViceHook.dll, with backups in MangoMenu/updates/backup-*. It leaves the gallery, settings and saves in place. If you have a customized ViceHook, set `mango_auto_update=0` in MangoMenu/settings.ini before starting the game. Install manually to refresh the helper or bundled resources. The helper needs .NET Framework 4.8 and write access to the mods directory.

For recovery, close the game. Back up the current files and copy both binaries from the same backup folder into mods. Restore its installed.txt receipt to MangoMenu/updates if present. If there was no receipt, move the current receipt out of the updates folder.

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

## FUN

Press **F11 → FUN** in story free roam. Enter or A toggles a switch. Use Left and Right for **Colossus** and **Traffic**. Every effect starts off. **Stop All** cancels FUN, including pending shots and falling meteors. The main **Turn Everything Off** switch also stops FUN. Neither action undoes collisions, injuries or explosions that already happened. Use a separate save.

- **Meteor Shower** rains fiery trails and ground blasts around you outdoors. **Meteor Gun** calls one down on a hit 10-200 m away. A strike fizzles if you move within 10 m of its target.
- **Jet Gun** launches a Lazer along your aim. Rapid fire is sampled at up to one launch every 80 ms while held. Mango limits the queue to three shots and keeps up to five jets in flight for four seconds each. It drops stale requests and skips cleanup of a jet you enter.
- **Colossus** temporarily boosts muscle and size on supported story characters. Punch to launch nearby targets. **Jade** gives a green glow, a 24 m jump and a wide landing shockwave. **Ember** glows red, runs faster and adds a second pulse on landing from a 16 m jump. Your own higher run and jump settings take priority.
- **Quake Jump** gives a 12 m slam jump on its own. **Rocket Run** boosts speed up to 4x. **Shockwave** throws nearby traffic and pedestrians once.
- **Traffic** has three modes. Repel pushes cars away, Twister spins them around you and Popcorn tosses them up. **Disco Ride** adds moving colors to your vehicle.

## Player shortcuts

**Player → Focus Max** shows the current Focus meter in game units. Press **Enter** or **A** to refill it once. **Right** or **D-pad Right** toggles the same **Unlimited Focus** setting as **More → Health & Abilities**. The **Auto** label appears while it is on. The shortcut leaves the character's rank and story unlocks alone.

Use **Player → Outfits** with the active story character. The seven looks are Robbery, Suit, Vacation, Night Ride, Track Day, Ocean Drive and After Hours. Restore Outfit recalls the clothes from before the first preset for that character in this session. Keep a separate save before changing clothes. The story wardrobe may retain items.

**Player → Player Care** has a one-time Freshen Up action. No Dirt clears dirt and blood. No Sweat and Stay Dry clear moisture. No Tired Face clears idle expression overrides while the gameplay camera is active. No Fatigue shares Infinite Stamina. These options leave story sleep and odor stats alone.

### Unlock All

Open **Player → Outfits → Unlock All** while playing Jason or Lucia. The same shortcut appears in the active character's **Wardrobe**. Check the name in the title. Choose **Everything** or a single category under **Scope**, then press the first row to start.

* **Game + Mango** requests storage of missing compatible catalog items in batches. Back up your save first. The game can keep these additions. **Stop** cancels remaining requests. You can reopen this page to see progress or retry missing pieces.
* **Mango Only** provides immediate access in the menu without sending any inventory requests. This option is also the fallback for pieces the game does not store. Applying an individual piece still changes your look.
* The four category counts show actual game ownership. Browse a category for **Owned**, **Wearing** and **Mango** labels. The last label means Mango can try the item directly on your character. The game may still reject a look.
* Run the action separately for each protagonist. Keep the local access file **MangoMenu/wardrobe_unlocks.ini** when upgrading. It applies across saves on that installation. **Reset Mango Access** clears that character's local access and keeps the game's inventory intact.

Changing characters interrupts the batch. The menu excludes base bodies and pieces marked as never unlockable. Story-only pieces and unverified shared variants stay local. The action does not complete missions, set awards or alter shop progression.

### Physique

Open **Player → Physique** as Jason or Lucia. Check the character name in the page title. Switching protagonists switches profiles.

* **Muscle** and **Body Fat** adjust appearance relative to the original shape. Zero restores the original value. These percentages are slider offsets.
* **Apply Build** lets you browse Lean, Athletic, Muscular, Powerhouse and Heavy with the arrows. Press Enter to apply. These presets change only muscle and fat.
* **Fine Tune** adjusts chest, arms, core, back, hips and legs separately. A global slider replaces the corresponding regional values. **Reset Physique** restores muscle and fat while keeping your face, clothing and other settings. Keep **MangoMenu/bodyshape.ini** when upgrading.
* **Strength**, **Stamina**, **Melee Stamina** and **Grit** edit game ranks for the active character. The menu reads each change back. Keep a separate save because the game may retain these changes. **Restore Ranks** undoes this session’s changes on the same character while leaving ranks that have since changed in game alone. It cannot restore a previous session or a different character instance.

## Modify in Store

### Weapons

* In **Weapons → Modify in Store** choose **Equipped Weapon** or a model. You can also press **Right** on a weapon under **Give Weapons**.
* Mango asks the game for compatible parts. Select a row to toggle a part in your draft. If only a part ID is available, press **Right** on it to set a local name. A named optic, suppressor, magazine or light can change the illustrated model. The real appearance depends on the equipped weapon.
* **Apply & Inspect** equips the weapon and checks the fitted parts. Equipping can replace a carried weapon. Turn on **Live Inspect** for immediate changes to that equipped weapon. It starts off each time you open the workbench. **Read Equipped** replaces the draft with the currently fitted parts. **Clear Selection** removes them immediately only in live mode.
* **Save As...** creates a named preset. **Add to Favorites** saves the current selection and stars it. From **Accessory Presets** or **Favorite Presets**, press **Enter** to equip or **Right** to edit, update, unstar or delete. Use **Mod All Weapons** to reuse a setup across models. **Loadouts** controls your inventory.
* Unsupported weapons show **No accessories**. An incompatible combination may be rejected. Mango checks the result and tries to put the previous parts back if application fails.

### Mod All Weapons

1. Open **Weapons → Mod All Weapons**. Use **Copy From** to select the equipped weapon, a favorite or a saved preset. To use unsaved parts, choose **Copy to All** at the workbench.
2. Keep **Add Only** to preserve existing parts and add compatible ones. **Match Setup** removes other parts and skips guns that cannot take the whole setup.
3. Choose **Carried** for the current wheel or **Carried + Future** to also fit compatible weapons drawn later this session.
4. Highlight a weapon to see which parts fit. **Enter** excludes or includes that model. **Right** opens **Match Parts** to pick an equivalent, skip a part or reset to automatic matching. These choices affect this setup only.
5. Press **Apply Mods** and let Mango cycle through your weapons. It tries to return to the original weapon. A game rejection or an interrupted draw can leave a weapon unchanged. Check each result.

Automatic matching uses identical component IDs first. If two IDs differ, name the equivalent parts identically in the workbench. A name must be unique on the target. An ambiguous name, a duplicate or an unsupported part will not be added twice or guessed. **Refresh Weapons** reads the wheel again and discards the current review.

**Stop Auto-Fit** stops future applications. **Undo Last Batch** stops Auto-Fit and tries to restore the previous parts on weapons you still carry with the same character. Later manual changes are preserved. Starting another batch replaces that undo point. These controls are session-only. Keep a separate save, since the game can save changes to weapons.

### Vehicles

* Use **Vehicles → Favorite Vehicles → Favorite Current Vehicle** while seated. You can also press **Right** on a spawner model to see versions, then **Right** on a version to bookmark its factory setup.
* Press **Enter** on a favorite to spawn it or **Right** to remove it. Select **Vehicles → Modify in Store** while seated to browse available parts. Highlight a paint, rim, tint or spoiler for a representative view. Press **Enter** on a part to fit it to the actual vehicle. Performance changes have no visual effect on the illustration.
* Mango saves confirmed shop edits to the favorite you just created or spawned. A different car of the same model stays separate. If the game cannot report the full setup, check the notification. **Saved Vehicles** still maintains independent snapshots.

Keep `mods/MangoMenu/weapon_presets.ini` and `mods/MangoMenu/vehicle_favorites.ini` when upgrading. Mango creates them on the first write. Each list holds up to 200 entries. Personal files stay local.

## Vehicle loading and local previews

**Vehicles → Spawn Vehicle → Search All Vehicles** opens an alphabetical list. Search by model or kit name. Aircraft combines planes and helicopters, including the P-996 LAZER. Special Builds lists alternate kit presets. **Right** on any base model opens all of its versions. Counts depend on the models accepted by the game.

The plugins include original models for the showroom and workbench. **Concept** identifies an illustration by family, with approximate proportions and accessories. Both **Previews** and **3D Previews** default to on. Existing preferences survive upgrades. Disabling 3D keeps a static image. Turn off Previews to hide the whole panel.

**3D Previews** in **Settings → Appearance** looks for compatible local .m3d files in gallery/3d/cars, gallery/3d/items and gallery/3d/groups before looking for PNGs. Use PgUp / PgDn to rotate, Tab to zoom or compare. Compare keeps the same scale while you browse, with 100 m across the hangar or 4 m across the counter. Press Tab again to reset. Gallery files are optional and stay local.

Category covers use lowercase letters only, for example `gallery/hd/groups/melee.png` and `gallery/hd/groups/planes.png`. When exact inventory art is missing, Mango checks `gallery/hd/variants/<8-digit-hash>.png` and then the category. Similar, Category and Base Model labels identify representative images.


Vehicle Preload is on by default. It requests one validated vehicle after 180 ms on a row. Changing rows releases unused requests. Toggle it in Settings if background streaming competes with the game. Vehicle creation still depends on the game and available space.

Use your own PNGs in `MangoMenu/gallery/cars/<model>.png` or `MangoMenu/gallery/items/<8-digit-hash>.png`. Use lowercase model names, uppercase hex hashes and a 20:11 aspect ratio. Transparent cutouts at 480 × 264 or 960 × 528 get a studio background, soft shadows and surface detail. Opaque artwork keeps its own colors. For finished previews, put a matching file in `gallery/hd/cars/` or `gallery/hd/items/` up to 1920 × 1056. HD takes precedence and skips the lighting pass. Restart the game after replacing images. The built-in illustrations appear automatically when the gallery has no matching artwork.

## Troubleshooting and removal

If the menu stays closed, check the native mod setting and look for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log`. Check for a second loader or a conflicting hotkey. Pressing F11 in the launcher itself does nothing.

To uninstall, close the game and move `MangoMenu.asi` and the `MangoMenu` folder out of `mods`. Remove ViceHook only if you installed it for Mango alone. Restore any earlier files from your backup. Removing the plugin does not undo changes made to a save.
