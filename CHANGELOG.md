# Mango Menu changelog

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
