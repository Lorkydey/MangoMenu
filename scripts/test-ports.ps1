# Run the offline menu suite against simulated Windows host names. Never start a game or launcher.
[CmdletBinding()]
param(
    [string] $TestDirectory = (Join-Path $PSScriptRoot '..\out\test'),
    [string] $Resources = (Join-Path $PSScriptRoot '..\resources'),
    [string] $OutputDirectory,
    [string[]] $Port
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$TestDirectory = (Resolve-Path -LiteralPath $TestDirectory).ProviderPath
$Resources = (Resolve-Path -LiteralPath $Resources).ProviderPath
$runner = Join-Path $TestDirectory 'vodka-menu-test.exe'
$bridge = Join-Path $TestDirectory 'ViceHook.dll'
foreach ($path in $runner, $bridge, (Join-Path $Resources 'settings.default.ini')) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing test input $path" }
}
# The production bridge has the same filename. Only use the simulator's exports.
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($bridge)).Contains("testBegin" + [char]0)) {
    throw "Expected the offline test bridge in $TestDirectory"
}

$cases = @(
    @{ id = 'vodka';            exe = 'vodka-menu-test' }
    @{ id = 'larp';             exe = 'larp-menu-test' }
    @{ id = 'generic';          exe = 'menu-test' }
    @{ id = 'vodka-rdna';       exe = 'vodka-rdna-test' }
    @{ id = 'minixs';           exe = 'MiniXS-test' }
    @{ id = 'bandaid';          exe = 'bandaid-test' }
    @{ id = 'darner';           exe = 'darner-test' }
    @{ id = 'victory';          exe = 'VIctory-test' }
    @{ id = 'victory-nvidia';   exe = 'victory-nvidia-test' }
    @{ id = 'foxhound';         exe = 'foxhound-test' }
    @{ id = 'ocean-drive';      exe = 'OceanDrive-test' }
    @{ id = 'shadder';          exe = 'SHADDER-test' }
    @{ id = 'larp-amd';         exe = 'larp-amd-test' }
    @{ id = 'larp-more-better'; exe = 'larp-more-better-test' }
    @{ id = 'larpcity';         exe = 'LarpCity-test' }
    @{ id = 'gimzzy';           exe = 'GIMZZY-test' }
    @{ id = 'nerr';             exe = 'larp';      layout = 'nerr' }
    @{ id = 'vodka';            exe = 'larp';      layout = 'legacy-vodka' }
    @{ id = 'vodka-rdna';       exe = 'vodka';     layout = 'rdna-notes' }
    @{ id = 'larp-more-better'; exe = 'larp';      layout = 'lmb-build' }
    @{ id = 'larp';             exe = 'larp';      layout = 'unrelated' }
    @{ id = 'darner';           exe = 'menu-test'; override = 'darner'; mangoKeys = '1' }
    @{ id = 'generic';          exe = 'menu-test'; override = 'garbage' }
    @{ id = 'clancy';           exe = 'Clancy' }
    @{ id = 'larpslop';         exe = 'larpslop' }
    @{ id = 'revictory';        exe = 'ReVIctory-RDNA3' }
    @{ id = 'aura';             exe = 'aura' }
    @{ id = 'vesper';           exe = 'vesper' }
    @{ id = 'dilih';            exe = 'larp-dilih' }
    @{ id = 'jaxe';             exe = 'jaxe-amd' }
    @{ id = 'sousa';            exe = 'sousa' }
)
if ($Port) {
    foreach ($id in $Port) {
        if ($id -notin $cases.id) { throw "Unknown simulated port $id" }
    }
    $cases = @($cases | Where-Object { $_.id -in $Port })
}
if (!$OutputDirectory) { $OutputDirectory = Join-Path $TestDirectory 'ports' }
$parent = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
if (($parent.TrimEnd('\') + '\').StartsWith($Resources.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Keep test output outside the resource tree.'
}
$run = Join-Path $parent ((Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [guid]::NewGuid().ToString('N').Substring(0,8))
[void][IO.Directory]::CreateDirectory($run)
Write-Output "Offline host test logs in $run"
$utf8 = [Text.UTF8Encoding]::new($false)
$index = 0
foreach ($case in $cases) {
    $id = $case.id
    $index++
    $folder = Join-Path $run ('{0:00}-{1}' -f $index,$id)
    $bin = Join-Path $folder 'runtime\bin'
    [void][IO.Directory]::CreateDirectory($bin)
    # These empty files are just detection markers. The simulator is the only program launched.
    if ($case['layout'] -eq 'nerr') {
        [IO.File]::WriteAllText((Join-Path $folder 'Nerr Launcher.exe'), '')
    } elseif ($case['layout'] -eq 'legacy-vodka') {
        [IO.File]::WriteAllText((Join-Path $bin 'vodka-launcher.exe'), '')
    } elseif ($case['layout'] -eq 'rdna-notes') {
        [IO.File]::WriteAllText((Join-Path $bin 'README.md'), '# vodka-rdna', [Text.Encoding]::UTF8)
    } elseif ($case['layout'] -eq 'lmb-build') {
        [IO.File]::WriteAllText((Join-Path $folder 'runtime\BUILD.txt'), 'larp-more-better v0.6.3 for Windows x64')
    } elseif ($case['layout'] -eq 'unrelated') {
        [IO.File]::WriteAllText((Join-Path $folder 'runtime\README.md'), '# larp-more-better-other')
    }
    $exe = Join-Path $bin ($case.exe + '.exe')
    Copy-Item -LiteralPath $runner -Destination $exe
    Copy-Item -LiteralPath $bridge -Destination $bin
    Copy-Item -LiteralPath $Resources -Destination (Join-Path $bin 'MangoMenu') -Recurse

    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $exe
    $info.WorkingDirectory = $bin
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.WindowStyle = 'Hidden'
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.StandardOutputEncoding = $utf8
    $info.StandardErrorEncoding = $utf8
    # Do not leak credentials, game paths, input overrides or personal settings to the fixtures.
    $envBlock = $info.EnvironmentVariables
    $envBlock.Clear()
    foreach ($key in 'SystemRoot','WINDIR','SystemDrive','PROCESSOR_ARCHITECTURE','NUMBER_OF_PROCESSORS') {
        $value = [Environment]::GetEnvironmentVariable($key)
        if ($value) { $envBlock[$key] = $value }
    }
    $envBlock['PATH'] = [Environment]::SystemDirectory
    foreach ($key in 'USERPROFILE','APPDATA','LOCALAPPDATA','TEMP') {
        $dir = Join-Path $folder $key
        [void][IO.Directory]::CreateDirectory($dir)
        $envBlock[$key] = $dir
    }
    $envBlock['TMP'] = $envBlock['TEMP']
    $envBlock['MANGO_EXPECT_PORT'] = $id
    if ($case['override']) { $envBlock['MANGO_PORT'] = $case.override }
    if ($case['mangoKeys']) {
        $envBlock['DARNER_MANGO_KEYS'] = '1'
        $envBlock['DARNER_MNK_BINDINGS'] = Join-Path $bin 'bindings.ini'
        [IO.File]::WriteAllText($envBlock['DARNER_MNK_BINDINGS'], "View=V`nLB=Tab`nRB=Q, Mouse5`n", $utf8)
    }

    $process = [Diagnostics.Process]::Start($info)
    try {
        # Drain both pipes concurrently. The fixture emits a lot of diagnostic text.
        $output = $process.StandardOutput.ReadToEndAsync()
        $errors = $process.StandardError.ReadToEndAsync()
        $timedOut = !$process.WaitForExit(180000)
        if ($timedOut) {
            $process.Kill()
            $process.WaitForExit()
        }
        $stdout = $output.GetAwaiter().GetResult()
        $stderr = $errors.GetAwaiter().GetResult()
        [IO.File]::WriteAllText((Join-Path $folder 'stdout.log'), $stdout, $utf8)
        [IO.File]::WriteAllText((Join-Path $folder 'stderr.log'), $stderr, $utf8)
        if ($timedOut -or $process.ExitCode -ne 0) {
            # The runner's temporary log directory disappears after the job.
            # Print only the tail of this isolated fixture's diagnostics.
            foreach ($stream in @($stdout, $stderr)) {
                foreach ($line in ($stream -split '\r?\n' | Select-Object -Last 15)) {
                    if ($line) { Write-Output ("  [host test] " + $line.Substring(0, [Math]::Min(500, $line.Length))) }
                }
            }
        }
        if ($timedOut) { throw "Menu test timed out for $id. See $folder" }
        if ($process.ExitCode -ne 0) { throw "Menu test failed for $id (exit $($process.ExitCode)). See $folder" }
        if ($stdout -cnotmatch ('(?m)^PASS port ' + [regex]::Escape($id) + '\r?$')) {
            throw "Missing host check for $id. See $folder"
        }
        $passed = [regex]::Matches($stdout, '(?m)^PASS ').Count
        Write-Output "PASS $index/$($cases.Count) $($case.exe).exe -> $id ($passed checks)"
    } finally {
        $process.Dispose()
    }
}
Write-Output "PASS all $index offline host tests"
