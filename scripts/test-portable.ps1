# Test the shipping client and server from a fresh directory outside
# the project, without relying on copies of assets in the build tree.
# -Quick checks the files and plays both online Atraco arenas.
param([ValidateRange(1,65527)][int]$Port = 39622, [switch]$Quick,
      [string]$Package = 'LastBullet-win64.zip')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = Split-Path -Parent $PSScriptRoot
$zip = Join-Path $root $Package
$checksum = Get-Content -LiteralPath (Join-Path $root "dist\$Package.sha256") -Raw
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne ($checksum -split '\s+')[0]) {
    throw 'ZIP checksum mismatch. Rebuild with scripts\build.ps1 -Package.'
}

# Include a non-ANSI character to exercise the Windows Unicode path handling.
$parent = (Resolve-Path -LiteralPath ([IO.Path]::GetTempPath())).Path.TrimEnd('\')
$name = 'LastBullet ' + [char]0x661F + ' ' + [guid]::NewGuid().ToString('N')
$work = (New-Item -ItemType Directory -Path (Join-Path $parent $name)).FullName
try {
    [IO.Compression.ZipFile]::ExtractToDirectory($zip, $work)
    $game = Join-Path $work 'LastBullet'
    foreach ($file in 'LastBullet.exe','LastBulletRange.exe','LastBulletServer.exe','portable.txt','LEEME.txt',
                      'assets\maps\landing.json','art\vertice\vertice.json',
                      'art\distrito\distrito.json','art\haneul\haneul.json','art\haneul\Ground0.glb','art\haneul\props.json','art\haneul\Light.bin','art\haneul\Sky.env','art\haneul\mat\materials.json','art\haneul\props\bench.glb','art\distrito\loot_box.glb','assets\models.json',
                      'art\arsenal\Rifle.glb','art\arsenal\Burst.glb','art\arsenal\Shotgun.glb',
                      'art\props\Sedan.glb','art\colliders\Sedan.json', 'art\anim\ual.bin', 'art\outfits\Medium.rig.json','art\outfits\Medium.wear','art\outfits\Twill.png','art\fp\ArmsMedium.glb','art\fp\Carbine.json','art\tp\anim.bin','art\tp\LICENCIA.txt','art\sounds\announcer\start.wav','art\sounds\crowd\murmur.wav') {
        if (!(Test-Path -LiteralPath (Join-Path $game $file) -PathType Leaf)) {
            throw "Missing $file"
        }
    }
    $files = Get-ChildItem -LiteralPath $work -Recurse -File
    $unexpected = $files | Where-Object { $_.Name -match '^(screenshot.*|frames\.txt)$|\.(cfg|log|pdb|blend)$' }
    if ($unexpected) { throw "Unexpected files: $($unexpected.Name)" }
    Write-Host "Verified ZIP with $($files.Count) files"
    $options = @{
        Server = Join-Path $game 'LastBulletServer.exe'
        Client = Join-Path $game 'LastBullet.exe'
        WorkingDirectory = $work
        Build = $work
        Graphics = $true
        WaitForPlayers = $true
    }
    if ($Quick) {
        & "$PSScriptRoot\test-network.ps1" @options -Heist -Port $Port
        return
    }
    foreach ($vertical in $false,$true) {
        foreach ($mode in @{}, @{ Arsenal = $true }, @{ Core = $true }) {
            & "$PSScriptRoot\test-network.ps1" @options @mode -Port $Port -Vertice:$vertical
            $Port++
        }
    }
    foreach ($mode in @{ Heist = $true }, @{ Heist = $true; Haneul = $true }, @{ Distrito = $true }) {
        & "$PSScriptRoot\test-network.ps1" @options @mode -Port $Port
        $Port++
    }
} finally {
    $path = (Resolve-Path -LiteralPath $work).Path
    if ((Split-Path -Parent $path) -eq $parent -and (Split-Path -Leaf $path) -eq $name -and
        !((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        Remove-Item -LiteralPath $path -Recurse -Force
    }
}
