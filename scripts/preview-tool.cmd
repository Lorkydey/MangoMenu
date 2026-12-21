@echo off
setlocal
rem Offline builder, separate from the two runtime modules. Build before the
rem hook so it can check the exact companion binary before starting it.
if not defined CARGO_TARGET_DIR set "CARGO_TARGET_DIR=%CD%\out\rust"
if not defined CARGO_ENCODED_RUSTFLAGS set "RUSTFLAGS=-C target-feature=+crt-static"
set "CFG="
if defined MANGO_CARGO_CONFIG set CFG=--offline --config "%MANGO_CARGO_CONFIG%"
cargo build --locked --release --manifest-path tools\preview-materials\Cargo.toml %CFG% 2>&1 || exit /b 1
cargo test --locked --release --manifest-path tools\preview-materials\Cargo.toml %CFG% 2>&1 || exit /b 1
rc /nologo /d MANGO_PREVIEW_TOOL /I art /fo out\obj\studio.res art\flight.rc || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /utf-8 /bigobj /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DMANGO_PREVIEW_TOOL /Isrc /Ithird_party\menu-sdk /Foout\hook-tool.obj /Feout\bin\MangoPreviewCache.exe scripts\vehicle_views.cpp out\hook\miniz_tinfl.obj out\obj\studio.res "%CARGO_TARGET_DIR%\release\mango_preview_materials.lib" /link /OPT:REF /OPT:ICF kernel32.lib synchronization.lib ntdll.lib userenv.lib ws2_32.lib dbghelp.lib shell32.lib windowscodecs.lib ole32.lib advapi32.lib bcrypt.lib || exit /b 1
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $s=[Security.Cryptography.SHA256]::Create(); [IO.File]::WriteAllBytes('out\hook\preview.sha256',$s.ComputeHash([IO.File]::ReadAllBytes('out\bin\MangoPreviewCache.exe')))" || exit /b 1
exit /b 0
