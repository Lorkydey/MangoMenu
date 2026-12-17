# Windows x64, Visual Studio Build Tools with Desktop development with C++.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Push-Location -LiteralPath $PSScriptRoot
try {
    $finder = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vcvars = & $finder -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars64.bat |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (!$vcvars) { throw 'Install the Visual Studio C++ tools for x64.' }
    $env:MANGO_VCVARS = $vcvars
    if (Test-Path -LiteralPath 'out') { throw 'Use a fresh checkout or move the previous out directory before rebuilding.' }
    foreach ($dir in 'out\bin','out\obj','out\hook','out\test','out\package\mods') {
        New-Item -ItemType Directory -Path $dir | Out-Null
    }
    $cs = Join-Path $env:SystemRoot 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    $opts = @('/nologo','/optimize+','/nowarn:0649','/r:System.Web.Extensions.dll','/r:System.IO.Compression.dll','updater\MangoUpdate.cs')
    & $cs /out:out\bin\MangoUpdate.exe @opts
    if ($LASTEXITCODE) { throw 'Updater compilation failed.' }
    & $cs /main:UpdateTests /out:out\test\UpdateTests.exe @opts tests\updates.cs
    if ($LASTEXITCODE) { throw 'Updater test compilation failed.' }
    & .\out\test\UpdateTests.exe
    if ($LASTEXITCODE) { throw 'Updater tests failed.' }
    & .\scripts\compile.cmd
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
    Copy-Item -LiteralPath 'resources' -Destination 'out\test\MangoMenu' -Recurse
    Push-Location -LiteralPath 'out\test'
    try {
        foreach ($hostName in 'vodka-menu-test','larp-menu-test','menu-test') {
            if ($hostName -ne 'vodka-menu-test') {
                Copy-Item -LiteralPath 'vodka-menu-test.exe' -Destination "$hostName.exe"
            }
            & ".\$hostName.exe"
            if ($LASTEXITCODE -ne 0) { throw "Menu test failed for $hostName" }
        }
    } finally { Pop-Location }

    Copy-Item -LiteralPath 'out\bin\ViceHook.dll','out\bin\MangoMenu.asi' -Destination 'out\package\mods'
    Copy-Item -LiteralPath 'resources' -Destination 'out\package\mods\MangoMenu' -Recurse
    Copy-Item -LiteralPath 'out\bin\MangoUpdate.exe' -Destination 'out\package\mods\MangoMenu'
    Copy-Item -LiteralPath 'licenses' -Destination 'out\package\licenses' -Recurse
    Copy-Item -LiteralPath 'LICENSE','INSTALL.md','NOTICE.md' -Destination 'out\package'
    & .\scripts\verify.ps1
    $archive = Join-Path $PSScriptRoot 'out\MangoMenu-1.1.0-beta.10-win64.zip'
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [System.IO.Compression.ZipFile]::CreateFromDirectory((Resolve-Path 'out\package').Path, $archive)
    $sha = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    $line = $sha + '  ' + [IO.Path]::GetFileName($archive)
    [IO.File]::WriteAllText("$archive.sha256", $line + [Environment]::NewLine, [Text.Encoding]::ASCII)
    Write-Output $line
} finally {
    Remove-Item -LiteralPath Env:\MANGO_VCVARS -ErrorAction SilentlyContinue
    Pop-Location
}
