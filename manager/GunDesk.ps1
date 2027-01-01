[CmdletBinding()]
param([Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference = 'Stop'

# Project the same build 1.0.2.1 tables as weapons::lockerCatalog(),
# workbench::previewModel(), mango_native::mountFor() and rack::lookup().
# No assets, local machine paths or per-player files are included.
$src = Join-Path $PSScriptRoot '..\src'
$names = @{}
foreach ($line in [IO.File]::ReadAllLines("$PSScriptRoot\..\resources\weapons.txt")) {
    if ($line -match '^0x([A-F0-9]{8})\|([^|]+)$' -and !$names.ContainsKey($Matches[1])) {
        $names[$Matches[1]] = $Matches[2].Trim()
    }
}
$locker = [regex]::Match([IO.File]::ReadAllText("$src\weapons.cpp"),
    '(?s)lockerCatalog\(\)\s*\{.*?uint32_t candidates\[\] = \{(.*?)\};')
if (!$locker.Success) { throw 'Cannot find the game locker list.' }
$classes = [ordered]@{}
$rows = [Collections.Generic.List[string]]::new()
foreach ($match in [regex]::Matches($locker.Groups[1].Value, '0x([A-F0-9]{8})u')) {
    $id = $match.Groups[1].Value
    # Carry families differ from the display categories, notably for the
    # special firearms at the end of the launcher list in weapons.cpp.
    switch ($id) {
        '63701876' { $group = 'Handguns' }
        '78F78BAD' { $group = 'Long Guns' }
        'CECD88AB' { $group = 'Handguns' }
        '82ACE2D4' { $group = 'Throwables' }
        '8D6185FC' { $group = 'Melee' }
    }
    if (!$group -or !$names[$id]) { throw "Unknown game weapon $id." }
    $classes.Add($id, $group)
    $rows.Add("W|$id|$group|$($names[$id])")
}
if ($classes.Count -ne 92) { throw 'Review the revised game carry families.' }

# The native presets include a zero for each vacant slot. Emit only occupied
# slots in their original order so the first weapon remains the drawn one.
. "$PSScriptRoot\PresetNames.ps1"
$source = [IO.File]::ReadAllText("$src\weapons.cpp")
$row = '\{\s*"([A-Za-z0-9 ]+)"\s*,\s*\{([^}]+)\}\s*\}\s*,?'
foreach ($preset in Read-MangoPresets $source 'kPresets' $row) {
    $ids = foreach ($weapon in $preset.Groups[2].Value.Split(',')) {
        if ($weapon.Trim() -eq '0') { continue }
        if ($weapon.Trim() -cnotmatch '^0x([A-F0-9]{8})u$' -or !$classes.Contains($Matches[1])) {
            throw "Unknown loadout weapon $weapon."
        }
        $Matches[1]
    }
    $rows.Add((@('L', ($ids -join ',')) + $preset.Fields) -join '|')
}

$base = @{}
foreach ($line in [IO.File]::ReadAllLines("$src\mango_catalog.inc")) {
    if ($line -match '\{L"items/([0-9A-F]{8})",false,[1-9]\d*,\{(\d+)') {
        $base[$Matches[1]] = $Matches[2]
    }
}
$mount = @{}
foreach ($line in [IO.File]::ReadAllLines("$src\mango_mounts.inc")) {
    if ($line -match '\{(\d+),0x(\w+)u,0x(\w+)u,\d+,"([^"]+)",(\d+)\}') {
        $key = $Matches[1] + ':' + $Matches[2]
        if (!$mount.ContainsKey($key)) { $mount[$key] = @($Matches[4],[int]$Matches[5],$Matches[3]) }
    }
}
$component = @{}
foreach ($line in [IO.File]::ReadAllLines("$src\mango_components.inc")) {
    if ($line -match '\{0x(\w+)u,0x(\w+)u,0x(\w+)u\}') {
        $component[$Matches[1]+':'+$Matches[2]] = $Matches[3]
    }
}
$slots = @{}
$groups = @{}
foreach ($line in [IO.File]::ReadAllLines("$src\mango_weapon_slots.inc")) {
    # Include independently selectable standard-base parts only. A nonzero
    # prerequisite needs the live inventory. Defaults are provided by the game.
    if ($line -notmatch '\{0x(\w+)u,0x(\w+)u,0x\w+u,0x\w+u,0x(\w+)u,0x0000u,0x\w+u,false\}') { continue }
    $id,$mod,$slot = $Matches[1],$Matches[2],$Matches[3]
    if (!$classes.Contains($id) -or !$base[$id]) { continue }
    $model = $component[$id+':'+$mod]
    $part = $mount[$base[$id]+':'+$model]
    if (!$part) { continue }
    $label = $part[0]
    $group = switch ($label) {
        {$_ -in 'Red dot','Sight','Holo','Scope'} { 'Optic'; break }
        {$_ -in 'Front rail','Angled grip','Foregrip','Front grip','Vertical grip'} { 'Foregrip'; break }
        'Suppressor' { if ($id -eq '42A2194A' -and $slot -eq '55F8E085') { 'Barrel' } else { 'Muzzle' }; break }
        default { $label }
    }
    # Keep one human label per actual inventory slot, and vice versa.
    $a = $id+':'+$slot
    $b = $id+':'+$group
    if (($slots[$a] -and $slots[$a] -ne $group) -or ($groups[$b] -and $groups[$b] -ne $slot)) {
        throw "Ambiguous part slot for $id / $mod."
    }
    $slots[$a] = $group
    $groups[$b] = $slot
    # Keep inventory codes distinct from preview model and attachment socket.
    $rows.Add("P|$id|$mod|$group|$label " + $part[1].ToString('D2') + "|$model|$($part[2])")
}
if (!$slots.Count) { throw 'The offline weapon parts catalog is empty.' }
[IO.File]::WriteAllLines($OutputPath, $rows.ToArray(), [Text.UTF8Encoding]::new($false))
