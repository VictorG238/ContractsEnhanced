# Generates the installer artwork (no game assets: plain shapes and text drawn with GDI+).
#   powershell -NoProfile -ExecutionPolicy Bypass -File installer/make_art.ps1
# Writes installer/art/wizard-<w>x<h>.bmp (welcome/finish panel) and installer/art/small-<w>x<h>.bmp (page header icon)
# at 100-200 % DPI (Inno Setup picks the closest size), and installer/art/social-preview.png (GitHub social preview).
# Palette of the F10 panel: night slate-blue surfaces, silver rules, CONTRACTS in the logo's red.
Add-Type -AssemblyName System.Drawing
$out = Join-Path $PSScriptRoot 'art'
New-Item -ItemType Directory -Force $out | Out-Null

$bg = [System.Drawing.Color]::FromArgb(12, 15, 21)
$slate = [System.Drawing.Color]::FromArgb(30, 39, 54)
$silver = [System.Drawing.Color]::FromArgb(196, 202, 212)
$red = [System.Drawing.Color]::FromArgb(168, 26, 30)
$white = [System.Drawing.Color]::FromArgb(238, 240, 244)
$grey = [System.Drawing.Color]::FromArgb(132, 140, 154)

function Font([string]$name, [float]$size, [System.Drawing.FontStyle]$style) {
    $f = New-Object System.Drawing.Font($name, $size, $style, [System.Drawing.GraphicsUnit]::Pixel)
    if ($f.Name -ne $name) { $f = New-Object System.Drawing.Font('Segoe UI', $size, $style, [System.Drawing.GraphicsUnit]::Pixel) }
    return $f
}

function New-Canvas([int]$w, [int]$h) {
    $bmp = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.TextRenderingHint = 'AntiAliasGridFit'
    $g.Clear($bg)
    return $bmp, $g
}

# Vertical gradient from the slate band to the background, like moonlight from above.
function Fill-Night($g, [int]$w, [int]$h) {
    $rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, $slate, $bg, [float]90)
    $g.FillRectangle($brush, $rect)
}

# Welcome/finish panel. No text other than the name: the wizard is translated, the image is not.
function Wizard([int]$w, [int]$h) {
    $s = $w / 164.0          # horizontal scale and type size
    $v = $h / 314.0          # vertical scale (the panel's proportions differ slightly between DPI sizes)
    $bmp, $g = New-Canvas $w $h
    Fill-Night $g $w $h
    $brushRed = New-Object System.Drawing.SolidBrush($red)
    $brushSilver = New-Object System.Drawing.SolidBrush($silver)
    # red accent bar on the left, a silver rule under the title, a thin red rule near the bottom
    $g.FillRectangle($brushRed, 0, 0, [int](8 * $s), $h)
    $g.FillRectangle($brushSilver, [int](22 * $s), [int](156 * $v), [int](120 * $s), [int][Math]::Max(1, 2 * $s))
    $g.FillRectangle($brushRed, [int](22 * $s), [int](286 * $v), [int](28 * $s), [int][Math]::Max(1, 2 * $s))
    $small = Font 'Copperplate Gothic Bold' (12 * $s) ([System.Drawing.FontStyle]::Bold)
    $title = Font 'Copperplate Gothic Bold' (17 * $s) ([System.Drawing.FontStyle]::Bold)
    $sub = Font 'Copperplate Gothic Bold' (13 * $s) ([System.Drawing.FontStyle]::Bold)
    $g.DrawString('HITMAN', $small, $brushSilver, [float](22 * $s), [float](92 * $v))
    $g.DrawString('CONTRACTS', $title, $brushRed, [float](20 * $s), [float](108 * $v))
    $g.DrawString('ENHANCED', $sub, (New-Object System.Drawing.SolidBrush($white)), [float](22 * $s), [float](134 * $v))
    $bmp.Save((Join-Path $out "wizard-${w}x${h}.bmp"), [System.Drawing.Imaging.ImageFormat]::Bmp)
    $g.Dispose(); $bmp.Dispose()
}

function Small([int]$w, [int]$h) {
    $s = [Math]::Min($w, $h) / 55.0
    $bmp, $g = New-Canvas $w $h
    Fill-Night $g $w $h
    $bar = [int](10 * $s)
    $g.FillRectangle((New-Object System.Drawing.SolidBrush($red)), 0, $h - $bar, $w, $bar)
    $f = Font 'Copperplate Gothic Bold' (21 * $s) ([System.Drawing.FontStyle]::Bold)
    $fmt = New-Object System.Drawing.StringFormat
    $fmt.Alignment = 'Center'; $fmt.LineAlignment = 'Center'
    $g.DrawString('HC', $f, (New-Object System.Drawing.SolidBrush($silver)), (New-Object System.Drawing.RectangleF(0, 0, $w, [float]($h - $bar))), $fmt)
    $bmp.Save((Join-Path $out "small-${w}x${h}.bmp"), [System.Drawing.Imaging.ImageFormat]::Bmp)
    $g.Dispose(); $bmp.Dispose()
}

# GitHub social preview (Settings > Social preview), 1280x640 PNG.
function Social {
    $w = 1280; $h = 640
    $bmp, $g = New-Canvas $w $h
    Fill-Night $g $w $h
    $brushRed = New-Object System.Drawing.SolidBrush($red)
    $brushWhite = New-Object System.Drawing.SolidBrush($white)
    $brushSilver = New-Object System.Drawing.SolidBrush($silver)
    $brushGrey = New-Object System.Drawing.SolidBrush($grey)
    $g.FillRectangle($brushRed, 0, 0, 24, $h)
    $g.FillRectangle($brushSilver, 110, 338, 780, 4)
    $g.DrawString('HITMAN', (Font 'Copperplate Gothic Bold' 54 ([System.Drawing.FontStyle]::Bold)), $brushSilver, [float]106, [float]96)
    $g.DrawString('CONTRACTS', (Font 'Copperplate Gothic Bold' 112 ([System.Drawing.FontStyle]::Bold)), $brushRed, [float]96, [float]148)
    $g.DrawString('ENHANCED', (Font 'Copperplate Gothic Bold' 60 ([System.Drawing.FontStyle]::Bold)), $brushWhite, [float]106, [float]262)
    $g.DrawString('Widescreen, high-FPS and field-of-view fixes for Hitman: Contracts (PC)', (Font 'Segoe UI' 30 ([System.Drawing.FontStyle]::Regular)), $brushWhite, [float]110, [float]370)
    $g.DrawString('Hor+ widescreen  -  field of view up to 140 %  -  FPS limit  -  correct game speed', (Font 'Segoe UI' 24 ([System.Drawing.FontStyle]::Regular)), $brushGrey, [float]110, [float]430)
    $g.DrawString('In-game settings (F10)  -  one-click installer  -  free & open source', (Font 'Segoe UI' 24 ([System.Drawing.FontStyle]::Regular)), $brushGrey, [float]110, [float]470)
    $g.DrawString('github.com/VictorG238/ContractsEnhanced', (Font 'Segoe UI' 26 ([System.Drawing.FontStyle]::Bold)), $brushRed, [float]110, [float]550)
    $bmp.Save((Join-Path $out 'social-preview.png'), [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}

# Inno Setup's sizes for 100, 125, 150, 175 and 200 % DPI; the installer stretches the closest one to the panel.
Get-ChildItem $out -Filter *.bmp | Remove-Item
foreach ($size in @(@(164, 314), @(192, 386), @(246, 459), @(273, 556), @(328, 628))) { Wizard $size[0] $size[1] }
foreach ($size in @(@(55, 55), @(64, 68), @(83, 80), @(92, 97), @(110, 106))) { Small $size[0] $size[1] }
Social
Get-ChildItem $out | ForEach-Object { "$($_.Name) $($_.Length)" }
