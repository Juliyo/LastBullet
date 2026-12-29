#!/bin/bash
set -euo pipefail

usage() {
    echo "Usage: $0 [--build DIR] [--media DIR] [--package] [--skip-tests] [--fast]"
}

build=build
media=
package=false
skip_tests=false
compression=-6
while (($#)); do
    case "$1" in
        --build|-Build) build=${2:?Expected a build directory}; shift ;;
        --media|-Media) media=${2:?Expected a media directory}; shift ;;
        --package|-Package) package=true ;;
        --skip-tests|-SkipTests) skip_tests=true ;;
        --fast|-Fast) skip_tests=true; compression=-1 ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done

cd "$(dirname "$0")/.."
source scripts/linux-env.sh
if [[ $(uname -s) == Linux ]]; then
    if $package; then
        echo "--package only makes the macOS ZIP" >&2
        exit 2
    fi
    compiler=(-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++)
else
    compiler=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
fi
./scripts/tools.sh
if [[ $(uname -s) == Linux && -f $lb_tools/x11-ready ]]; then
    compiler+=("-DCMAKE_PREFIX_PATH=$lb_tools/usr" "-DCMAKE_EXE_LINKER_FLAGS=-L$lb_libs")
fi
cmake -S . -B "$build" -G Ninja "${compiler[@]}" \
    -DCMAKE_BUILD_TYPE=Release -DLB_CLIENT=ON -DBUILD_TESTING=ON
cmake --build "$build" --parallel 8

if [[ -n $media ]]; then
    ./scripts/import-media.sh --media "$media" --baker "$build/LastBulletBake"
else
    for file in maps/landing.json models.json ui/LastBulletHUD2.png sounds/footsteps.wav \
                characters/soldier_rifle_idle.lbanim characters/soldier_rocket_jump.lbanim; do
        if [[ ! -f assets/$file ]]; then
            ./scripts/import-media.sh --baker "$build/LastBulletBake"
            break
        fi
    done
fi

if ! $skip_tests; then
    ctest --test-dir "$build" --output-on-failure -j 3
fi

if $package; then
    cmake --install "$build" --prefix "$PWD/dist/LastBullet"
    archive=LastBullet-macos.zip
    temp=$(mktemp -d "$PWD/dist/package.XXXXXXXX")
    trap 'rm -f "$temp/$archive"; rmdir "$temp"' EXIT

    # Only include this install's files, never settings or old files from dist.
    prefix="$PWD/dist/LastBullet/"
    while IFS= read -r path || [[ -n $path ]]; do
        if [[ $path != "$prefix"* || $path == */../* || ! -f $path || -L $path ]]; then
            echo "Unexpected install path: $path" >&2
            exit 1
        fi
        relative=${path#"$prefix"}
        printf 'LastBullet/%s\n' "${relative#./}"
    done < "$build/install_manifest.txt" | (cd dist && zip -q -MM "$compression" "$temp/$archive" -@)
    mv -f "$temp/$archive" "$archive"
    shasum -a 256 "$archive" | tee "dist/$archive.sha256"
fi
