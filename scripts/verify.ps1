$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = (Resolve-Path -LiteralPath 'out\package').Path
$files = @(Get-ChildItem -LiteralPath $root -Recurse -File -Force)
$base = 'mods/MangoMenu/'
$graphite = @('themes/graphite/search.png')
foreach ($icon in 'player','vehicles','weapons','looks','world','fun','quick','manager','settings','group') {
    $graphite += "themes/graphite/$icon.png","themes/graphite/amber-$icon.png"
}
foreach ($path in $graphite) {
    if (!(Test-Path -LiteralPath (Join-Path $root ($base + $path)) -PathType Leaf)) { throw "Missing $path" }
}
if (!(Test-Path -LiteralPath (Join-Path $root 'licenses\miniz-LICENSE.txt') -PathType Leaf)) { throw 'Missing miniz notice' }
if (Test-Path -LiteralPath (Join-Path $root 'mods\MangoMenu\gallery')) { throw 'Gallery files must stay local' }
if ($files.Name -match '^meteor_.*\.png$') { throw 'Obsolete meteor overlay in package' }
foreach ($file in $files) {
    $relative = $file.FullName.Substring($root.Length+1).Replace('\','/')
    if ($relative -in @('mods/MangoMenu.asi','mods/ViceHook.dll','LICENSE','INSTALL.md','NOTICE.md')) { continue }
    if ($relative -match '^licenses/[A-Za-z0-9._-]+\.(txt|md)$') { continue }
    if ($relative -in @('mods/PhoneSDK/apps/mango_mechanic/name.txt','mods/PhoneSDK/apps/mango_mechanic/layout.json')) { continue }
    if (!$relative.StartsWith($base)) { throw "Unexpected package path $relative" }
    $asset = $relative.Substring($base.Length)
    if ($asset -ceq 'characters/cj.msk') { continue }
    if ($asset -cin @('Nextbots/README.txt','nextbot-intro.wav','physgun/physgun.mpg','physgun/CREDITS.txt','toolgun/toolgun.mpg','toolgun/CREDITS.txt')) { continue }
    if ($asset -eq 'MangoPreviewCache.exe') { continue }
    if ($asset -match '^(mango_breaker\.hlsl|banner\.png|mangologo\.png|settings\.default\.ini|(objects|locations|peds|scenarios|vehicles|vehicle_model_parts|vehicle_parts|weapons)\.txt)$') { continue }
    if ($asset -match '^themes/(mango\.ini|coast\.png|midnight_gold\.ini)$') { continue }
    if ($asset -cin $graphite) { continue }
    if ($asset -match '^(locales/[a-z]{2}-[A-Z]{2}\.ini|pricedown/metrics\.txt|(pricedown|xmas)/[A-Za-z0-9_-]+\.png)$') { continue }
    throw "Unexpected resource $asset"
}
if ((Get-FileHash -LiteralPath "$root\mods\MangoMenu\characters\cj.msk").Hash -ne '04C61415D44C023E16F24CB61FF747F583237DB047B552F587B182607E1A3626') { throw 'Incorrect CJ mesh' }
if (!(Test-Path -LiteralPath "$root\licenses\CJ-model.txt" -PathType Leaf)) { throw 'Missing CJ credit' }
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$root\mods\ViceHook.dll")).Contains('mangoSkinOverlayV1')) { throw 'Missing CJ presentation support' }
$helper=(Get-FileHash -LiteralPath "$root\mods\MangoMenu\MangoPreviewCache.exe").Hash
$pinned=[BitConverter]::ToString([IO.File]::ReadAllBytes((Resolve-Path -LiteralPath 'out\hook\preview.sha256').Path)).Replace('-','')
if ($helper -ne $pinned -or $helper -ne (Get-FileHash -LiteralPath 'out\bin\MangoPreviewCache.exe').Hash) { throw 'Incorrect preview builder' }
foreach ($notice in 'VI-SeaLevel.txt','Preview-GPL-3.0.txt','Preview-Notices.md','Preview-Dependencies.txt') {
    if (!(Test-Path -LiteralPath "$root\licenses\$notice" -PathType Leaf)) { throw "Missing $notice" }
}
if ('mango_preview_cache=1' -notin (Get-Content -LiteralPath "$root\mods\MangoMenu\settings.default.ini")) { throw 'Cache preparation is not enabled' }
foreach ($name in 'ViceHook.dll','MangoMenu.asi') {
    $prod = (Get-FileHash -LiteralPath "out\bin\$name").Hash
    if ((Get-FileHash -LiteralPath "$root\mods\$name").Hash -ne $prod) { throw "Wrong build of $name" }
}
if ((Get-FileHash -LiteralPath 'out\test\ViceHook.dll').Hash -eq (Get-FileHash -LiteralPath "$root\mods\ViceHook.dll").Hash) {
    throw 'Test bridge in the production package.'
}
foreach ($path in 'mango_breaker.hlsl','settings.default.ini','themes\coast.png','themes\mango.ini','mangologo.png','banner.png','locales\en-US.ini','locales\fr-FR.ini','vehicles.txt','weapons.txt','objects.txt') {
    if (!(Test-Path -LiteralPath "$root\mods\MangoMenu\$path" -PathType Leaf)) { throw "Missing $path" }
}
$settings = Get-Content -LiteralPath "$root\mods\MangoMenu\settings.default.ini"
foreach ($line in 'menu_key=F11','noclip_key=F4','language=en-US','mango_zoom=100','mango_vehicle_preload=1','mango_previews=1','mango_3d=1','mango_car_hack=0','favorites_wheel=0','spooner_key=0','mango_auto_update=0','update_check=1','theme_file=mango.ini') {
    if ($line -notin $settings) { throw "Unexpected defaults. Expected $line" }
}
$app = Join-Path $root 'mods\PhoneSDK\apps\mango_mechanic'
if ((Get-Content -LiteralPath "$app\name.txt" -Raw).Trim() -ne 'Mechanic') {throw 'Missing Mechanic title'}
$phone = Get-Content -LiteralPath "$app\layout.json" -Raw | ConvertFrom-Json
if ($phone.version -ne 1 -or ($phone.rows -join ',') -ne 'metric,pair,pair' -or ($phone.pages[0] -join ',') -ne 'Garage,No favorites,Prev,Next,Deliver,Park') { throw 'Unexpected PhoneSDK app layout' }
Write-Output "PASS package layout and release binaries ($($files.Count) files)"
