<#
.SYNOPSIS
  Automated OPD2514 Tablet QA Runner (v5.27) with mandatory Release-only restore.
.PARAMETER Serial
  ADB device serial (default: 1b0f0788 for OPD2514).
.PARAMETER Tier
  QA tier: "smoke" (9 Tier 1 classes) or "full" (17 Tier 1+2 classes).
#>
param(
    [string]$Serial = "1b0f0788",
    [ValidateSet("smoke", "full")]
    [string]$Tier = "smoke"
)

$ErrorActionPreference = "Stop"
$CoreRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..\..\..\..\..")
$StudioRoot = Join-Path (Split-Path $CoreRoot -Parent) "RemoteFM1Android"
$DeployScript = Join-Path $PSScriptRoot "deploy_tablet_release.ps1"

$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
$env:ANDROID_HOME = "$env:LOCALAPPDATA\Android\Sdk"
$Adb = Join-Path $env:ANDROID_HOME "platform-tools\adb.exe"

$Tier1 = @(
    "com.quixotic7.remotefm1.CoreTest",
    "com.quixotic7.remotefm1.firmware.NativeAudioNonSilenceTest",
    "com.quixotic7.remotefm1.UserDspAndNeuralInstrumentedTest",
    "com.quixotic7.remotefm1.PanelMidiTest",
    "com.quixotic7.remotefm1.PresetBrowserUiTest",
    "com.quixotic7.remotefm1.MidiFileSheetUiTest",
    "com.quixotic7.remotefm1.WorkstationFaceplateUiTest",
    "com.quixotic7.remotefm1.WorkstationAppUiTest",
    "com.quixotic7.remotefm1.UiControlsExhaustiveTest"
)
$Tier2 = @(
    "com.quixotic7.remotefm1.FaceplateUiTest",
    "com.quixotic7.remotefm1.firmware.FrankenLuccaStressTest",
    "com.quixotic7.remotefm1.firmware.PerfTest",
    "com.quixotic7.remotefm1.AudioControlDeviceTest",
    "com.quixotic7.remotefm1.RecompositionTest",
    "com.quixotic7.remotefm1.SkinDeviceTest",
    "com.quixotic7.remotefm1.midi.MidiEngineTest",
    "com.quixotic7.remotefm1.folder.SafRemoteFolderTest"
)

$Classes = if ($Tier -eq "full") { $Tier1 + $Tier2 } else { $Tier1 }
$ClassArg = $Classes -join ","

Write-Host "[run_tablet_qa] Tier=$Tier ($($Classes.Count) classes) Serial=$Serial"
$TestExit = 1

try {
    Push-Location $StudioRoot
    # Verify device online
    $Devs = (& $Adb devices) -join "`n"
    if ($Devs -notmatch [regex]::Escape($Serial)) {
        throw "Device $Serial is not connected/authorized."
    }
    $ErrorActionPreference = "Continue"
    $dumpExisting = (& $Adb -s $Serial shell dumpsys package org.frankenlucca.studio 2>$null) -join "`n"
    if ($dumpExisting -and ($dumpExisting -match "versionName=") -and ($dumpExisting -notmatch "DEBUGGABLE")) {
        Write-Host "[run_tablet_qa] Existing install is Release-signed — uninstalling before Debug instrumented tests (States/ and RemoteFM1/ preserved on /sdcard/)..."
        & $Adb -s $Serial uninstall org.frankenlucca.studio | Out-Host
    }
    & $Adb -s $Serial uninstall org.frankenlucca.studio.test 2>$null | Out-Null

    Write-Host "[run_tablet_qa] Running connectedDebugAndroidTest..."
    & .\gradlew.bat connectedDebugAndroidTest --no-daemon "-Pandroid.testInstrumentationRunnerArguments.class=$ClassArg"
    $TestExit = $LASTEXITCODE
    Write-Host "[run_tablet_qa] connectedDebugAndroidTest exit=$TestExit"
    $ErrorActionPreference = "Stop"
}
finally {
    Pop-Location
    Write-Host "[run_tablet_qa] Mandatory Release-only restore on $Serial..."
    if (Test-Path $DeployScript) {
        & $DeployScript -Serial $Serial
    } else {
        Write-Warning "deploy_tablet_release.ps1 not found at $DeployScript — uninstalling .test manually"
        & $Adb -s $Serial uninstall org.frankenlucca.studio.test 2>$null
    }
}

if ($TestExit -ne 0) {
    Write-Host "[run_tablet_qa] FAILED (exit=$TestExit)"
}
exit $TestExit
