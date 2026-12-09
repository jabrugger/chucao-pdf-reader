param([string]$Source)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
$folder = [IO.Path]::Combine($root, 'assets', 'branding')
[IO.Directory]::CreateDirectory($folder) | Out-Null
$original = [IO.Path]::Combine($folder, 'chucao-original.jpg')
if ($Source) {
    $sourcePath = [IO.Path]::GetFullPath($Source)
    if ($sourcePath -ne $original) { [IO.File]::Copy($sourcePath, $original, $true) }
}
if (![IO.File]::Exists($original)) { throw 'Falta la imagen original del chucao.' }
$image = [Drawing.Image]::FromFile($original)
function Round-BrandCorners([Drawing.Bitmap]$bitmap) {
    $size = $bitmap.Width
    # The inner card starts at about 7.4% of the canvas, with a 6.6% radius.
    # Adding the white margin gives a parallel outer contour with a 14% radius.
    $radius = [single]($size * 0.14)
    $diameter = [single]($radius * 2)
    $mask = [Drawing.Bitmap]::new($size, $size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [Drawing.Graphics]::FromImage($mask)
    $path = [Drawing.Drawing2D.GraphicsPath]::new()
    try {
        $graphics.Clear([Drawing.Color]::Transparent)
        $graphics.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $path.AddArc(0, 0, $diameter, $diameter, 180, 90)
        $path.AddArc($size - $diameter, 0, $diameter, $diameter, 270, 90)
        $path.AddArc($size - $diameter, $size - $diameter, $diameter, $diameter, 0, 90)
        $path.AddArc(0, $size - $diameter, $diameter, $diameter, 90, 90)
        $path.CloseFigure()
        $graphics.FillPath([Drawing.Brushes]::White, $path)
        $corner = [int][Math]::Ceiling($radius) + 1
        for ($y = 0; $y -lt $corner; $y++) {
            for ($x = 0; $x -lt $corner; $x++) {
                foreach ($point in @(@($x, $y), @(($size - 1 - $x), $y), @($x, ($size - 1 - $y)), @(($size - 1 - $x), ($size - 1 - $y)))) {
                    $px = [int]$point[0]; $py = [int]$point[1]
                    $coverage = $mask.GetPixel($px, $py).A
                    if ($coverage -eq 255) { continue }
                    $color = $bitmap.GetPixel($px, $py)
                    $alpha = [int][Math]::Round($color.A * $coverage / 255.0)
                    $bitmap.SetPixel($px, $py, [Drawing.Color]::FromArgb($alpha, $color.R, $color.G, $color.B))
                }
            }
        }
    } finally { $path.Dispose(); $graphics.Dispose(); $mask.Dispose() }
}
function Resize-Brand([int]$size, [switch]$Rounded) {
    $bitmap = [Drawing.Bitmap]::new($size, $size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.Clear([Drawing.Color]::White)
        $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $graphics.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $graphics.DrawImage($image, [Drawing.Rectangle]::new(0, 0, $size, $size))
    } finally { $graphics.Dispose() }
    if ($Rounded) { Round-BrandCorners $bitmap }
    return $bitmap
}
try {
    $large = Resize-Brand 1024 -Rounded
    try { $large.Save([IO.Path]::Combine($folder, 'chucao.png'), [Drawing.Imaging.ImageFormat]::Png) } finally { $large.Dispose() }
    $welcomeBitmap = Resize-Brand 256
    try {
        $welcomeBitmap.Save([IO.Path]::Combine($folder, 'chucao-home.bmp'), [Drawing.Imaging.ImageFormat]::Bmp)
    } finally { $welcomeBitmap.Dispose() }
    $preview = Resize-Brand 256 -Rounded
    try { $preview.Save([IO.Path]::Combine($folder, 'chucao-icon-256.png'), [Drawing.Imaging.ImageFormat]::Png) } finally { $preview.Dispose() }
    $sizes = @(16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
    $frames = foreach ($size in $sizes) {
        $bitmap = Resize-Brand $size -Rounded
        $stream = [IO.MemoryStream]::new()
        try {
            $bitmap.Save($stream, [Drawing.Imaging.ImageFormat]::Png)
            [PSCustomObject]@{size=$size; bytes=$stream.ToArray()}
        } finally { $stream.Dispose(); $bitmap.Dispose() }
    }
    $output = [IO.File]::Create([IO.Path]::Combine($folder, 'chucao.ico'))
    $writer = [IO.BinaryWriter]::new($output)
    try {
        $writer.Write([UInt16]0); $writer.Write([UInt16]1); $writer.Write([UInt16]$frames.Count)
        $offset = 6 + 16 * $frames.Count
        foreach ($frame in $frames) {
            $dimension = if ($frame.size -eq 256) { 0 } else { $frame.size }
            $writer.Write([byte]$dimension); $writer.Write([byte]$dimension)
            $writer.Write([byte]0); $writer.Write([byte]0)
            $writer.Write([UInt16]1); $writer.Write([UInt16]32)
            $writer.Write([UInt32]$frame.bytes.Length); $writer.Write([UInt32]$offset)
            $offset += $frame.bytes.Length
        }
        foreach ($frame in $frames) { $writer.Write([byte[]]$frame.bytes) }
    } finally { $writer.Dispose() }
} finally { $image.Dispose() }
Write-Host 'Identidad preparada: PNG, bitmap de bienvenida e ICO de 10 tamaños.'
