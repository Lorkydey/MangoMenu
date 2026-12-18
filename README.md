<p align="center">
  <img src="resources/mangologo.png" width="78" alt="">
  <img src="resources/banner.png" width="300" alt="Mango Menu">
</p>

<h1 align="center">Mango Menu</h1>

<p align="center">
  A compact offline story mode menu for GTA VI on Windows.<br>
  <a href="https://github.com/Lorkydey/MangoMenu/releases"><b>Download the Windows beta</b></a> ·
  <a href="INSTALL.md">Installation</a> ·
  <a href="NOTICE.md">Credits</a>
</p>

**Compatibility** · GTA VI Xbox Series build **1.0.2.1** running under **VODKA** with native mods enabled. Windows x64 only. You need your own game and runtime. This is an experimental, unofficial menu for single-player use.

<p align="center">
  <img src="docs/home.png" width="44%" alt="Mango home showing the six sections and live stats">
  <img src="docs/player.png" width="44%" alt="Player shortcuts with flight, health, Focus Max and money controls">
</p>

*Screenshots from the offline test harness. The example stats are simulated.*

## Start here

Back up your story saves before trying the beta. From the [release page](https://github.com/Lorkydey/MangoMenu/releases), download the newest **MangoMenu-…-win64.zip**. Extract it and copy the contents of its `mods` folder into VODKA’s `mods` folder with the game closed. Avoid duplicate ViceHook installations. [Full instructions and removal](INSTALL.md).

Press **F11** in story mode. Navigate with the arrows, select with **Enter**, go back with **Backspace**, and toggle flight with **F4**.

| Page | Controls |
| --- | --- |
| Player | Health, armor, flight, physique, strength, stamina, wanted level, money and character profiles |
| Vehicles | Model search, spawning, part previews, repairs and favorites |
| Weapons | Inventory, ammo, loadouts, presets and Mod All Weapons |
| World | Time, weather, teleportation and free camera |
| FUN | Jet Gun, meteor strikes, Colossus, traffic tricks and shockwaves |
| Settings | Appearance, controls and detailed help |

**FUN** lets you combine powers for one session. Fire jets, call down meteors, try Jade or Ember and send traffic spinning. Use **Stop All** to end the effects. [Controls and limits](INSTALL.md#fun).

<p align="center">
  <img src="docs/fun.png" width="370" alt="FUN in the offline simulator with Meteor Shower, Jet Gun and Jade enabled">
</p>

**Player → Focus Max** refills the current meter. Press **Right** to toggle automatic refills.

**Player → Physique** edits the active story character. Change strength, muscle and body fat independently. Try five builds or fine-tune six areas. [How to restore your original settings](INSTALL.md#physique).

<p align="center">
  <img src="docs/physique.png" width="370" alt="Player physique editor in the offline simulator with separate strength, muscle and body fat controls">
</p>

**Player → Outfits → Unlock All** opens clothing, accessories, tattoos and beauty options for your active character. Choose a category or everything. [See how game ownership and local Mango access work](INSTALL.md#unlock-all).

<p align="center">
  <img src="docs/unlock-all.png" width="370" alt="Jason's wardrobe unlock options and category counts in the offline simulator">
</p>

**Player → Outfits** has seven presets for both story characters and a session restore button. **Player Care** offers instant cleanup, automatic dirt and sweat removal, dry clothes, facial idle reset and stamina.

**Vehicles → Spawn Vehicle** includes an A–Z search, 23 aircraft and a Special Builds page for 60 additional kit presets. Press **Right** on a model for all of its versions.

**Vehicles → Favorite Vehicles** saves your current build. Choose **Modify in Store** to preview and fit parts. Mango remembers confirmed shop changes on that exact vehicle. Press **Right** on a version in the spawner to bookmark it before spawning.

**Weapons → Modify in Store** opens the workbench. Select parts, use **Apply & Inspect** to equip the result, then **Save As...** or **Add to Favorites**. Use **Right** on a saved preset to edit it. [Store controls and persistence](INSTALL.md#modify-in-store).

<p align="center">
  <img src="docs/garage.png" width="48%" alt="Modify in Store showing a painted vehicle and favorite controls">
  <img src="docs/workbench.png" width="48%" alt="The accessory workbench with two parts selected">
</p>

*Offline shop previews with simulated parts. Concept models illustrate a family. Inspect your actual build in game.*

**Weapons → Mod All Weapons** copies a setup to compatible guns. Choose a favorite or use **Copy to All** at the workbench. Highlight each gun to check compatibility. Press **Enter** to include or exclude it, or **Right** to select equivalent parts. [Fit modes, Auto-Fit and undo](INSTALL.md#mod-all-weapons).

<p align="center">
  <img src="docs/mod-all.png" width="92%" alt="Mod All Weapons preview showing one compatible part and one unmatched optic in the offline simulator">
</p>

**Vehicles → Car Hack** automates access to the car you enter or spawn before Chapter 3. Turn it on with Enter. The [shared switch](INSTALL.md#car-hack) replaces Auto Unlock and No Key Needed. It starts off in the public build.

**Settings → Move & Resize** lets you reposition the menu with the arrow keys, scale it from 75% to 150% with PgUp / PgDn, or press Tab to snap it to the corners and center. Enter saves and Backspace cancels. **Vehicle Preload** starts loading a single model when you pause on a vehicle.

<p align="center">
  <img src="docs/layout.png" width="370" alt="Mango Move and Resize editor with keyboard controls">
</p>

**Settings → Updates** checks releases from [Lorkydey/MangoMenu](https://github.com/Lorkydey/MangoMenu/releases). Use **Check Now** for a one-time check. Mango checks at startup and installs verified updates on exit by default. You can turn either option off in Settings → Updates. The updater verifies the release ZIP against GitHub's SHA-256 digest and keeps a backup of both plugins. [Update and recovery instructions](INSTALL.md#github-updates).

**Previews** and **3D Previews** are on by default in **Settings → Appearance**. Mango includes original 3D illustrations in the plugins. A **Concept** label identifies a representative design. Your local gallery takes priority when browsing. Rotate with **PgUp / PgDn** and cycle three zoom levels and a fixed comparison scale with **Tab**. [Prepare your own 3D gallery](docs/gallery.md).

The public build supports optional local PNG previews. If you have your own artwork, use `mods/MangoMenu/gallery/cars/<model>.png` for vehicles or `mods/MangoMenu/gallery/items/<8-digit-hash>.png` for inventory. Use lowercase model names, uppercase hex hashes and 480 × 264 or 960 × 528 transparent cutouts for studio lighting. [HD overrides and upgrade instructions](INSTALL.md) cover finished artwork and the files to replace. No gameplay images are bundled or fetched.

## Build from source

On Windows x64, install Visual Studio 2022 Build Tools with **Desktop development with C++** and a Windows SDK. The update helper builds with the Windows .NET Framework 4.8 compiler. Open PowerShell in a fresh checkout and run the build script.

```powershell
.\build.ps1
```

The script compiles the menu and ViceHook, tests navigation and callbacks against a simulated game, and checks the package contents. It creates a ZIP and SHA-256 checksum under `out/`. The suite runs without game files. It does not validate game physics, frame rate or every in-game effect.

The repository includes the required C++ sources and SDK headers. [Third-party notices and pinned revisions](NOTICE.md) explain the origins of the code. The ZIP is a portable plugin package. It does not include VODKA or any machine-specific launcher.

## Credits

Made by [Lorkydey](https://heythomas.dev) · [GitHub](https://github.com/Lorkydey) · [X](https://x.com/lorkydey)

Adapted from [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit and contributors, with [ViceHook](https://github.com/ACDevkit/vicehook) and [MinHook](https://github.com/TsudaKageyu/minhook). [MIT license](LICENSE) for the code, subject to the included third-party licenses.
