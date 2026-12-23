#!/bin/bash
set -euo pipefail

usage() {
    echo "Usage: $0 [--port PORT] [--quick]"
}

port=39622
quick=false
while (($#)); do
    case "$1" in
        --quick|-Quick) quick=true ;;
        --port|-Port) port=${2:?Expected a port}; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done
max_port=65527
if $quick; then max_port=65535; fi
if [[ ! $port =~ ^[1-9][0-9]{0,4}$ || $port -gt $max_port ]]; then
    echo "Expected a starting port from 1 to $max_port" >&2
    exit 2
fi

cd "$(dirname "$0")/.."
archive=LastBullet-macos.zip
digest=$(shasum -a 256 "$archive")
if [[ $digest != "$(<"dist/$archive.sha256")" ]]; then
    echo "ZIP checksum mismatch. Rebuild with scripts/build.sh --package." >&2
    exit 1
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/LastBullet 星.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
unzip -q "$archive" -d "$work"
game="$work/LastBullet"
for file in LastBullet LastBulletServer art/icons/LastBullet.png LEEME.txt \
            assets/maps/landing.json art/vertice/vertice.json art/distrito/distrito.json \
            art/haneul/haneul.json art/haneul/Ground0.glb \
            art/distrito/loot_box.glb assets/models.json art/arsenal/Rifle.glb art/arsenal/Burst.glb \
            art/arsenal/Shotgun.glb art/props/Sedan.glb art/colliders/Sedan.json art/anim/ual.bin \
            art/outfits/Medium.rig.json art/sounds/announcer/start.wav art/sounds/crowd/murmur.wav; do
    if [[ ! -f $game/$file ]]; then
        echo "Missing $file" >&2
        exit 1
    fi
done
unexpected=$(find "$work" -type f \( -iname 'screenshot*' -o -iname frames.txt -o -iname '*.cfg' \
    -o -iname '*.log' -o -iname '*.pdb' -o -iname '*.blend' \))
if [[ -n $unexpected ]]; then
    echo "Unexpected files: $unexpected" >&2
    exit 1
fi
echo "Verified ZIP with $(find "$work" -type f | awk 'END {print NR}') files"

check() {
    ./scripts/test-network.sh --graphics --wait-for-players --build "$work" --working-directory "$game" \
        --server "$game/LastBulletServer" --client "$game/LastBullet" --port "$port" "$@"
    port=$((port + 1))
}
if $quick; then
    check --heist
else
    check
    check --arsenal
    check --core
    check --vertice
    check --vertice --arsenal
    check --vertice --core
    check --heist
    check --heist --haneul
    check --distrito
fi
