@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call "%MANGO_VCVARS%" >nul || exit /b 1
set "TEMP=%CD%\out\obj"
set "TMP=%TEMP%"
set "CFLAGS=/nologo /O2 /MT /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Ithird_party\minhook\include /MP4 /c /Foout\hook\"
set "MIN=third_party\minhook\src"
cl %CFLAGS% /DMINIZ_NO_ARCHIVE_APIS /DMINIZ_NO_DEFLATE_APIS /DMINIZ_NO_ZLIB_APIS third_party\miniz\miniz_tinfl.c || exit /b 1
cl %CFLAGS% %MIN%\buffer.c %MIN%\hook.c %MIN%\trampoline.c %MIN%\hde\hde64.c || exit /b 1
call scripts\preview-tool.cmd || exit /b 1
cl %CFLAGS% /std:c++17 /EHa third_party\vicehook\src\*.cpp || exit /b 1
rc /nologo /d MANGO_PREVIEW_DIGEST /I art /I out\hook /fo out\hook\flight.res art\flight.rc || exit /b 1
link /nologo /DLL out\hook\*.obj out\hook\flight.res psapi.lib user32.lib gdi32.lib ole32.lib advapi32.lib shell32.lib /OUT:out\bin\ViceHook.dll /IMPLIB:out\hook\ViceHook.lib || exit /b 1

set "CXX=/nologo /O2 /MT /std:c++17 /EHsc /utf-8 /bigobj /W3 /D_CRT_SECURE_NO_WARNINGS /Ithird_party\menu-sdk /Isrc"
cl %CXX% /MP4 /Foout\obj\ /c src\*.cpp || exit /b 1
rc /nologo /fo out\obj\menu_locales.res art\menu_locales.rc || exit /b 1
link /nologo /DLL out\obj\*.obj out\obj\menu_locales.res out\hook\ViceHook.lib user32.lib gdi32.lib /OUT:out\bin\MangoMenu.asi || exit /b 1

cl %CXX% /Foout\test\ /Feout\test\release-feed-test.exe tests\release_feed.cpp out\obj\release_feed.obj || exit /b 1
out\test\release-feed-test.exe || exit /b 1
cl %CXX% /Foout\test\ /Feout\test\cj-scene-test.exe tests\cj_scene.cpp || exit /b 1
out\test\cj-scene-test.exe resources || exit /b 1
for %%i in (body input render) do (
    cl %CXX% /Foout\test\ /Feout\test\phys-%%i.exe tests\phys_%%i.cpp || exit /b 1
    out\test\phys-%%i.exe || exit /b 1
)
cl %CXX% /Foout\test\ /Feout\test\tool-props-test.exe tests\tool_props.cpp || exit /b 1
out\test\tool-props-test.exe || exit /b 1
for %%i in (profiles audio chase draw) do (
    cl %CXX% /Foout\test\ /Feout\test\next-%%i.exe tests\next_%%i.cpp || exit /b 1
    out\test\next-%%i.exe || exit /b 1
)
for %%i in (rider street hud deck) do (
    cl %CXX% /Foout\test\ /Feout\test\chaos-%%i.exe tests\chaos_%%i.cpp || exit /b 1
    out\test\chaos-%%i.exe || exit /b 1
)
cl %CXX% /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Foout\test\ /Feout\test\game-paths-test.exe tests\game_paths.cpp || exit /b 1
out\test\game-paths-test.exe || exit /b 1
cl %CXX% /Foout\test\ /Feout\test\gamekit.exe tests\gamekit.cpp || exit /b 1
out\test\gamekit.exe || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /utf-8 /W4 /Itests\tracker_stubs /Foout\test\ /Feout\test\trackers-test.exe tests\trackers.cpp || exit /b 1
out\test\trackers-test.exe || exit /b 1
cl %CXX% /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Foout\test\ /Feout\test\gallery-test.exe tests\gallery.cpp out\hook\miniz_tinfl.obj shell32.lib || exit /b 1
out\test\gallery-test.exe || exit /b 1
cl /nologo /O2 /MT /std:c++17 /utf-8 /EHa /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Foout\test\ /Feout\test\preview-cache-test.exe tests\preview_cache.cpp out\hook\flight.res out\hook\miniz_tinfl.obj shell32.lib user32.lib gdi32.lib ole32.lib || exit /b 1
out\test\preview-cache-test.exe || exit /b 1

rem The test DLL has no access to the game. Keep it outside the production package.
cl /nologo /O2 /MT /std:c++17 /utf-8 /EHa /DNOMINMAX /DWIN32_LEAN_AND_MEAN /LD /Foout\test\ tests\bridge.cpp /link out\hook\flight.res out\hook\miniz_tinfl.obj shell32.lib user32.lib gdi32.lib ole32.lib /OUT:out\test\ViceHook.dll /IMPLIB:out\test\ViceHook.lib || exit /b 1
cl %CXX% /Foout\test\ /c tests\menu.cpp || exit /b 1
rem Use the offline slot list only for the test executable.
cl %CXX% /DMANGO_SIM_VEHICLES /Foout\test\ /c src\vehmods.cpp || exit /b 1
rem Simulated appearance data for the offline fitting-room tests only.
cl %CXX% /DMANGO_SIM_WARDROBE /Foout\test\ /c src\metaped.cpp || exit /b 1
rem Route inventory grants through the offline bridge only in the simulator.
cl %CXX% /DgiveItemRaw=offlineUnusedGive /Foout\test\ /c src\spawn.cpp || exit /b 1
cl %CXX% /DaddStorageItem=offlineUnusedAddStorageItem /DslotOwners=offlineUnusedSlotOwners /DaddItemTo=offlineUnusedAddItemTo /DaddItemAt=offlineUnusedAddItemAt /Foout\test\ /c src\wallet.cpp || exit /b 1
pushd out\obj
rem Simulate the release feed and the browser in menu tests.
dir /B *.obj | findstr /V /I /L /X "main.obj release_feed.obj vehmods.obj metaped.obj spawn.obj wallet.obj" >..\test\objects.txt
link /nologo @..\test\objects.txt menu_locales.res ..\test\menu.obj ..\test\vehmods.obj ..\test\metaped.obj ..\test\spawn.obj ..\test\wallet.obj ..\test\ViceHook.lib user32.lib gdi32.lib ole32.lib /OUT:..\test\vodka-menu-test.exe || exit /b 1
popd
exit /b 0
