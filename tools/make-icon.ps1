# 產生 src\DesktopSimulator\app.ico：仿 Office 2013 的書本構圖。左邊是帶透視的主色書皮，上面是白色字母；右邊是白色平板，螢幕裡有觸控點與漣漪。
# 每個尺寸各自繪製（小尺寸省略細節），不是縮圖，才不會糊掉。
param(
    [string]$IconPath = (Join-Path $PSScriptRoot '..\src\DesktopSimulator\app.ico'),
    [string]$PreviewPath = ''
)

Add-Type -AssemblyName System.Drawing

$IconSizes = 16, 24, 32, 48, 64, 128, 256
$DetailedFromSize = 48
$LetterText = 'D'
$LetterFontName = 'Segoe UI'
$AccentColor = [System.Drawing.Color]::FromArgb(255, 26, 115, 200)
$BodyColor = [System.Drawing.Color]::White
$ScreenColor = [System.Drawing.Color]::FromArgb(255, 222, 236, 250)
$LetterColor = [System.Drawing.Color]::White
$GlyphColor = [System.Drawing.Color]::White

function New-RoundedRectanglePath([single]$x, [single]$y, [single]$width, [single]$height, [single]$radius) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $diameter = [math]::Min($radius * 2, [math]::Min($width, $height))
    $path.AddArc($x, $y, $diameter, $diameter, 180, 90)
    $path.AddArc($x + $width - $diameter, $y, $diameter, $diameter, 270, 90)
    $path.AddArc($x + $width - $diameter, $y + $height - $diameter, $diameter, $diameter, 0, 90)
    $path.AddArc($x, $y + $height - $diameter, $diameter, $diameter, 90, 90)
    $path.CloseFigure()
    return $path
}

function New-PolygonPath($points) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddPolygon([System.Drawing.PointF[]]$points)
    return $path
}

function New-Point([double]$x, [double]$y) {
    return New-Object System.Drawing.PointF ([single]$x), ([single]$y)
}

# 座標都以邊長的比例給出
function Draw-Tablet($graphics, [double]$size, [bool]$detailed) {
    $outlineWidth = [math]::Max(1, $size * 0.03)
    $body = New-RoundedRectanglePath ($size * 0.50) ($size * 0.17) ($size * 0.46) ($size * 0.66) ($size * 0.05)
    $bodyBrush = New-Object System.Drawing.SolidBrush $BodyColor
    $outlinePen = New-Object System.Drawing.Pen $AccentColor, $outlineWidth
    $graphics.FillPath($bodyBrush, $body)
    $graphics.DrawPath($outlinePen, $body)

    # 書皮蓋住左側一小段，所以螢幕與觸控點以露出來的部分置中
    $visibleLeft = 0.56
    $visibleRight = 0.96
    $centerX = $size * ($visibleLeft + $visibleRight) / 2
    $centerY = $size * 0.50
    if ($detailed) {
        $screenInset = $size * 0.045
        $screen = New-RoundedRectanglePath ($size * $visibleLeft + $screenInset) ($size * 0.17 + $screenInset) ($size * ($visibleRight - $visibleLeft) - 2 * $screenInset - $outlineWidth) ($size * 0.66 - 2 * $screenInset) ($size * 0.02)
        $screenBrush = New-Object System.Drawing.SolidBrush $ScreenColor
        $graphics.FillPath($screenBrush, $screen)
        $screenBrush.Dispose()
        $screen.Dispose()

        $ripplePen = New-Object System.Drawing.Pen $AccentColor, ([math]::Max(1, $size * 0.02))
        foreach ($rippleRadius in ($size * 0.115), ($size * 0.075)) {
            $graphics.DrawEllipse($ripplePen, $centerX - $rippleRadius, $centerY - $rippleRadius, 2 * $rippleRadius, 2 * $rippleRadius)
        }
        $ripplePen.Dispose()
        $touchRadius = $size * 0.04
    } else {
        $touchRadius = $size * 0.11
    }
    $touchBrush = New-Object System.Drawing.SolidBrush $AccentColor
    $graphics.FillEllipse($touchBrush, $centerX - $touchRadius, $centerY - $touchRadius, 2 * $touchRadius, 2 * $touchRadius)
    foreach ($disposable in $body, $bodyBrush, $outlinePen, $touchBrush) { $disposable.Dispose() }
}

function Draw-Cover($graphics, [double]$size) {
    # 右緣是固定在平板旁的轉軸，比平板還高；左緣向前翻開，所以比較短
    $cover = New-PolygonPath @(
        (New-Point ($size * 0.04) ($size * 0.16)),
        (New-Point ($size * 0.56) ($size * 0.06)),
        (New-Point ($size * 0.56) ($size * 0.94)),
        (New-Point ($size * 0.04) ($size * 0.84)))
    $coverBrush = New-Object System.Drawing.SolidBrush $AccentColor
    $graphics.FillPath($coverBrush, $cover)
    foreach ($disposable in $cover, $coverBrush) { $disposable.Dispose() }
}

# 字母轉成路徑後依高度縮放、置中，不依賴字型的度量值，各尺寸的位置才一致
function Draw-Letter($graphics, [double]$size) {
    $targetHeight = $size * 0.40
    $centerX = $size * 0.29
    $centerY = $size * 0.50

    $fontFamily = New-Object System.Drawing.FontFamily $LetterFontName
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddString($LetterText, $fontFamily, [int][System.Drawing.FontStyle]::Bold, 100, (New-Object System.Drawing.PointF 0, 0), [System.Drawing.StringFormat]::GenericDefault)
    $bounds = $path.GetBounds()
    $scale = $targetHeight / $bounds.Height

    $transform = New-Object System.Drawing.Drawing2D.Matrix
    $transform.Translate([single](-($bounds.X + $bounds.Width / 2)), [single](-($bounds.Y + $bounds.Height / 2)))
    $transform.Scale([single]$scale, [single]$scale, 'Append')
    $transform.Translate([single]$centerX, [single]$centerY, 'Append')
    $path.Transform($transform)

    $letterBrush = New-Object System.Drawing.SolidBrush $LetterColor
    $graphics.FillPath($letterBrush, $path)
    foreach ($disposable in $fontFamily, $path, $transform, $letterBrush) { $disposable.Dispose() }
}
function New-IconBitmap([int]$size) {
    $bitmap = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = 'AntiAlias'
    $graphics.PixelOffsetMode = 'HighQuality'
    $graphics.Clear([System.Drawing.Color]::Transparent)

    $detailed = $size -ge $DetailedFromSize
    Draw-Tablet $graphics $size $detailed
    Draw-Cover $graphics $size
    Draw-Letter $graphics $size

    $graphics.Dispose()
    return $bitmap
}

function ConvertTo-PngBytes([System.Drawing.Bitmap]$bitmap) {
    $stream = New-Object System.IO.MemoryStream
    $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    return , $stream.ToArray()
}

function Write-IconFile([string]$path, $pngImages) {
    $headerSize = 6
    $entrySize = 16
    $stream = [System.IO.File]::Create($path)
    $writer = New-Object System.IO.BinaryWriter $stream
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$pngImages.Count)

    $offset = $headerSize + $entrySize * $pngImages.Count
    foreach ($image in $pngImages) {
        $dimensionByte = if ($image.Size -ge 256) { 0 } else { $image.Size }
        $writer.Write([byte]$dimensionByte)
        $writer.Write([byte]$dimensionByte)
        $writer.Write([byte]0)
        $writer.Write([byte]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$image.Bytes.Length)
        $writer.Write([uint32]$offset)
        $offset += $image.Bytes.Length
    }
    foreach ($image in $pngImages) {
        $writer.Write($image.Bytes)
    }
    $writer.Dispose()
}

$bitmaps = foreach ($size in $IconSizes) { @{ Size = $size; Bitmap = New-IconBitmap $size } }
$images = foreach ($entry in $bitmaps) { @{ Size = $entry.Size; Bytes = (ConvertTo-PngBytes $entry.Bitmap) } }
$resolvedIconPath = [System.IO.Path]::GetFullPath($IconPath)
Write-IconFile $resolvedIconPath $images
Write-Host "寫入 $resolvedIconPath（$($IconSizes -join ', ')）"

if ($PreviewPath) {
    $padding = 16
    $sheetWidth = [int](($IconSizes | Measure-Object -Sum).Sum + $padding * ($IconSizes.Count + 1))
    $sheet = New-Object System.Drawing.Bitmap $sheetWidth, (256 + 2 * $padding)
    $sheetGraphics = [System.Drawing.Graphics]::FromImage($sheet)
    $sheetGraphics.Clear([System.Drawing.Color]::FromArgb(255, 235, 235, 235))
    $x = $padding
    foreach ($entry in $bitmaps) {
        $sheetGraphics.DrawImage($entry.Bitmap, $x, $padding)
        $x += $entry.Size + $padding
    }
    $sheet.Save($PreviewPath)
    $sheetGraphics.Dispose()
    $sheet.Dispose()
}
foreach ($entry in $bitmaps) { $entry.Bitmap.Dispose() }
