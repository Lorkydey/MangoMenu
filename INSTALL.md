# Mango Menu 1.1.0-beta.29

Mango Menu for **offline story mode** on Windows x64. Requires your own GTA VI Xbox Series **1.0.2.1** and a runtime that can load ViceHook and ASI mods. Profile tests simulate launchers. They do not establish in-game compatibility with every release. This package has no native PS5 or Linux binary.

## Install

Choose a Windows x64 download from [Mango Menu releases](https://github.com/Lorkydey/MangoMenu/releases/tag/v1.1.0-beta.29).

- **MangoMenu-1.1.0-beta.29-with-Manager-win64.zip** includes the menu and the Windows app. The Manager needs .NET Framework 4.8 and the Microsoft Edge WebView2 Runtime.
- **MangoMenu-1.1.0-beta.29-win64.zip** includes the menu alone. You can add the Manager later.
- Both Windows downloads contain `mods/MangoMenu.asi`. The source ZIPs are for developers.

1. Close the game. Back up your saves or start a separate story profile. Money, inventory and character changes can persist.
2. Extract the ZIP. Open the mods folder selected by your launcher. See [Windows profiles](#windows-profiles) below.
3. Back up any existing ViceHook or trainer installation outside the mods folder. Avoid loading duplicate copies of ViceHook or Mango. Copy the **contents** of the ZIP's `mods` folder into that one folder. If another mod needs its own build of ViceHook, use a separate profile.

```text
mods/
  ViceHook.dll
  MangoMenu.asi
  MangoMenu/
    settings.default.ini
    MangoPreviewCache.exe
    themes/
    ...
```

4. If you chose the bundle, copy the complete `Mango Manager` folder **beside** the active `mods` folder. Keep its files together. Open `Mango Manager/MangoManager.exe` on Windows and check **Settings → Installation**. [Manager guide](https://github.com/Lorkydey/MangoMenu/blob/v1.1.0-beta.29/manager/README.md)
5. Start your game normally with native mods enabled. Once you control your character, press **F11**, or **F4** on SHADDER. For the overlay, use windowed or borderless mode and select **Mango Manager**. Throughout this guide, F11 refers to your menu key.

## Mango Menu in French

Use **F11 → Settings → Language → Français**. The labels change immediately. Mango remembers the selection in your profile. Switch back in **Paramètres → Langue**. French is also bundled in the ASI for partial upgrades.

If a different menu appears, check the banner and **Settings → Updates → Installed**. Select the profile containing `MangoMenu.asi` and its `MangoMenu` folder. Disable the other trainer in that profile and restart. Keep your personal `settings.ini` and your saves.

**En français** — Ouvre **F11 → Settings → Language**, puis choisis **Français** avec les flèches. Le changement est immédiat. Si tu vois une autre bannière que Mango, vérifie le dossier de mods actif et désactive l’autre menu dans ce profil avant de relancer. Sur SHADDER, utilise F4.

## Windows profiles

The launcher's selected folder takes priority. Check the [ViceHook installation notes](https://github.com/ACDevkit/vicehook/blob/main/docs/INSTALL.md) if it differs from the common locations below.

| Profile IDs | Where to look | Open menu | Flight |
| --- | --- | --- | --- |
| `vodka`, `vodka-rdna` | Mods → Open folder, or `mods` beside the runtime | F11 | F4 |
| `larp`, `larpcity`, `larp-amd`, `larp-more-better`, `minixs`, `bandaid`, `gimzzy` | `%LARP_MODS_DIR%`, `%LOCALAPPDATA%\larp\mods` or the runtime's local `mods` | F11 | F4 |
| `nerr` | Enable **Load local DLL and ASI mods** and use the selected folder under the runtime | F11 | F5 |
| `shadder` | `engine\mods` | F4 | Home |
| `victory`, `victory-nvidia`, `foxhound`, `ocean-drive` | `%LOCALAPPDATA%\victory\mods` | F11 | F4 |
| `darner` | `%DARNER_HOME%\mods` or `%LOCALAPPDATA%\darner\mods` | F11 | F4 |
| `clancy`, `larpslop`, `dilih`, `jaxe`, `sousa` | Your loader's mods folder. These profiles assume LARP shortcuts | F11 | F4 |
| `revictory` | Active `mods` folder for the title or `%LOCALAPPDATA%\revictory\mods` | F11 | F4 |
| `aura`, `vesper` | Your loader's mods folder. These profiles use generic shortcuts | F11 | F4 |
| `generic` | Your compatible loader's active mods folder | F11 | F4 |

Mango reads the host name and a few local release markers. Check **Settings → Hotkeys** for the selected profile and effective keys. A fork that uses the original executable can appear under its parent profile. If necessary, set `MANGO_PORT` to an ID from the table in the launcher's environment for that session. An unknown value uses auto-detection. Remove the variable to reset it.

For missing previews, set `MANGO_GAME_DIR` to the local game folder containing both `levels.rpf` and `data.rpf`. A valid game path on the runtime command line takes priority. The preview reader also tries the matching runtime variables and nearby folders. Use a local path without junctions or network shares. No drive scan is needed.

If there is no `ViceHook.log` after launching, check the loader and active folder. Some builds such as GIMZZY require a compatible loader already installed. No extra loader is included. A profile changes keys and file discovery only. It cannot provide native mod support or adapt another game build.

## Upgrading from an earlier beta

**Missing MangoMenu.asi?** Check the ZIP before extracting it. Open `mods` and look for `MangoMenu.asi` alongside `ViceHook.dll`. If you see `src` and `build.ps1` instead, download the Windows package. In VODKA, use **Mods → Open folder** to find the active folder. Avoid `mods/mods/MangoMenu.asi`. After restarting, check **Settings → Updates → Installed** and the `plugin MangoMenu.asi loaded` entry in `ViceHook.log`.

The ZIP ships only the template, **settings.default.ini**. Mango creates your personal **settings.ini** on first launch. Existing settings take priority, including your menu position, zoom, hotkeys and remembered options. If you replace the entire MangoMenu subfolder, Mango can restore missing settings and saved hairstyles from the last local copies in **mods/MangoMenu.settings.bak** and **mods/MangoMenu.hair.bak**. To reset preferences intentionally, close the game and move both the personal INI and its backup out of the mods folder.

Close the game and back up your existing mods folder and story saves. Replace **both** `mods/MangoMenu.asi` and `mods/ViceHook.dll` with the pair in the same ZIP. Merge the packaged `mods/MangoMenu/` resources, including `objects.txt` and the matching `MangoPreviewCache.exe`, into your existing folder. Keep your personal `settings.ini`, gallery, presets, scenes and other saved data. You can remove the unused `MangoUpdate.exe` left by earlier betas.

To use the optional Mechanic app with a separately installed PhoneSDK host, copy `mods/PhoneSDK/apps/mango_mechanic/` into the matching apps folder. Keep your other phone apps and settings.

If you are upgrading from beta.14 or earlier, update **both** files for 3D previews. The reader lives in ViceHook. There is no separate gallery to install.

## New in beta 29

- **Mango Manager** opens on Windows or over a windowed or borderless game. Toggle Mango modules, scan your mods and review compatibility warnings.
- **Workshop** lets you build outfits, customize weapons and vehicles, and share presets as `.mango` packs. Prepare a pack on Windows and find it in game.
- **Menu layout** adds Modern and Classic navigation, saved looks with Delete, and optional Smart Pause. Use the Manager to rearrange or hide categories. [#36](https://github.com/Lorkydey/MangoMenu/issues/36)
- **Controller shortcuts** can be changed or switched off. Holding both shoulders for the item wheel no longer opens Mango. [#37](https://github.com/Lorkydey/MangoMenu/issues/37)
- **On-screen Messages** lets you silence notifications, hide control hints or turn both off. The shortcut checker flags conflicts, including F9 on Darner.
- **Library** includes optional Nextbots, Physgun & Toolgun, Chaos Roulette, Super Speed, Don't Stop Driving and the Favorites Wheel. Your pins stay saved when the wheel is off.

## New in beta 28

- **Windows ZIP** — The update alert shows the exact download filename. The ZIP now uses portable paths, and the build checks every file after compression.
- **Outfit previews** — Highlight a supported outfit or piece to try it on. Select to wear it or go back to cancel.
- **Favorites Wheel** — Off by default, on controller and keyboard. Turn it on under **Settings → Controller** or **Quick Access**. A shortcut you already picked in beta 27 keeps working. ([#32](https://github.com/Lorkydey/MangoMenu/issues/32))
- **Hotkeys** — Ctrl+G no longer opens the scene editor by accident. Turn it back on under **World → Mango Creator → Scene Editor → Ctrl+G Shortcut**. First Person has no default key any more. Pick one under **Settings → Hotkeys**.
- **Languages** — Expanded the language files, including Simplified Chinese, and translated the new menus.

## New in beta 27

- **Controller** — L1 + R1 and LB + RB work for masks again. The Favorites Wheel is optional under **Settings → Hotkeys**. Alt+X still works.
- **French** — Switch to Français in Settings and see the menu change immediately. The plugin also includes the translations for partial upgrades.
- **Startup** — Mango warns you if it detects a conflicting menu in the same session.
- **Tsunami** — Cross Map sends the crest inland. Flood Streets covers the full water grid on supported builds. The continuous 3D breaker still requires a compatible custom renderer.

## New in beta 26

* **FUN → Playground** brings Tsunami, Extreme Traffic, Tornado and NPC Possession. Use **Restore Ocean** to reset the flood or **Stop All** to end active effects.
* Go on patrol with **LSPDFR**. Pick a district, call in a partner and make traffic stops.
* **Mango Community** lets you browse packs and share builds. Create a timed run under **FUN → Challenges**.
* Open the menu on Windows with **RB / R1 + D-pad Left**. Change the shortcut in **Settings → Hotkeys**.
* Added 25 Windows launcher profiles, including one generic fallback. A profile handles paths and hotkeys. In-game support depends on the runtime.
* Improved rapid fire, heavy weapon categories, the startup animation and garage recovery.

[Playground guide](#playground) · [Community packs](#mango-community) · [Launcher profiles](#windows-profiles)

## New in beta 25

* **F11 → FUN → Insanely Rapid Fire** adds extra shots with your equipped gun. Hold the trigger after the first shot. Release it to stop. Turn the mode off or use **Stop All** to return to your own ammo and reload settings. Heavy weapons fire at a lower rate.
* **No Trackers** checks vehicles created by Mango again after their parts load. It also filters trackers when spawning a saved favorite. Cars you find in the world keep their usual behavior.
* **Hair & Beauty → Hairstyles** lets you preview a style and select it to remember it for that character. Mission outfits take priority. Use **Follow game** to stop restoring the saved style.
* Allow time for the first vehicle preview cache to build. Keep the helper and ViceHook from the same ZIP. [Preview settings and troubleshooting](#vehicle-loading-and-local-previews)

## New in beta 24

* **Loadouts → Guns** restores saved attachments more reliably. If an old loadout never recorded a part, fit it once and use **Save As Loadout** again. Keep your existing `loadouts.txt` when upgrading.
* **Vehicles** shows revised wheel proportions and reflections. Both the initial view and rotation use the new wheel fitting. The standard ZIP uses your local models. Mango prepares vehicle previews and detailed finishes in the background on the first launch. You can also prepare them before playing.

## New in beta 23

Open **F11 → Made by Lorkydey** and select **Donate** for [Tipeee](https://tipeee.com/mangomenu) or **Join Discord** for the [community server](https://discord.gg/SY2AdKmb6F). Press **Enter** or **A** to open the link in your browser. You decide whether to donate or join on the page that opens.

## New in beta 22

* **F11** works when another menu starts first. Keep only one copy of Mango, including renamed copies. If another menu also uses F11, rebind that shortcut in its settings.
* **Loadouts → Guns → Build a Loadout → Save As Loadout** captures fitted parts on the guns you carry. **Save What I Carry** also reads holstered weapons. Choose **Equip** or press **Right** on a saved loadout to restore it. Check **Last result** if a part could not be verified.
* If an older save has no accessory data, fit your parts and use **Overwrite With What I Carry** once. This replaces the whole weapon list, so check your wheel first. You can also save a separate loadout.

## New in beta 21

In **Weapons → Modify**, **Apply** can now fit compatible parts while the weapon stays holstered. **Equipped** means the weapon is in hand. **Fitted … in inventory** confirms the parts are on the stored weapon. Select it from the weapon wheel when the game lets you draw it.

## New in beta 20

* **Vehicles → Full Perf Upgrade** is the second row, just below **Instant Repair**. The upgrade keeps your car’s appearance. [Vehicle controls and rim recovery](#vehicles)
* **Weapons → Modify** opens the workbench. Once Mango accepts **Apply**, the menu closes and fitting continues in the background. [Weapon controls](#weapons)
* **Player → Outfit Studio → Unlock All** lets you choose wardrobe items, weapons or both. **Weapons → Weapon Locker** lists stored and missing models. [Storage options and limits](#unlock-all)

## New in beta 17

* **Quick Access**. Search with **Ctrl + F** and pin an action with **Ctrl + P**. Close F11, hold **Alt + X**, choose a favorite with the arrows and release to run it. Undo applies to supported settings only.
* **Loadouts**. Manage cars, guns and accessory presets. Save outfits in **Player → Outfit Studio → Saved Looks**. Share data packs from **Workshop**.
* **Vehicles**. Park a favorite in **Personal Garage**. Under **Driving → Time Trial**, set start and finish points at least 25 m apart and try **Race Ghost**.
* **World → Squad & Convoy**. Deploy guards, set a waypoint for a personal driver or get in the lead vehicle and select **Send Convoy**. Escort navigation is experimental. Drivers can lose formation away from roads, including on runways. Try **Update Orders** or dismiss the vehicles.
* **World → Mango Creator**. Open **Scene Editor** to place objects and use **Scene Library** to save them. In detached free camera, add at least two positions under **Camera Tracks**, then select **Play**.
* **FUN**. Try **Chaos Mode**, **Sandbox** and **Challenges**. EA Mod and Mobile Ads are jokes with no real payments. Use **Stop All** to end effects.

## GitHub updates

When a newer build is available, select **New update available** at the top of the F11 home menu with **Enter** or **A**. Your default browser opens the GitHub page for that version. Choose the Windows ZIP under **Assets**.

**F11 → Settings → Updates → Release Alerts** is on by default. Mango checks public release metadata once per session and displays a notification when a newer version is available. You can turn off startup checks and use **Check Now** at any time. The menu never downloads or installs release files. Visit [Mango Menu releases](https://github.com/Lorkydey/MangoMenu/releases) to update manually. A public release can overwrite local customizations.

Beta builds include newer prereleases and stable releases. Stable builds check stable releases only. GitHub receives a standard HTTPS request including your IP address. No account tokens, game data, settings or save files are sent.

## Controls

| Key | Action |
| --- | --- |
| F11 (SHADDER F4) | Open or close Mango |
| Arrow keys | Move or adjust |
| Enter / Backspace | Select / return |
| F4 (Nerr F5, SHADDER Home) | Toggle flight |
| WASD or ZQSD | Fly |
| Space / Ctrl | Rise / descend |
| Shift / Alt | Speed up / slow down |

To silence Mango during play, set **Settings → On-screen Messages → Off**. Choose **Notifications Only** to hide control hints, or **Hints Only** to silence pop-ups. This preference also applies at startup. It keeps the menu, game HUD and other mods available. In settings.ini, use `mango_messages=3` for Off or `mango_messages=0` for All.

Land before turning flight off. **Settings → Detailed Help** expands hints. **EXP** means experimental. Confirm a cash removal twice within four seconds. Leave at least $1 in your wallet.

### Controller on Windows

Hold **RB** (PlayStation **R1**) and press **D-pad Left** to open or close Mango. In **Settings → Controller → Open / Close**, press **Right** to disable the pad shortcut or **A / Cross** to assign two buttons. Your keyboard shortcut still works. In settings.ini, `menu_pad=none` disables the combo and `menu_pad=auto` restores the default. Holding both bumpers while navigating the item wheel no longer opens Mango with the default combo.

| Action | Xbox | PlayStation |
| --- | --- | --- |
| Move or adjust | Left stick or D-pad | Left stick or D-pad |
| Select / Back | A / B | Cross / Circle |
| On-screen keyboard, erase / submit | X / Y | Square / Triangle |
| Vehicle versions | X | Square |
| 3D preview, rotate / zoom | Right stick / Y | Right stick / Triangle |
| Weapon editor, rotate / pan | Right stick / hold LB and move the right stick | Right stick / hold L1 and move the right stick |
| Weapon editor, zoom out / in | LT / RT | L2 / R2 |
| Weapon editor, reset view | Click right stick | R3 |
| Weapon editor, tools / apply | X / Y | Square / Triangle |
| Move & Resize, smaller / larger | LT / RT | L2 / R2 |
| Move & Resize, snap / reset | X / Y | Square / Triangle |

**LB + RB / L1 + R1** stays free for masks. The Favorites Wheel is off by default. Turn it on for the active profile in **F11 → Mango Manager → Favorites Wheel** or the desktop **Library**. **Settings → Controller** and **Quick Access** also control the same switch. For a controller shortcut, open **Settings → Hotkeys → Favorites Wheel** and assign two buttons. Pick a pair without **B / Circle** or the mask combo. Close Mango, hold your pair, aim with the right stick and release to use. Press **B / Circle** to cancel. On a keyboard, pin a row with **Ctrl+P** and hold **Alt+X** with the arrow keys to select.

## Car Hack

Open **F11 → Vehicles → Car Hack** and press Enter. The same switch appears in Spawn Vehicle. It replaces Auto Unlock and No Key Needed. The public beta defaults to off, including on upgrade. Mango remembers the switch in its own settings.

When enabled, Mango applies access to the car you enter, checks again in the driver’s seat and handles new spawns. It works independently of the Chapter 3 unlock. It leaves the story, inventory and original Key Cloner mini-game alone. Switch it off to cancel pending checks and stop automatic access. Cars already unlocked stay unlocked. **Unlock Current Vehicle** is a one-time manual action.

## Layout

Open **Settings → Move & Resize**. Move with the arrows or D-pad. Hold Shift to nudge by one pixel. PgUp and PgDn change the scale by 5% between 75% and 150%. Tab cycles the corners and center. Home resets the draft. Press Enter to save or Backspace to cancel. Closing with F11 discards the draft. Long pages adapt the number of visible rows to fit.

**Settings → Appearance** also has Menu Scale, Menu Width, Previews and Reload Themes. Active theme edits reload automatically. Use Reload Themes after adding a new file.

## FUN

Open **F11 → FUN** in story free roam. Every effect starts off. Select a form with Enter or A. Use Left and Right to change **Traffic**. **Stop All** cancels pending shots, falling meteors and active powers. **Turn Everything Off** also stops FUN. Neither action undoes collisions, injuries or explosions that already happened. Use a separate save.

- **Meteor Shower** drops rotating rocks from 110–145 m above the target. Look toward the skyline outdoors. A full fall takes 6.2–7.5 seconds. **Meteor Gun** calls a faster strike on hits 10–200 m away. Rocks can hit roofs on the way down. They fizzle within 10 m of you or if their model fails to load. **Stop All** clears active rocks and cancels pending strikes.
- **Jet Gun** uses the camera's aim when you raise your weapon and keeps the original hip-fire path. Mango queues up to three shots and keeps up to five jets in flight for four seconds each. It drops stale requests and skips cleanup of a jet you enter.
- **Become Atlas** gives you a 24 m jump and a wide landing shockwave. **Become Ember** gives you a faster rush, a 16 m jump and a second landing pulse. Both temporarily increase muscle and size on supported story characters. Existing higher run and jump settings take priority.
- **Quake Jump** gives a 12 m slam jump on its own. **Rocket Run** boosts speed up to 4x. **Shockwave** throws nearby traffic and pedestrians once.
- **Traffic** has three modes. Repel pushes cars away, Twister spins them around you and Popcorn tosses them up. **Disco Ride** adds moving colors to your vehicle.

### Become CJ

Install all three files from the same **Windows x64** download. Keep the folder structure.

* `mods/MangoMenu.asi`
* `mods/ViceHook.dll`
* `mods/MangoMenu/characters/cj.msk`

Open **FUN → Become CJ** on foot in third person. Switching weapons keeps the option on. Turn it off to restore your usual look. The skin follows the active character’s skeleton and keeps their voice and inventory.

The included Windows overlay cannot read world depth. CJ can show through objects or be absent from game-only captures. The overlay steps aside in vehicles, during fades and in unsupported camera views. It resumes automatically when a valid pose and camera return. Hosts providing the Mango scene pass use that renderer instead.

See the [model credit and changes](licenses/CJ-model.txt). Developers rebuilding the mesh from the credited ASCII FBX and textures can use `tools/cj/bake_cj.py` with NumPy and Pillow. The mesh is already included in the repository.

### Colossus Powers

Choose a form, close F11 and try the shortcuts on foot. You can also trigger moves in **FUN → Colossus Powers**. **Return to Normal** ends the transformation and leaves other FUN effects active.

| Keyboard | Controller | Move |
| --- | --- | --- |
| H | LB + Y | Face an empty parked car within 5 m. Press once to lift, again to throw. On keyboard, hold the second press to charge and release to throw. |
| Shift + H | Drop Car in the menu | Lower the car in front of you. |
| J | LB + X | Thunderclap pushes nearby traffic away. Ember adds a second pulse. |
| K | LB + B | Rush forward on foot or dive during a super jump. |
| L | LB + A | At full charge, Atlas launches nearby vehicles and Ember calls down a ring of fire. |

Punch, jump or throw to recharge. The grip expires after 25 seconds and releases if someone enters the vehicle. Occupied, attached and mission vehicles are excluded. Arm poses depend on a supported character skeleton.

## Player shortcuts

**Player → Focus Max** shows the current Focus meter in game units. Press **Enter** or **A** to refill it once. **Right** or **D-pad Right** toggles the same **Unlimited Focus** setting as **More → Health & Abilities**. The **Auto** label appears while it is on. The shortcut leaves the character's rank and story unlocks alone.

Use **Player → Outfit Studio → Presets** with the active story character. The seven looks are Robbery, Suit, Vacation, Night Ride, Track Day, Ocean Drive and After Hours. Restore Outfit recalls the clothes from before the first preset for that character in this session. Keep a separate save before changing clothes. The story wardrobe may retain items.

On foot, enable **Settings → Appearance → Previews** and pause on a look. **Preview** appears once the clothes are ready. Use **Left / Right** to rotate where supported. Press **Enter / A** to wear the look or **Backspace / B** to cancel. Closing Mango also cancels the preview. In tight spaces the camera looks for a clear angle or returns to the game view.

**Player → Player Care** has a one-time Freshen Up action. No Dirt clears dirt and blood. No Sweat and Stay Dry clear moisture. No Tired Face clears idle expression overrides while the gameplay camera is active. No Fatigue shares Infinite Stamina. These options leave story sleep and odor stats alone.

### Unlock All

Back up your story save first. Open **Player → Outfit Studio → Unlock All** with Jason or Lucia. Check the character name at the top. Choose **Everything** and **Game + Mango**, then select **Unlock All**. You can also choose a cosmetic group, all cosmetics or weapons only.

* Mango requests one item at a time and waits for the game to confirm it. A full wardrobe can take several minutes. If a request stays unconfirmed, Mango stops. Refresh storage before retrying. No cash is charged and nothing is equipped. Weapons go to the active character’s locker. The weapon wheel still has its normal limits.
* **Requests** counts processed entries. **Confirmed** counts new items read back from game storage. **Stop** keeps previous additions. After a partial run, open the page again to retry missing items. Changing characters interrupts the run.
* **Weapons → Weapon Locker** lets you check individual models or select **Store All Weapons**. A missing locker cannot receive items. Return to free roam and refresh.
* **Outfit Studio** lets you pick clothing, accessories, tattoos, hair and beauty items, remove pieces in **Wearing Now** and save a look. **Owned** means it is in the game inventory. **Mango** means access through this mod only.
* **Mango Only** provides local cosmetic access without any game storage requests. Keep **MangoMenu/wardrobe_unlocks.ini** when upgrading. **Reset Mango Access** clears this character’s local access and keeps the game inventory intact.
* Open **Outfit Studio → Tattoos** on your active character to apply or remove a single design. **Reward Tattoos** lists designs with challenge requirements. Shop challenges stay unchanged.
* In **Hair & Beauty**, highlight an item to preview it on a stand-in. Select to wear it or go back to cancel. Use left and right to rotate. Nail styles are available on Lucia. Hair colors may require a catalog hairstyle. **Follow game** clears the saved hairstyle for this character. Mission outfits take priority.
* **Game + Mango** stores eligible clothes, accessories and weapons. Hair, color, makeup, nails, tattoos and other salon services stay local to Mango. A saved hairstyle can return after an outfit change. Other live cosmetics can reset when the game rebuilds a look.
* If an older save already shows every salon choice as applied, keep a backup and use a save from before the affected unlock. Mango does not remove existing purchases or rewrite the salon history.

Run separately for each protagonist. Base bodies, cut content, mission-only weapons and non-player items are excluded. Story-only clothes and shared variants without a verified body stay local. The game can refuse individual items. Owning a piece does not complete a challenge or change a shop’s progression rules.

### Physique

Open **Player → Physique** as Jason or Lucia. Check the character name in the page title. Switching protagonists switches profiles.

* **Muscle** and **Body Fat** adjust appearance relative to the original shape. Zero restores the original value. These percentages are slider offsets.
* **Apply Build** lets you browse Lean, Athletic, Muscular, Powerhouse and Heavy with the arrows. Press Enter to apply. These presets change only muscle and fat.
* **Fine Tune** adjusts chest, arms, core, back, hips and legs separately. A global slider replaces the corresponding regional values. **Reset Physique** restores muscle and fat while keeping your face, clothing and other settings. Keep **MangoMenu/bodyshape.ini** when upgrading.
* **Strength**, **Stamina**, **Melee Stamina** and **Grit** edit game ranks for the active character. The menu reads each change back. Keep a separate save because the game may retain these changes. **Restore Ranks** undoes this session’s changes on the same character while leaving ranks that have since changed in game alone. It cannot restore a previous session or a different character instance.

## Workshops

### Weapons

* In **Weapons → Modify**, choose **Equipped Weapon** or a model. You can also press **Right** on a weapon under **Give Weapons**.
* Select a part with **↑ / ↓**. Use **← / →** to preview or **Enter** to browse choices. Drag with the left mouse button to rotate. Release it and the weapon glides to a stop. The camera keeps its distance while you rotate. Right-drag to pan, use the wheel to zoom and press **Tab** to reset.
* Press **Enter** to keep a part and move on to another slot. Click **Apply** at the top right to equip the whole build, including the part you’re previewing. With a keyboard or controller, confirm the last part and select **Apply** in the list.
* Once Mango accepts **Apply**, F11 closes. Mango draws the weapon or requests it if you don’t have it, then fits the parts in the background. Equipping can replace a carried weapon. Wait for the weapon name and part count before switching weapons or characters.
* If the game blocks a draw, Mango checks the active character’s locker. If it cannot identify the right copy, draw the intended weapon and use **Equipped Weapon**.
* If the game returns an incomplete parts list, Mango checks the inventory slots on the carried weapon. If the game only lists parts after a draw, keep a free slot. When a fit fails, try drawing the weapon on foot and selecting **Equipped Weapon**. Look for the matching `Workbench` entry in `mods/ViceHook.log`.
* Press **Space** in the workbench for **Tools**. Mango can read older preset IDs that match a single compatible attachment. Open the preset with **Right**, review the parts and choose **Update Preset** to save the new IDs.
* **Save As...** creates a named preset. **Add to Favorites** saves the current selection and stars it. From **Accessory Presets** or **Favorite Presets**, press **Enter** to equip or **Right** to edit, update, unstar or delete. Use **Mod All Weapons** to reuse a setup across models. **Loadouts** controls your inventory.
* Unsupported weapons show **No accessories**. An incompatible combination may be rejected. Mango checks the result and tries to restore the previous parts after a failed fit. Newly acquired parts can remain in inventory.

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
* While seated, select **Vehicles → Full Perf Upgrade**. Mango skips unranked parts and complete presets. Wheels, tires, suspension, bumpers, paint, exhausts and bodywork stay as they are. This action leaves global driving settings alone. Use **Instant Repair** separately for damage.
* Select **Vehicles → Modify** while seated. Choose a category, preview parts with **← / →** and press **Enter** to confirm. Open **Advanced** for extra slots. What you can see and fit varies by vehicle.
* **Vehicles → Modify → Wheels & Tires** lists **Rims** and **Factory Rims** separately when available. Choose with **← / →**, confirm with **Enter** or cancel with **Backspace**. Mango keeps the original wheel in place until the replacement goes on. If a previous version left the slot empty, choose a listed rim and press **Enter** to fit it. Previews resume once there’s a wheel to restore. The game may refuse some options.
* Mango saves confirmed shop edits to the favorite you just created or spawned. A different car of the same model stays separate. If the game cannot report the full setup, check the notification. **Saved Vehicles** still maintains independent snapshots.

Keep `mods/MangoMenu/weapon_presets.ini` and `mods/MangoMenu/vehicle_favorites.ini` when upgrading. Mango creates them on the first write. Each list holds up to 200 entries. Personal files stay local.

## Vehicle loading and local previews

**First launch.** Copy the full `mods` folder contents, including `MangoMenu/MangoPreviewCache.exe`. With previews enabled, Mango automatically runs this local tool at low priority while the game loads. Leave **1 GiB free** on the drive containing the mod. The two files take about **708 MiB** in `mods/MangoMenu/cache/previews-v2`. Preparation time varies with your CPU and storage. You can keep playing. The regular 3D viewer works immediately and switches to the new previews as soon as both files are ready.

**Want all 327 vehicles and 17 category views ready before opening the menu?** Drag your game folder (the one containing `levels.rpf` and `data.rpf`) onto `MangoPreviewCache.exe` after installing the mod. Double-clicking also works if the tool can find the game nearby. Wait for **Ready**. No separate software or account is required.

The cache speeds up the first angle with factory paint. Rotation, custom paint, attachments and zoom still use the 3D renderer. Textures come from your own files and apply to supported vehicle and weapon materials. Missing files, insufficient space or a mismatched helper leave the regular renderer available. The tool does not write to the game archives or fetch content.

To opt out of automatic preparation, set `mango_preview_cache=0` in `mods/MangoMenu/settings.ini` before launch. Set it back to `1` to re-enable it. To rebuild a damaged cache, close the game and run the tool manually. Your gallery and presets are separate.

**Vehicles → Spawn Vehicle → Search All Vehicles** opens an alphabetical list. Search by model or kit name. Aircraft combines planes and helicopters, including the P-996 LAZER. Special Builds lists alternate kit presets. **Right** on any base model opens all of its versions. Counts depend on the models accepted by the game.

On build 1.0.2.1, the showroom and workbench read geometry directly from the installed game. Mango detects the game folder from the launcher or its location and uses the existing studio lighting and colors. No model pack, export or download is needed. Both **Previews** and **3D Previews** default to on. Existing preferences survive upgrades. Disabling 3D keeps a static image. Turn off Previews to hide the whole panel.

**3D Previews** in **Settings → Appearance** checks for a compatible local game model first, then a custom .m3d and matching PNGs. **Similar** marks a related model. **Concept** marks an illustration, including simulated accessory changes in the shop. If every model shows Concept, check that you installed both plugins together and launched with the correct game directory. Use PgUp / PgDn to rotate, Tab to zoom or compare. Compare keeps the same scale while you browse, with 100 m across the hangar or 4 m across the counter. Press Tab again to reset.

To check detection, open the vehicle spawner and look for `Mango 3D` in `ViceHook.log`. The game directory selected in VODKA should contain both `levels.rpf` and `data.rpf` from build 1.0.2.1. Restart after changing that directory. The menu uses its own materials, so paint and surface details may differ from gameplay.

Category covers use lowercase letters only, for example `gallery/hd/groups/melee.png` and `gallery/hd/groups/planes.png`. When exact inventory art is missing, Mango checks `gallery/hd/variants/<8-digit-hash>.png` and then the category. Similar, Category and Base Model labels identify representative images.


Vehicle Preload is on by default. It requests one validated vehicle after 180 ms on a row. Changing rows releases unused requests. Toggle it in Settings if background streaming competes with the game. Vehicle creation still depends on the game and available space.

Use your own PNGs in `MangoMenu/gallery/cars/<model>.png` or `MangoMenu/gallery/items/<8-digit-hash>.png`. Use lowercase model names, uppercase hex hashes and a 20:11 aspect ratio. Transparent cutouts at 480 × 264 or 960 × 528 get a studio background, soft shadows and surface detail. Opaque artwork keeps its own colors. For finished previews, put a matching file in `gallery/hd/cars/` or `gallery/hd/items/` up to 1920 × 1056. HD takes precedence and skips the lighting pass. Restart the game after replacing images. The built-in illustrations appear automatically when the gallery has no matching artwork.

## Playground

Open **F11 → FUN → Playground** or use **RB + D-pad Left** with the default controller mapping. Start in free roam outdoors. The effects start off each session. **Stop All** ends the effects, including other FUN modes. It cannot undo collisions or story events.

* **Tsunami** (FUN > Playground) raises the game's ocean. On foot, try **Go to Rooftop** or **Go to Coast** before starting. The sea retreats, then a single 70 m wave approaches from open water by default. Choose **Slow** for a longer approach. Change **Waves** (1-5), **Crest Height** (3-180 m), **Surge Speed**, **High Water** and **Sea State** before starting.
  * **Flood Streets** uses 16 spare water regions to cover the full 60 × 68 grid on 1.0.2.1. **Coverage** shows **Map + ocean** when active. Higher terrain can stay dry. If the grid is unavailable the mode falls back to **Ocean only**. Avoid combining ocean mods.
  * **Cross Map** carries the moving crest inland from the starting shoreline to the far boundary. Each crossing can take several minutes. Turn it off before starting for a short beach break with the same map-wide high water.
  * Leave **Wave Front (Beta)** and **Flood Streets** on for the moving breaker. A continuous 3D crest requires a separate custom VODKA renderer with FSR and ambient estimation enabled and ray tracing off. The Windows ZIP includes the shader only. Hosts with this renderer accept the absolute path to `mods/MangoMenu/mango_breaker.hlsl` in `MANGO_BREAKER_SHADER` before launch. Look for **3D breaker** under **Water Renderer**. Other builds use the game's water and particle effects. The main flood rises behind the crest. Toggle **Breaking Foam**, **Vehicle Current** and **Flight Assist** during the event. In flight (F4 by default), you rise with the water. Hold descend to dive.
  * **Keep Flooded** pauses the high-water timer. **Restore Ocean** immediately releases the city cells, resets sea level and hands waves back to the weather. Use **Undo Last Teleport** to return from a viewing spot.
* **Extreme Traffic** sets nearby occupied street traffic to your target speed immediately, including drivers waiting at red lights. The default is 500 km/h. Your vehicle, parked cars, mod spawns and cars already caught by the tornado are excluded.
* **Tornado** sends a travelling funnel through the street for 48 seconds.
* **NPC Possession** lets you target a civilian on foot. For wildlife it copies the model. **Shareable Forms** lists 20 character models to try. Use **Return to Player** on foot to switch back.

### LSPDFR

Face a civilian driver within 65 m and select **Traffic Stop**. Track the vehicle in the patrol display. Once it stops, approach within 12 m and choose **Challenge** to ask the driver to step out. **Release** closes the call. Extreme Traffic and Tornado leave an active traffic stop alone.

This is Mango's own story-mode patrol. Choose **District** while off duty, then enable **On Duty** on foot to equip a police model. Vice Beach, Leonida County and Vice City have different uniforms. **Patrol Vehicles** uses the service presets supplied in your vehicle catalog and follows your usual spawner settings. **First Person** toggles the bodycam view. Turn **On Duty** off to return to your original character.

With the menu closed, hold **LB / L1** and tap the D-pad. **Up** requests an incident, **Down** calls or dismisses a partner on foot, **Right** signals a driver or challenges a contact on foot, and **Left** releases the contact. Custom bindings take priority. You can also use the menu entries.

Water command reference for Xbox build 1.0.2.1 is [VISE by letilav0](https://github.com/letilav0/VISE/blob/main/docs/re-deep/weather-time-water-1.0.2.1.md).

## Mango Community

Build your own timed run in **FUN → Challenges → Custom Challenge**. Pick an objective, set a duration between 15 seconds and 10 minutes, then add Angry Drivers or Reverse Gravity. **Play** starts the challenge. **Save Challenge** writes a named pack to Local Packs.

Open **FUN → Mango Community** or **Quick Access → Workshop**. **Refresh GitHub** requests the curated catalog. The last valid catalog and starter packs work offline. **Popular** sorts by the last recorded GitHub thumbs-up counts. Unranked entries appear last.

Use **Share Preset** to make a local file, then open **Local Packs** to review it. To submit, choose **Submit Creation → Copy Pack → Open GitHub Draft** and paste the text. Review it before posting. No creations are sent automatically. See [the catalog guide](https://github.com/Lorkydey/MangoMenu/blob/v1.1.0-beta.29/workshop/README.md).

## Troubleshooting and removal

If the menu stays closed, check the native mod setting and look for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log`. Check for a second loader or a conflicting hotkey. Pressing F11 in the launcher itself does nothing.

To uninstall, close the game and move `MangoMenu.asi` and the `MangoMenu` folder out of `mods`. Remove only the optional `mango_mechanic` folder installed by this package under `mods/PhoneSDK/apps/`. Remove ViceHook only if you installed it for Mango alone. Restore any earlier files from your backup. Removing the plugin does not undo changes made to a save.
