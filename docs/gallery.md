# 3D gallery

The viewer reads geometry on demand from the player's own build 1.0.2.1. It checks the archive sizes and signatures and reads only the indexed blocks for the current model. It assembles separate components at their attachment points, then renders a studio view with its own materials. It never writes game models to disk. The ZIP contains no game geometry or textures.

The index covers 327 vehicles and 125 inventory entries. Of these inventory entries, 19 use a related model marked **Similar**. The interactive accessory mock-ups and fallback illustrations use **Concept**. The supported game model takes priority over a custom .m3d while browsing. The virtual paths `@studio` and `@game` are reserved.

Mango checks the launcher's explicit title or folder first, including `--game-dir`, `--game-path`, `--game` and `--title`. Then it tries `MANGO_GAME_DIR`, the matching host's game directory variables and local folders near the plugin, runtime and working directory. It requires both `levels.rpf` and `data.rpf` in the same folder and validates them before use. The search stops after four parents and skips network shares and reparse points. When no compatible pair is found, the built-in illustrations and custom gallery remain available.

After building from source, run `out\test\gallery-test.exe --installed` with `MANGO_GAME_DIR` pointing to the game directory. The same test accepts `--installed --game-dir "D:\Games\Example"`. It reads every selection and checks four fresh overlay models at two angles without exporting meshes. The regular build checks a synthetic triangle and the complete index without requiring an installation.

## First launch

The standalone `MangoPreviewCache.exe` builds material pages from the player's local installation and renders each standard vehicle angle once. Mango checks that the helper matches the installed hook before starting it. Both files are checked in a staging directory and the index is promoted last. Existing compatible caches in the game's `Mango Menu/Cache` directory are reused. The new cache lives under `mods/MangoMenu/cache/previews-v2`.

The first angle comes from the cache for 327 vehicles and 17 categories. Each image is verified before display. The menu still renders the model for changes to paint, position or scale. The surface maps apply to models with supported UVs. [First launch, manual preparation and opt-out](../INSTALL.md#vehicle-loading-and-local-previews).

## Create a preview

Use your own artwork. Sample its surface as a point cloud with normals and vertex colors. Use metres, Y up. For the counter, lay the object flat on the XZ plane with its longest axis along X. Each nonempty line of the text file contains nine or ten whitespace-separated numbers.

```text
# x y z  nx ny nz  red green blue  gloss
0.0 0.1 0.0  0 1 0  211 133 72  64
```

XYZ is the position. The next three values give the outward normal. RGB and optional gloss are integers from 0 to 255. Aim for about 600 samples across the longest dimension with evenly spaced coverage. The converter requires a nonzero span on each axis. It accepts up to 1.9 million samples. Use Python 3.9 or newer.

```powershell
python scripts/pack_preview.py hangar model.xyz gallery/3d/cars/example.m3d
python scripts/pack_preview.py counter object.xyz gallery/3d/items/1234ABCD.m3d
```

Copy your gallery directory into mods/MangoMenu. Vehicle names use lowercase, inventory keys use eight uppercase hexadecimal digits. Category covers go in gallery/3d/groups with the same stems as the PNG gallery. Restart the game to load added or replaced files.

## View and compare

Enable Previews and 3D Previews in Settings → Appearance. PgUp and PgDn rotate in 10° steps. Tab cycles normal view, two closer views and Compare. The aircraft camera uses perspective and keeps its distance during rotation. Aircraft measuring at least 26 m along any axis use the larger hangar. The background stays fixed as you rotate the model.

Compare uses the same camera and large hangar for every aircraft. At the centre of the floor, the frame spans 100 m. Move between rows to compare sizes at the same angle. The counter spans 4 m in Compare.

Mango projects the surface samples with depth testing, lighting and shadows locally. Only the current model is kept in memory. Previous views share the gallery bitmap budget. A missing or malformed file falls back to the existing PNG lookup. No gallery files are requested from GitHub.
