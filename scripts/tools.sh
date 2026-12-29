#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/.."
source scripts/linux-env.sh

if [[ $(uname -s) == Linux ]]; then
    for tool in gcc g++ git python3 cmake ctest; do
        if ! command -v "$tool" >/dev/null; then
            echo "Missing $tool. On Ubuntu run: sudo apt install build-essential git python3 python3-venv cmake" >&2
            exit 1
        fi
    done

    # Without root, keep Ninja and the X11 and OpenGL headers in the user's
    # cache, as tools.ps1 does on Windows. System packages are used if present.
    packages=()
    command -v ninja >/dev/null || packages+=(ninja-build)
    if [[ ! -e /usr/include/X11/extensions/XInput2.h || ! -e /usr/include/X11/extensions/Xrandr.h ||
          ! -e /usr/include/X11/extensions/Xinerama.h || ! -e /usr/include/X11/Xcursor/Xcursor.h ||
          ! -e /usr/include/GL/glx.h ]] && [[ ! -f $lb_tools/x11-ready ]]; then
        packages+=(libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev
                   libxfixes-dev libxrender-dev x11proto-dev libgl-dev libglx-dev)
    fi
    # The game opens PulseAudio at run time; WSLg offers no other sound device.
    if [[ ! -e /usr/lib/$(uname -m)-linux-gnu/libpulse.so.0 && ! -e $lb_libs/libpulse.so.0 ]]; then
        packages+=(libpulse0 libsndfile1 libasyncns0 libflac12t64 libvorbis0a libvorbisenc2 libopus0
                   libogg0 libmpg123-0t64 libmp3lame0)
    fi
    if ((${#packages[@]})); then
        if ! command -v apt-get >/dev/null; then
            echo "Install Ninja and the X11 and OpenGL development packages of your distribution" >&2
            exit 1
        fi
        downloads=$(mktemp -d)
        trap 'rm -rf -- "$downloads"' EXIT
        (cd "$downloads" && apt-get download "${packages[@]}")
        mkdir -p "$lb_tools"
        for package in "$downloads"/*.deb; do
            dpkg-deb -x "$package" "$lb_tools"
        done
        # The .so links are relative to the system's runtime libraries, and the
        # static archives would be linked in their place.
        if [[ -e $lb_libs/libX11.so || -L $lb_libs/libX11.so ]]; then
            for link in "$lb_libs"/*.so; do
                name=$(readlink "$link")
                if [[ $name != /* ]]; then
                    target="/usr/lib/$(uname -m)-linux-gnu/$name"
                    if [[ ! -e $target ]]; then
                        echo "Missing $target. Run: sudo apt install xorg-dev libgl-dev" >&2
                        exit 1
                    fi
                    ln -sf "$target" "$link"
                fi
            done
            rm -f "$lb_libs"/*.a
            touch "$lb_tools/x11-ready"
        fi
    fi

    # Pillow converts the 2017 textures, as sips does on macOS.
    if ! python3 -c 'import PIL' 2>/dev/null && [[ ! -x $lb_cache/python/bin/python ]]; then
        python3 -m venv "$lb_cache/python"
        "$lb_cache/python/bin/pip" install --quiet pillow
    fi
    g++ --version
else
    for tool in clang clang++ git python3 sips cmake ctest ninja zip unzip shasum; do
        if ! command -v "$tool" >/dev/null; then
            echo "Missing $tool. Install Xcode Command Line Tools (xcode-select --install) and run: brew install cmake ninja" >&2
            exit 1
        fi
    done
    clang++ --version
fi
cmake --version
ninja --version
