#!/bin/bash
set -euo pipefail

usage() {
    echo "Usage: $0 --base REV [--candidate REV|worktree] [--scenario casings|coins|all]"
}

base=
candidate=worktree
scenario=all
while (($#)); do
    case "$1" in
        --base) base=${2:?Expected a base revision}; shift ;;
        --candidate) candidate=${2:?Expected a candidate revision}; shift ;;
        --scenario) scenario=${2:?Expected a scenario}; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
case "$scenario" in
    casings|coins|all) ;;
    *) usage >&2; exit 2 ;;
esac
if [[ -z $base ]]; then usage >&2; exit 2; fi

cd "$(dirname "$0")/.."
base=$(git rev-parse --verify --end-of-options "$base^{commit}")
if [[ $candidate != worktree ]]; then
    candidate=$(git rev-parse --verify --end-of-options "$candidate^{commit}")
fi
if [[ ! -f assets/maps/landing.json || ! -f assets/models.json ]]; then
    echo "Prepare assets first: cmake --preset relwithdebinfo && cmake --build --preset relwithdebinfo --target prepare-assets" >&2
    exit 2
fi

mkdir -p build
out=$(mktemp -d "$PWD/build/visuals.XXXXXXXX")
echo "Visual comparison: $out"
tmp=$(mktemp -d "$out/build.XXXXXXXX")
trap 'cmake -E remove_directory "$tmp"' EXIT
local_build="$PWD/cmake-build-relwithdebinfo"
cmake --preset relwithdebinfo > "$out/configure.log"
cmake --build --preset relwithdebinfo --target LastBulletCompareImages

# Hold assets and dependency versions fixed. Never switch the developer's checkout.
build_client() {
    local side=$1 revision=$2 source="$tmp/$1" dep
    if [[ $revision == worktree ]]; then
        cmake --build --preset relwithdebinfo --target LastBullet
        client="$local_build/LastBullet"
        return
    fi
    mkdir "$source"
    git archive "$revision" CMakeLists.txt src tools tests | tar -xf - -C "$source"
    local deps=()
    for dep in bullet enet json raylib; do
        deps+=("-DFETCHCONTENT_SOURCE_DIR_$(echo "$dep" | tr '[:lower:]' '[:upper:]')=$local_build/_deps/$dep-src")
    done
    client="$source/build/LastBullet"
    cmake -S "$source" -B "$source/build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DLB_CLIENT=ON -DBUILD_TESTING=OFF "${deps[@]}" > "$out/$side-configure.log"
    cmake --build "$source/build" --target LastBullet -j 8 > "$out/$side-build.log" || {
        tail -40 "$out/$side-build.log" >&2
        exit 2
    }
}

unset LASTBULLET_CAM LASTBULLET_FOV LASTBULLET_MAP_ONLY
export LASTBULLET_QUALITY=2
capture() {
    local side=$1 group=$2 dir="$out/$1/$2" map=$3 shot
    shift 3
    local IFS=,
    LASTBULLET_SHOTS="$*" "$client" --map "$map" --size 960x540 --shots "$dir"
    for shot in "$@"; do
        if [[ ! -s $dir/$shot ]]; then
            echo "Missing capture: $dir/$shot" >&2
            exit 2
        fi
        if [[ $side == base ]]; then
            captures+=("$group/$shot")
        fi
    done
}

run() {
    echo "Building and capturing $1 ($2)"
    build_client "$1" "$2"
    if [[ $scenario != coins ]]; then
        capture "$1" casings distrito weapon3.png aim3.png reload3.png fp-pump.png \
            fp-eject0.png fp-eject1.png fp-eject2.png fp-eject3.png fp-blast.png
    fi
    if [[ $scenario != casings ]]; then
        capture "$1" distrito distrito coins-before.png coins-burst.png coins-fall.png coins-settle.png coins-rest.png
        capture "$1" haneul haneul coins-start.png coins.png
    fi
}

captures=()
run base "$base"
run candidate "$candidate"
report="$out/report.md"
printf '### Visual regression: %s\n\n`%s` vs `%s`, quality 2\n\n' "$scenario" "$base" "$candidate" > "$report"
printf '| Capture | Resolution | Changed pixels |\n|---|---|---:|\n' >> "$report"
status=0
for name in "${captures[@]}"; do
    result=$("$local_build/LastBulletCompareImages" "$out/base/$name" "$out/candidate/$name") || {
        code=$?
        if ((code != 1)); then exit "$code"; fi
        status=1
    }
    printf '| %s | %s |\n' "$name" "$result" >> "$report"
done
cat "$report"
exit "$status"
