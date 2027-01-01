# Windows x64, Windows PowerShell 5.1. Build from the project, never a user's mods tree.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Work,
    [string]$CorePath,
    [string]$ProfilePath
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression
$project = (Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
[void][IO.Directory]::CreateDirectory($Work)
$Work = (Resolve-Path -LiteralPath $Work).Path

# Bind the 3D overlay and preview reader as one verified pair. Older local
# builds do not export the character/tool renderer needed by stock runtimes.
# Its launch scripts require the exact matching local ViceHook build.
$payload = [ordered]@{}
$notices = [ordered]@{}
$pins = @{}
$payload['MangoMenu.asi'] = "$project\out\bin\MangoMenu.asi"
if ($CorePath) { $payload['MangoMenu.asi'] = (Resolve-Path -LiteralPath $CorePath).Path }
if ($ProfilePath) {
    $sourceMods = Join-Path (Resolve-Path -LiteralPath $ProfilePath).Path 'mods'
    $payload['ViceHook.dll'] = "$sourceMods\ViceHook.dll"
    $payload['MangoMenu/MangoPreviewCache.exe'] = "$sourceMods\MangoMenu\MangoPreviewCache.exe"
    $pins['ViceHook.dll'] = '6F7B58AE1D8C86452ECD67B2B251235DBD07D44E14CB056B1AE375728A8CF761'
    $pins['MangoMenu/MangoPreviewCache.exe'] = 'A65CD9C439EB2478DE481F2B4DAFAFAE3E44BA52BB2772D0AC60E3B4002A5C3D'
    if ((Get-FileHash -LiteralPath $payload['ViceHook.dll']).Hash -eq '3B78235D4BEEB2E7441722207BD7EA993B7319E9CD1DC48DC9696911BE692BFB') {
        $payload['ViceHook.dll'] = "$project\out\bin\ViceHook.dll"
        $payload['MangoMenu/MangoPreviewCache.exe'] = "$project\out\bin\MangoPreviewCache.exe"
    }
} else {
    $payload['ViceHook.dll'] = "$project\out\bin\ViceHook.dll"
    $payload['MangoMenu/MangoPreviewCache.exe'] = "$project\out\bin\MangoPreviewCache.exe"
}

# Stick to the public file layout. Never include player settings, workshop installs,
# saves, journals, gallery entries or build caches. Only include the pinned CJ asset.
$payload['MangoMenu/characters/cj.msk'] = "$project\resources\characters\cj.msk"
$pins['MangoMenu/characters/cj.msk'] = '04C61415D44C023E16F24CB61FF747F583237DB047B552F587B182607E1A3626'
$payload['MangoMenu/nextbot-intro.wav'] = "$project\art\startup.wav"
$payload['MangoMenu/mango_breaker.hlsl'] = "$project\src\mango_breaker.hlsl"
foreach ($path in @(
    'banner.png','mangologo.png','settings.default.ini','locations.txt','objects.txt',
    'peds.txt','scenarios.txt','vehicles.txt','vehicle_model_parts.txt','vehicle_parts.txt',
    'weapons.txt','themes/coast.png','themes/mango.ini','themes/midnight_gold.ini',
    'themes/graphite/search.png','pricedown/metrics.txt','Nextbots/README.txt'
)) {
    $payload["MangoMenu/$path"] = "$project\resources\$path"
}
foreach ($icon in 'player','vehicles','weapons','looks','world','fun','quick','manager','settings','group') {
    foreach ($name in "$icon.png","amber-$icon.png") {
        $payload["MangoMenu/themes/graphite/$name"] = "$project\resources\themes\graphite\$name"
    }
}
foreach ($lang in 'de-DE','en-US','es-MX','fr-FR','pt-BR','ru-RU','tr-TR','zh-CN') {
    $payload["MangoMenu/locales/$lang.ini"] = "$project\resources\locales\$lang.ini"
}
foreach ($folder in 'pricedown','xmas') {
    $pattern = if ($folder -eq 'pricedown') { '^[gw]_[0-9]{3}\.png$' } else {
        '^(bokeh_(gold|green|red)|bulb_(blue|gold|green|red|white)|dot|flake_[0-3]|glow_(blue|gold|green|red|white)|holly_(left|right)|snowcap|star|stripe)\.png$'
    }
    $files = @(Get-ChildItem -LiteralPath "$project\resources\$folder" -File -Filter '*.png' |
        Where-Object { $_.Name -cmatch $pattern } | Sort-Object Name)
    if ($files.Count -eq 0) { throw "Missing $folder images" }
    foreach ($file in $files) { $payload["MangoMenu/$folder/$($file.Name)"] = $file.FullName }
}
foreach ($path in 'layout.json','name.txt') {
    $payload["PhoneSDK/apps/mango_mechanic/$path"] = "$project\phone\apps\mango_mechanic\$path"
}

foreach ($path in 'LICENSE','NOTICE.md','INSTALL.md') { $notices[$path] = "$project\$path" }
foreach ($file in Get-ChildItem -LiteralPath "$project\licenses" -File | Sort-Object Name) {
    if ($file.Name -cmatch '^[A-Za-z0-9._-]+\.(txt|md)$') {
        $notices["licenses/$($file.Name)"] = $file.FullName
    }
}
$notices['licenses/Preview-GPL-3.0.txt'] = "$project\tools\preview-materials\LICENSE"
$notices['licenses/Preview-Notices.md'] = "$project\tools\preview-materials\THIRD_PARTY_NOTICES.md"
# These two assets and their credits already ship as resources inside the ASI.
foreach ($name in 'physgun','toolgun') {
    $notices["licenses/$name-CREDITS.txt"] = "$project\resources\$name\CREDITS.txt"
}

function Write-MangoArchive([string]$file, [System.Collections.IDictionary]$items, [bool]$manifest) {
    $lines = [Collections.Generic.List[string]]::new()
    $hash = [Security.Cryptography.SHA256]::Create()
    $output = [IO.File]::Open($file, [IO.FileMode]::Create, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try {
        $archive = [IO.Compression.ZipArchive]::new($output, [IO.Compression.ZipArchiveMode]::Create, $true)
        try {
            foreach ($item in $items.GetEnumerator()) {
                $name = $item.Key
                $src = Get-Item -LiteralPath $item.Value -Force
                if ($src.PSIsContainer -or ($src.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                    $src.Length -le 0 -or $src.Length -gt 48MB) { throw "Invalid source for $name" }
                $bytes = [IO.File]::ReadAllBytes($src.FullName)
                $digest = [BitConverter]::ToString($hash.ComputeHash($bytes)).Replace('-','')
                if ($pins.ContainsKey($name) -and $digest -cne $pins[$name]) {
                    throw "Unexpected profile binary for $name. Check the build pair."
                }
                if ($name -eq 'MangoMenu.asi') {
                    $ascii = [Text.Encoding]::ASCII.GetString($bytes)
                    if (!$ascii.Contains('Mango Manager') -or $ascii.Contains('MANGO_QA_ROOT') -or
                        $ascii.Contains('QA DONE')) { throw 'Expected a production Mango Manager ASI.' }
                }
                if ($name -eq 'ViceHook.dll') {
                    if (![Text.Encoding]::ASCII.GetString($bytes).Contains('mangoSkinOverlayV1')) {
                        throw 'Missing CJ and tool preview renderer'
                    }
                    # The helper SHA-256 is embedded in the DLL at build time.
                    $helperBytes = $hash.ComputeHash([IO.File]::ReadAllBytes($items['MangoMenu/MangoPreviewCache.exe']))
                    $helper = [BitConverter]::ToString($helperBytes).Replace('-','')
                    if ($pins.ContainsKey('MangoMenu/MangoPreviewCache.exe') -and
                        $pins['MangoMenu/MangoPreviewCache.exe'] -cne $helper) {
                        throw 'Unexpected profile preview helper.'
                    }
                    # A single-byte mapping preserves raw data for the ordinal lookup.
                    $latin = [Text.Encoding]::GetEncoding(28591)
                    if (!$latin.GetString($bytes).Contains($latin.GetString($helperBytes))) {
                        throw 'ViceHook and the preview helper must come from the same build.'
                    }
                    $pins['MangoMenu/MangoPreviewCache.exe'] = $helper
                }
                if ($manifest) { $lines.Add($digest + [char]9 + $bytes.Length + [char]9 + $name) }
                $entry = $archive.CreateEntry($name,[IO.Compression.CompressionLevel]::Optimal)
                $entry.LastWriteTime = [DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
                $stream = $entry.Open()
                try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
            }
        } finally { $archive.Dispose() }
    } finally { $output.Dispose(); $hash.Dispose() }
    if ($manifest) {
        [IO.File]::WriteAllLines("$Work\payload.txt",$lines,[Text.UTF8Encoding]::new($false))
    }
}
Write-MangoArchive "$Work\payload.zip" $payload $true
Write-MangoArchive "$Work\Mango.NOTICES.zip" $notices $false
