# Configures, builds and tests LastBullet with the clang toolchain from
# tools.ps1. The first time it also imports the original 2017 media (map,
# props, soldier, weapons, sounds) into ./assets, which needs LastBulletBake.
#
#   .\scripts\build.ps1            # build + tests
#   .\scripts\build.ps1 -Package   # also produces LastBullet-win64.zip
#   .\scripts\build.ps1 -Media D:\old\media   # import from a local media copy
param([switch]$Package, [string]$Media)
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot\.."
try {
    . "$PSScriptRoot\tools.ps1"
    cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE) { throw 'CMake failed' }
    cmake --build build --parallel 8
    if ($LASTEXITCODE) { throw 'Build failed' }
    if (!(Test-Path assets\characters\soldier_rocket_jump.lbanim) -or !(Test-Path assets\ui\LastBulletHUD2.png)) {
        if ($Media) { & "$PSScriptRoot\import-media.ps1" -Media $Media } else { & "$PSScriptRoot\import-media.ps1" }
    }
    ctest --test-dir build --output-on-failure
    if ($LASTEXITCODE) { throw 'Tests failed' }
    if ($Package) {
        cmake --install build --prefix dist/LastBullet
        if ($LASTEXITCODE) { throw 'Install failed' }
        Compress-Archive -Path dist/LastBullet -DestinationPath LastBullet-win64.zip -Force
    }
} finally { Pop-Location }
