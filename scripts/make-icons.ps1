# Renders Clippy's app/tray icons (rounded gradient tile + Segoe Fluent clipboard glyph) into multi-size .ico files.
# Usage: pwsh scripts/make-icons.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$assets = Join-Path $PSScriptRoot '..\src\Clippy\Assets'
New-Item -ItemType Directory -Force $assets | Out-Null

function New-RoundedRect([System.Drawing.RectangleF]$r, [float]$radius) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $radius * 2
    $p.AddArc($r.X, $r.Y, $d, $d, 180, 90)
    $p.AddArc($r.Right - $d, $r.Y, $d, $d, 270, 90)
    $p.AddArc($r.Right - $d, $r.Bottom - $d, $d, $d, 0, 90)
    $p.AddArc($r.X, $r.Bottom - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

function New-IconPng([int]$size, [string]$from, [string]$to) {
    $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'HighQuality'
    $g.CompositingQuality = 'HighQuality'
    $g.Clear([System.Drawing.Color]::Transparent)

    $inset = [Math]::Max(0.5, $size * 0.02)
    $rect = New-Object System.Drawing.RectangleF($inset, $inset, ($size - 2 * $inset), ($size - 2 * $inset))
    $tile = New-RoundedRect $rect ([float]($size * 0.25))
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, [System.Drawing.ColorTranslator]::FromHtml($from), [System.Drawing.ColorTranslator]::FromHtml($to), [float]45)
    $g.FillPath($brush, $tile)

    # Soft top highlight for a bit of depth.
    $shine = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, [System.Drawing.Color]::FromArgb(46, 255, 255, 255), [System.Drawing.Color]::FromArgb(0, 255, 255, 255), [float]90)
    $g.FillPath($shine, $tile)

    # Clipboard glyph (Segoe Fluent Icons U+E77F "Paste"), centred by its real outline bounds.
    $family = New-Object System.Drawing.FontFamily('Segoe Fluent Icons')
    $glyph = New-Object System.Drawing.Drawing2D.GraphicsPath
    $glyph.AddString([string][char]0xE77F, $family, 0, [float]($size * 0.62), (New-Object System.Drawing.PointF(0, 0)), [System.Drawing.StringFormat]::GenericTypographic)
    $b = $glyph.GetBounds()
    $m = New-Object System.Drawing.Drawing2D.Matrix
    $m.Translate([float](($size - $b.Width) / 2 - $b.X), [float](($size - $b.Height) / 2 - $b.Y))
    $glyph.Transform($m)
    $g.FillPath([System.Drawing.Brushes]::White, $glyph)

    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    return , $ms.ToArray()
}

function Write-Ico([string]$path, [string]$from, [string]$to) {
    $sizes = 16, 20, 24, 32, 40, 48, 64, 256
    $images = foreach ($s in $sizes) { , (New-IconPng $s $from $to) }
    $out = New-Object System.IO.MemoryStream
    $w = New-Object System.IO.BinaryWriter($out)
    $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $s = $sizes[$i]
        $w.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
        $w.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
        $w.Write([byte]0); $w.Write([byte]0)
        $w.Write([uint16]1); $w.Write([uint16]32)
        $w.Write([uint32]$images[$i].Length); $w.Write([uint32]$offset)
        $offset += $images[$i].Length
    }
    foreach ($img in $images) { $w.Write($img) }
    $w.Flush()
    [System.IO.File]::WriteAllBytes($path, $out.ToArray())
    "wrote $path"
}

Write-Ico (Join-Path $assets 'Clippy.ico') '#8B5CF6' '#3B82F6'
Write-Ico (Join-Path $assets 'ClippyPaused.ico') '#A1A1AA' '#52525B'

# Large preview for docs.
[System.IO.File]::WriteAllBytes((Join-Path $assets 'Clippy-256.png'), (New-IconPng 256 '#8B5CF6' '#3B82F6'))

# Microsoft Store package logos (src/Clippy/Package.appxmanifest). Every logo comes at 100 % and 200 % scale, and the
# taskbar and Start menu also pick exact pixel sizes ("targetsize"), shown without a plate behind them.
$store = Join-Path $assets 'Store'
New-Item -ItemType Directory -Force $store | Out-Null

function Write-Logo([string]$path, [int]$width, [int]$height, [double]$share) {
    # The icon tile, $share of the height, centred on a transparent canvas.
    $tileSize = [int][Math]::Round($height * $share)
    $tileStream = New-Object System.IO.MemoryStream(, (New-IconPng $tileSize '#8B5CF6' '#3B82F6'))
    $tile = [System.Drawing.Image]::FromStream($tileStream)
    $canvas = New-Object System.Drawing.Bitmap($width, $height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($canvas)
    $g.Clear([System.Drawing.Color]::Transparent)
    $g.DrawImage($tile, [int](($width - $tileSize) / 2), [int](($height - $tileSize) / 2), $tileSize, $tileSize)
    $g.Dispose()
    $tile.Dispose()
    $tileStream.Dispose()
    $canvas.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $canvas.Dispose()
}

foreach ($scale in 100, 200) {
    $f = $scale / 100
    Write-Logo (Join-Path $store "Square44x44Logo.scale-$scale.png") (44 * $f) (44 * $f) 1.0
    Write-Logo (Join-Path $store "Square150x150Logo.scale-$scale.png") (150 * $f) (150 * $f) 0.5
    Write-Logo (Join-Path $store "Wide310x150Logo.scale-$scale.png") (310 * $f) (150 * $f) 0.5
    Write-Logo (Join-Path $store "StoreLogo.scale-$scale.png") (50 * $f) (50 * $f) 1.0
}
foreach ($size in 16, 24, 32, 48, 256) {
    Write-Logo (Join-Path $store "Square44x44Logo.targetsize-$($size)_altform-unplated.png") $size $size 1.0
}
"wrote the Store logos to $store"

# Installer wizard images (installer/Clippy.iss), at 100 % and 200 %: the icon on a transparent background, so it
# sits well in both the light and the dark wizard. The large one shows on the last page, the small one on the others.
$installer = Join-Path $PSScriptRoot '..\installer'
foreach ($f in 1, 2) {
    Write-Logo (Join-Path $installer "WizardImage-$($f * 100).png") (164 * $f) (314 * $f) 0.36
    Write-Logo (Join-Path $installer "WizardSmallImage-$($f * 100).png") (55 * $f) (55 * $f) 0.9
}
"wrote the installer images to $installer"
