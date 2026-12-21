# Offline material builder

This library belongs to the standalone Mango preview preparation tool. It reads the local game's build 1.0.2.1 materials and writes one temporary `MMAT1021` file. No textures, game archives or player data are part of the source or the download. The runtime decoder is built into the standalone tool.

## Building on Windows x64

Use the MSVC Rust toolchain and Visual Studio C++ Build Tools. Run these commands from this directory. The first Cargo build fetches the dependencies pinned in `Cargo.lock`. The built tool needs no network access.

```powershell
$env:RUSTFLAGS = '-C target-feature=+crt-static'
cargo build --locked --release
cargo test --locked --release
```

The build imports byte ranges from `../../src/mango_catalog.inc` and `../../src/mango_high.inc`. Build the standalone tool with `/MT /OPT:REF /OPT:ICF` and link `target/release/mango_preview_materials.lib`, `kernel32.lib`, `synchronization.lib`, `ntdll.lib`, `userenv.lib`, `ws2_32.lib` and `dbghelp.lib`.

```cpp
extern "C" int mango_build_materials(const wchar_t* gameDir, const wchar_t* outputFile);
```

Pass a game directory and a fresh temporary filename as NUL-terminated UTF-16 paths. Each invocation uses a two-thread pool. The builder checks that all 5,321 slots and 1,302 pages resolved before writing the header. The caller handles validation and final placement. Only publish the temporary file on return code 0.

| Result | Meaning |
| --- | --- |
| 0 | All material pages were written |
| 1 | Invalid path argument |
| 2 | Target already exists |
| 3 | Worker pool unavailable |
| 4 | Incompatible or missing data, damaged files or I/O failure |
| 5 | Internal error caught at the library boundary |

## Source and notices

Copyright © 2026 Lorkydey. This standalone builder component is licensed under the [GNU General Public License, version 3 only](LICENSE).

The decoder uses [SixNG Core](https://github.com/holdmysocks/SixNG/tree/e78164c64b51d4f181111f82b998549ff60f6aae/crates/sixng-core) at revision `e78164c64b51d4f181111f82b998549ff60f6aae`, compiled without its optional audio feature. Its upstream notices are preserved in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The exact dependency revisions are in [Cargo.lock](Cargo.lock).

When distributing the standalone tool, provide its corresponding source and build scripts, the dependency sources, and the applicable licenses alongside the matching binary. Local preview caches stay on the player's machine.
