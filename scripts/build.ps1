# Configures, builds and tests LastBullet with the local clang toolchain.
#   .\scripts\build.ps1
#   .\scripts\build.ps1 -Package -Build build-remake
#   .\scripts\build.ps1 -Media D:\old\media
#   .\scripts\build.ps1 -Package -SkipTests   (the tests already passed on this build)
#   .\scripts\build.ps1 -Package -Fast        (no tests, quicker and a little larger ZIP)
param([switch]$Package, [string]$Media, [string]$Build = 'build', [switch]$SkipTests, [switch]$Fast)
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
try {
    . "$PSScriptRoot\tools.ps1"
    cmake -S . -B $Build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE) { throw 'CMake failed' }
    cmake --build $Build --parallel 8
    if ($LASTEXITCODE) { throw 'Build failed' }

    $required = @('maps\landing.json','models.json','ui\LastBulletHUD2.png','sounds\footsteps.wav',
                  'characters\soldier_rifle_idle.lbanim','characters\soldier_rocket_jump.lbanim')
    $missing = $required | Where-Object { !(Test-Path -LiteralPath "assets\$_" -PathType Leaf) }
    if ($Media -or $missing) {
        & "$PSScriptRoot\import-media.ps1" -Media $Media -Baker "$Build\LastBulletBake.exe"
    }
    if (!$SkipTests -and !$Fast) {
        ctest --test-dir $Build --output-on-failure -j 3
        if ($LASTEXITCODE) { throw 'Tests failed' }
    }
    if ($Package) {
        cmake --install $Build --prefix dist/LastBullet
        if ($LASTEXITCODE) { throw 'Install failed' }

        # Archive only installed files. A previously launched portable copy
        # can contain private settings, screenshots or an old executable.
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $prefix = (Resolve-Path -LiteralPath 'dist\LastBullet').Path + '\'
        $output = Join-Path $PWD 'LastBullet-win64.zip'
        $temp = Join-Path $PWD ("dist\LastBullet-" + [guid]::NewGuid().ToString('N') + '.zip')
        $level = if ($Fast) { 'Fastest' } else { 'Optimal' }
        $archive = [IO.Compression.ZipFile]::Open($temp, 'Create')
        try {
            foreach ($path in (Get-Content -LiteralPath "$Build\install_manifest.txt" -Encoding UTF8)) {
                $full = [IO.Path]::GetFullPath($path)
                if (!$full.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
                    throw "Unexpected install path: $path"
                }
                $name = 'LastBullet/' + $full.Substring($prefix.Length).Replace('\','/')
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $full, $name, $level)
            }
        } finally { $archive.Dispose() }
        Move-Item -LiteralPath $temp -Destination $output -Force
        $hash = Get-FileHash -LiteralPath $output -Algorithm SHA256
        $digest = $hash.Hash.ToLowerInvariant() + '  LastBullet-win64.zip'
        Set-Content -LiteralPath 'dist\LastBullet-win64.zip.sha256' -Value $digest -Encoding Ascii
        $hash
    }
} finally { Pop-Location }
