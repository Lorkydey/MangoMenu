[CmdletBinding()]
param([Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference = 'Stop'

# Package only the two display-name tables, not the C++ catalog or any player files.
# Prefixes keep clothing and weapon IDs in separate namespaces.
$strings = [Collections.Generic.List[string]]::new()
$names = [Collections.Generic.SortedDictionary[string,string]]::new([StringComparer]::Ordinal)
$wardrobe = [IO.File]::ReadAllLines("$PSScriptRoot\..\src\wardrobe_catalog.inc")
$table = ''
foreach ($line in $wardrobe) {
    if ($line -match '^static const .+ (kStr|kItems|kExtras)\[\] = \{$') {
        $table = $Matches[1]
        continue
    }
    if (!$table) { continue }
    if ($line -eq '};') { $table = ''; continue }
    if ($table -eq 'kStr') {
        if ($line -notmatch '^\s*"((?:[^"\\]|\\["\\])*)",\s*$') { throw 'Unexpected wardrobe string format.' }
        $strings.Add([Regex]::Unescape($Matches[1]))
        continue
    }
    # kExtras has an additional pack hash before the category. The first
    # match wins, as in wardrobe.cpp's catalog(item) followed by extra(item).
    if ($line -notmatch '^\s*\{0x([A-F0-9]{8})u, (?:0x[A-F0-9]{8}u, )?-?\d+, (\d+), (\d+), \d+, \d+(?:, \d+)?\},\s*$') {
        throw 'Unexpected wardrobe item format.'
    }
    $key = 'L' + $Matches[1]
    $name = $strings[[int]$Matches[2]]
    $variant = $strings[[int]$Matches[3]]
    if (!$name -or $names.ContainsKey($key)) { continue }
    if ($variant) { $name += " ($variant)" }
    $names.Add($key, $name)
}
$looks = $names.Count
foreach ($line in [IO.File]::ReadAllLines("$PSScriptRoot\..\resources\weapons.txt")) {
    if ($line -match '^0x([0-9A-F]{8})\|(.+)$') {
        $key = 'G' + $Matches[1]
        if (!$names.ContainsKey($key)) { $names.Add($key, $Matches[2].Trim()) }
    }
}
if (!$looks -or $names.Count -eq $looks) { throw 'Missing clothing or weapon names.' }
$writer = [IO.StreamWriter]::new($OutputPath, $false, [Text.UTF8Encoding]::new($false))
try {
    foreach ($pair in $names.GetEnumerator()) { $writer.WriteLine($pair.Key + '=' + $pair.Value) }
} finally { $writer.Dispose() }
