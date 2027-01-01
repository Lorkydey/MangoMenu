# Only run the freshly built executable in an isolated folder. No owner HWND
# is passed. Failed startup must return to the ASI without opening a dialog.
param([Parameter(Mandatory)][string]$App,[Parameter(Mandatory)][string]$Work)
$ErrorActionPreference='Stop'
$probe=Join-Path $Work ('bootstrap-' + [guid]::NewGuid().ToString('N'))
[void](New-Item -ItemType Directory -Path $probe)
Copy-Item -LiteralPath "$App\MangoManager.exe" -Destination $probe
function Test-MangoBootstrap([int]$expected,[string]$case){
    $process=Start-Process -FilePath "$probe\MangoManager.exe" -WorkingDirectory $probe -ArgumentList '--overlay' -WindowStyle Hidden -PassThru
    try {
        if(!$process.WaitForExit(10000)){throw "Mango Manager did not return to game ($case)"}
        if($process.ExitCode -ne $expected){throw ('{0}: got {1:X}, expected {2:X}' -f $case,$process.ExitCode,$expected)}
    } finally { $process.Dispose() }
}
foreach ($file in 'Microsoft.Web.WebView2.Core.dll','Microsoft.Web.WebView2.WinForms.dll','WebView2Loader.dll'){
    Test-MangoBootstrap 0x4D1E3 "missing $file"
    Set-Content -LiteralPath "$probe\$file" -Value 'corrupt test fixture' -Encoding ASCII
    Test-MangoBootstrap 0x4D1E3 "broken $file"
    Copy-Item -LiteralPath "$App\$file" -Destination $probe -Force
}
$previous=$env:WEBVIEW2_BROWSER_EXECUTABLE_FOLDER
try {
    $env:WEBVIEW2_BROWSER_EXECUTABLE_FOLDER=Join-Path $probe 'absent-runtime'
    Test-MangoBootstrap 0x4D1E4 'missing WebView2 Runtime'
} finally { $env:WEBVIEW2_BROWSER_EXECUTABLE_FOLDER=$previous }
Write-Output 'PASS WebView2 startup checks: 7'
