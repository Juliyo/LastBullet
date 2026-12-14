# Imports the original LastBullet media folder (2017) into ./assets.
#
# The original game loaded ../media/landing.json, the OBJ props, weapons, the
# animated soldier and the sounds. This script copies what the remake needs,
# converts textures that only exist as TIFF, caps their resolution and writes
# assets/models.json, the material catalog the renderer reads.
#
#   .\scripts\import-media.ps1                      # fetches the team repository
#   .\scripts\import-media.ps1 -Media D:\old\media  # uses a local copy
param(
    [string]$Media,
    [string]$Repository = 'https://github.com/emf31/LastBullet.git',
    [int]$MaxSize = 2048,
    [string]$Baker
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Resolve-Path "$PSScriptRoot\.."
$out = Join-Path $root 'assets'

if (!$Media) {
    $cache = Join-Path $env:LOCALAPPDATA 'LastBullet\original'
    # git reports progress on stderr, which 'Stop' would treat as a failure.
    $ErrorActionPreference = 'Continue'
    if ((Test-Path -LiteralPath $cache) -and !(Test-Path -LiteralPath "$cache\.git\HEAD")) {
        # An interrupted clone or an unrelated directory must be left intact.
        $cache = Join-Path $env:LOCALAPPDATA ("LastBullet\original-" + [guid]::NewGuid().ToString('N'))
    }
    if (!(Test-Path "$cache\.git")) {
        git clone --filter=blob:none --no-checkout --depth 1 $Repository $cache
        if ($LASTEXITCODE) { throw 'git clone failed' }
    }
    git -C $cache sparse-checkout init --no-cone | Out-Null
    Set-Content -Encoding ascii "$cache\.git\info\sparse-checkout" "/Desarrollo/BulletTest/media/"
    git -C $cache read-tree -mu HEAD
    if ($LASTEXITCODE) { throw 'git checkout failed' }
    $Media = "$cache\Desarrollo\BulletTest\media"
    $ErrorActionPreference = 'Stop'
}
$Media = (Resolve-Path $Media).Path
if (!(Test-Path "$Media\landing.json")) { throw "$Media does not contain landing.json" }

# ---------------------------------------------------------------- textures --
$index = @{}
Get-ChildItem -Recurse -File $Media -Include *.png, *.jpg, *.jpeg, *.tif, *.tiff, *.tga |
    ForEach-Object { $index[$_.Name.ToLowerInvariant()] += @($_.FullName) }

function Find-Texture([string]$reference, [string]$mtlDir) {
    $reference = $reference.Trim().Trim('"').Replace('\', '/')
    foreach ($candidate in @("$Media/$reference", "$mtlDir/$reference", "$mtlDir/$(Split-Path -Leaf $reference)")) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return (Resolve-Path -LiteralPath $candidate).Path }
    }
    $leaf = Split-Path -Leaf $reference
    $stem = [IO.Path]::GetFileNameWithoutExtension($leaf).ToLowerInvariant()
    foreach ($ext in @([IO.Path]::GetExtension($leaf).ToLowerInvariant(), '.png', '.jpg', '.tif', '.tga')) {
        $hits = $index["$stem$ext"]
        if ($hits) {
            # Prefer files living next to the material, then anything else.
            $near = $hits | Where-Object { $_.StartsWith($mtlDir) } | Select-Object -First 1
            if ($near) { return $near }
            return $hits[0]
        }
    }
    return $null
}

$converted = @{}
$jpeg = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
function Convert-Texture([string]$source, [string]$kind) {
    if (!$source) { return $null }
    $key = "$source|$kind"
    if ($converted.ContainsKey($key)) { return $converted[$key] }
    $stem = [IO.Path]::GetFileNameWithoutExtension($source) -replace '[^A-Za-z0-9_\-]', '_'
    $image = [Drawing.Image]::FromFile($source)
    try {
        $alpha = $kind -eq 'albedo' -and [Drawing.Image]::IsAlphaPixelFormat($image.PixelFormat) -and
                 [IO.Path]::GetExtension($source) -ne '.jpg'
        $limit = if ($kind -eq 'albedo' -or $kind -eq 'normal') { $MaxSize } else { [Math]::Min($MaxSize, 1024) }
        $scale = [Math]::Min(1.0, $limit / [Math]::Max($image.Width, $image.Height))
        $w = [Math]::Max(1, [int]($image.Width * $scale)); $h = [Math]::Max(1, [int]($image.Height * $scale))
        $format = if ($alpha) { [Drawing.Imaging.PixelFormat]::Format32bppArgb } else { [Drawing.Imaging.PixelFormat]::Format24bppRgb }
        $bitmap = New-Object Drawing.Bitmap $w, $h, $format
        $g = [Drawing.Graphics]::FromImage($bitmap)
        $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $g.DrawImage($image, 0, 0, $w, $h)
        $g.Dispose()
        $name = "textures/$stem" + $(if ($kind -ne 'albedo') { "_$kind" } else { '' }) + $(if ($alpha) { '.png' } else { '.jpg' })
        $target = Join-Path $out $name
        if ($alpha) {
            $bitmap.Save($target, [Drawing.Imaging.ImageFormat]::Png)
        } else {
            $params = New-Object Drawing.Imaging.EncoderParameters 1
            $params.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 92L
            $bitmap.Save($target, $jpeg, $params)
        }
        $bitmap.Dispose()
    } finally { $image.Dispose() }
    $converted[$key] = $name
    return $name
}

# ------------------------------------------------------------------ models --
$catalog = [ordered]@{}
$keys = @{ 'map_kd' = 'albedo'; 'map_ks' = 'specular'; 'map_kn' = 'normal'; 'norm' = 'normal';
           'map_bump' = 'normal'; 'bump' = 'normal'; 'map_ke' = 'emissive' }

function Import-Model([string]$obj, [string]$target, [switch]$CatalogOnly) {
    if (!(Test-Path -LiteralPath $obj)) { Write-Warning "Missing $obj"; return }
    $objDir = Split-Path $obj
    $lines = Get-Content -LiteralPath $obj
    $mtlName = ($lines | Where-Object { $_ -match '^mtllib\s+' } | Select-Object -First 1) -replace '^mtllib\s+', ''
    $mtlPath = if ($mtlName) { Join-Path $objDir $mtlName.Trim() } else { $null }
    if ($mtlPath -and !(Test-Path -LiteralPath $mtlPath)) {
        # window55.obj points at window45.mtl; fall back to the material next to it.
        $mtlPath = [IO.Path]::ChangeExtension($obj, '.mtl')
    }
    $materials = @(); $current = $null
    if ($mtlPath -and (Test-Path -LiteralPath $mtlPath)) {
        foreach ($raw in Get-Content -LiteralPath $mtlPath) {
            $line = $raw.Trim()
            if ($line -match '^newmtl\s+(.+)$') {
                $current = [ordered]@{ name = $Matches[1].Trim(); color = @(1, 1, 1) }
                $materials += $current
            } elseif ($current -and $line -match '^Kd\s+([\d.eE+-]+)\s+([\d.eE+-]+)\s+([\d.eE+-]+)') {
                $current.color = @([double]$Matches[1], [double]$Matches[2], [double]$Matches[3])
            } elseif ($current -and $line -match '^(\w+)\s+(?:-\S+\s+\S+\s+)*(.+)$' -and $keys.ContainsKey($Matches[1].ToLowerInvariant())) {
                $kind = $keys[$Matches[1].ToLowerInvariant()]
                if ($Matches[2] -match 'noemisivo') { continue }
                $file = Find-Texture $Matches[2] (Split-Path $mtlPath)
                if ($file) { $current[$kind] = Convert-Texture $file $kind }
                else { Write-Warning "$(Split-Path -Leaf $mtlPath): texture $($Matches[2]) not found" }
            }
        }
    }
    if ($CatalogOnly) { $catalog[$target] = $materials; return }
    $base = [IO.Path]::ChangeExtension($target, $null).TrimEnd('.')
    $mtlOut = "$base.mtl"
    # Strip texture statements: the engine reads them from models.json so that a
    # texture shared by many props is loaded once.
    $invariant = [Globalization.CultureInfo]::InvariantCulture
    $mtlText = foreach ($m in $materials) {
        "newmtl $($m.name)"; "Kd " + (($m.color | ForEach-Object { ([double]$_).ToString($invariant) }) -join ' '); ''
    }
    Set-Content -Encoding ascii (Join-Path $out $mtlOut) $mtlText
    $leaf = Split-Path -Leaf $mtlOut
    # Polygons are fan triangulated here: raylib's OBJ reader only copes with
    # triangles and quads, and some props contain n-gons.
    $body = $lines | ForEach-Object {
        if ($_ -match '^mtllib\s+') { "mtllib $leaf" }
        elseif ($_ -match '^f\s') {
            $v = @($_.Trim() -split '\s+' | Select-Object -Skip 1)
            if ($v.Count -le 3) { $_ }
            else { for ($i = 1; $i -lt $v.Count - 1; $i++) { "f $($v[0]) $($v[$i]) $($v[$i + 1])" } }
        }
        else { $_ }
    }
    if (!$mtlName) { $body = @("mtllib $leaf") + $body }
    Set-Content -Encoding ascii (Join-Path $out $target) $body
    $catalog[$target] = $materials
}

foreach ($dir in 'maps', 'props', 'textures', 'weapons', 'items', 'sounds', 'characters') {
    New-Item -Force -ItemType Directory (Join-Path $out $dir) | Out-Null
}
Copy-Item "$Media\landing.json" "$out\maps\landing.json" -Force

$map = Get-Content "$Media\landing.json" -Raw | ConvertFrom-Json
$props = $map | Where-Object tag -eq 'Zona' | ForEach-Object { $_.o_children } | ForEach-Object nombre | Sort-Object -Unique
foreach ($name in $props) {
    $source = "$Media\Props\$name.obj"
    if (!(Test-Path -LiteralPath $source)) { $source = "$Media\Props\$($name -replace '\s*\(\d+\)$', '').obj" }
    Write-Host "prop  $name"
    Import-Model $source "props/$($name -replace '\s*\(\d+\)$', '').obj"
}
$models = [ordered]@{
    'weapons/pistol.obj'    = 'Weapons\pistolaTexturizada.obj'
    'weapons/assault.obj'   = 'Weapons\asalto.obj'
    'weapons/sniper.obj'    = 'Weapons\sniperFinalv2.obj'
    'weapons/rocket.obj'    = 'Weapons\rocket.obj'
    'items/medkit.obj'      = 'Weapons\MedkitFinalV2.obj'
    'items/platform.obj'    = 'Props\Plataforma.obj'
    'items/rocket_shell.obj'= 'Bullets\rocketbullet.obj'
}
foreach ($entry in $models.GetEnumerator()) {
    Write-Host "model $($entry.Key)"
    Import-Model "$Media\$($entry.Value)" $entry.Key
}

# The soldier is a 191 frame vertex animation (one OBJ per frame). Its
# materials are imported here, the frames are baked by LastBulletBake.
$soldier = "$Media\personaje1"
# Each clip is a different mesh (topology, UVs and material list change
# between run, idle and jump), so each one is baked on its own.
$animations = [ordered]@{
    rifle_run   = @('00', '0-16')
    rifle_idle  = @('017', '17-47')
    rifle_jump  = @('094', '94-117', 'inplace')
    rocket_run  = @('0118', '118-134')
    rocket_idle = @('0136', '136-166')
    rocket_jump = @('0168', '168-190', 'inplace')
    death       = @('048', '48-93')
}
foreach ($a in $animations.GetEnumerator()) {
    Import-Model "$soldier\$($a.Value[0]).obj" "characters/soldier_$($a.Key).lbanim" -CatalogOnly
}
if (!$Baker) {
    $Baker = Get-ChildItem "$root\build*\LastBulletBake.exe" -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if ($baker) {
    foreach ($a in $animations.GetEnumerator()) {
        & $Baker $soldier "$out\characters\soldier_$($a.Key).lbanim" $a.Value[1] $a.Value[2]
        if ($LASTEXITCODE) { throw "Baking $($a.Key) failed" }
    }
} else {
    Write-Warning 'Build LastBulletBake (scripts\build.ps1) and run this script again to bake the soldier.'
}

($catalog | ConvertTo-Json -Depth 6) | Set-Content -Encoding utf8 "$out\models.json"

$sounds = 'shootPistola.mp3', 'shoot.mp3', 'shootSniper.mp3', 'shootRocket.mp3', 'reloadPistola.mp3',
          'reloadAssault.mp3', 'reloadRifle.mp3', 'rocketReload.mp3', 'Jump.mp3', 'death1.wav', 'death2.wav',
          'death3.wav', 'death4.wav', 'health.mp3', 'pickup.wav', 'footsteps.wav', 'Aim.mp3', 'MenuSong.mp3',
          'sonidoAmbiente.mp3'
foreach ($s in $sounds) { Copy-Item "$Media\Sounds\$s" "$out\sounds\$s" -Force }

# The CEGUI artwork and fonts of the 2017 menus live in this repository.
$gui = Join-Path $root 'Desarrollo\BulletTest\GUI'
New-Item -Force -ItemType Directory "$out\ui" | Out-Null
foreach ($f in 'imagesets\LastBulletBackground.png', 'imagesets\LastBulletHeader.png', 'imagesets\LastBulletHUD2.png',
               'imagesets\LastBulletCarga.png', 'imagesets\sniper.png', 'imagesets\logo.png',
               'fonts\Jura-DemiBold.ttf', 'fonts\OpenSans.ttf', 'fonts\LicenseSIL.txt', 'fonts\LicenseApache.txt') {
    Copy-Item (Join-Path $gui $f) "$out\ui\" -Force
}
$size = (Get-ChildItem -Recurse -File $out | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Imported {0} props, {1} textures, {2:N1} MiB" -f $props.Count, $converted.Count, $size)
