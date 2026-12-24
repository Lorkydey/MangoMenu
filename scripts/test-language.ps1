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
foreach ($scenario in 'full','embedded') {
    $bin = Join-Path $base $scenario
    $assets = Join-Path $bin 'MangoMenu'
    [void][IO.Directory]::CreateDirectory($bin)
    Copy-Item -LiteralPath $bridge,(Join-Path $TestDirectory 'vodka-menu-test.exe') -Destination $bin
    Copy-Item -LiteralPath $Resources -Destination $assets -Recurse
    if ($scenario -eq 'embedded') {
        # Only the ASI was upgraded. The French and reference files are missing.
        foreach ($file in 'fr-FR.ini','en-US.ini') {
            Rename-Item -LiteralPath (Join-Path $assets "locales\$file") -NewName ($file + '.unavailable')
        }
    }
    foreach ($phase in 'live','cold') {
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
            if ($p.ExitCode -ne 0 -or $log -notmatch 'PASS live language') {
                throw "Failed language test at $bin ($phase) $log"
            }
        } finally { $p.Dispose() }
        Write-Output "PASS locale $scenario / $phase"
    }
}
Write-Output "Offline language captures in $base"
