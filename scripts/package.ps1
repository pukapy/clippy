<#
.SYNOPSIS
    Packages a Release build of Clippy for every channel: the installer, the portable zip and the Microsoft Store
    package. Build first with build.ps1; the CI and release workflows run both.

.DESCRIPTION
    Writes to dist\ (or -Output):
      Clippy-v<version>-setup-x64.exe              the installer (Inno Setup 6.5 or later, preinstalled on GitHub's
                                                   Windows runners)
      Clippy-v<version>-portable-x64.zip           the app folder: unzip anywhere and run Clippy.exe
      store\Clippy_<version>.0_x64.msixupload      for Partner Center (with -Store)

    The version comes from the VERSION file.

.EXAMPLE
    pwsh ./build.ps1; pwsh ./scripts/package.ps1                 # installer and portable zip

.EXAMPLE
    pwsh ./scripts/package.ps1 -Store -StoreName 12345pukapy.Clippy -StorePublisher CN=... -StorePublisherDisplayName pukapy
#>
param(
    # Where the packages go.
    [string] $Output = (Join-Path $PSScriptRoot '..\dist'),

    # Also build the Microsoft Store package.
    [switch] $Store,

    # The package identity Partner Center assigned (Product management > Product identity). Without it the Store
    # package carries placeholders: fine for checking that it builds, not for uploading.
    [string] $StoreName,
    [string] $StorePublisher,
    [string] $StorePublisherDisplayName,

    # The app's name in the Store, exactly as reserved in Partner Center (e.g. "Clippy: Clipboard History"). The
    # package must carry it; without it the package is named "Clippy".
    [string] $StoreDisplayName,

    # Skip the installer (when Inno Setup isn't installed).
    [switch] $NoInstaller
)
$ErrorActionPreference = 'Stop'

$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim()
$app = Join-Path $root 'bin\x64\Release\Clippy'
if (-not (Test-Path (Join-Path $app 'Clippy.exe'))) { throw "No Release build in $app. Build first: pwsh ./build.ps1" }
New-Item -ItemType Directory -Force $Output | Out-Null
$Output = (Resolve-Path $Output).Path

# ------------------------------------------------------------------------------------------------------------- staging
# Exactly what ships: the app without debug symbols or the linker's by-products (Clippy.lib, Clippy.exp), with its
# license and third-party notices.
$staging = Join-Path $root 'obj\package\Clippy'
Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $staging | Out-Null
& robocopy.exe $app $staging /E /XF *.pdb *.lib *.exp /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw "Copying the app failed (robocopy exit code $LASTEXITCODE)" }
Copy-Item (Join-Path $root 'LICENSE'), (Join-Path $root 'THIRD-PARTY-NOTICES.md') $staging

# A package says nothing about the machine that built it.
# - No file carries the folder it was built in (build\Common.props keeps it out of the binaries); checked here, as
#   plain and as UTF-16 text, so that a new leak fails the packaging instead of shipping.
# - Every file gets one time, written as UTC wall-clock time: the installer and the zip record local time, which would
#   tell the builder's time zone. On CI's runners, whose clock is UTC, this is simply the time of packaging.
$latin1 = [System.Text.Encoding]::Latin1
$buildFolder = $root.TrimEnd('\')
$needles = @($buildFolder, $latin1.GetString([System.Text.Encoding]::Unicode.GetBytes($buildFolder)))
$leaking = Get-ChildItem $staging -Recurse -File | Where-Object {
    $content = $latin1.GetString([System.IO.File]::ReadAllBytes($_.FullName))
    $needles | Where-Object { $content.IndexOf($_, [StringComparison]::OrdinalIgnoreCase) -ge 0 }
}
if ($leaking) { throw "These files carry the build folder's path ($buildFolder): $($leaking.Name -join ', ')" }
$stamp = [DateTime]::SpecifyKind([DateTime]::UtcNow, [DateTimeKind]::Unspecified)
Get-ChildItem $staging -Recurse | ForEach-Object { $_.CreationTime = $stamp; $_.LastWriteTime = $stamp }
(Get-Item $staging).LastWriteTime = $stamp

# ------------------------------------------------------------------------------------------------------------- installer
if (-not $NoInstaller) {
    $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
        "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $iscc) { throw 'Inno Setup 6 not found. Install it (winget install JRSoftware.InnoSetup), or pass -NoInstaller.' }
    & $iscc /Q "/DAppVersion=$version" "/DSourceDir=$staging" "/DOutputDir=$Output" (Join-Path $root 'installer\Clippy.iss')
    if ($LASTEXITCODE) { throw "Building the installer failed (ISCC exit code $LASTEXITCODE)" }
}

# ------------------------------------------------------------------------------------------------------------- portable
# One top-level folder, so "Extract all" gives a tidy Clippy folder. Written file by file: Compress-Archive adds
# entries for the folders themselves, stamped with the local time of packaging.
$zip = Join-Path $Output "Clippy-v$version-portable-x64.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($file in Get-ChildItem $staging -Recurse -File) {
        $name = 'Clippy/' + [System.IO.Path]::GetRelativePath($staging, $file.FullName).Replace('\', '/')
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, $file.FullName, $name, [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
}
finally {
    $archive.Dispose()
}

# ------------------------------------------------------------------------------------------------------------- store
if ($Store) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $visualStudio = & $vswhere -latest -prerelease -products * -requires Microsoft.Component.MSBuild -property installationPath
    $msbuild = Join-Path $visualStudio 'MSBuild\Current\Bin\amd64\MSBuild.exe'

    # MSBuild splits -p values at ',' and ';': escape them, should Partner Center's values ever contain one.
    function ConvertTo-MSBuildValue([string] $value) { $value.Replace('%', '%25').Replace(',', '%2C').Replace(';', '%3B') }
    $properties = @('-p:Configuration=Release', '-p:Platform=x64', '-p:ClippyStore=true', "-p:AppxPackageDir=$Output\store\")
    if ($StoreName) { $properties += "-p:ClippyStoreName=$(ConvertTo-MSBuildValue $StoreName)" }
    if ($StorePublisher) { $properties += "-p:ClippyStorePublisher=$(ConvertTo-MSBuildValue $StorePublisher)" }
    if ($StorePublisherDisplayName) { $properties += "-p:ClippyStorePublisherDisplayName=$(ConvertTo-MSBuildValue $StorePublisherDisplayName)" }
    if ($StoreDisplayName) { $properties += "-p:ClippyStoreDisplayName=$(ConvertTo-MSBuildValue $StoreDisplayName)" }

    Remove-Item -Recurse -Force (Join-Path $Output 'store') -ErrorAction SilentlyContinue
    & $msbuild (Join-Path $root 'src\Clippy\Clippy.vcxproj') -nologo -v:minimal -m @properties
    if ($LASTEXITCODE) { throw 'Building the Store package failed' }
}

Get-ChildItem $Output -Recurse -File -Include *.exe, *.zip, *.msixupload |
    ForEach-Object { '{0}  ({1:N1} MB)' -f $_.FullName.Substring($Output.Length + 1), ($_.Length / 1MB) }
