# Mango Menu changelog

## 1.1.0-beta.29

- **Mango Manager** opens on Windows or over a windowed or borderless game. Toggle Mango modules, scan your mods and review compatibility warnings.
- **Workshop** lets you build outfits, customize weapons and vehicles, and share presets as `.mango` packs. Prepare a pack on Windows and find it in game.
- **Menu layout** adds Modern and Classic navigation, saved looks with Delete, and optional Smart Pause. Use the Manager to rearrange or hide categories. [#36](https://github.com/Lorkydey/MangoMenu/issues/36)
- **Controller shortcuts** can be changed or switched off. Holding both shoulders for the item wheel no longer opens Mango. [#37](https://github.com/Lorkydey/MangoMenu/issues/37)
- **On-screen Messages** lets you silence notifications, hide control hints or turn both off. The shortcut checker flags conflicts, including F9 on Darner.
- **Library** includes optional Nextbots, Physgun & Toolgun, Chaos Roulette, Super Speed, Don't Stop Driving and the Favorites Wheel. Your pins stay saved when the wheel is off.

## 1.1.0-beta.28

- **Windows download** — The update alert names the `-win64.zip` file. The build checks that `mods/MangoMenu.asi` and every other file unpack at the expected paths with the correct contents.
- **Become CJ** — Open **FUN → Become CJ** on foot. The new skin follows your character through weapon changes. [Renderer requirements and limits](INSTALL.md#become-cj)
- **Extreme Traffic** — The speed target now reaches newly streamed traffic beyond the old nearby list on supported builds, up to 500 km/h.
- **Outfit Studio** — Preview hair, colors, nails, tattoos and clothing in one place. New Unlock All grants keep salon services local to Mango. Existing damaged saves may still need a backup.
- **Outfits** — Highlight a look to preview it on a temporary stand-in. Confirm to equip it. Back cancels the preview. The camera checks for walls and adjusts its angle in small rooms.
- **Controller** — Clearing the Favorites Wheel shortcut also turns off Alt+X. An invalid or conflicting controller binding from an older install can no longer turn the wheel on.
- **Favorites Wheel** — Off by default, on controller and keyboard. Turn it on under **Settings → Controller** or **Quick Access**. A shortcut you already picked in beta 27 keeps working. ([#32](https://github.com/Lorkydey/MangoMenu/issues/32))
- **Hotkeys** — Ctrl+G no longer opens the scene editor by accident. Turn it back on under **World → Mango Creator → Scene Editor → Ctrl+G Shortcut**. First Person has no default key any more. Pick one under **Settings → Hotkeys**.
- **Languages** — Expanded the language files, including Simplified Chinese, and translated the new menus.

## 1.1.0-beta.27

- **Controller** — L1 + R1 and LB + RB work for masks again. The Favorites Wheel is optional under **Settings → Hotkeys**. Alt+X still works.
- **French** — Switch to Français in Settings and see the menu change immediately. The plugin also includes the translations for partial upgrades.
- **Startup** — Mango warns you if it detects a conflicting menu in the same session.
- **Tsunami** — Cross Map sends the crest inland. Flood Streets covers the full water grid on supported builds. The continuous 3D breaker still requires a compatible custom renderer.

## 1.1.0-beta.26

* **FUN → Playground** brings Tsunami, Extreme Traffic, Tornado and NPC Possession. Use **Restore Ocean** to reset the flood or **Stop All** to end active effects.
* Go on patrol with **LSPDFR**. Pick a district, call in a partner and make traffic stops.
* **Mango Community** lets you browse packs and share builds. Create a timed run under **FUN → Challenges**.
* Open the menu on Windows with **RB / R1 + D-pad Left**. Change the shortcut in **Settings → Hotkeys**.
* Added 25 Windows launcher profiles, including one generic fallback. A profile handles paths and hotkeys. In-game support depends on the runtime.
* Improved rapid fire, heavy weapon categories, the startup animation and garage recovery.

Tsunami uses native water and foam. The continuous 3D crest requires a separate custom renderer. See [Playground](INSTALL.md#playground).

## 1.1.0-beta.25

* Added **FUN → Insanely Rapid Fire**. Hold the trigger for full auto, unlimited ammo and no reload. Turning it off preserves your manual ammo settings. Extra rounds use the equipped gun with fixed damage and a lower fire rate for heavy weapons.
* Extended **No Trackers** to Mango spawns including service and convoy vehicles. Mango checks for late trackers and skips them when restoring saved cars.
* Fixed secondary weapons losing their saved attachments when switching back to the primary gun. Mango checks the parts again after holstering.
* Added hairstyle previews and per-character choices. Improved tattoo selection and the checks that **Unlock All** performs before changing inventory.
* Added background preparation of vehicle previews and materials from local game files. Reopening cached vehicles is faster.
* Moved default settings into a separate template to preserve personal preferences during updates.
* Added a lower-left **Mango Menu loaded** animation with sound as story mode starts. Automatic update notices stay on the F11 home screen.

## 1.1.0-beta.24

* Fixed a case where **Equip** restored a saved gun without its attachments. Mango now separates fixed components from fitted accessories when saving and restoring a loadout.
* Vehicle previews now size each tyre by its width and diameter. Bikes have slimmer tyres, the Dump has its wheels again, and the Rhino no longer has road tyres over its tracks.
* Updated paint, glass and metal reflections as you rotate a vehicle. Trucks with paired wheels now show the inner tyres too.
* Added support for an optional local first-view cache. The standard ZIP renders directly from your own game files. It contains no pre-rendered vehicles or game textures.

## 1.1.0-beta.23

* Added **Donate** and **Join Discord** to **F11 → Made by Lorkydey**. One opens the [Mango Menu Tipeee page](https://tipeee.com/mangomenu), the other opens the [Discord invite](https://discord.gg/SY2AdKmb6F).
* Added keyboard and controller hints for both links. Holding the button won't open a stack of tabs.

## 1.1.0-beta.22

* Fixed a startup conflict that could leave F11 unresponsive when running multiple menus ([#15](https://github.com/Lorkydey/MangoMenu/issues/15)). Mango now checks for duplicate copies of itself only.
* Fixed **Save As Loadout** losing fitted attachments. The builder keeps explicit workshop edits and reads parts on the other selected guns you carry.
* **Equip** and the **Right** shortcut restore saved parts on supported holstered guns. Overwriting a loadout keeps the previous setup if the gun cannot be read. Older saves missing attachments need to be saved again with the parts fitted.

## 1.1.0-beta.21

* Fixed a case where **Apply** added a weapon to the wheel but failed to fit its accessories. Mango now checks the active character’s locker and can identify a holstered weapon even when the game reports empty hands.
* Added a second draw attempt after fitting if the character is still unarmed. The confirmation distinguishes an equipped weapon from a verified fit in inventory.
* Filtered out preview models with no known attachment slot unless the game reports them as compatible. Added checks for busy inventory transactions and ambiguous copies.
* Added offline tests for the AdB PD-90 with three parts, the AdB FRA, duplicate weapons and repeated applications.

## 1.1.0-beta.20

* Moved **Full Perf Upgrade** directly below **Instant Repair** in Vehicles. It chooses the highest verified mechanical upgrades from the current kit, skips unranked parts and leaves the vehicle’s appearance alone.
* Separated **Rims** and **Factory Rims**. Removed the wheel-hiding option from the list and added checks for rejected or cancelled previews.
* Shortened the weapon workbench shortcut to **Weapons → Modify**. When Mango accepts **Apply**, F11 closes and fitting continues in the background. Mango checks the carried weapon’s inventory slots when the game returns an incomplete parts list.
* Smoothed weapon rotation with drag inertia and a steady camera distance. The scroll wheel controls zoom.
* Extended **Unlock All** to the active character’s wardrobe and weapon locker. Progress distinguishes requests from confirmed inventory changes. **Mango Only** remains available for local cosmetic access.

[Installation and upgrade instructions](INSTALL.md) · [Workshop controls](INSTALL.md#workshops) · [Unlock All limits](INSTALL.md#unlock-all)
