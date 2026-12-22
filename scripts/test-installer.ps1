<#
.SYNOPSIS
    Smoke-tests the installer end to end: install silently, start Clippy, quit it, uninstall, and check that the
    history survives. CI runs it on every build.

.DESCRIPTION
    Meant for CI and clean machines. It installs and uninstalls exactly like a user would, so on a PC where Clippy is
    installed it would take over that installation's entry under Settings > Apps; it refuses to run there.

.EXAMPLE
    pwsh ./scripts/test-installer.ps1 -Installer dist/Clippy-v1.0.0-setup-x64.exe
#>
param(
    [Parameter(Mandatory)] [string] $Installer,

    # A scratch folder for the installed app and its history; deleted afterwards.
    [string] $WorkDir = (Join-Path ([System.IO.Path]::GetTempPath()) "clippy-installer-test-$PID")
)
$ErrorActionPreference = 'Stop'

# The installer's AppId (installer/Clippy.iss); Inno Setup registers it under this key.
$uninstallKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{6E3F2B8A-4C1D-4F7E-9B2A-7D5C8E1F0A93}_is1'
if (Test-Path $uninstallKey) { throw 'Clippy is installed on this PC. Run this test on a machine without it (CI does).' }
if (Get-Process Clippy -ErrorAction SilentlyContinue) { throw 'Clippy is running. Quit it first: the installer would close it.' }

function Wait-Until([scriptblock] $Condition, [int] $Seconds, [string] $What) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while (-not (& $Condition)) {
        if ((Get-Date) -gt $deadline) { throw "Timed out after $Seconds s waiting for: $What" }
        Start-Sleep -Milliseconds 250
    }
}

$app = Join-Path $WorkDir 'app'
$data = Join-Path $WorkDir 'history'
$exe = Join-Path $app 'Clippy.exe'
New-Item -ItemType Directory -Force $WorkDir | Out-Null
try {
    # Install: silent, into the scratch folder, without the "Start with Windows" task.
    $setup = Start-Process -FilePath $Installer -PassThru -Wait -ArgumentList @(
        '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', "/DIR=`"$app`"", '/TASKS=""', "/LOG=`"$WorkDir\setup.log`"")
    if ($setup.ExitCode -ne 0) { throw "Setup failed with exit code $($setup.ExitCode); see $WorkDir\setup.log" }
    if (-not (Test-Path $exe)) { throw "Setup reported success, but $exe is missing" }
    $version = (Get-Item $exe).VersionInfo.ProductVersion
    Write-Host "Installed Clippy $version"

    # Run: on a scratch history, quietly in the tray.
    $env:CLIPPY_DATA_DIR = $data
    $clippy = Start-Process -FilePath $exe -ArgumentList '--background' -PassThru
    Wait-Until { Test-Path (Join-Path $data 'clippy.db') } 30 'Clippy to create its history'
    Start-Sleep -Seconds 2
    if ($clippy.HasExited) { throw "Clippy exited right after starting (exit code $($clippy.ExitCode))" }
    Write-Host 'Clippy started and created its encrypted history'

    # Quit: the way Windows and installers ask a program to close.
    & taskkill.exe /PID $clippy.Id | Out-Null
    if (-not $clippy.WaitForExit(15000)) { throw 'Clippy did not quit when asked to close' }
    if ($clippy.ExitCode -ne 0) { throw "Clippy quit with exit code $($clippy.ExitCode)" }
    Write-Host 'Clippy quit cleanly'

    # Uninstall: the uninstaller copies itself elsewhere and returns at once, so wait for the files to go.
    $uninstaller = Get-ChildItem $app -Filter 'unins*.exe' | Select-Object -First 1
    if (-not $uninstaller) { throw 'No uninstaller was installed' }
    Start-Process -FilePath $uninstaller.FullName -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait
    Wait-Until { -not (Test-Path $exe) } 60 'the uninstaller to remove Clippy'
    if (-not (Test-Path (Join-Path $data 'clippy.db'))) { throw 'The uninstaller deleted the history without being asked' }
    Write-Host 'Uninstalled; the history was kept'
}
finally {
    Remove-Item Env:CLIPPY_DATA_DIR -ErrorAction SilentlyContinue
    Get-Process Clippy -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$app*" } | Stop-Process -Force
    Remove-Item -Recurse -Force $WorkDir -ErrorAction SilentlyContinue
}
Write-Host 'Installer smoke test passed' -ForegroundColor Green
