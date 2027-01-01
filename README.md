<h1 align="center">
  <img src="resources/mangologo.png" width="54" alt="">
  <img src="resources/banner.png" width="210" alt="Mango Menu">
</h1>

<p align="center">
  <strong>Mango Menu</strong> for GTA VI · Offline story mode · Windows x64<br>
  <img src="https://komarev.com/ghpvc/?username=Lorkydey-MangoMenu&amp;label=Views&amp;base=76000&amp;abbreviated=true&amp;color=0e75b6&amp;style=for-the-badge" alt="Mango Menu views with a custom 76,000 starting value" title="Total views">
  <a href="https://github.com/Lorkydey/MangoMenu/releases"><img src="https://img.shields.io/github/downloads/Lorkydey/MangoMenu/total?style=for-the-badge&amp;label=Downloads&amp;logo=github&amp;logoColor=white&amp;color=2ea44f" alt="Total downloads across all Mango Menu releases"></a>
  <a href="https://discord.gg/SY2AdKmb6F"><img src="https://img.shields.io/badge/Discord-Join-5865F2?style=for-the-badge&amp;logo=discord&amp;logoColor=white" alt="Join the Mango Menu Discord"></a>
  <a href="https://tipeee.com/mangomenu"><img src="https://img.shields.io/badge/Tipeee-Donate-E30D24?style=for-the-badge&amp;logo=githubsponsors&amp;logoColor=white" alt="Donate to Mango Menu on Tipeee"></a>
</p>

<p align="center">
  <a href="https://github.com/Lorkydey/MangoMenu/releases/download/v1.1.0-beta.29/MangoMenu-1.1.0-beta.29-with-Manager-win64.zip"><strong>Download Mango Menu + Manager · Beta 29</strong></a> ·
  <a href="https://github.com/Lorkydey/MangoMenu/releases/download/v1.1.0-beta.29/MangoMenu-1.1.0-beta.29-win64.zip">Menu only</a> ·
  <a href="INSTALL.md">Install</a> ·
  <a href="INSTALL.md#upgrading-from-an-earlier-beta">Upgrade</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <img src="docs/home.png" width="29%" alt="Classic Mango Menu home, including Loadouts and Quick Access">
  <img src="docs/bodyguards.jpg" width="67%" alt="Five bodyguards in suits on the airstrip in story mode">
  <br>
  <img src="docs/garage.png" width="45%" alt="Vehicles → Modify with an orange Emerus in the hangar and Performance selected">
  <img src="docs/workbench.png" width="51%" alt="Duke 556 in the 3D workbench with the optic mount highlighted and Apply at the top right">
  <br>
  <em>Open a screenshot for full size. Menu stats are simulated. Bodyguards are shown in game.</em>
</p>

## Start here

Mango is an unofficial beta for **offline story mode only**. You need your own copy of GTA VI for Xbox Series (build **1.0.2.1**) and a Windows x64 runtime with ViceHook and ASI support. See [Windows profiles](INSTALL.md#windows-profiles) for launcher folders, keys and test coverage.

**Back up your saves first.** Money, inventory and character changes can persist after you remove Mango.

<details>
<summary><strong>Install or upgrade</strong> · Files, settings and troubleshooting</summary>

1. Close the game and back up your existing `mods` folder. In VODKA, choose **Mods → Open folder**.
2. Choose **Mango Menu + Manager** for the Windows app and in-game overlay, or **Menu only** for just the plugin. Both Windows ZIPs contain `mods/MangoMenu.asi`.
3. Copy the **contents** of the ZIP’s `mods` folder into your active `mods` folder. Check that `MangoMenu.asi` sits next to `ViceHook.dll`. Avoid a second `mods` folder inside the first.
4. With the bundle, place the **Mango Manager** folder beside the active **mods** folder. Open **MangoManager.exe** on Windows or select **Mango Manager** in the menu in windowed or borderless mode. [Manager guide](manager/README.md)
5. Start story mode and press **F11** (**F4** on SHADDER). Check **Settings → Updates → Installed** to confirm the version.

**Upgrading?** Replace both files from the same ZIP and merge the `MangoMenu` folder, including `MangoPreviewCache.exe`. Keep your `settings.ini`, loadouts, presets, gallery and scenes. [Upgrade guide](INSTALL.md#upgrading-from-an-earlier-beta)

**If the menu stays closed**, check for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log` and look for another mod using F11. [Troubleshooting and removal](INSTALL.md#troubleshooting-and-removal)

</details>

<details>
<summary><strong>What’s new in beta 29</strong> · Mango Manager, Workshop and controller fixes</summary>

- **Mango Manager** opens on Windows or over a windowed or borderless game. Toggle Mango modules, scan your mods and review compatibility warnings.
- **Workshop** lets you build outfits, customize weapons and vehicles, and share presets as `.mango` packs. Prepare a pack on Windows and find it in game.
- **Menu layout** adds Modern and Classic navigation, saved looks with Delete, and optional Smart Pause. Use the Manager to rearrange or hide categories. [#36](https://github.com/Lorkydey/MangoMenu/issues/36)
- **Controller shortcuts** can be changed or switched off. Holding both shoulders for the item wheel no longer opens Mango. [#37](https://github.com/Lorkydey/MangoMenu/issues/37)
- **On-screen Messages** lets you silence notifications, hide control hints or turn both off. The shortcut checker flags conflicts, including F9 on Darner.
- **Library** includes optional Nextbots, Physgun & Toolgun, Chaos Roulette, Super Speed, Don't Stop Driving and the Favorites Wheel. Your pins stay saved when the wheel is off.

[Beta 29 release notes](https://github.com/Lorkydey/MangoMenu/releases/tag/v1.1.0-beta.29) · [Full changelog](CHANGELOG.md)

</details>

## Explore the menu

<kbd>F11</kbd>&nbsp;Open/close · <kbd>↑</kbd>&nbsp;<kbd>↓</kbd>&nbsp;Browse · <kbd>←</kbd>&nbsp;<kbd>→</kbd>&nbsp;Adjust · <kbd>Enter</kbd>&nbsp;Select · <kbd>Backspace</kbd>&nbsp;Back

<details>
<summary><strong>Player</strong> · Flight, Focus, physique and outfits</summary>

- Press **F4** to fly. Land before switching flight off. [Flight controls](INSTALL.md#controls)
- In **Focus Max**, press **Enter** to refill once or **Right** for automatic refills.
- Use **Physique** to adjust strength, muscle and body fat. **Player Care** clears dirt and sweat and restores stamina. [Restore your original build](INSTALL.md#physique)
- Open **Player → Outfit Studio** for seven presets, individual pieces, hair, nails, tattoos and saved looks. **Unlock All** keeps salon services in Mango. Some rewards still require challenges. [Unlock options and limits](INSTALL.md#unlock-all)

<p align="center">
  <img src="docs/physique.png" width="41%" alt="Jason's physique editor with strength, muscle and body fat controls">
  <img src="docs/outfits.png" width="41%" alt="Outfit presets">
</p>

</details>

<details>
<summary><strong>Vehicles</strong> · Spawn, repair, customize and save cars</summary>

- Open **Spawn Vehicle** and press **Right** on a model to see its versions. Press **Right** again on a version to bookmark it.
- While seated, use **Instant Repair** for damage or **Full Perf Upgrade** for mechanical upgrades. Wheels, suspension and bodywork stay as they are.
- In **Modify**, use the arrows to preview parts and **Backspace** to cancel. Choose **Favorite Vehicles → Favorite Current Vehicle** to save your build.
- **Car Hack** lets you access vehicles before Chapter 3. It’s off by default.

[Vehicle workshop](INSTALL.md#vehicles) · [Car Hack](INSTALL.md#car-hack) · [3D previews](INSTALL.md#vehicle-loading-and-local-previews)

</details>

<details>
<summary><strong>Weapons</strong> · 3D workbench, attachments and presets</summary>

1. Open **Modify**. Drag to rotate, right-drag to pan, scroll to zoom and press **Tab** to reset the view.
2. Use **← / →** to preview parts and **Enter** to keep a choice. Press **Space** for presets.
3. Choose **Apply** to equip the build. The menu closes while Mango fits the parts. Wait for the weapon name and part count before switching.

**Mod All Weapons** copies a setup to compatible guns. Highlight a gun to check what fits. Press **Right** to match parts or **Enter** to include or exclude it.

<p align="center">
  <img src="docs/mod-all.png" width="88%" alt="Mod All Weapons showing the Duke 1922 and the parts that fit each carried weapon">
</p>

[Workbench controls](INSTALL.md#weapons) · [Fit modes and undo](INSTALL.md#mod-all-weapons)

</details>

<details>
<summary><strong>Loadouts</strong> · Cars, guns and attachments</summary>

Use **Loadouts → Guns → Build a Loadout → Save As Loadout** to save the fitted parts on the guns you carry. Choose **Equip** to restore them. If an older loadout is missing a part, fit it once and save the loadout again.

Manage cars and accessory presets or share packs through **Workshop**. Clothing is in **Player → Outfit Studio**.

</details>

<details>
<summary><strong>World</strong> · Bodyguards, convoys and Mango Creator</summary>

- Open **Squad & Convoy** to deploy guards or set a waypoint for a driver. To lead a convoy, enter the lead vehicle and choose **Send Convoy**. Escorts can lose formation off-road.
- In **Mango Creator**, place props, characters and cars with **Scene Editor**. Save the scene in **Scene Library**. In detached free camera, add two or more positions to **Camera Tracks** and select **Play**.
- Change the time, set the weather or teleport to a new location.

</details>

<details>
<summary><strong>FUN</strong> · Colossus powers, meteors and Jet Gun</summary>

Choose **Become Atlas** or **Become Ember**, close the menu and face an empty parked car. Press **H** to lift it. Hold **H** again and release to throw, or use **Shift + H** to set it down.

Open [Playground](INSTALL.md#playground) for Tsunami, Extreme Traffic, Tornado and NPC Possession. Try **Meteor Shower** outdoors. **Stop All** clears falling rocks and active powers. Damage already done stays in the world. [FUN controls and limits](INSTALL.md#fun)

<p align="center">
  <img src="docs/fun.png" width="40%" alt="FUN with Atlas active and options for Meteor Shower, Jet Gun and Insanely Rapid Fire">
  <img src="docs/powers.png" width="42%" alt="Colossus Powers with keyboard and gamepad shortcuts for lifting and throwing cars">
</p>

</details>

<details>
<summary><strong>Settings</strong> · Layout, 3D previews and update alerts</summary>

- In **Move & Resize**, use the arrows to move, **PgUp / PgDn** to resize and **Tab** to snap to a corner or the center. **Enter** saves. **Backspace** cancels.
- **Appearance → 3D Previews** is on by default. Mango reads models from your game files. Allow **1 GiB** for the local cache. **Similar** means a related variant and **Concept** means an illustration.
- **Vehicle Preload** starts loading a model when you pause on a vehicle. Turn it off if browsing the list causes stuttering.
- **Updates → Release Alerts** checks GitHub once per session by default. Select **New update available** to open the release in your browser. You install updates manually.

[Layout controls](INSTALL.md#layout) · [Preview setup](INSTALL.md#vehicle-loading-and-local-previews) · [Custom galleries](docs/gallery.md) · [Update alerts](INSTALL.md#github-updates)

<p align="center">
  <img src="docs/layout.png" width="350" alt="Move and Resize with the shortcuts for moving, scaling and snapping the menu">
</p>

</details>

<details>
<summary><strong>Quick Access</strong> · Search, favorites and undo</summary>

Press **Ctrl + F** anywhere in Mango to search by the current label or the original name. Try **Invincible** or **God Mode**. Press **Ctrl + P** to pin a row. **Recent** keeps your last ten distinct actions for this session. With Favorites Wheel enabled, close the menu, hold **Alt + X**, choose a favorite with the arrows and release to run it. **Undo** works on supported settings only.

**Settings → Menu Layout** switches between **Modern** and **Classic**. Modern groups saved cars under Vehicles, gun loadouts under Weapons and saved looks under Appearance. Switch to Classic to use the previous layout. Your presets and favorites stay in place.

In **Mango Manager → Settings → Menu layout**, drag categories to reorder them, hide entries or build up to eight custom categories with up to 30 shortcuts each. Press **Save** to update the open game. You can export or import a layout file (`.mango`) from the desktop app. These files contain menu choices only. Settings always stays accessible.

**Settings → Smart Pause** lets you slow the game to 10% or nearly freeze it while you browse. The default is Off. Previews and actions may need to run at normal speed. Closing the menu restores your previous game speed.

<p align="center">
  <img src="docs/quick-access.png" width="350" alt="Quick Access with search, favorites, recent actions and profiles">
</p>

</details>

## Project

<details>
<summary><strong>Build from source</strong> · Windows x64</summary>

Install Visual Studio 2022 Build Tools with **Desktop development with C++**, a Windows SDK and the [Rust MSVC toolchain](tools/preview-materials/README.md) with Cargo on PATH. From a fresh checkout, run the build script in PowerShell.

```powershell
.\build.ps1
```

The script builds the preview helper and menu, runs offline tests and verifies the package. Find the ZIP and SHA-256 checksum in `out/`. The tests use a simulated game and cannot verify physics, performance or every in-game effect.

</details>

Made by [Lorkydey](https://heythomas.dev) · [GitHub](https://github.com/Lorkydey) · [X](https://x.com/lorkydey) · [Join Discord](https://discord.gg/SY2AdKmb6F) · [Support on Tipeee](https://tipeee.com/mangomenu)

[MIT license](LICENSE) · [Credits and third-party licenses](NOTICE.md)
