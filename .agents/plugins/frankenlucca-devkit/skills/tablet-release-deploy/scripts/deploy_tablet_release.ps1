param(
    [string]$CoreDir = "C:\Users\leonh\Desktop\Professional\Software Projects\Felucca Unleashed",
    [string]$StudioDir = "C:\Users\leonh\Desktop\Professional\Software Projects\RemoteFM1Android",
    [string]$Serial = "",
    [switch]$SkipBuild,
    [switch]$SkipPacks
)

$ErrorActionPreference = "Stop"

$Adb = Join-Path $env:LOCALAPPDATA "Android\Sdk\platform-tools\adb.exe"
if (-not (Test-Path $Adb)) {
    $found = Get-Command adb -ErrorAction SilentlyContinue
    if ($found) { $Adb = $found.Source } else { throw "adb not found." }
}

$adbArgs = @()
if ($Serial) { $adbArgs += @("-s", $Serial) }

Write-Host "[deploy] Checking connected tablet..."
$devices = & $Adb devices
Write-Host ($devices -join "`n")

if (-not $SkipBuild) {
    Push-Location $StudioDir
    try {
        Write-Host "[deploy] Building signed Release APK..."
        & .\gradlew.bat releaseApk
        if ($LASTEXITCODE -ne 0) { throw "releaseApk build failed ($LASTEXITCODE)" }
    } finally {
        Pop-Location
    }
}

$apk = Get-ChildItem -Path (Join-Path $StudioDir "build\release") -Filter "FrankenLuccaStudio-*.apk" |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $apk) { throw "No FrankenLuccaStudio-*.apk found in build\release" }

Write-Host "[deploy] Removing any .test or debuggable studio packages..."
& $Adb @adbArgs uninstall org.frankenlucca.studio.test 2>$null | Out-Null

$dumpBefore = (& $Adb @adbArgs shell dumpsys package org.frankenlucca.studio 2>$null) -join "`n"
if ($dumpBefore -match "DEBUGGABLE") {
    Write-Host "[deploy] Existing install is DEBUGGABLE — uninstalling cleanly before Release install."
    & $Adb @adbArgs uninstall org.frankenlucca.studio | Out-Host
}

Write-Host "[deploy] Installing $($apk.Name)..."
& $Adb @adbArgs install -r $apk.FullName | Out-Host
if ($LASTEXITCODE -ne 0) { throw "adb install failed ($LASTEXITCODE)" }

$dumpAfter = (& $Adb @adbArgs shell dumpsys package org.frankenlucca.studio) -join "`n"
if ($dumpAfter -match "DEBUGGABLE") {
    throw "ERROR: Installed org.frankenlucca.studio still reports DEBUGGABLE!"
}
$verLine = ($dumpAfter -split "`n" | Where-Object { $_ -match "versionCode=|versionName=" }) -join " | "
Write-Host "[deploy] Verified Release install: $verLine"

if (-not $SkipPacks) {
    $packs = @(
        "felucca_unleashed-surge_data_pack.zip",
        "felucca_unleashed-soundfont_pack.zip",
        "felucca_unleashed-surge_full_expansion_pack.zip"
    )
    & $Adb @adbArgs shell mkdir -p /sdcard/Documents/felucca_unleashed /sdcard/Download | Out-Null
    foreach ($p in $packs) {
        $src = Join-Path $CoreDir "build\$p"
        if (Test-Path $src) {
            Write-Host "[deploy] Pushing $p (preserving States/ and RemoteFM1/)..."
            & $Adb @adbArgs push $src /sdcard/Documents/felucca_unleashed/ | Out-Host
            & $Adb @adbArgs push $src /sdcard/Download/ | Out-Host
        }
    }
}

Write-Host "[deploy] Done. States/ and RemoteFM1/ preserved."
