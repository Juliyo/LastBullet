# Makes everything in art/haneul again, from the scripts to the files the
# game reads. The maps of each prop are baked on the way (Cycles and maps.py),
# so allow some fifteen minutes; -Only takes the names of a few props.
#   .\scripts\export-haneul.ps1                 models, ground, city and layout
#   .\scripts\export-haneul.ps1 -Only bench,tank
#   .\scripts\export-haneul.ps1 -Textures D:\cc0   cooks the materials too
#   .\scripts\export-haneul.ps1 -Materials        only the layers made here, before the props
#   .\scripts\export-haneul.ps1 -Blend            build\Haneul.blend, by collections
# docs\haneul\LICENCIAS.md says where the textures come from.
param([string[]]$Only = @(), [string]$Textures, [switch]$Materials, [switch]$Blend, [switch]$LayoutOnly,
      [string]$Blender = "$env:LOCALAPPDATA\LastBullet\tools\blender-4.5.9-windows-x64\blender.exe",
      [string]$Python = 'python', [int]$Jobs = 7)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$env:PYTHONIOENCODING = 'utf-8'
$env:LB_PYTHON = (Get-Command $Python).Source   # build.py finishes the maps with it: Blender's own has no PIL
Push-Location $root
try {
    $blenderArguments = '-b', '--factory-startup', '--python-exit-code', '1', '--python'
    if ($Only) {
        $names = $Only -split ','
    } else {
        # Asked of the catalogue itself: part of it is put together as it loads.
        $file = Join-Path ([IO.Path]::GetTempPath()) "haneul-names-$PID.txt"
        & $Blender @blenderArguments tools\haneul\build.py -- --names $file | Out-Null
        if ($LASTEXITCODE) { throw 'Blender failed' }
        $names = @(Get-Content $file)
        Remove-Item $file
    }
    if ($Blend) {
        & $Blender @blenderArguments tools\haneul\build.py -- @names --blend (Join-Path $root 'build\Haneul.blend') | Out-Null
        if ($LASTEXITCODE) { throw 'Blender failed' }
        Write-Host 'build\Haneul.blend'
        return
    }
    if ($Textures) {
        & $Python -I tools\haneul\textures.py $Textures
        if ($LASTEXITCODE) { throw 'textures.py failed' }
        & $Python tools\haneul\pictures.py $Textures
        if ($LASTEXITCODE) { throw 'pictures.py failed' }
    }
    if ($Textures -or $Materials) {
        # The layers drawn here, the marks of use, and the table that names them all.
        foreach ($step in 'procedural.py', 'marks.py', 'materials.py') {
            & $Python "tools\haneul\$step"
            if ($LASTEXITCODE) { throw "$step failed" }
        }
    }
    if (!$LayoutOnly) {
        # The props, shared out among several copies of Blender.
        $running = foreach ($k in 0..($Jobs - 1)) {
            $part = @(for ($i = $k; $i -lt $names.Count; $i += $Jobs) { $names[$i] })
            if ($part) {
                Start-Process $Blender -ArgumentList ($blenderArguments + 'tools\haneul\build.py' + '--' + $part + '--no-maps') -PassThru -NoNewWindow `
                    -RedirectStandardOutput (Join-Path ([IO.Path]::GetTempPath()) "haneul-$k.log")
            }
        }
        $running | ForEach-Object { $null = $_.Handle; $_.WaitForExit() }
        if ($running | Where-Object { $_.ExitCode }) { throw "A prop failed: see haneul-*.log in $([IO.Path]::GetTempPath())" }
        # At the end and only once: it already takes every core, and much memory.
        & $Python tools\haneul\maps.py @names
        if ($LASTEXITCODE) { throw 'maps.py failed' }
        Write-Host "$($names.Count) props"
    }
    if (!$Only) {
        & $Blender @blenderArguments tools\haneul\ground.py -- (Join-Path $root 'art\haneul') | Select-String 'vertices'
        if ($LASTEXITCODE) { throw 'ground.py failed' }
        & $Python tools\haneul\dress.py art\haneul
        if ($LASTEXITCODE) { throw 'dress.py failed' }
        # The bots' routes as the physics of the game sees them.
        $judge = 'build\LastBulletHeistTests.exe'
        if (Test-Path $judge) {
            $env:LB_WRONG = '1'
            $closed = & $judge haneul part 0
            $env:LB_WRONG = $null
            $closed | & $Python tools\haneul\routes.py art\haneul
            if ($LASTEXITCODE) { throw 'routes.py failed' }
        } else {
            Write-Warning 'Build the game first (scripts\build.ps1): the routes of the bots were not checked.'
        }
        Write-Host 'Start the game once with --map haneul: it traces the light again (art\haneul\Light.bin).'
    }
} finally {
    Pop-Location
}
