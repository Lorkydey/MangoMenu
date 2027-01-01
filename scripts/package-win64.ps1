# Verify the actual Windows download, including the path the mod loader sees.
# With -Archive, check an existing ZIP without writing any files.
[CmdletBinding(DefaultParameterSetName='Build')]
param(
    [Parameter(ParameterSetName='Check',Mandatory=$true)][string]$Archive,
    [Parameter(ParameterSetName='Build')][string]$OutputDirectory = (Join-Path $PSScriptRoot '..\out'),
    [string]$BundleDirectory
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$project = Split-Path -Parent $PSScriptRoot
$stage = if ($BundleDirectory) { $BundleDirectory } else { Join-Path $project 'out\package' }
$package = (Resolve-Path -LiteralPath $stage).Path
$header = Get-Content -LiteralPath (Join-Path $project 'src\version.h') -Raw
if ($header -cnotmatch '(?m)^#define MANGO_VERSION "([0-9]+\.[0-9]+\.[0-9]+(?:-(?:alpha|beta|rc)\.[0-9]+)?)"[\t ]*\r?$') {
    throw 'Missing or invalid Mango version.'
}
$version = $Matches[1]
$name = if ($BundleDirectory) { "MangoMenu-$version-with-Manager-win64.zip" } else { "MangoMenu-$version-win64.zip" }
$create = $PSCmdlet.ParameterSetName -eq 'Build'

# Compare every entry with the already verified staging tree. Reject wrappers,
# duplicates, stale builds and extra files, even if the package folder was fine.
$expected = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
foreach ($file in Get-ChildItem -LiteralPath $package -Recurse -File -Force) {
    $expected.Add($file.FullName.Substring($package.Length+1).Replace('\','/'), $file)
}
$plugin = 'mods/MangoMenu.asi'
$required = @($plugin, 'mods/ViceHook.dll', 'mods/MangoMenu/settings.default.ini', 'mods/MangoMenu/MangoPreviewCache.exe', 'mods/MangoMenu/characters/cj.msk')
if ($BundleDirectory) {
    $required += 'Mango Manager/MangoManager.exe','Mango Manager/Mango.NOTICES.zip','Mango Manager/INSTALL.txt'
} else {
    $required += 'licenses/CJ-model.txt'
}
foreach ($path in $required) {
    if (!$expected.ContainsKey($path)) { throw "Missing $path in staging" }
}
$marker = "MANGO-MENU:$version" + ':'
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($expected[$plugin].FullName)).Contains($marker)) {
    throw "MangoMenu.asi does not match $version"
}
if ($create) {
    $Archive = Join-Path (Resolve-Path -LiteralPath $OutputDirectory).Path $name
    # Windows PowerShell can store backslashes in CreateFromDirectory.
    # Emit the portable ZIP entry names explicitly, including on .NET Framework.
    $writer = [IO.Compression.ZipFile]::Open($Archive, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($path in ($expected.Keys | Sort-Object)) {
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $writer, $expected[$path].FullName, $path, [IO.Compression.CompressionLevel]::Optimal)
        }
    } finally { $writer.Dispose() }
} else {
    $Archive = (Resolve-Path -LiteralPath $Archive).Path
}
if ([IO.Path]::GetFileName($Archive) -cne $name) { throw "Expected $name" }
$zip = [IO.Compression.ZipFile]::OpenRead($Archive)
try {
    foreach ($entry in $zip.Entries) {
        $path = $entry.FullName
        if ($path.Contains('\')) { throw "Non-portable Windows separator in ZIP entry $path" }
        if (!$expected.ContainsKey($path)) { throw "Unexpected or duplicate ZIP entry $path" }
        $file = $expected[$path]
        if ($entry.Length -ne $file.Length) { throw "Wrong length for $path" }
        $stream = $entry.Open()
        try {
            $hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash
        } finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash) {
            throw "Wrong contents for $path"
        }
        [void]$expected.Remove($path)
    }
    if ($expected.Count) { throw "Missing in Windows ZIP: $($expected.Keys -join ', ')" }
    Write-Output "PASS $name, $plugin and all $($zip.Entries.Count) files verified"
} finally { $zip.Dispose() }

if ($create) {
    $sha = (Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash.ToLowerInvariant()
    $line = "$sha  $name"
    [IO.File]::WriteAllText("$Archive.sha256", $line + [Environment]::NewLine, [Text.Encoding]::ASCII)
    Write-Output $line
}
