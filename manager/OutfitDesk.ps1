[CmdletBinding()]
param([Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference='Stop'

# Use story clothing and salon items only. Exclude mission pieces, awards
# flagged as never-wearable, and salon placeholders with no matching kit.
$groups=@{
    0='Tops'; 1='Tops'; 2='Tops'; 3='Tops'; 4='Jackets'; 5='Jackets'
    10='Bottoms'; 11='Bottoms'; 12='Bottoms'; 14='Bottoms'; 15='Shoes'
    17='Hats'; 19='Masks'; 20='Glasses'; 21='Headphones'; 22='Necklaces'
    23='Watches'; 24='Bracelets'; 25='Rings'
    31='Hairstyles'; 32='Hair Color'; 33='Facial Hair'; 34='Facial Hair Color'
    35='Eyebrows'; 36='Makeup'; 37='Nails'; 38='Tattoos'; 39='Piercings'
    40='Grills'; 41='Chest Hair'
}
# Salon sets in the installed 1.0.2.1 wardrobe use IncludedKits. Resolve
# them here so the native importer receives its usual individual pieces.
$kits=@{}
foreach($line in [IO.File]::ReadLines("$PSScriptRoot\OutfitModels.inc")){
    if($line -cmatch '^C([0-9A-F]{8}) ([0-9A-F]{8}(,[0-9A-F]{8}){0,4})$'){
        $kits.Add($Matches[1],$Matches[2])
    }
}
function Read-MangoOutfitLabels([string]$Lang) {
    $result=@{}
    foreach($line in [IO.File]::ReadLines("$PSScriptRoot\..\resources\locales\$Lang.ini")){
        if($line -cmatch '^name\.wardrobe_item\.0X([0-9A-F]{8})=([^\t]+)$'){
            $result[$Matches[1]]=$Matches[2].Trim()
        }
    }
    return $result
}
$en=Read-MangoOutfitLabels 'en-US'
$fr=Read-MangoOutfitLabels 'fr-FR'
$rows=[Collections.Generic.List[string]]::new()
$seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$active=$false
foreach($line in [IO.File]::ReadLines("$PSScriptRoot\..\src\wardrobe_catalog.inc")){
    if(!$active){if($line -eq 'static const CatItem kItems[] = {'){$active=$true};continue}
    if($line -eq '};'){break}
    if($line -cnotmatch '^\s*\{0x([A-F0-9]{8})u, (\d+), \d+, \d+, (\d+), (\d+), (\d+)\},\s*$'){
        throw 'Unexpected wardrobe catalog format.'
    }
    $id=$Matches[1];$cat=[int]$Matches[2];$gender=[int]$Matches[3];$flags=[int]$Matches[4];$parts=[int]$Matches[5]
    if(!$groups.ContainsKey($cat)){continue}
    if($cat -lt 31) {
        if($flags -ne 0 -or $gender -notin 1,2 -or $id -in '28B9713F','F31883A7'){continue}
    } elseif(($flags -band 16) -or $gender -notin 0,1,2 -or $id -in '85B1037C','A5CB7A04','EAE86823'){
        continue
    }
    if(!$en[$id] -or !$seen.Add($id)){continue}
    $row=@($id, $gender, $groups[$cat], $parts, $en[$id], $fr[$id])
    if($kits.ContainsKey($id)){$row+=$kits[$id]}
    $rows.Add(($row -join [char]9))
}
if(!$rows.Count){throw 'Missing wardrobe catalog.'}

# Keep the two story characters' four-piece sets separate and in game order.
. "$PSScriptRoot\PresetNames.ps1"
$source = [IO.File]::ReadAllText("$PSScriptRoot\..\src\mango_outfits.inc")
$row = '\{\s*"([A-Za-z0-9 ]+)"\s*,\s*"[^"]*"\s*,\s*\{([^}]+)\}\s*,\s*\{([^}]+)\}\s*\}\s*,?'
foreach ($preset in Read-MangoPresets $source 'mangoLooks' $row) {
    $looks = foreach ($index in 2,3) {
        $items = $preset.Groups[$index].Value -replace '\s',''
        if ($items -cnotmatch '^0x[A-F0-9]{8}u(,0x[A-F0-9]{8}u){3}$') {
            throw 'Unexpected wardrobe preset format.'
        }
        $items -creplace '0x|u',''
    }
    $rows.Add((@('L') + $looks + $preset.Fields) -join [char]9)
}
[IO.File]::WriteAllLines($OutputPath,$rows,[Text.UTF8Encoding]::new($false))
