# Sourced by the other scripts on Linux. Does nothing on macOS.
if [[ $(uname -s) == Linux ]]; then
    lb_cache="${XDG_CACHE_HOME:-$HOME/.cache}/LastBullet"
    lb_tools="$lb_cache/tools"
    lb_libs="$lb_tools/usr/lib/$(uname -m)-linux-gnu"
    PATH="$lb_tools/usr/bin:$PATH"
    export PATH
    # On WSL, Mesa may choose its software renderer. Ask for the Direct3D 12
    # driver, which reaches the Windows graphics card, and prefer the NVIDIA
    # one on laptops with two. Values already set by the user win.
    if [[ -e /dev/dxg ]]; then
        export GALLIUM_DRIVER="${GALLIUM_DRIVER:-d3d12}"
        export MESA_D3D12_DEFAULT_ADAPTER_NAME="${MESA_D3D12_DEFAULT_ADAPTER_NAME:-NVIDIA}"
    fi
fi
