$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = (Resolve-Path -LiteralPath 'out\package').Path
$files = @(Get-ChildItem -LiteralPath $root -Recurse -File -Force)
$base = 'mods/MangoMenu/'
foreach ($file in $files) {
    $relative = $file.FullName.Substring($root.Length+1).Replace('\','/')
    if ($relative -in @('mods/MangoMenu.asi','mods/ViceHook.dll','LICENSE','INSTALL.md','NOTICE.md')) { continue }
    if ($relative -match '^licenses/[A-Za-z0-9._-]+\.(txt|md)$') { continue }
    if (!$relative.StartsWith($base)) { throw "Unexpected package path $relative" }
    $asset = $relative.Substring($base.Length)
    if ($asset -ceq 'MangoUpdate.exe' -and (Get-FileHash -LiteralPath $file.FullName).Hash -eq (Get-FileHash -LiteralPath 'out\bin\MangoUpdate.exe').Hash) { continue }
    if ($asset -match '^(banner\.png|mangologo\.png|settings\.ini|(locations|peds|scenarios|vehicles|vehicle_model_parts|vehicle_parts|weapons)\.txt)$') { continue }
    if ($asset -match '^themes/(mango\.ini|coast\.png|midnight_gold\.ini)$') { continue }
    if ($asset -match '^(locales/[a-z]{2}-[A-Z]{2}\.ini|pricedown/metrics\.txt|(pricedown|xmas)/[A-Za-z0-9_-]+\.png)$') { continue }
    throw "Unexpected resource $asset"
}
foreach ($name in 'ViceHook.dll','MangoMenu.asi') {
    $prod = (Get-FileHash -LiteralPath "out\bin\$name").Hash
    if ((Get-FileHash -LiteralPath "$root\mods\$name").Hash -ne $prod) { throw "Wrong build of $name" }
}
if ((Get-FileHash -LiteralPath 'out\test\ViceHook.dll').Hash -eq (Get-FileHash -LiteralPath "$root\mods\ViceHook.dll").Hash) {
    throw 'Test bridge in the production package.'
}
foreach ($path in 'MangoUpdate.exe','settings.ini','themes\coast.png','themes\mango.ini','mangologo.png','banner.png','locales\en-US.ini','vehicles.txt','weapons.txt') {
    if (!(Test-Path -LiteralPath "$root\mods\MangoMenu\$path" -PathType Leaf)) { throw "Missing $path" }
}
$settings = Get-Content -LiteralPath "$root\mods\MangoMenu\settings.ini"
foreach ($line in 'menu_key=F11','noclip_key=F4','language=en-US','mango_zoom=100','mango_vehicle_preload=1','mango_previews=1','mango_3d=1','mango_car_hack=0','mango_auto_update=1','update_check=1','theme_file=mango.ini') {
    if ($line -notin $settings) { throw "Unexpected defaults. Expected $line" }
}
Write-Output "PASS package layout and release binaries ($($files.Count) files)"
