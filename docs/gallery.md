# 3D gallery

Mango includes original 3D illustrations. Supply your own optional artwork to override them while browsing. The interactive part preview uses the built-in shapes to show changes. The path segment `@studio` is reserved for these virtual models. The public ZIP does not contain game models, textures or a game archive reader.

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
