<#
.SYNOPSIS
    Checks the popup of the built Clippy through UI Automation, on a sample history, and saves a screenshot of each
    state it checks.

.DESCRIPTION
    Clippy starts as a UI test instance (CLIPPY_UI_REVIEW) on a scratch history seeded by clippyctl. A test instance
    runs beside an installed Clippy and never records the clipboard, registers no shortcut and leaves the startup
    entry alone. The popup is opened through the instance's message window and driven with UI Automation patterns
    only: nothing is typed and no window is brought to the front.

    Checked: the rows of the sample history, the search box filtering them, the settings page with its sections, and
    that no visible text is blank. CI runs this after the package smoke tests.

.EXAMPLE
    pwsh ./scripts/test-ui.ps1 -Screenshots dist/ui
#>
#Requires -Version 7.2
param(
    [ValidateSet('Debug', 'Release')] [string] $Configuration = 'Release',

    # Where the screenshots go: one PNG per checked state.
    [string] $Screenshots = (Join-Path (Split-Path $PSScriptRoot) 'dist\ui')
)
$ErrorActionPreference = 'Stop'

$bin = Join-Path (Split-Path $PSScriptRoot) "bin\x64\$Configuration"
$clippyExe = Join-Path $bin 'Clippy\Clippy.exe'
$clippyctlExe = Join-Path $bin 'clippyctl.exe'
foreach ($exe in $clippyExe, $clippyctlExe) {
    if (-not (Test-Path $exe)) { throw "$exe not found. Build first: pwsh ./build.ps1" }
}

Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Drawing
Add-Type -Namespace Clippy.Test -Name Native -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)]
public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string className, string title);
[DllImport("user32.dll")]
public static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);
[DllImport("user32.dll")]
public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
[DllImport("user32.dll")]
public static extern bool PrintWindow(IntPtr window, IntPtr dc, uint flags);
[DllImport("user32.dll")]
public static extern bool GetWindowRect(IntPtr window, out Rect rect);
public struct Rect { public int Left, Top, Right, Bottom; }
'@

$WM_CLOSE = 0x0010
$ShowPopupMessage = 0x8001  # MessageWindow::kShowPopupMessage, WM_APP + 1
$PrintFullContent = 2       # PW_RENDERFULLCONTENT: XAML content rendered with DirectComposition

$Automation = [System.Windows.Automation.AutomationElement]
$TreeScope = [System.Windows.Automation.TreeScope]

# Runs Condition until it returns something, or fails after Seconds.
function Wait-Until([string] $What, [scriptblock] $Condition, [int] $Seconds = 10) {
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    while ([DateTime]::UtcNow -lt $deadline) {
        $result = & $Condition
        if ($result) { return $result }
        Start-Sleep -Milliseconds 200
    }
    throw "Timed out after $Seconds s waiting for $What"
}

# The hidden message window of the Clippy process with this id.
function Find-MessageWindow([int] $ProcessId) {
    $window = [IntPtr]::Zero
    while ($true) {
        # [NullString]::Value, not $null: PowerShell would pass "" and match only windows without a title.
        $window = [Clippy.Test.Native]::FindWindowEx([IntPtr]::Zero, $window, 'Clippy.MessageWindow', [NullString]::Value)
        if ($window -eq [IntPtr]::Zero) { return $null }
        $owner = 0
        [void][Clippy.Test.Native]::GetWindowThreadProcessId($window, [ref]$owner)
        if ($owner -eq $ProcessId) { return $window }
    }
}

# The element below Parent with this AutomationId (a XAML x:Name), or nothing.
function Find-Element($Parent, [string] $AutomationId) {
    $condition = [System.Windows.Automation.PropertyCondition]::new($Automation::AutomationIdProperty, $AutomationId)
    $Parent.FindFirst($TreeScope::Descendants, $condition)
}

function Find-Visible($Parent, [string] $AutomationId) {
    $element = Find-Element $Parent $AutomationId
    if ($element -and -not $element.Current.IsOffscreen) { $element }
}

# Every visible element of this control type below Parent; with IncludeOffscreen, also those scrolled out of view.
function Find-All($Parent, $ControlType, [switch] $IncludeOffscreen) {
    $condition = [System.Windows.Automation.PropertyCondition]::new($Automation::ControlTypeProperty, $ControlType)
    @($Parent.FindAll($TreeScope::Descendants, $condition) | Where-Object { $IncludeOffscreen -or -not $_.Current.IsOffscreen })
}

function Get-Rows($Popup) {
    $list = Find-Element $Popup 'ClipList'
    if (-not $list) { return @() }
    Find-All $list ([System.Windows.Automation.ControlType]::ListItem)
}

# Fails when a visible piece of text in the popup is blank.
function Assert-NoBlankText($Popup, [string] $State) {
    $blank = @(Find-All $Popup ([System.Windows.Automation.ControlType]::Text) |
            Where-Object { [string]::IsNullOrWhiteSpace($_.Current.Name) })
    if ($blank) {
        $names = ($blank | ForEach-Object { if ($_.Current.AutomationId) { $_.Current.AutomationId } else { '(unnamed)' } }) -join ', '
        throw "$State shows $($blank.Count) blank text elements: $names"
    }
}

# Saves the window as it is drawn, without bringing it to the front.
function Save-Screenshot([IntPtr] $Window, [string] $Name) {
    $rect = [Clippy.Test.Native+Rect]::new()
    [void][Clippy.Test.Native]::GetWindowRect($Window, [ref]$rect)
    $bitmap = [System.Drawing.Bitmap]::new($rect.Right - $rect.Left, $rect.Bottom - $rect.Top)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $dc = $graphics.GetHdc()
        try { [void][Clippy.Test.Native]::PrintWindow($Window, $dc, $PrintFullContent) }
        finally { $graphics.ReleaseHdc($dc) }
        $bitmap.Save((Join-Path $Screenshots "$Name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
}

function Write-Passed([string] $Check) {
    Write-Host "  ok  $Check"
}

New-Item -ItemType Directory -Force $Screenshots | Out-Null
$data = Join-Path ([IO.Path]::GetTempPath()) "clippy-ui-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory $data | Out-Null
$env:CLIPPY_DATA_DIR = $data
$process = $null
$started = [Diagnostics.Stopwatch]::StartNew()
try {
    $seedOutput = "$(& $clippyctlExe seed)"
    $seedMatch = [regex]::Match($seedOutput, 'seeded (\d+) sample clips')
    if ($LASTEXITCODE -or -not $seedMatch.Success) { throw "clippyctl seed failed: $seedOutput" }
    $seeded = [int]$seedMatch.Groups[1].Value
    Write-Host "Seeded $seeded sample clips into $data"

    $env:CLIPPY_UI_REVIEW = '1'
    $process = Start-Process $clippyExe -ArgumentList '--background' -PassThru
    $messageWindow = Wait-Until 'the test instance to start' {
        if ($process.HasExited) { throw "Clippy exited with code $($process.ExitCode) before its window appeared" }
        Find-MessageWindow $process.Id
    } -Seconds 30
    [void][Clippy.Test.Native]::PostMessage($messageWindow, $ShowPopupMessage, [IntPtr]::Zero, [IntPtr]::Zero)

    $popupCondition = [System.Windows.Automation.AndCondition]::new(
        [System.Windows.Automation.PropertyCondition]::new($Automation::ProcessIdProperty, $process.Id),
        [System.Windows.Automation.PropertyCondition]::new($Automation::ControlTypeProperty, [System.Windows.Automation.ControlType]::Window))
    $popup = Wait-Until 'the popup' {
        $window = $Automation::RootElement.FindFirst($TreeScope::Children, $popupCondition)
        if ($window -and -not $window.Current.IsOffscreen) { $window }
    } -Seconds 15
    $popupWindow = [IntPtr]$popup.Current.NativeWindowHandle
    Write-Passed 'the popup opens'

    # The sample history.
    $expectedCount = if ($seeded -eq 1) { '1 clip' } else { "$seeded clips" }
    Wait-Until "the footer to read '$expectedCount'" { (Find-Visible $popup 'StatusText').Current.Name -eq $expectedCount } | Out-Null
    $rows = Wait-Until 'rows in the list' { $found = Get-Rows $popup; if ($found.Count -ge [Math]::Min($seeded, 5)) { , $found } }
    Write-Passed "the list shows the sample history ($($rows.Count) rows visible, footer '$expectedCount')"
    Assert-NoBlankText $popup 'The results'
    Write-Passed 'no blank text in the results'
    Save-Screenshot $popupWindow '1-results'

    # Searching.
    $searchBox = Find-Visible $popup 'SearchBox'
    $searchBox.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern).SetValue('WindowsAppSDK')
    $hits = Wait-Until 'the search to narrow the list' {
        $found = Get-Rows $popup
        if ($found.Count -ge 1 -and $found.Count -lt $rows.Count) { , $found }
    }
    $hitText = ($hits | ForEach-Object { $_.Current.Name; Find-All $_ ([System.Windows.Automation.ControlType]::Text) | ForEach-Object { $_.Current.Name } }) -join ' '
    if ($hitText -notmatch 'WindowsAppSDK') { throw "The search for 'WindowsAppSDK' shows rows without it: $hitText" }
    Write-Passed "the search box filters ($($hits.Count) of $($rows.Count) rows match 'WindowsAppSDK')"
    Save-Screenshot $popupWindow '2-search'
    $searchBox.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern).SetValue('')
    Wait-Until 'the list to come back' { (Get-Rows $popup).Count -ge $rows.Count } | Out-Null

    # The settings page.
    (Find-Visible $popup 'SettingsButton').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
    # SettingsPane, a user control, has no automation peer of its own: wait for a control on the page instead.
    Wait-Until 'the settings page' { Find-Visible $popup 'PauseSwitch' } | Out-Null
    # The page scrolls: sections further down exist but are out of view, so they are looked up whether visible or not.
    $texts = Find-All $popup ([System.Windows.Automation.ControlType]::Text) -IncludeOffscreen | ForEach-Object { $_.Current.Name }
    foreach ($section in 'Recording', 'Shortcut and look', 'Storage') {
        if ($texts -notcontains $section) { throw "The settings page has no '$section' section. It has: $($texts -join ' | ')" }
    }
    $dataFolder = (Find-Element $popup 'DataFolderText').Current.Name
    if ($dataFolder -notlike "*$(Split-Path $data -Leaf)*") { throw "The settings page names another data folder: $dataFolder" }
    Write-Passed 'the settings page opens with its sections and the scratch data folder'
    Assert-NoBlankText $popup 'The settings page'
    Write-Passed 'no blank text on the settings page'
    Save-Screenshot $popupWindow '3-settings'

    (Find-Visible $popup 'BackButton').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
    Wait-Until 'the search to come back' { Find-Visible $popup 'SearchBox' } | Out-Null
    Write-Passed 'back returns to the search'

    [void][Clippy.Test.Native]::PostMessage($messageWindow, $WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $process.WaitForExit(15000)) { throw 'The test instance did not quit within 15 s of WM_CLOSE' }
    Write-Passed 'the test instance quits'
    Write-Host "UI test passed in $([int]$started.Elapsed.TotalSeconds) s; screenshots in $Screenshots" -ForegroundColor Green
}
catch {
    # The test instance's own log says what went wrong on its side.
    $log = Join-Path $data 'clippy.log'
    if (Test-Path $log) {
        Write-Host "Last lines of the test instance's log:"
        Get-Content $log -Tail 20 | ForEach-Object { Write-Host "  $_" }
    }
    throw
}
finally {
    if ($process -and -not $process.HasExited) { $process.Kill() }
    Remove-Item Env:CLIPPY_UI_REVIEW, Env:CLIPPY_DATA_DIR -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $data -ErrorAction SilentlyContinue
}
