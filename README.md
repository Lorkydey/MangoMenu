<h1 align="center">
  <img src="resources/mangologo.png" width="54" alt="">
  <img src="resources/banner.png" width="210" alt="Mango Menu">
</h1>

<p align="center">
  <strong>Mango Menu</strong> for GTA VI · Offline story mode · Windows x64<br>
  <img src="https://komarev.com/ghpvc/?username=Lorkydey-MangoMenu&amp;label=Views&amp;base=76000&amp;abbreviated=true&amp;color=0e75b6&amp;style=for-the-badge" alt="Mango Menu views with a custom 76,000 starting value" title="76,000 starting value plus README badge loads">
  <a href="https://github.com/Lorkydey/MangoMenu/releases"><img src="https://img.shields.io/github/downloads/Lorkydey/MangoMenu/total?style=for-the-badge&amp;label=Downloads&amp;logo=github&amp;logoColor=white&amp;color=2ea44f" alt="Total downloads across all Mango Menu releases"></a>
  <a href="https://discord.gg/SY2AdKmb6F"><img src="https://img.shields.io/badge/Discord-Join-5865F2?style=for-the-badge&amp;logo=discord&amp;logoColor=white" alt="Join the Mango Menu Discord"></a>
  <a href="https://tipeee.com/mangomenu"><img src="https://img.shields.io/badge/Tipeee-Donate-E30D24?style=for-the-badge&amp;logo=githubsponsors&amp;logoColor=white" alt="Donate to Mango Menu on Tipeee"></a>
</p>

<p align="center">
  <a href="https://github.com/Lorkydey/MangoMenu/releases/download/v1.1.0-beta.26/MangoMenu-1.1.0-beta.26-win64.zip"><strong>Download beta 26 (ZIP)</strong></a> ·
  <a href="INSTALL.md">Install</a> ·
  <a href="INSTALL.md#upgrading-from-an-earlier-beta">Upgrade</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <img src="docs/home.png" width="29%" alt="Mango Menu home with all eight sections, including Loadouts and Quick Access">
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
2. Extract the Windows ZIP from [GitHub Releases](https://github.com/Lorkydey/MangoMenu/releases). Copy the **contents** of its `mods` folder into your launcher’s active `mods` folder. Keep only one copy each of `ViceHook.dll` and `MangoMenu.asi`.
3. Start story mode and press **F11** (**F4** on SHADDER) once you control your character.

**Upgrading?** Replace both files from the same ZIP and merge the `MangoMenu` folder, including `MangoPreviewCache.exe`. Keep your `settings.ini`, loadouts, presets, gallery and scenes. [Upgrade guide](INSTALL.md#upgrading-from-an-earlier-beta)

**If the menu stays closed**, check for `plugin MangoMenu.asi loaded` in `mods/ViceHook.log` and look for another mod using F11. [Troubleshooting and removal](INSTALL.md#troubleshooting-and-removal)

</details>

<details>
<summary><strong>What’s new in beta 26</strong> · Playground, patrols and controller support</summary>

- **FUN → Playground*- brings Tsunami, Extreme Traffic, Tornado and NPC Possession. Use **Restore Ocean*- to reset the flood or **Stop All*- to end active effects.
- Go on patrol with **LSPDFR**. Pick a district, call in a partner and make traffic stops.
- **Mango Community*- lets you browse packs and share builds. Create a timed run under **FUN → Challenges**.
- Open the menu on Windows with **RB / R1 + D-pad Left**. Change the shortcut in **Settings → Hotkeys**.
- Added 25 Windows launcher profiles, including one generic fallback. A profile handles paths and hotkeys. In-game support depends on the runtime.
- Improved rapid fire, heavy weapon categories, the startup animation and garage recovery.

[Playground and water rendering](INSTALL.md#playground) · [Beta 26 release notes](https://github.com/Lorkydey/MangoMenu/releases/tag/v1.1.0-beta.26) · [Full changelog](CHANGELOG.md)

</details>

## Explore the menu

<kbd>F11</kbd>&nbsp;Open/close · <kbd>↑</kbd>&nbsp;<kbd>↓</kbd>&nbsp;Browse · <kbd>←</kbd>&nbsp;<kbd>→</kbd>&nbsp;Adjust · <kbd>Enter</kbd>&nbsp;Select · <kbd>Backspace</kbd>&nbsp;Back

<details>
<summary><strong>Player</strong> · Flight, Focus, physique and outfits</summary>

- Press **F4** to fly. Land before switching flight off. [Flight controls](INSTALL.md#controls)
- In **Focus Max**, press **Enter** to refill once or **Right** for automatic refills.
- Use **Physique** to adjust strength, muscle and body fat. **Player Care** clears dirt and sweat and restores stamina. [Restore your original build](INSTALL.md#physique)
- Choose one of seven looks in **Outfits**. **Unlock All** requests eligible cosmetics and weapons for the active character. Some rewards still require challenges. [Unlock options and limits](INSTALL.md#unlock-all)

<p align="center">
  <img src="docs/physique.png" width="41%" alt="Jason's physique editor with strength, muscle and body fat controls">
  <img src="docs/outfits.png" width="41%" alt="Outfits with Unlock All, seven presets, Outfit Studio and Restore Outfit">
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
<summary><strong>Loadouts</strong> · Cars, guns and Outfit Studio</summary>

Use **Loadouts → Guns → Build a Loadout → Save As Loadout** to save the fitted parts on the guns you carry. Choose **Equip** to restore them. If an older loadout is missing a part, fit it once and save the loadout again.

Manage cars and accessory presets, save looks in **Outfit Studio** or share packs through **Workshop**.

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

With Mango open, press **Ctrl + F** to search and **Ctrl + P** to pin an action. Close the menu, hold **Alt + X**, choose a favorite with the arrows and release to run it. **Undo** works on supported settings only.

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
