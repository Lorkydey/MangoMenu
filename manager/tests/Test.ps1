[CmdletBinding()]
param([string]$CorePath="",[string]$ProfilePath="",[switch]$UIOnly,[switch]$UseGallery,[string]$TrailerPath="",[string]$Work = "$PSScriptRoot\..\..\out\manager-build")
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\..\.."
try {
    [void][IO.Directory]::CreateDirectory($Work)
    $Work = (Resolve-Path -LiteralPath $Work).Path
    $root = Join-Path $Work ('test-' + [guid]::NewGuid().ToString('N'))
    $game=Join-Path $root 'GTA VI'
    $root=Join-Path $game 'Mango Menu'
    $app=Join-Path $root 'Mango Manager'
    [void][IO.Directory]::CreateDirectory("$root\mods\MangoMenu")
    $csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    if(!$UIOnly){
    foreach($part in @('ControllerDesigner,Controller','NextbotStudio,NextbotStudio','StoryVault,StoryVault','ExternalMods,ExternalMods')){
        $source,$testName=$part.Split(',')
        $extra=@()
        if($testName -eq 'Controller'){$extra+='manager\Discovery.cs'}
        & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 /r:System.Web.Extensions.dll /r:System.Drawing.dll /r:System.Windows.Forms.dll "/out:$root\$($testName)Tests.exe" @extra "manager\$source.cs" "manager\tests\$($testName)Test.cs"
        if($LASTEXITCODE){throw "$testName test build failed"}
        & "$root\$($testName)Tests.exe"
        if($LASTEXITCODE){throw "$testName tests failed"}
    }
    & .\manager\ItemNames.ps1 -OutputPath "$root\mango-item-names.txt"
    $itemNamesResource = "/resource:$root\mango-item-names.txt,mango-item-names.txt"
    & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 /r:System.Web.Extensions.dll /resource:workshop\catalog.txt,workshop.txt $itemNamesResource "/out:$root\StoreTests.exe" manager\Store.cs manager\tests\StoreTest.cs
    if($LASTEXITCODE){throw 'Storage test build failed'}
    & "$root\StoreTests.exe"
    if($LASTEXITCODE){throw 'Storage checks failed'}
    & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 /r:System.Web.Extensions.dll /resource:workshop\catalog.txt,workshop.txt $itemNamesResource "/out:$root\CreationTests.exe" manager\Store.cs manager\Creations.cs manager\tests\CreationsTest.cs
    if($LASTEXITCODE){throw 'Creation test build failed'}
    & "$root\CreationTests.exe"
    if($LASTEXITCODE){throw 'Creation tests failed'}
    & .\manager\OutfitDesk.ps1 -OutputPath "$root\mango-outfits.txt"
    & .\manager\GunDesk.ps1 -OutputPath "$root\gun-desk.txt"
    foreach($testName in @('OutfitDesk','GunDesk','CarDesk','Bundle')){
        $extra=@()
        if($testName -ne 'Bundle'){$extra+="manager\$testName.cs"}
        & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 /r:System.Web.Extensions.dll /resource:workshop\catalog.txt,workshop.txt $itemNamesResource "/resource:$root\mango-outfits.txt,mango-outfits.txt" "/resource:$root\gun-desk.txt,gun-desk.txt" "/resource:manager\StoryModels.tsv,story-models.tsv" "/out:$root\$testName.exe" manager\Store.cs @extra "manager\tests\${testName}Test.cs"
        if($LASTEXITCODE){throw "$testName test build failed"}
        & "$root\$testName.exe"
        if($LASTEXITCODE){throw "$testName tests failed"}
    }
    & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 "/out:$root\DiscoveryTests.exe" manager\Discovery.cs manager\tests\DiscoveryTest.cs
    if($LASTEXITCODE){throw 'Discovery test build failed'}
    & "$root\DiscoveryTests.exe"
    if($LASTEXITCODE){throw 'Discovery tests failed'}
    }
    & .\manager\build.ps1 -Work $Work -Destination $app -Test -TrailerPath $TrailerPath -ProfilePath $ProfilePath -CorePath $CorePath
    if(!$UIOnly){
        & .\manager\tests\Startup.ps1 -App $app -Work $root
        & $csc /nologo /target:exe /platform:x64 /warnaserror+ /codepage:65001 /r:System.IO.Compression.dll "/resource:$Work\payload.zip,payload.zip" "/resource:$Work\payload.txt,payload.txt" "/out:$root\InstallerTests.exe" manager\Installer.cs manager\tests\InstallerTest.cs
        if($LASTEXITCODE){throw 'Installer test build failed'}
        & "$root\InstallerTests.exe"
        if($LASTEXITCODE){throw 'Installer tests failed'}
    }
    if($ProfilePath -and $UseGallery){
        foreach($category in 'items','cars'){
            $from=Join-Path $ProfilePath "mods\MangoMenu\gallery\$category"
            if(Test-Path -LiteralPath $from){
                $target=Join-Path $root "mods\MangoMenu\gallery\$category"
                [void][IO.Directory]::CreateDirectory($target)
                Get-ChildItem -LiteralPath $from -Filter '*.png' -File | Where-Object { !$_.Attributes.HasFlag([IO.FileAttributes]::ReparsePoint) -and $_.Length -lt 200000 } | Copy-Item -Destination $target
            }
        }
    }
    # Isolated files with the right magic bytes, never game code.
    Set-Content -LiteralPath "$root\qa-only" -Value '1'
    Set-Content "$game\game_scarlett_master.exe" -Value 'MZ-FIXTURE' -Encoding ASCII
    [void][IO.Directory]::CreateDirectory("$game\Mango Live\mods")
    Set-Content "$game\Mango Live\vodka.exe" -Value 'MZ-FIXTURE' -Encoding ASCII
    foreach($name in 'common.rpf','levels.rpf'){ Set-Content "$game\$name" -Value '9FPR-fixture' -Encoding ASCII }
    Write-Output "Testing in $root"
    $oldFixture=$env:MANGO_STAGE_FIXTURE
    if($ProfilePath){$env:MANGO_STAGE_FIXTURE=Split-Path (Resolve-Path -LiteralPath $ProfilePath).Path -Parent}
    try { $test = Start-Process -FilePath "$app\MangoManager.exe" -WorkingDirectory $app -WindowStyle Hidden -PassThru } finally { $env:MANGO_STAGE_FIXTURE=$oldFixture }
    if(!$test.WaitForExit(420000)){throw "Timeout. See $root"}
    $result=Get-Content -LiteralPath "$root\test.txt" -Raw
    if($result -notlike 'PASS WebView2*'){throw $result}
    Write-Output $result
    Write-Output "Screenshots in $root"
} finally { Pop-Location }
