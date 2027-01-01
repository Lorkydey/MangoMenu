# Run the real menu against the offline overlay in isolated directories.
[CmdletBinding()]
param(
    [string] $TestDirectory = (Join-Path $PSScriptRoot '..\out\test'),
    [string] $Resources = (Join-Path $PSScriptRoot '..\resources')
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$bridge = Join-Path $TestDirectory 'ViceHook.dll'
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($bridge)).Contains("testBegin" + [char]0)) {
    throw 'Missing test bridge'
}
$base = Join-Path $TestDirectory ('locale-' + [Guid]::NewGuid().ToString('N'))
$locales = @(Get-ChildItem -LiteralPath (Join-Path $Resources 'locales') -Filter '*.ini' -File |
    Select-Object -ExpandProperty BaseName)
if ($locales.Count -ne 8 -or 'en-US' -notin $locales) { throw 'Expected all eight language packs' }

# The live smoke test visits a few representative pages. Check every other
# source key too, including catalog names and format arguments in notifications.
function Read-MangoLocale([string] $Code) {
    $result = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $path = Join-Path $Resources "locales\$Code.ini"
    foreach ($line in [IO.File]::ReadAllLines($path, [Text.UTF8Encoding]::new($false,$true))) {
        if (!$line.StartsWith('text.') -and !$line.StartsWith('name.')) { continue }
        $eq = $line.IndexOf('=')
        if ($eq -lt 1 -or $eq -eq $line.Length-1) { throw "$Code invalid locale entry $line" }
        $result.Add($line.Substring(0,$eq).Trim(),$line.Substring($eq+1))
    }
    return ,$result
}
$english = Read-MangoLocale 'en-US'
if (!$english.Count) { throw 'Empty reference language' }
$format = [regex]'%%|%[-+#0]*[0-9]*(?:\.[0-9]+)?(?:ll|l|z)?[diuoxXfFeEgGcs]'
foreach ($code in ($locales -ne 'en-US')) {
    $pack = Read-MangoLocale $code
    foreach ($pair in $english.GetEnumerator()) {
        if (!$pack.ContainsKey($pair.Key)) { throw "$code missing $($pair.Key) ($($pair.Value))" }
        $value = $pack[$pair.Key]
        if ($value.Contains('%') -or $pair.Value.Contains('%')) {
            $expected = $format.Matches($pair.Value) -join ','
            if (($format.Matches($value) -join ',') -cne $expected) {
                throw "$code format mismatch for $($pair.Key) ($($pair.Value))"
            }
        }
    }
}
Write-Host "PASS all eight locales cover $($english.Count) keys with matching format arguments"
foreach ($scenario in 'full','embedded') {
    $bin = Join-Path $base $scenario
    $assets = Join-Path $bin 'MangoMenu'
    [void][IO.Directory]::CreateDirectory($bin)
    Copy-Item -LiteralPath $bridge,(Join-Path $TestDirectory 'vodka-menu-test.exe') -Destination $bin
    Copy-Item -LiteralPath $Resources -Destination $assets -Recurse
    if ($scenario -eq 'embedded') {
        # Simulate upgrading only the ASI, without any locale files or English reference.
        Rename-Item -LiteralPath (Join-Path $assets 'locales') -NewName 'locales.unavailable'
    }
    # One live pass saves each choice and finishes in English. Restart first with the
    # untouched settings.ini, then with the settings saved for each other language.
    foreach ($phase in @('live','en-US') + ($locales -ne 'en-US')) {
        if ($phase -notin 'live','en-US') {
            Copy-Item -LiteralPath (Join-Path $bin "$phase.ini") -Destination (Join-Path $assets 'settings.ini') -Force
        }
        $info = [Diagnostics.ProcessStartInfo]::new()
        $info.FileName = Join-Path $bin 'vodka-menu-test.exe'
        $info.WorkingDirectory = $bin
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        $info.RedirectStandardOutput = $true
        $info.RedirectStandardError = $true
        $envBlock = $info.EnvironmentVariables
        $envBlock.Clear()
        foreach ($key in 'SystemRoot','WINDIR','SystemDrive','PROCESSOR_ARCHITECTURE','NUMBER_OF_PROCESSORS') {
            $envBlock[$key] = [Environment]::GetEnvironmentVariable($key)
        }
        $envBlock['PATH'] = [Environment]::SystemDirectory
        foreach ($name in 'TEMP','TMP','APPDATA','LOCALAPPDATA','USERPROFILE') { $envBlock[$name] = $bin }
        $envBlock['MANGO_TEST_MENU_LANGUAGE'] = $phase
        $p = [Diagnostics.Process]::Start($info)
        try {
            $stdout = $p.StandardOutput.ReadToEndAsync()
            $stderr = $p.StandardError.ReadToEndAsync()
            if (!$p.WaitForExit(90000)) { $p.Kill(); throw "Timeout for $scenario $phase" }
            $log = $stdout.Result + $stderr.Result
            [IO.File]::WriteAllText((Join-Path $bin "$phase.log"), $log)
            if ($p.ExitCode -ne 0 -or !$log.Contains("PASS language $phase ")) {
                throw "Failed language test at $bin ($phase) $log"
            }
        } finally { $p.Dispose() }
        Write-Output "PASS locale $scenario / $phase"
    }
}
Write-Output "Offline language captures in $base"
