# The mod keeps preset names and item IDs in C++, and translates the names
# through text.* entries in its locale files. Embed those labels so a preset
# picker also works before the local game has a Mango installation.
function Read-MangoPresets([string]$Source, [string]$Table, [string]$Row) {
    $block = [regex]::Match($Source, '(?s)' + $Table + '\[\]\s*=\s*\{(.*?)\};')
    $body = [regex]::Replace($block.Groups[1].Value, '(?s)/\*.*?\*/', '')
    if (!$body.Trim() -or [regex]::Replace($body, $Row, '').Trim()) {
        throw "Unexpected format in $Table."
    }

    $presets = [ordered]@{}
    foreach ($entry in [regex]::Matches($body, $Row)) {
        $name = $entry.Groups[1].Value
        $presets.Add($name, [pscustomobject]@{
            Id = $name.ToLowerInvariant().Replace(' ', '-')
            Name = $name
            Groups = $entry.Groups
            Labels = [ordered]@{}
        })
    }
    $keys = @{}
    foreach ($locale in 'en-US','fr-FR','de-DE','es-MX','pt-BR','ru-RU','tr-TR','zh-CN') {
        $code = $locale.Substring(0,2)
        $file = [IO.File]::ReadAllText("$PSScriptRoot\..\resources\locales\$locale.ini")
        foreach ($text in [regex]::Matches($file, '(?m)^text\.([A-F0-9]{16})=([^\r\n\t|]+)\r?$')) {
            $key = $text.Groups[1].Value
            $title = $text.Groups[2].Value.Trim()
            if ($code -eq 'en') {
                if ($presets.Contains($title)) { $keys[$key] = $presets[$title] }
            } elseif ($keys.ContainsKey($key)) {
                $keys[$key].Labels.Add($code, $title)
            }
        }
    }
    foreach ($preset in $presets.Values) {
        if ($preset.Labels.Count -ne 7) { throw "Missing translations for $($preset.Name)." }
        $labels = foreach ($code in $preset.Labels.Keys) {
            if ($code -ne 'fr') { "$code=$($preset.Labels[$code])" }
        }
        [pscustomobject]@{
            Fields = @($preset.Id, $preset.Name, $preset.Labels.fr) + $labels
            Groups = $preset.Groups
        }
    }
}
