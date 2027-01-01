[CmdletBinding()]
param([Parameter(Mandatory)][string]$Work,
      [Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$finder = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vcvars = & $finder -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars64.bat |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (!$vcvars) { throw 'Install the Visual Studio C++ tools for x64.' }

# Build the independent outfit reader against the same locked, offline
# dependencies as tools/preview-materials. No dependency on a game at build time.
$source=Join-Path $PSScriptRoot '..\tools\preview-materials'
$outfit=Join-Path $Work 'stage-outfit'
[void](New-Item -ItemType Directory -Force -Path "$outfit\src")
if(!(Test-Path -LiteralPath "$Work\mango-outfits.txt")){
    & "$PSScriptRoot\OutfitDesk.ps1" -OutputPath "$Work\mango-outfits.txt"
}
Copy-Item -LiteralPath "$Work\mango-outfits.txt","$PSScriptRoot\OutfitModels.inc" -Destination "$outfit\src" -Force
Copy-Item -LiteralPath "$PSScriptRoot\OutfitPreview.rs" -Destination "$outfit\src\main.rs" -Force
Copy-Item -LiteralPath "$source\Cargo.lock" -Destination $outfit -Force
$manifest=[IO.File]::ReadAllText("$source\Cargo.toml") -replace '(?s)\[lib\].*?\[dependencies\]', '[dependencies]'
[IO.File]::WriteAllText("$outfit\Cargo.toml",$manifest)
$target=if($env:MANGO_STAGE_TARGET){$env:MANGO_STAGE_TARGET}else{"$outfit\target"}
$options=@('build','--locked','--offline','--release','--manifest-path',"$outfit\Cargo.toml",'--target-dir',$target)
$deps=if($env:MANGO_STAGE_DEPENDENCIES){$env:MANGO_STAGE_DEPENDENCIES}else{"$PSScriptRoot\..\..\dependencies"}
if(Test-Path -LiteralPath "$deps\.cargo\config.toml"){
    $options+=@('--config',(Resolve-Path -LiteralPath "$deps\.cargo\config.toml").Path)
}
# Keep absolute build paths out of Rust diagnostics embedded in MangoOutfit.exe.
# Cargo's encoded form preserves spaces in user and dependency directories.
$flagsBefore=$env:CARGO_ENCODED_RUSTFLAGS
try{
    $flags=@('-C','target-feature=+crt-static')
    foreach($root in @($env:USERPROFILE,$env:CARGO_HOME,$env:RUSTUP_HOME,$PSScriptRoot,$Work,$target,$deps)){
        if(!$root){continue}
        $prefix=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($root)
        $flags+="--remap-path-prefix=$prefix=source"
    }
    $env:CARGO_ENCODED_RUSTFLAGS=$flags -join [char]31
    & cargo @options
    if($LASTEXITCODE){throw 'Offline outfit decoder build failed. Set MANGO_STAGE_DEPENDENCIES to the vendored preview dependencies.'}
}finally{$env:CARGO_ENCODED_RUSTFLAGS=$flagsBefore}

# Build the standalone native reader.
# No game path, archive content, live hook or launcher is needed at build time.
$build=Join-Path $Work 'stage-native'
[void](New-Item -ItemType Directory -Force -Path $build)
[void](New-Item -ItemType Directory -Force -Path $Destination)
$Destination=(Resolve-Path -LiteralPath $Destination).Path
$savedVars=$env:MANGO_STAGE_VCVARS
$savedSource=$env:MANGO_STAGE_SOURCE
$savedPath=$env:Path
Push-Location -LiteralPath $build
try {
    $env:MANGO_STAGE_VCVARS=$vcvars
    $env:MANGO_STAGE_SOURCE=$PSScriptRoot
    # Older VsDevCmd scripts call vswhere by name inside the installer folder.
    $env:Path="$(Split-Path -LiteralPath $finder);$savedPath"
    # Keep the source name in miniz assertions relative on every build machine.
    Copy-Item -LiteralPath "$PSScriptRoot\..\third_party\miniz\miniz_tinfl.c" -Destination $build -Force
    $compile=@(
        'call "%MANGO_STAGE_VCVARS%" >nul',
        'cl /nologo /O2 /MT /c /DMINIZ_NO_ARCHIVE_APIS /DMINIZ_NO_DEFLATE_APIS /DMINIZ_NO_ZLIB_APIS /I"%MANGO_STAGE_SOURCE%\..\third_party\miniz" miniz_tinfl.c',
        'cl /nologo /O2 /MT /LD /EHsc /utf-8 /std:c++17 /DNOMINMAX /DWIN32_LEAN_AND_MEAN "%MANGO_STAGE_SOURCE%\StageAssets.cpp" miniz_tinfl.obj /link /OUT:MangoStage.dll /OPT:REF /OPT:ICF ole32.lib shell32.lib'
    ) -join ' && '
    & $env:ComSpec /d /c $compile
    if($LASTEXITCODE){throw 'Stage preview reader build failed.'}
    Copy-Item -LiteralPath 'MangoStage.dll' -Destination $Destination -Force
    Copy-Item -LiteralPath "$target\release\mango-preview-materials.exe" -Destination "$Destination\MangoOutfit.exe" -Force
    Copy-Item -LiteralPath "$source\LICENSE" -Destination "$Destination\MangoOutfit.LICENSE.txt" -Force
    Copy-Item -LiteralPath "$source\THIRD_PARTY_NOTICES.md" -Destination "$Destination\MangoOutfit.NOTICE.md" -Force
    if(Test-Path -LiteralPath "$deps\MangoPreviewMaterials-dependency-licenses.txt"){
        Copy-Item -LiteralPath "$deps\MangoPreviewMaterials-dependency-licenses.txt" -Destination "$Destination\MangoOutfit.DEPENDENCIES.txt" -Force
    }
} finally {
    Pop-Location
    $env:MANGO_STAGE_VCVARS=$savedVars
    $env:MANGO_STAGE_SOURCE=$savedSource
    $env:Path=$savedPath
}
