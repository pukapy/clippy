<#
.SYNOPSIS
    Smoke-tests the Microsoft Store package: installs it the way the Store would, starts Clippy with its package
    identity, quits it and removes the package. CI runs it on every build.

.DESCRIPTION
    The Store signs packages itself, so the package Partner Center gets is unsigned. To install it here, this script
    signs a copy with a throwaway certificate and trusts that certificate for the machine, which needs administrator
    rights (GitHub's runners have them). Everything is removed again at the end.

.EXAMPLE
    pwsh ./scripts/test-store-package.ps1 -PackageDir dist/store
#>
param(
    # The folder package.ps1 -Store wrote: it holds <name>_Test\<name>.msix and its dependencies.
    [Parameter(Mandatory)] [string] $PackageDir
)
$ErrorActionPreference = 'Stop'

function Wait-Until([scriptblock] $Condition, [int] $Seconds, [string] $What) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while (-not (& $Condition)) {
        if ((Get-Date) -gt $deadline) { throw "Timed out after $Seconds s waiting for: $What" }
        Start-Sleep -Milliseconds 250
    }
}

Add-Type -Namespace Native -Name User32 -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)]
public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string className, string title);
[DllImport("user32.dll")]
public static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);
[DllImport("user32.dll")]
public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
'@

# Asks Clippy to quit through its message window, the path Windows and installers take. Started from the Start menu,
# Clippy opens its popup, and a close request sent to a visible popup only hides it, the way Alt+F4 does.
function Request-Quit([System.Diagnostics.Process] $Process) {
    $window = [IntPtr]::Zero
    while ($true) {
        $window = [Native.User32]::FindWindowEx([IntPtr]::Zero, $window, 'Clippy.MessageWindow', [NullString]::Value)
        if ($window -eq [IntPtr]::Zero) { throw "Clippy's message window was not found" }
        $owner = [uint32]0
        [Native.User32]::GetWindowThreadProcessId($window, [ref] $owner) | Out-Null
        if ($owner -eq $Process.Id) { break }
    }
    [Native.User32]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null  # WM_CLOSE
}

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Run this as administrator: trusting the test certificate needs it.'
}

$msix = Get-ChildItem $PackageDir -Recurse -Filter *.msix | Where-Object { $_.Directory.Name -like '*_Test' } | Select-Object -First 1
if (-not $msix) { throw "No test package (*_Test\*.msix) in $PackageDir. Build it with: pwsh ./scripts/package.ps1 -Store" }
$dependencies = Get-ChildItem (Join-Path $msix.DirectoryName 'Dependencies\x64') -Filter *.appx -ErrorAction SilentlyContinue

# The certificate must name the publisher the package manifest declares.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead($msix.FullName)
try {
    $reader = New-Object System.IO.StreamReader($archive.GetEntry('AppxManifest.xml').Open())
    [xml] $manifest = $reader.ReadToEnd()
    $reader.Dispose()
}
finally { $archive.Dispose() }
$identity = $manifest.Package.Identity
Write-Host "Package $($identity.Name) $($identity.Version), publisher $($identity.Publisher)"

$work = Join-Path ([System.IO.Path]::GetTempPath()) "clippy-store-test-$PID"
New-Item -ItemType Directory -Force $work | Out-Null
$signed = Join-Path $work $msix.Name
Copy-Item $msix.FullName $signed
$certificate = $null
$trusted = $null
try {
    # Sign a copy with a throwaway code-signing certificate, and trust it for this machine.
    $certificate = New-SelfSignedCertificate -Type Custom -Subject $identity.Publisher -KeyUsage DigitalSignature `
        -FriendlyName 'Clippy package test' -CertStoreLocation 'Cert:\CurrentUser\My' `
        -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}')
    $cer = Join-Path $work 'test.cer'
    Export-Certificate -Cert $certificate -FilePath $cer | Out-Null
    $trusted = Import-Certificate -FilePath $cer -CertStoreLocation 'Cert:\LocalMachine\TrustedPeople'

    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Recurse -Filter signtool.exe |
        Where-Object { $_.FullName -match '\\x64\\' } | Sort-Object FullName -Descending | Select-Object -First 1
    & $signtool.FullName sign /fd SHA256 /sha1 $certificate.Thumbprint /s My $signed | Out-Null
    if ($LASTEXITCODE) { throw "Signing the test package failed (signtool exit code $LASTEXITCODE)" }

    # Install it the way the Store would, with its framework dependencies.
    if ($dependencies) { Add-AppxPackage -Path $signed -DependencyPath $dependencies.FullName }
    else { Add-AppxPackage -Path $signed }
    $package = Get-AppxPackage -Name $identity.Name
    if (-not $package) { throw 'The package did not install' }
    Write-Host "Installed $($package.PackageFullName)"

    # Start it through its package identity, as the Start menu would, and check that it keeps running.
    Start-Process "shell:AppsFolder\$($package.PackageFamilyName)!App"
    Wait-Until { Get-Process Clippy -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$($package.InstallLocation)*" } } 30 'Clippy to start from its package'
    Start-Sleep -Seconds 3
    $clippy = Get-Process Clippy -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$($package.InstallLocation)*" } | Select-Object -First 1
    if (-not $clippy) { throw 'Clippy exited right after starting from its package' }
    Write-Host 'Clippy started with its package identity'

    Request-Quit $clippy
    if (-not $clippy.WaitForExit(15000)) { throw 'Clippy did not quit when asked to' }
    Write-Host 'Clippy quit cleanly'
}
finally {
    Get-AppxPackage -Name $identity.Name -ErrorAction SilentlyContinue | Remove-AppxPackage -ErrorAction SilentlyContinue
    if ($trusted) { Remove-Item "Cert:\LocalMachine\TrustedPeople\$($trusted.Thumbprint)" -ErrorAction SilentlyContinue }
    if ($certificate) { Remove-Item "Cert:\CurrentUser\My\$($certificate.Thumbprint)" -ErrorAction SilentlyContinue }
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
Write-Host 'Store package smoke test passed' -ForegroundColor Green
