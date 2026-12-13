$ErrorActionPreference = 'Stop'
$root = "$env:LOCALAPPDATA\LastBullet\tools"
New-Item -Force -ItemType Directory $root | Out-Null
function Install-Archive($path, $digest, $binary) {
    if (!(Test-Path "$root\$binary")) {
        $zip = "$root\$(Split-Path -Leaf $path)"
        curl.exe -fLsS --retry 3 "https://github.com/$path" -o $zip
        if ($LASTEXITCODE -or (Get-FileHash $zip).Hash -ne $digest) { throw "Invalid download $path" }
        tar.exe -xf $zip -C $root
        if ($LASTEXITCODE) { throw "Cannot extract $zip" }
        Remove-Item -LiteralPath $zip
    }
    $env:PATH = "$(Split-Path "$root\$binary");$env:PATH"
    & "$root\$binary" --version
}
Install-Archive 'mstorsjo/llvm-mingw/releases/download/20261202/llvm-mingw-20261202-ucrt-x86_64.zip' '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158' 'llvm-mingw-20261202-ucrt-x86_64\bin\clang++.exe'
Install-Archive 'Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip' 'bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c' 'cmake-4.5.1-windows-x86_64\bin\cmake.exe'
Install-Archive 'ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip' '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65' 'ninja.exe'
