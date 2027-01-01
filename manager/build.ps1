[CmdletBinding()]
param([string]$Work = "$PSScriptRoot\..\out\manager-build",
      [string]$Destination = "$PSScriptRoot\..\out\manager\Mango Manager",
      [string]$CorePath='', [string]$ProfilePath='', [string]$TrailerPath='',
      [switch]$Test)
$ErrorActionPreference='Stop'
[void][IO.Directory]::CreateDirectory($Work)
[void][IO.Directory]::CreateDirectory($Destination)
$Work=(Resolve-Path -LiteralPath $Work).Path
$Destination=(Resolve-Path -LiteralPath $Destination).Path
# An optional local trailer must match the release it illustrates.
if($TrailerPath){
    $video=Get-Item -LiteralPath $TrailerPath
    $menuVersion=[regex]::Match([IO.File]::ReadAllText("$PSScriptRoot\..\src\version.h"),'#define MANGO_VERSION "([^"]+)"').Groups[1].Value
    if(!$menuVersion -or $video.Name -cne "release-$menuVersion.mp4" -or $video.Length -lt 12 -or $video.Length -gt 40MB){throw 'Expected release-<MANGO_VERSION>.mp4, at most 40 MiB'}
    $stream=$video.OpenRead()
    try{
        $header=New-Object byte[] 8
        if($stream.Read($header,0,8) -ne 8 -or [Text.Encoding]::ASCII.GetString($header,4,4) -cne 'ftyp'){throw 'Invalid trailer format'}
    }finally{$stream.Dispose()}
}
$pkg="$Work\webview.nupkg"
$wv="$Work\webview"
$version='1.0.2903.40'
if(!(Test-Path -LiteralPath $pkg)){
    Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $pkg
}
if((Get-FileHash -LiteralPath $pkg).Hash -ne 'EF128016DD1E51C59178C827ED5B8AA3322C57AFA8675D930F8109505542AD74'){throw 'Invalid WebView2 package'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
if(!(Test-Path -LiteralPath $wv)){
    [System.IO.Compression.ZipFile]::ExtractToDirectory($pkg,$wv)
}
# Verify a reused build cache against the pinned SDK before compiling or copying it.
$sdk=[System.IO.Compression.ZipFile]::OpenRead($pkg)
try {
    $webviewDigests=foreach($name in 'lib/net462/Microsoft.Web.WebView2.Core.dll','lib/net462/Microsoft.Web.WebView2.WinForms.dll','runtimes/win-x64/native/WebView2Loader.dll'){
        $stream=$sdk.GetEntry($name).Open()
        try { $digest=(Get-FileHash -InputStream $stream).Hash } finally { $stream.Dispose() }
        if ($digest -cne (Get-FileHash -LiteralPath (Join-Path $wv $name)).Hash){throw "Stale WebView2 SDK file $name in $wv"}
        "$digest $([IO.Path]::GetFileName($name))"
    }
    [IO.File]::WriteAllLines("$Work\webview-digests.txt",[string[]]$webviewDigests,[Text.UTF8Encoding]::new($false))
} finally { $sdk.Dispose() }
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& "$PSScriptRoot\Payload.ps1" -Work $Work -ProfilePath $ProfilePath -CorePath $CorePath
& "$PSScriptRoot\LayoutLabels.ps1" -OutputPath "$Work\layout-labels.tsv"
& "$PSScriptRoot\ItemNames.ps1" -OutputPath "$Work\mango-item-names.txt"
& "$PSScriptRoot\OutfitDesk.ps1" -OutputPath "$Work\mango-outfits.txt"
& "$PSScriptRoot\GunDesk.ps1" -OutputPath "$Work\gun-desk.txt"
& "$PSScriptRoot\StageAssets.ps1" -Work $Work -Destination $Destination
$previewDigests=foreach($name in 'MangoStage.dll','MangoOutfit.exe'){
    "$((Get-FileHash -LiteralPath (Join-Path $Destination $name)).Hash) $name"
}
[IO.File]::WriteAllLines("$Work\preview-digests.txt",[string[]]$previewDigests,[Text.UTF8Encoding]::new($false))
Push-Location $PSScriptRoot
try {
    Add-Type -AssemblyName System.Drawing
    $img=[System.Drawing.Image]::FromFile("$PSScriptRoot\..\resources\mangologo.png")
    $ico=[IO.BinaryWriter]::new([IO.File]::Create("$Work\Mango.ico"))
    try {
        $sizes=16,32,48,64,128,256
        $ico.Write([uint16]0); $ico.Write([uint16]1); $ico.Write([uint16]$sizes.Count)
        $data=@()
        $offset=6+16*$sizes.Count
        foreach($size in $sizes){
            $bm=[Drawing.Bitmap]::new($size,$size)
            $g=[Drawing.Graphics]::FromImage($bm)
            $g.InterpolationMode='HighQualityBicubic'
            $g.DrawImage($img, [Drawing.Rectangle]::new(0,0,$size,$size), [Drawing.Rectangle]::new(185,110,1024,1024),[Drawing.GraphicsUnit]::Pixel)
            $g.Dispose()
            $s=[IO.MemoryStream]::new()
            $bm.Save($s,[Drawing.Imaging.ImageFormat]::Png)
            $bytes=$s.ToArray()
            $s.Dispose();$bm.Dispose()
            $ico.Write([byte]($size%256));$ico.Write([byte]($size%256));$ico.Write([uint16]0)
            $ico.Write([uint16]1);$ico.Write([uint16]32);$ico.Write([int]$bytes.Length);$ico.Write([int]$offset)
            $offset+=$bytes.Length
            $data+=,$bytes
        }
        foreach($bytes in $data){$ico.Write([byte[]]$bytes)}
    }finally{$ico.Dispose();$img.Dispose()}
    $flags=@('/nologo','/target:winexe','/optimize+','/platform:x64','/warnaserror+','/codepage:65001',
      '/r:System.IO.Compression.dll',"/resource:$Work\payload.zip,payload.zip","/resource:$Work\payload.txt,payload.txt",
      "/resource:$Work\webview-digests.txt,webview-digests.txt","/resource:$Work\preview-digests.txt,preview-digests.txt",
      '/resource:health.js,health.js','/resource:health.css,health.css',
      '/resource:finish.css,finish.css','/resource:interface.js,interface.js',
      '/resource:library-finish.css,library-finish.css','/resource:atelier-finish.css,atelier-finish.css',
      '/r:System.Drawing.dll','/r:System.Windows.Forms.dll','/r:System.Web.Extensions.dll','/r:System.Net.Http.dll',
      "/r:$wv\lib\net462\Microsoft.Web.WebView2.Core.dll","/r:$wv\lib\net462\Microsoft.Web.WebView2.WinForms.dll",
      "/out:$Destination\MangoManager.exe","/win32icon:$Work\Mango.ico",
      '/resource:..\workshop\catalog.txt,workshop.txt','/resource:..\resources\mangologo.png,logo.png',
      "/resource:$Work\mango-item-names.txt,mango-item-names.txt",
      "/resource:$Work\mango-outfits.txt,mango-outfits.txt","/resource:$Work\gun-desk.txt,gun-desk.txt",
      '/resource:StoryModels.tsv,story-models.tsv','/resource:catalog.js,catalog.js','/resource:catalog.css,catalog.css',
      '/resource:mods.js,mods.js','/resource:mods.css,mods.css','/resource:mod-catalog.js,mod-catalog.js',
      '/resource:tools.js,tools.js','/resource:tools.css,tools.css','/resource:controller.js,controller.js','/resource:controller.css,controller.css','/resource:nextbot.js,nextbot.js','/resource:nextbot.css,nextbot.css',
      '/resource:library.js,library.js','/resource:library.css,library.css',
      '/resource:dropdown.js,dropdown.js','/resource:dropdown.css,dropdown.css',
      "/resource:$Work\layout-labels.tsv,layout-labels.tsv",
      '/resource:layout.js,layout.js','/resource:layout.css,layout.css','/resource:..\src\mango_layout_catalog.inc,layout.tsv',
      '/resource:atelier.css,atelier.css','/resource:atelier.js,atelier.js',
      '/resource:motion.js,motion.js','/resource:motion.css,motion.css',
      '/resource:smart.css,smart.css','/resource:smart.js,smart.js','/resource:character.css,character.css','/resource:character.js,character.js','/resource:garage.css,garage.css',
      '/resource:garage.js,garage.js','/resource:overlay.js,overlay.js','/resource:stage.js,stage.js','/resource:stage.css,stage.css','/resource:languages.js,languages.js','/resource:desk.js,desk.js','/resource:desk.css,desk.css',
      '/resource:..\art\startup.wav,startup.wav','/resource:studio.js,studio.js','/resource:studio.css,studio.css',
      '/resource:..\src\version.h,version.h','/resource:index.html,index.html','/resource:style.css,style.css','/resource:app.js,app.js')
    foreach ($asset in Get-ChildItem media -File -Include '*.png','*.jpg' -Recurse){
        if($asset.Name -eq 'cover.png'){continue}
        $flags+="/resource:$($asset.FullName),$($asset.Name)"
    }
    if ($TrailerPath){$flags+="/resource:$($video.FullName),$($video.Name)"}
    if ($Test){$flags+='/define:MANAGER_TEST'; $flags+='tests\Smoke.cs'}
    & $csc @flags Store.cs StoryVault.cs SaveVault.cs ControllerDesigner.cs NextbotStudio.cs Layout.cs Bootstrap.cs Manager.cs ExternalMods.cs Stage.cs StageAssets.cs VehicleStage.cs Desk.cs OutfitDesk.cs GunDesk.cs CarDesk.cs Sharing.cs Creations.cs Locations.cs Discovery.cs Installer.cs
    if($LASTEXITCODE){throw 'Desktop build failed'}
    Copy-Item -LiteralPath "$wv\lib\net462\Microsoft.Web.WebView2.Core.dll","$wv\lib\net462\Microsoft.Web.WebView2.WinForms.dll","$wv\runtimes\win-x64\native\WebView2Loader.dll" -Destination $Destination
    Copy-Item -LiteralPath "$wv\LICENSE.txt" -Destination "$Destination\WebView2.LICENSE.txt"
    Copy-Item -LiteralPath "$wv\NOTICE.txt" -Destination "$Destination\WebView2.NOTICE.txt"
    Copy-Item -LiteralPath "$Work\Mango.NOTICES.zip" -Destination $Destination
    Get-FileHash "$Destination\MangoManager.exe" | Select-Object -ExpandProperty Hash
}finally{Pop-Location}
