# Windows PowerShell 5.1. Only use release inputs. The build cache can be
# reused, but each distribution starts with a new, empty staging directory.
#Requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$CorePath,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\out'),
    [string]$Work = (Join-Path $PSScriptRoot '..\out\bundle-build'),
    [string]$TrailerPath = ''
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression.FileSystem
$project = (Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$core = (Resolve-Path -LiteralPath $CorePath).Path
foreach ($dir in $OutputDirectory, $Work) {
    if (!(Test-Path -LiteralPath $dir -PathType Container)) {
        [void](New-Item -ItemType Directory -Path $dir -Force)
    }
}
$Work = (Resolve-Path -LiteralPath $Work).Path
$OutputDirectory = (Resolve-Path -LiteralPath $OutputDirectory).Path
$stage = Join-Path $Work ('bundle-' + [guid]::NewGuid().ToString('N'))
$app = Join-Path $stage 'Mango Manager'
$mods = Join-Path $stage 'mods'
[void](New-Item -ItemType Directory -Path $stage)
# Never copy an installed Manager, its user data, or a player's mods directory.
& "$project\manager\Build.ps1" -Work $Work -CorePath $core -Destination $app -TrailerPath $TrailerPath

$desktop = @(
    'MangoManager.exe', 'MangoStage.dll', 'MangoOutfit.exe', 'Mango.NOTICES.zip',
    'MangoOutfit.DEPENDENCIES.txt', 'MangoOutfit.LICENSE.txt', 'MangoOutfit.NOTICE.md',
    'Microsoft.Web.WebView2.Core.dll', 'Microsoft.Web.WebView2.WinForms.dll',
    'WebView2Loader.dll', 'WebView2.LICENSE.txt', 'WebView2.NOTICE.txt'
)
$actual = @(Get-ChildItem -LiteralPath $app -Force)
if (Compare-Object $desktop $actual.Name -CaseSensitive) { throw 'Unexpected desktop package layout.' }
foreach ($file in $actual) {
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or !$file.Length) {
        throw "Invalid desktop component $($file.Name)"
    }
}

# Read embedded resources without running the app. Repair must restore precisely
# the same payload as a drag-and-drop install.
$assembly = [Reflection.Assembly]::ReflectionOnlyLoad([IO.File]::ReadAllBytes("$app\MangoManager.exe"))
foreach ($name in 'payload.zip','payload.txt') {
    $stream = $assembly.GetManifestResourceStream($name)
    if (!$stream) { throw "Missing embedded $name" }
    try { $hash = (Get-FileHash -InputStream $stream).Hash } finally { $stream.Dispose() }
    if ($hash -ne (Get-FileHash -LiteralPath "$Work\$name").Hash) { throw "Stale embedded $name" }
}
$expected = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($line in [IO.File]::ReadAllLines("$Work\payload.txt")) {
    $digest, $size, $path = $line.Split([char]9)
    if ($path -cnotmatch '^(?:MangoMenu\.asi|ViceHook\.dll|MangoMenu/[^:]+|PhoneSDK/apps/mango_mechanic/(?:layout\.json|name\.txt))$' -or
        $path -match '(^|/)(?:\.{1,2}|settings\.ini|manager\.ini|saves?|profiles?|logs?|workshop|backups?)(/|$)|\\|//|[. ](/|$)' -or
        $digest -cnotmatch '^[A-F0-9]{64}$' -or [long]$size -le 0) { throw "Invalid manifest entry $path" }
    $expected.Add($path,$digest)
}
if ($expected['MangoMenu.asi'] -ne (Get-FileHash -LiteralPath $core).Hash) { throw 'Wrong menu build.' }
$payload = [IO.Compression.ZipFile]::OpenRead("$Work\payload.zip")
try {
    foreach ($entry in $payload.Entries) {
        $path = $entry.FullName
        if (!$expected.ContainsKey($path)) { throw "Unexpected or duplicate entry $path" }
        $dest = Join-Path $mods $path
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$dest,$false)
        if ((Get-FileHash -LiteralPath $dest).Hash -cne $expected[$path]) { throw "Payload mismatch for $path" }
        [void]$expected.Remove($path)
    }
    if ($expected.Count) { throw 'Incomplete mod payload.' }
} finally { $payload.Dispose() }
$credits = [IO.Compression.ZipFile]::OpenRead("$app\Mango.NOTICES.zip")
try {
    foreach ($name in 'LICENSE','NOTICE.md','licenses/CJ-model.txt','licenses/Preview-GPL-3.0.txt','licenses/Preview-Dependencies.txt','licenses/ViceHook-LICENSE.txt') {
        if (!$credits.GetEntry($name)) { throw "Missing $name in notices" }
    }
} finally { $credits.Dispose() }
Copy-Item -LiteralPath "$project\manager\INSTALL.txt" -Destination $app
& "$PSScriptRoot\package-win64.ps1" -OutputDirectory $OutputDirectory -BundleDirectory $stage
Write-Output "Verified staging directory: $stage"
