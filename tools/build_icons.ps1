# Rebuild the desktop icons with Windows PowerShell. These are source assets,
# so a normal CMake build does not depend on PowerShell or WPF.
using namespace System.Windows
using namespace System.Windows.Media
using namespace System.Windows.Media.Imaging
using namespace System.IO

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore, WindowsBase
$root = Join-Path $PSScriptRoot '..\art\icons'
New-Item -ItemType Directory -Force -Path $root | Out-Null

function New-Gradient([string]$from, [string]$to, [double]$angle = 90) {
    return [LinearGradientBrush]::new([ColorConverter]::ConvertFromString($from),
        [ColorConverter]::ConvertFromString($to), $angle)
}

function New-Emblem([int]$size, [bool]$server) {
    $visual = [DrawingVisual]::new()
    $dc = $visual.RenderOpen()
    $dc.PushTransform([ScaleTransform]::new($size/256, $size/256))

    # An orbital horizon for the game, three status lights for the server.
    $ice, $rim, $base = '#83eeff', '#a16bff', '#45237f'
    if ($server) { $ice, $rim, $base = '#abffda', '#21e3c2', '#035466' }
    $dc.DrawGeometry((New-Gradient $ice $rim 65), $null,
        [Geometry]::Parse('M47,9 H209 L247,47 V209 L209,247 H47 L9,209 V47 Z'))
    $dc.DrawGeometry((New-Gradient '#060e25' $base 68), $null,
        [Geometry]::Parse('M50,16 H206 L240,50 V206 L206,240 H50 L16,206 V50 Z'))
    $dc.DrawGeometry('#85061023', $null,
        [Geometry]::Parse('M16,206 Q70,168 240,131 V206 L206,240 H50 Z'))
    if ($server) {
        $dc.DrawGeometry($rim, $null, [Geometry]::Parse('M59,193 H98 L94,206 H55 Z M109,193 H148 L144,206 H105 Z M159,193 H198 L194,206 H155 Z'))
    } else {
        $dc.DrawGeometry((New-Gradient $ice $rim 12), $null,
            [Geometry]::Parse('M41,220 Q116,170 226,175 Q122,189 41,220 Z'))
    }
    if ($size -gt 24) {
        $dc.DrawGeometry($ice, $null, [Geometry]::Parse('M173,22 L176,36 191,40 176,43 173,56 170,43 155,40 170,36 Z'))
        $dc.DrawGeometry($rim, $null, [Geometry]::Parse('M82,33 L84,40 91,42 84,44 82,51 80,44 73,42 80,40 Z'))
    }

    # Italic monogram, with the diagonal cut of the 2017 wordmark.
    $lb = [Geometry]::Parse('M54,65 H88 L72,139 H117 L110,168 H32 Z
        M141,65 H197 C237,65 235,102 209,114 C236,129 217,168 181,168 H119 Z
        M168,90 H189 C202,90 199,105 186,105 H165 Z
        M160,127 H182 C197,127 193,143 179,143 H157 Z')
    $dc.PushTransform([TranslateTransform]::new(0,5))
    $dc.DrawGeometry('#040a19', $null, $lb)
    $dc.Pop()
    $dc.DrawGeometry((New-Gradient '#ffffff' $ice 73), $null, $lb)
    if ($size -ge 40) {
        $dc.DrawGeometry('#bc0c1530', $null, [Geometry]::Parse('M61,65 H66 L37,168 Z'))
    }
    $dc.Pop()
    $dc.Close()

    $frame = [RenderTargetBitmap]::new($size,$size,96,96,[PixelFormats]::Pbgra32)
    $frame.Render($visual)
    $png = [PngBitmapEncoder]::new()
    $png.Frames.Add([BitmapFrame]::Create($frame))
    $buffer = [MemoryStream]::new()
    $png.Save($buffer)
    return ,$buffer.ToArray()
}

foreach ($name in 'LastBullet','LastBulletServer') {
    $sizes = 16,20,24,32,40,48,64,96,128,256
    $frames = foreach ($size in $sizes) { New-Emblem $size ($name -eq 'LastBulletServer') }
    if ($name -eq 'LastBullet') {
        [File]::WriteAllBytes((Join-Path $root 'LastBullet.png'), $frames[-1])
    }
    $stream = [BinaryWriter]::new([File]::Create((Join-Path $root "$name.ico")))
    try {
        $stream.Write([uint16]0)
        $stream.Write([uint16]1)
        $stream.Write([uint16]$sizes.Count)
        $offset = 6 + 16 * $sizes.Count
        for ($i = 0; $i -lt $sizes.Count; $i++) {
            $s = $sizes[$i] % 256
            $stream.Write([byte[]]($s,$s,0,0,1,0,32,0))
            $stream.Write([int]$frames[$i].Length)
            $stream.Write([int]$offset)
            $offset += $frames[$i].Length
        }
        foreach ($frame in $frames) { $stream.Write([byte[]]$frame) }
    } finally { $stream.Dispose() }
}
