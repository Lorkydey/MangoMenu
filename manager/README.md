# Mango Manager

Open **F11 → Mango Manager** or run **MangoManager.exe** from the Windows companion. For the in-game overlay, keep `Mango Manager/MangoManager.exe` next to the active `mods` folder. In windowed or borderless mode, the same Library, Mods and Workshop tabs open over the game. Select **Back to game** or press **F11** to return. **Esc** closes a dialog or an enlarged preview first. The overlay doesn't pause gameplay. If the companion is missing, F11 keeps your place and shows where to install it.

**Library** saves your switches automatically and shares them with F11. Turning off a module stops its effects and hides its controls. Favorites remain saved. Both clients read `mods/MangoMenu/manager.ini` and coordinate writes via `manager.lock`. Existing installations keep their active settings. Use **Settings → Module backups** to save and restore the switches without changing game saves or other mod settings.

### Installed mods

Open **Mods** to scan the selected installation. Use **Ctrl+F** to search by name or folder and **Rescan** after adding files. The list includes ASI files at the profile root and in `bin`, plus ASI, DLL, Lua, C# and JavaScript files under common mod and script folders. An enabled file can still fail to load. Mods packed inside game archives or stored in other installations can be absent.

**Listed** shows filename matches against the bundled GTA6-Mods.fr catalogue. Only opening a link visits the site. Your file list stays on your PC. A matching name cannot verify the file's origin, safety or version.

Close the game and use the Windows app to disable a supported file. Confirm its path first. Manager appends `.disabled` and removes that suffix when you re-enable the file. The change takes effect on the next launch. Other files in the same mod stay in place. DLLs, protected components and conflicting paths are locked. The in-game overlay lets you browse this list while **Library** still controls Mango modules live.

### Search and previews

Press **Ctrl+K** to find modules, tools, Workshop editors and F11 actions. Use the arrow keys and Enter to open a result. Selecting an F11 action shows its location in the layout editor without executing it.

Open **Nextbots** in the Library to use **Nextbot Studio**. Pick a PNG or JPEG, optionally add a voice, and save the pair under a new name. The voice effects and volume apply to the audition. The game controls playback during chases. You can archive and restore pairs made in the Studio.

### Manager tools

**Controller Designer** is available under the Library cards and in Settings. Choose a keyboard key or a two-button controller shortcut. Resolve highlighted conflicts and close the game before applying changes. ViceHook controls its own keyboard shortcut for reloading plugins.

**Save Vault** works on Windows while the game is closed. It looks for one VODKA profile in the installation’s `data/7952987A/saves` directory. Only versioned story slots are supported.

1. Choose **Export** beside a slot and use a new `.mangosave` filename. Keep a separate backup of your full profile too. The file contains one story slot and excludes the player profile and settings.
2. Choose **Import a copy** to open a trusted `.mangosave`, or **Import SARC** to select a versioned `SARC####~…` folder. A checksum detects damaged files but cannot establish who created them.
3. Review the proposed empty manual slot before confirming. Cancel to leave the slot unused. The manager refuses occupied targets and reserves `SARC0015` from imports. If the destination changes, start again.

### Favorites Wheel

In **Library** or **F11 → Mango Manager**, switch **Favorites Wheel** on. It starts off on a new installation. The switches in **Quick Access** and **Settings → Controller** change the same setting. Select **In game** on the enabled module to access the favorites list, pinning and shortcut controls. **Ctrl+P** pins an action. Close the menu, hold **Alt+X**, select with the arrow keys and release to use it. On a controller, choose a pair and use the right stick. Both shoulder buttons together stay free for masks.

Switching off cancels an open wheel without firing the selected action. Your pins and shortcut remain saved. **Clear Hotkey** also resets the binding. The ordinary **Favorites** list always works.

## Dependency checks

Open the desktop app before launching a modified profile. Settings > Installation lists the menu and ViceHook separately from optional 3D previews and module assets. Missing package files can be restored with the game closed, after review. If the launcher pins another build, check its requirements before replacing anything. Remove duplicate copies from the active profile before retrying. Keep backups outside the mods folder.

If the system cannot load ViceHook, Windows cannot start the ASI or show its in-game warnings. The desktop app can still inspect the profile. A missing WebView2 component is reported before loading the interface. An incomplete preview installation leaves Library and repair available. Once the ASI loads, an unsupported game build or missing core game function stops Mango initialization. Checks cannot predict all third-party conflicts.

## Release banner

Open **Library** and select **Changelog** to read the beta 29 highlights offline in your chosen language. Select **GitHub** in the dialog for the full release notes. The beta 29 bundle ships without a trailer.

When the update check finds a newer build, the banner shows the new version and links to its release page. You can turn off startup checks in **Settings**.

## Installation

The companion manages local files and does not start the game. It first checks the nearby GTA VI installation. Use **Installation → Scan again** to look in common local locations and configured profile folders, or **Browse** to choose a folder. The Xbox build is identified by the signatures of `game_scarlett_master.exe`, `common.rpf` and `levels.rpf`. These checks identify the folder and do not verify every byte in the game.

Select the folder used by your existing ASI loader. With multiple results, check the selected path. **Choose mods folder** can link a separate local `mods` directory to a verified title. The selected location is stored per companion installation under `%LOCALAPPDATA%/MangoManager`. The plugin list shows local ASI and DLL filenames. It does not check whether a plugin runs.

**Install Mango Menu** and **Repair installation** show a confirmation before adding missing files from the embedded package. Close the game first. The installer checks the package hashes, rejects ambiguous core versions and linked folders, and rolls back files added by a failed operation. Existing custom files are kept. Resolve conflicts in the selected profile before proceeding. No changes are made to game archives, saves, or launch scripts. The installer does not update or downgrade an existing ASI.

## Pack Studio

Open **Workshop → Presets**. Select a ready-made outfit, weapon loadout or vehicle variant to edit it. **Robbery** starts with a black outfit, two suppressed weapons and a black Tempesta with tinted windows. Choose **New pack** for a blank draft. Trying a preset or a model leaves the contents of **My pack** unchanged.

Select **Save preset** for a single weapon with its attachments, a vehicle or an outfit. Give it a name and optionally a category. **My presets** keeps it on this PC, under the selected installation. Use the layers button to move it to a different category. Select **Add to pack** to include the preview in your current draft, or **Update pack** to replace the matching entry. Check **My pack** to see what will be exported. Only confirmed items are kept when you close the editor.

- **Weapons** lets you pin a starting weapon and choose parts for each slot. Select a callout to inspect a socket, then use the arrows beside the part to try alternatives. The available parts depend on the weapon. In a loadout preview, **Add loadout** replaces the weapon group. **Add to pack** adds or updates only the selected weapon.
- **Outfit** lets you try the seven preset looks on Jason and Lucia, and switch between them. To start from scratch, choose a top, bottoms and shoes. The **Required** buttons filter the catalog to the missing categories. Select a category to zoom in and try different pieces. Use **Salon** for hair, dye, facial hair, eyebrows, makeup, nails, tattoos, piercings and other options available for that character.
- **Vehicle** shows only the controls supported by the selected model. Choose primary and secondary paint from the palette or use a custom color. GTA VI uses the closest available paint. Browse **Body**, **Wheels**, **Performance** and **Details** with the arrows or open a list and choose a part. Select **Stock** to remove a choice. Paint, window tint and dirt have a live preview. The camera moves to the relevant area of the base car. Alternative parts and variants are fitted in the game when the vehicle spawns.
- **Creations** lets you add previously saved presets.

Drag the preview to rotate, use the wheel to zoom, and right-drag to pan. Double-click to reset the camera. The Manager reads local game archives on demand. Printed graphics, fabric, hair and fitted accessories are approximations. The Manager uses a reference image or basic model if detailed assets are unavailable. Select a clothing category, then a cut such as T-shirts, Hoodies or Sweatshirts. Search narrows the current selection. Each tile shows the item on its own. Select it to try it on Jason or Lucia. Save a single preset or use **Add to pack** to include the look.

The first visit creates thumbnails from the player's own GTA VI installation. The Manager prioritizes the selected model and visible rows. It keeps recent meshes in memory and up to 520 thumbnails locally in the WebView profile. Missing art falls back to the category icon. No gallery or shared texture cache is required.

Choose **My pack → Review & save**, then **Save .mango** to share a file or **Add to Workshop** for this installation. A single preset uses MANGO1. A bundle of 2–12 presets uses MANGO2. To equip a pack from the game, stand on foot as the matching character and choose **My pack → Equip pack** in the overlay. For packs added from the desktop, choose the complete pack under **Workshop → Installed packs** in the overlay or **Local Packs** in the game, then **Equip pack**. You can combine one outfit, one weapon loadout and one vehicle, or any two of these. The game applies them in that order. If a step fails, the remaining steps stop. Earlier steps may already be applied.

Individual presets remain available separately. Collections with repeated types or other preset types are imported as individual presets. If an older installation only has the individual presets, add the original .mango file to the Workshop again to restore the combined action.


## Character Studio 2.0

Open **Workshop → Character Studio** and choose Jason or Lucia. The camera, lighting and comparison tools sit on the model preview. **Studio 2.0** opens the character controls. A detailed preview needs the supported local game files and WebGL 2.

- **Before / After** compares the first outfit loaded for this character with your current draft. Drag the slider or focus it and use the arrow keys. Use the camera icon to replace the reference with the current outfit and shape. Both views follow the same rotation, zoom and lighting. Switching characters or leaving the editor clears the comparison.
- **Lighting** offers studio, warm indoor, daylight and night views. Lights and shadows move together on the model. The selection only affects the preview.
- **Idle pose** lets you select an animation for your character. Open Manager through F11 to apply it in the game. It begins after five seconds of standing still and stops when you move.
- **Emotion Editor** generates five portraits in memory from the selected local outfit. Choose an expression for a moving preview. With reduced motion enabled, the face holds the selected pose. Duration controls the expression sent to the game.
- **3D model** filters compatible models for the selected lead. Search by name or internal ID and pick a variation. The desktop preview continues to show your lead. Open Manager through F11 while standing still on foot, then select **Preview in F11** to see a temporary double. The game checks availability again. Confirm **Apply model** in F11 to change your appearance. **Original appearance** opens the restore action in F11. The selection stays local and is excluded from shared packs.

## Workshop and links

**Share an outfit**

1. In the game, go to **F11 → Player → Outfit Studio → Saved Looks** and use a free **Save Look** slot.
2. On Windows, open **Workshop → My creations**. Choose the saved look and select **Share**. The tab reads new saves while it is open. If a save has just changed, use Refresh.
3. Give the file a name. You can add a public nickname and a note. **Copy file** places one `.mango` file on the Windows clipboard for pasting into a chat. **Save file** writes a new file to the location you choose. Sharing never uploads it.

**Use a file someone sent you**

1. Save it locally. Select **Import .mango**, or copy the file in Explorer and use **Ctrl + V** in the Workshop.
2. Check the character, item counts and recognized item names. The cover images illustrate categories. Unrecognized items can still be present. Choose **Add to Workshop** to store the pack in the selected mods folder.
3. In the game, open **F11 → Mango Manager** and select the package icon beside **Back to game**. In the standalone ASI, use **Workshop → Local Packs**. Select the pack and choose **Import**. For a look, switch to the matching character and leave a free outfit slot. Equip the imported look in **Saved Looks**. Some items depend on the game build.

The desktop Workshop can also share saved vehicles, weapon loadouts with their attachment settings, Creator scenes and theme colors. It reads explicitly saved looks including legacy slots. Character transformations are separate from clothing. Automatic story backups are excluded. F11 exports from **Share Preset** appear under **Installed**. The desktop app accepts data presets only. Removing a managed pack moves it to `Workshop/Removed` and leaves any imported game slots intact.

**Privacy**. A shared file contains the selected creations and their metadata. Clear the nickname field to use “Local” on new work. Existing Workshop presets keep their credits. Clipboard copies stay in `%LOCALAPPDATA%/MangoManager/Shared` so they can be pasted after closing the app. You can delete old copies from that folder when you are done.

**Opening**. Click or press **Esc** to skip the animation. In **Settings**, replay it or turn off the animation and signature sound separately. Reduced motion skips automatic playback.

Optional `mango://install/nextbots` links open the module details after registration under Settings. Other slugs are `tools`, `chaos`, `playground`, `powers`, `parody`, `cj` and `favorites_wheel`. Links only open a preview. Disable links in Settings before moving or removing a registered copy. **Check now** queries GitHub releases on request.

## Drag-and-drop Windows bundle

From the repository root in Windows PowerShell 5.1, after building the release binaries, run

```powershell
.\scripts\package-bundle.ps1 -CorePath .\out\bin\MangoMenu.asi
```

The command builds a fresh Windows app and writes a single `MangoMenu-<version>-with-Manager-win64.zip` and its SHA-256 file under `out`. Use a new `-OutputDirectory` to keep multiple builds of the same version. The app's repair payload and the loose mod files must match. The script never takes a live profile as input. For offline SDK builds, put the pinned `webview.nupkg` into the build cache specified by `-Work` before starting.

Close both programs. Drop the two folders from the ZIP into the **parent of the active mods directory**. Merge folders to retain user data. See [the bilingual instructions](INSTALL.txt) for requirements and launch keys.

## Local Windows build

Run `./manager/build.ps1` from the project root on Windows x64 with .NET Framework 4.8 and the Microsoft Edge WebView2 runtime. The first build fetches the pinned WebView2 SDK from NuGet. Keep the entire `out/manager/Mango Manager` folder together. It can run from a separate local folder. This command only builds the desktop app. Use the bundle command above to package both components together. Build the project binaries in `out/bin` before packaging. By default the offline package uses those binaries. The optional `-ProfilePath` accepts this developer's pinned local ViceHook and preview helper pair only. Keep that variant private.

Preview builds need the Visual Studio x64 C++ tools and Rust with the locked offline dependencies from `tools/preview-materials`. Set `MANGO_STAGE_DEPENDENCIES` to the vendored directory containing `.cargo/config.toml` if it is outside the default dependencies directory. The optional `MANGO_STAGE_TARGET` points to a reusable Cargo target folder. Keep `MangoStage.dll`, `MangoOutfit.exe` and the accompanying notices alongside the Manager.

For beta 29, omit `-TrailerPath` from the build and test commands. Update the featured release, duration, translations and tests before bundling a future video.

Run `./manager/tests/Test.ps1` with the game closed for detection, storage, installer and WebView2 checks. Tests use synthetic game file headers, isolated mods folders and a separate WebView2 profile. F11 integration is covered by the project's offline port tests.
