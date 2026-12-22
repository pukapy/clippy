<#
.SYNOPSIS
    Restores NuGet packages and builds Clippy. Optionally formats or checks the formatting of the sources first, and
    runs static analysis or the tests after. scripts/package.ps1 turns the Release build into the installer, zip and
    Store package.

.EXAMPLE
    pwsh ./build.ps1                               # Release build

.EXAMPLE
    pwsh ./build.ps1 -Configuration Debug -Test    # Debug build, then the unit tests

.EXAMPLE
    pwsh ./build.ps1 -Format                       # clang-format every source file, then build

.EXAMPLE
    pwsh ./build.ps1 -CheckFormat -Test            # what CI runs: fail on unformatted code, build, test

.EXAMPLE
    pwsh ./build.ps1 -Analyze ClangTidy            # clang-tidy over ClippyCore, the tests and the tools

.EXAMPLE
    pwsh ./build.ps1 -Analyze ClangTidy -ChangedSince origin/main   # clang-tidy over what a branch changes

.EXAMPLE
    pwsh ./build.ps1 -Analyze Msvc                 # build everything with MSVC code analysis
#>
#Requires -Version 7.2
param(
    [ValidateSet('Debug', 'Release')] [string] $Configuration = 'Release',
    [switch] $Test,
    [switch] $Format,
    [switch] $CheckFormat,

    # Static analysis of Clippy's own sources: clang-tidy with .clang-tidy, or MSVC code analysis (/analyze) of the
    # whole build. The findings are listed in obj\analysis-<tool>.txt and never fail the build.
    [ValidateSet('ClangTidy', 'Msvc')] [string] $Analyze,

    # With -Analyze ClangTidy: only the sources changed since this commit, a changed header through its .cpp file.
    # Without it, clang-tidy covers ClippyCore, the tests and the tools. The app's own sources (src\Clippy) are
    # analyzed only when changed: each parses the whole C++/WinRT projection, minutes apiece, and MSVC code analysis
    # covers them anyway.
    [string] $ChangedSince,

    # With -Analyze ClangTidy: at most this many of the app's sources, minutes apiece; the rest are listed as not
    # analyzed. CI passes its core count, so they take a single parallel round and the job stays within its time limit.
    [ValidateRange(0, [int]::MaxValue)] [int] $MaxAppSources = [int]::MaxValue
)
$ErrorActionPreference = 'Stop'

# Formatting must not depend on whichever Visual Studio update is installed: clang-format releases lay out the same
# code slightly differently. This exact version formats the sources; CI installs it with pip.
$ClangFormatVersion = '20.1.8'

# The same goes for clang-tidy's findings. Visual Studio's own clang-tidy comes without clang's built-in headers and
# cannot parse the Windows SDK, so the build from pip is the one that counts.
$ClangTidyVersion = '20.1.0'

# One finding per line, as each tool prints it.
$ClangTidyPattern = '^(?<file>[A-Za-z]:\\.+?):(?<line>\d+):(?<column>\d+): (?:warning|error): (?<message>.+) \[(?<check>[^\]]+)\]$'
$MsvcPattern = '^\s*(?:\d+>)?(?<file>[A-Za-z]:\\.+?)\((?<line>\d+)(?:,(?<column>\d+))?\): warning (?<check>C\d+): (?<message>.+?)(?: \[[^\]]+\])?$'

# Visual Studio 2026 (the v145 toolset) with the "Desktop development with C++" workload.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$visualStudio = & $vswhere -latest -prerelease -products * -requires Microsoft.Component.MSBuild -property installationPath
if (-not $visualStudio) { throw 'Visual Studio not found. Install it with the "Desktop development with C++" workload.' }
$msbuild = Join-Path $visualStudio 'MSBuild\Current\Bin\amd64\MSBuild.exe'

# The first binary of the pinned version: the tool's environment variable (CLANG_FORMAT, CLANG_TIDY), then Visual
# Studio's, then any on the PATH.
function Find-LlvmTool([string] $Name, [string] $Version, [string] $PipVersion) {
    $candidates = @([Environment]::GetEnvironmentVariable($Name.Replace('-', '_').ToUpperInvariant())) +
        (@("VC\Tools\Llvm\x64\bin\$Name.exe", "Common7\IDE\VC\vcpackages\$Name.exe") | ForEach-Object { Join-Path $visualStudio $_ }) +
        @(Get-Command $Name -All -ErrorAction SilentlyContinue | ForEach-Object Source)
    $tool = $candidates | Where-Object { $_ -and (Test-Path $_) } |
        Where-Object { (& $_ --version) -match "version $([regex]::Escape($Version))\b" } | Select-Object -First 1
    if (-not $tool) { throw "$Name $Version not found. Install it: pip install $Name==$PipVersion" }
    $tool
}

# Clippy's own code: src, tests and tools, without what the build generates. Third-party code lives elsewhere.
function Test-OwnSource([string] $Path) {
    $relative = [IO.Path]::GetRelativePath($PSScriptRoot, [IO.Path]::GetFullPath($Path))
    $relative -match '^(src|tests|tools)\\' -and $relative -notmatch '\\Generated Files\\'
}

# Turns a tool's output lines into findings in Clippy's own code, with paths relative to the repository.
filter ConvertTo-Finding([string] $Pattern) {
    if ($_ -match $Pattern -and (Test-OwnSource $Matches.file)) {
        [pscustomobject]@{
            File    = [IO.Path]::GetRelativePath($PSScriptRoot, [IO.Path]::GetFullPath($Matches.file)).Replace('\', '/')
            Line    = [int]$Matches.line
            Column  = [int]$Matches.column
            Check   = $Matches.check
            Message = $Matches.message.Trim()
        }
    }
}

# Writes obj\<platform>\<configuration>\compile_commands.json from every project's compile commands, which carry the
# exact flags of the real build (build/CompileDatabase.targets). Returns its path.
function Write-CompileDatabase {
    $targets = Join-Path $PSScriptRoot 'build\CompileDatabase.targets'
    $projects = Get-ChildItem "$PSScriptRoot\src", "$PSScriptRoot\tests", "$PSScriptRoot\tools" -Recurse -Filter *.vcxproj
    $entries = foreach ($project in $projects) {
        $result = & $msbuild $project.FullName -nologo -t:ClippyCompileCommands -getTargetResult:ClippyCompileCommands `
            "-p:Configuration=$Configuration" -p:Platform=x64 "-p:SolutionDir=$PSScriptRoot\" "-p:ForceImportAfterCppTargets=$targets"
        if ($LASTEXITCODE) { throw "Reading the compile commands of $($project.Name) failed" }
        foreach ($command in ($result -join "`n" | ConvertFrom-Json).TargetResults.ClippyCompileCommands.Items) {
            foreach ($file in $command.Files -split ';') {
                [ordered]@{ directory = $command.WorkingDirectory; file = $file; command = "cl.exe $($command.Arguments) `"$file`"" }
            }
        }
    }
    $database = Join-Path $PSScriptRoot "obj\x64\$Configuration\compile_commands.json"
    New-Item -ItemType Directory -Force (Split-Path $database) | Out-Null
    ConvertTo-Json @($entries) | Set-Content $database
    $database
}

# The source files clang-tidy analyzes: see -ChangedSince. Full paths.
function Get-ClangTidyScope {
    if (-not $ChangedSince) {
        return Get-ChildItem "$PSScriptRoot\src\ClippyCore", "$PSScriptRoot\tests", "$PSScriptRoot\tools" -Recurse -Filter *.cpp |
            ForEach-Object FullName
    }
    $changed = git -C $PSScriptRoot diff --name-only $ChangedSince -- src tests tools
    if ($LASTEXITCODE) { throw "Listing the files changed since $ChangedSince failed" }
    $changed | Where-Object { $_ -match '\.(h|cpp)$' } | ForEach-Object { Join-Path $PSScriptRoot ($_ -replace '\.h$', '.cpp') } |
        Where-Object { (Test-Path $_) -and (Test-OwnSource $_) } | Sort-Object -Unique
}

# clang-tidy over the scope, on all cores. /WX- keeps compiler warnings from becoming errors that would hide the
# findings.
function Invoke-ClangTidy([string[]] $Sources) {
    $clangTidy = Find-LlvmTool clang-tidy $ClangTidyVersion $ClangTidyVersion
    $database = Write-CompileDatabase
    $known = @((Get-Content $database -Raw | ConvertFrom-Json).file | ForEach-Object { [IO.Path]::GetFullPath($_) })
    $sources = @($Sources | Where-Object { $known -contains $_ })
    Write-Host "clang-tidy: analyzing $($sources.Count) files"
    $directory = Split-Path $database
    $sources | ForEach-Object -ThrottleLimit ([Environment]::ProcessorCount) -Parallel {
        & $using:clangTidy -p $using:directory --quiet --extra-arg=/WX- $_ 2>$null
    } | ConvertTo-Finding -Pattern $ClangTidyPattern
}

# Names the app sources -MaxAppSources left out, on the console and in the job summary, with the command that
# analyzes them locally.
function Write-SkippedSources([string[]] $Sources) {
    if (-not $Sources) {
        return
    }
    $names = @($Sources | ForEach-Object { [IO.Path]::GetRelativePath($PSScriptRoot, $_).Replace('\', '/') })
    $note = "Not analyzed, to stay within the time limit: $($names.Count) app sources. To analyze them, run " +
        '`pwsh ./build.ps1 -Analyze ClangTidy -ChangedSince origin/main`.'
    Write-Host "`n$note"
    $names | ForEach-Object { Write-Host "  $_" }
    if ($env:GITHUB_ACTIONS) {
        Add-Content $env:GITHUB_STEP_SUMMARY (@('', $note, '') + @($names | ForEach-Object { "- ``$_``" }))
    }
}

# Escapes text for a GitHub Actions workflow command.
function Format-WorkflowText([string] $Text, [switch] $Property) {
    $escaped = $Text.Replace('%', '%25').Replace("`r", '%0D').Replace("`n", '%0A')
    if ($Property) { $escaped = $escaped.Replace(':', '%3A').Replace(',', '%2C') }
    $escaped
}

# Lists the findings in obj\<Report> and prints a count per check. In GitHub Actions, the first findings also become
# annotations (GitHub shows at most 50 per job) and the job summary counts them all. When nothing was analyzed, Note
# says so in their place.
function Write-Findings([string] $Title, [string] $Report, [object[]] $Findings, [string] $Note) {
    $Findings = @($Findings | Sort-Object File, Line, Column, Check -Unique)
    $byCheck = $Findings | Group-Object Check | Sort-Object @{ Expression = 'Count'; Descending = $true }, Name
    $reportPath = Join-Path $PSScriptRoot "obj\$Report"
    New-Item -ItemType Directory -Force (Split-Path $reportPath) | Out-Null  # a run without a build has no obj\ yet
    Set-Content $reportPath ($Findings | ForEach-Object { '{0}:{1}:{2}: {3}: {4}' -f $_.File, $_.Line, $_.Column, $_.Check, $_.Message })
    if ($Note) {
        Write-Host "`n${Title}: $Note"
        if ($env:GITHUB_ACTIONS) {
            Add-Content $env:GITHUB_STEP_SUMMARY @("### $Title", '', $Note)
        }
        return
    }

    Write-Host "`n${Title}: $($Findings.Count) findings in Clippy's sources"
    $byCheck | ForEach-Object { Write-Host ('{0,6}  {1}' -f $_.Count, $_.Name) }
    Write-Host "All of them: $reportPath"

    if ($env:GITHUB_ACTIONS) {
        foreach ($finding in $Findings | Select-Object -First 50) {
            $location = "file=$($finding.File),line=$($finding.Line),col=$($finding.Column)"
            Write-Host "::warning $location,title=$(Format-WorkflowText $finding.Check -Property)::$(Format-WorkflowText $finding.Message)"
        }
        $summary = @("### ${Title}: $($Findings.Count) findings", '', '| Check | Findings |', '|---|---:|') +
            @($byCheck | ForEach-Object { "| ``$($_.Name)`` | $($_.Count) |" }) + @('', "The full list is in the ``$Report`` artifact.")
        Add-Content $env:GITHUB_STEP_SUMMARY $summary
    }
}

if ($Format -or $CheckFormat) {
    $clangFormat = Find-LlvmTool clang-format $ClangFormatVersion $ClangFormatVersion
    $sources = Get-ChildItem -Path "$PSScriptRoot\src", "$PSScriptRoot\tests", "$PSScriptRoot\tools" -Recurse -Include *.h, *.cpp |
        Where-Object { $_.FullName -notmatch '\\Generated Files\\' }
    if ($CheckFormat) {
        & $clangFormat --dry-run --Werror --style=file $sources.FullName
        if ($LASTEXITCODE) { throw 'Some files are not formatted. Run: pwsh ./build.ps1 -Format' }
        Write-Host "All $($sources.Count) source files are formatted"
    }
    else {
        & $clangFormat -i --style=file $sources.FullName
        if ($LASTEXITCODE) { throw 'clang-format failed' }
        Write-Host "Formatted $($sources.Count) files"
    }
}

$solution = Join-Path $PSScriptRoot 'Clippy.sln'
& $msbuild $solution -nologo -v:minimal -t:restore -p:RestorePackagesConfig=true
if ($LASTEXITCODE) { throw 'NuGet restore failed' }

# clang-tidy needs a build only for the app's sources, which include headers the build generates.
$clangTidyScope = @()
$skippedAppSources = @()
if ($Analyze -eq 'ClangTidy') {
    $clangTidyScope = @(Get-ClangTidyScope)
    $skippedAppSources = @($clangTidyScope -match '\\src\\Clippy\\' | Select-Object -Skip $MaxAppSources)
    $clangTidyScope = @($clangTidyScope | Where-Object { $skippedAppSources -notcontains $_ })
}
$needsBuild = $Analyze -ne 'ClangTidy' -or $Test -or ($clangTidyScope -match '\\src\\Clippy\\')

# MSVC code analysis runs inside the compiler. Its findings go to a log file, not the console.
$analysisArguments = @()
if ($Analyze -eq 'Msvc') {
    $analysisLog = Join-Path $PSScriptRoot 'obj\analysis-msvc.log'
    New-Item -ItemType Directory -Force (Split-Path $analysisLog) | Out-Null
    $analysisArguments = '-p:RunCodeAnalysis=true', '-clp:ErrorsOnly', "-flp:LogFile=$analysisLog;WarningsOnly"
}
if ($needsBuild) {
    & $msbuild $solution -nologo -v:minimal -m "-p:Configuration=$Configuration" -p:Platform=x64 @analysisArguments
    if ($LASTEXITCODE) { throw 'Build failed' }
}

switch ($Analyze) {
    'ClangTidy' {
        if ($clangTidyScope) {
            Write-Findings 'clang-tidy' 'analysis-clang-tidy.txt' (Invoke-ClangTidy $clangTidyScope)
        }
        elseif (-not $skippedAppSources) {
            Write-Findings 'clang-tidy' 'analysis-clang-tidy.txt' @() -Note 'No C++ sources changed; nothing to analyze.'
        }
        else {
            Write-Findings 'clang-tidy' 'analysis-clang-tidy.txt' @() -Note 'Every changed source is an app source past the limit.'
        }
        Write-SkippedSources $skippedAppSources
    }
    'Msvc' { Write-Findings 'MSVC code analysis' 'analysis-msvc.txt' (Get-Content $analysisLog | ConvertTo-Finding -Pattern $MsvcPattern) }
}

if ($Test) {
    & "$PSScriptRoot\bin\x64\$Configuration\ClippyTests.exe"
    if ($LASTEXITCODE) { throw 'Tests failed' }
}

if ($needsBuild) {
    Write-Host "`nClippy: $PSScriptRoot\bin\x64\$Configuration\Clippy\Clippy.exe" -ForegroundColor Green
}
