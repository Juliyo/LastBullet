#!/bin/bash
# Runs the game on the graphics card under WSL: run-wsl.sh [--build DIR] [game options]
set -euo pipefail

cd "$(dirname "$0")/.."
source scripts/linux-env.sh
build=build
if [[ ${1:-} == --build ]]; then
    build=${2:?Expected a build directory}
    shift 2
fi
if [[ ! -x $build/LastBullet ]]; then
    echo "Missing $build/LastBullet. Run ./scripts/build.sh first." >&2
    exit 1
fi
# The sound libraries tools.sh keeps in the cache, when the system lacks them.
if [[ -e $lb_libs/libpulse.so.0 ]]; then
    export LD_LIBRARY_PATH="$lb_libs:$lb_libs/pulseaudio${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
# WSLg cannot hold the mouse for the game; this script does it from Windows.
if [[ -e /dev/dxg ]] && command -v powershell.exe >/dev/null && command -v wslpath >/dev/null; then
    export LASTBULLET_MOUSE_HELPER="${LASTBULLET_MOUSE_HELPER-$(wslpath -w scripts/wsl-mouse.ps1)}"
fi
exec "$build/LastBullet" "$@"
