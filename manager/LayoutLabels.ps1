[CmdletBinding()]
param([Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference = 'Stop'
$utf8 = [Text.UTF8Encoding]::new($false, $true)
$languages = 'en-US','fr-FR','de-DE','es-MX','pt-BR','ru-RU','tr-TR','zh-CN'

# Match src/i18n.cpp's FNV-1a over UTF-8 bytes. Mask each product to 64 bits.
function Get-MangoLayoutTextKey([string]$Label) {
    $hash = [bigint]::Parse('14695981039346656037')
    $mask = [bigint]::Parse('18446744073709551615')
    foreach ($b in $utf8.GetBytes($Label)) {
        $hash = (($hash -bxor [bigint]$b) * [bigint]1099511628211) -band $mask
    }
    'text.{0:X16}' -f [uint64]$hash
}

$catalog = [IO.File]::ReadAllLines("$PSScriptRoot\..\src\mango_layout_catalog.inc", $utf8)
if ($catalog[0] -cne 'R"layout(' -or $catalog[-1] -cne ')layout"' -or $catalog.Length -lt 3) {
    throw 'Unexpected layout catalog format.'
}
$items = [ordered]@{}
$wanted = @{}
foreach ($line in $catalog[1..($catalog.Length - 2)]) {
    $fields = $line.Split([char]9)
    if ($fields.Length -ne 5 -or $fields[1] -cnotmatch '^[a-z0-9._-]+$' -or !$fields[2]) {
        throw "Invalid layout catalog row: $line"
    }
    $key = Get-MangoLayoutTextKey $fields[2]
    $items.Add($fields[1], $key)
    $wanted[$key] = $fields[2]  # Multiple actions may share a label.
}

# Read each locale once, keeping only the strings used by the layout editor.
$packs = foreach ($language in $languages) {
    $pack = @{}
    foreach ($line in [IO.File]::ReadLines("$PSScriptRoot\..\resources\locales\$language.ini", $utf8)) {
        if ($line -cmatch '^(text\.[0-9A-F]{16})=([^\t]+)$' -and $wanted.ContainsKey($Matches[1])) {
            $pack.Add($Matches[1], $Matches[2])
        }
    }
    foreach ($key in $wanted.Keys) {
        if (!$pack[$key] -or ($language -eq 'en-US' -and $pack[$key] -cne $wanted[$key])) {
            throw "Missing or invalid layout label in $language for $($wanted[$key]) ($key)."
        }
    }
    $pack
}
$rows = foreach ($id in $items.Keys) {
    $values = foreach ($pack in $packs) { $pack[$items[$id]] }
    (@($id) + $values) -join [char]9
}
[IO.File]::WriteAllLines($OutputPath, [string[]]$rows, $utf8)
