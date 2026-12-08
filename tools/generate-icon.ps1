$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$assetsPath = Join-Path $PSScriptRoot '..\assets'
New-Item -ItemType Directory -Path $assetsPath -Force | Out-Null
$sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
## @param name Base filename for the generated PNG and ICO assets.
## @param accentColor HTML color of the stopwatch bezel and markings.
## @param symbol Glyph drawn on the watch face.
function New-ModeIcon($name, $accentColor, $symbol)
{
    $frames = @()

    foreach ($size in $sizes)
    {
        $canvasSize = $size * 4
        $canvas = New-Object System.Drawing.Bitmap $canvasSize, $canvasSize
        $graphics = [System.Drawing.Graphics]::FromImage($canvas)
        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $graphics.ScaleTransform($canvasSize / 32.0, $canvasSize / 32.0)
        $graphics.Clear([System.Drawing.Color]::Transparent)

        $accent = [System.Drawing.ColorTranslator]::FromHtml($accentColor)
        $face = [System.Drawing.ColorTranslator]::FromHtml('#151916')
        $accentBrush = [System.Drawing.SolidBrush]::new($accent)
        $faceBrush = [System.Drawing.SolidBrush]::new($face)
        $rim = [System.Drawing.Pen]::new($accent, 2)
        $outline = [System.Drawing.Pen]::new($face, 4)
        $hands = [System.Drawing.Pen]::new($accent, 2.8)
        $hands.StartCap = [System.Drawing.Drawing2D.LineCap]::Square
        $hands.EndCap = [System.Drawing.Drawing2D.LineCap]::Square
        $case = [System.Drawing.Point[]]@(
            [System.Drawing.Point]::new(9, 7), [System.Drawing.Point]::new(23, 7),
            [System.Drawing.Point]::new(28, 12), [System.Drawing.Point]::new(28, 24),
            [System.Drawing.Point]::new(23, 29), [System.Drawing.Point]::new(9, 29),
            [System.Drawing.Point]::new(4, 24), [System.Drawing.Point]::new(4, 12)
        )

        $graphics.FillRectangle($faceBrush, 10, 0, 12, 5)
        $graphics.FillRectangle($faceBrush, 13, 4, 6, 5)
        $graphics.FillRectangle($accentBrush, 11, 1, 10, 2)
        $graphics.FillRectangle($accentBrush, 15, 3, 2, 4)
        $graphics.FillPolygon($faceBrush, $case)
        $graphics.DrawPolygon($outline, $case)
        $graphics.DrawPolygon($rim, $case)
        if ($size -ge 32)
        {
            $graphics.FillRectangle($accentBrush, 6, 17, 2, 2)
            $graphics.FillRectangle($accentBrush, 24, 17, 2, 2)
        }

        switch ($symbol)
        {
            'clock'
            {
                $graphics.DrawLines($hands, [System.Drawing.Point[]]@(
                    [System.Drawing.Point]::new(15, 12),
                    [System.Drawing.Point]::new(15, 19),
                    [System.Drawing.Point]::new(20, 16)
                ))
            }
            'cup'
            {
                $graphics.FillRectangle($accentBrush, 9, 15, 10, 8)
                $graphics.DrawArc($rim, 16, 15, 7, 6, 270, 180)
                $graphics.FillRectangle($accentBrush, 12, 10, 2, 3)
                $graphics.FillRectangle($accentBrush, 16, 10, 2, 3)
            }
            'moon'
            {
                $moon = New-Object System.Drawing.Drawing2D.GraphicsPath
                $moon.AddBezier(17, 10, 11, 10, 8, 14, 9, 19)
                $moon.AddBezier(9, 19, 10, 26, 21, 29, 24, 19)
                $moon.AddBezier(24, 19, 17, 22, 12, 16, 17, 10)
                $moon.CloseFigure()
                $graphics.FillPath($accentBrush, $moon)
                $moon.Dispose()
            }
            'pause'
            {
                $graphics.FillRectangle($accentBrush, 10, 12, 4, 12)
                $graphics.FillRectangle($accentBrush, 18, 12, 4, 12)
            }
            'play'
            {
                $points = [System.Drawing.PointF[]]@(
                    [System.Drawing.PointF]::new(12, 11),
                    [System.Drawing.PointF]::new(23, 18),
                    [System.Drawing.PointF]::new(12, 25)
                )
                $graphics.FillPolygon($accentBrush, $points)
            }
        }

        $bitmap = New-Object System.Drawing.Bitmap $size, $size
        $output = [System.Drawing.Graphics]::FromImage($bitmap)
        $output.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $output.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
        $output.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $output.DrawImage($canvas, 0, 0, $size, $size)
        $stream = New-Object System.IO.MemoryStream
        $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
        $frames += ,$stream.ToArray()
        if ($size -eq 256)
        {
            [System.IO.File]::WriteAllBytes((Join-Path $assetsPath "$name.png"), $stream.ToArray())
        }

        $stream.Dispose()
        $output.Dispose()
        $bitmap.Dispose()
        $hands.Dispose()
        $outline.Dispose()
        $rim.Dispose()
        $faceBrush.Dispose()
        $accentBrush.Dispose()
        $graphics.Dispose()
        $canvas.Dispose()
    }

    # ICO directory followed by PNG frames (supported by Windows Vista and later).
    $iconStream = New-Object System.IO.MemoryStream
    $writer = New-Object System.IO.BinaryWriter $iconStream
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++)
    {
        $dimension = if ($sizes[$i] -eq 256) { 0 } else { $sizes[$i] }
        $writer.Write([byte]$dimension)
        $writer.Write([byte]$dimension)
        $writer.Write([byte]0)
        $writer.Write([byte]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$frames[$i].Length)
        $writer.Write([uint32]$offset)
        $offset += $frames[$i].Length
    }
    foreach ($frame in $frames)
    {
        $writer.Write([byte[]]$frame)
    }
    [System.IO.File]::WriteAllBytes((Join-Path $assetsPath "$name.ico"), $iconStream.ToArray())
    $writer.Dispose()
    $iconStream.Dispose()
    Write-Host "Created assets\$name.ico and assets\$name.png"
}

$focusColor = '#C4F36A'
$shortBreakColor = '#72DBC4'
$longBreakColor = '#EFB571'
New-ModeIcon 'pomodomer' $focusColor 'clock'
New-ModeIcon 'short-break' $shortBreakColor 'cup'
New-ModeIcon 'long-break' $longBreakColor 'moon'
foreach ($state in @('ready', 'paused'))
{
    $symbol = if ($state -eq 'ready') { 'play' } else { 'pause' }
    New-ModeIcon "focus-$state" $focusColor $symbol
    New-ModeIcon "short-break-$state" $shortBreakColor $symbol
    New-ModeIcon "long-break-$state" $longBreakColor $symbol
}
