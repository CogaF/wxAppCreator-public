#!/usr/bin/env bash
set -u

INI_PATH="${WXAC_TOOLCHAINS_INI:-${XDG_CONFIG_HOME:-$HOME/.config}/wxAppCreator/toolchains.ini}"
mkdir -p "$(dirname "$INI_PATH")"

check_cmd() {
    command -v "$1" >/dev/null 2>&1
}

GCC_FOUND=0
GCC_VER="not found"
GCC_PATH=""
if check_cmd g++ && check_cmd gcc; then
    GCC_FOUND=1
    GCC_PATH="$(command -v g++)"
    GCC_VER="$(g++ --version | head -n 1)"
fi

CLANG_FOUND=0
CLANG_VER="not found"
CLANG_PATH=""
if check_cmd clang++ && check_cmd clang; then
    CLANG_FOUND=1
    CLANG_PATH="$(command -v clang++)"
    CLANG_VER="$(clang++ --version | head -n 1)"
fi

cat > "$INI_PATH" <<EOF
[gcc]
found=$GCC_FOUND
runnable=$GCC_FOUND
path=$GCC_PATH
version=$GCC_VER

[clang]
found=$CLANG_FOUND
runnable=$CLANG_FOUND
path=$CLANG_PATH
version=$CLANG_VER
EOF

echo "=== wxAppCreator Linux Compiler & Toolchain Check ==="
echo "INI written: $INI_PATH"
echo ""
echo "[gcc]   found=$GCC_FOUND  ($GCC_VER)"
echo "[clang] found=$CLANG_FOUND  ($CLANG_VER)"
echo ""
echo "=== Build Tools ==="
for tool in cmake ninja pkg-config git python3 wx-config; do
    if check_cmd "$tool"; then
        ver="$("$tool" --version 2>/dev/null | head -n 1)"
        echo "  [OK]      $tool -> ${ver:-$(command -v "$tool")}"
    else
        echo "  [MISSING] $tool"
    fi
done

echo ""
if [ "$GCC_FOUND" -eq 0 ] || ! check_cmd cmake || ! check_cmd git; then
    echo "Install missing base tools on Debian/Ubuntu/Linux Mint:"
    echo "  sudo apt-get update && sudo apt-get install -y build-essential cmake ninja-build pkg-config git libwxgtk3.2-dev libgl1-mesa-dev"
elif ! check_cmd wx-config; then
    echo "wxWidgets dev package not found (wx-config missing). Install on Debian/Ubuntu/Linux Mint:"
    echo "  sudo apt-get install -y libwxgtk3.2-dev libgl1-mesa-dev"
fi
