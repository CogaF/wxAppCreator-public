#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
OUTPUT_DIR="$SCRIPT_DIR/Output"
BUILD_DIR="$REPO_DIR/_build_linux_release"
WX_PREFIX="${WX_PREFIX:-}"
BUILD_WX=0
WX_VERSION="${WX_VERSION:-3.3.3}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --wx-prefix)
            WX_PREFIX="$2"
            shift 2
            ;;
        --build-wx)
            BUILD_WX=1
            shift
            ;;
        --wx-version)
            WX_VERSION="$2"
            shift 2
            ;;
        -h|--help)
            echo "Usage: $0 [--wx-prefix <dir>] [--build-wx] [--wx-version 3.3.3]"
            exit 0
            ;;
        *)
            echo "Unknown option: $1"
            exit 1
            ;;
    esac
done

ARCH="$(dpkg --print-architecture 2>/dev/null || uname -m)"
UNAME_ARCH="$(uname -m)"

if [[ -z "$WX_PREFIX" ]]; then
    for cand in "$HOME/wx-${WX_VERSION}" "/opt/wx-${WX_VERSION}" "${WXWIN:-}"; do
        if [[ -n "$cand" && -x "$cand/bin/wx-config" ]]; then
            WX_PREFIX="$cand"
            break
        fi
    done
fi

if [[ "$BUILD_WX" -eq 1 || -z "$WX_PREFIX" ]] && ! command -v wx-config >/dev/null 2>&1; then
    WX_SRC="${WX_SRC:-$HOME/wxWidgets-${WX_VERSION}}"
    WX_PREFIX="${WX_PREFIX:-$HOME/wx-${WX_VERSION}}"
    echo "[wx] Building static wxWidgets ${WX_VERSION} into $WX_PREFIX ..."
    if [[ ! -d "$WX_SRC/.git" ]]; then
        git clone --depth 1 --branch "v${WX_VERSION}" --recurse-submodules --shallow-submodules \
            https://github.com/wxWidgets/wxWidgets.git "$WX_SRC"
    fi
    cmake -S "$WX_SRC" -B "$WX_SRC/_build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DwxBUILD_SHARED=OFF \
        -DwxBUILD_SAMPLES=OFF \
        -DwxBUILD_TESTS=OFF \
        -DCMAKE_INSTALL_PREFIX="$WX_PREFIX"
    cmake --build "$WX_SRC/_build" --parallel
    cmake --install "$WX_SRC/_build"
fi

CMAKE_EXTRA=()
if [[ -n "$WX_PREFIX" ]]; then
    export PATH="$WX_PREFIX/bin:$PATH"
    CMAKE_EXTRA+=(-DCMAKE_PREFIX_PATH="$WX_PREFIX" -DwxWidgets_CONFIG_EXECUTABLE="$WX_PREFIX/bin/wx-config")
fi

echo "[build] Configuring wxAppCreator (Release) ..."
GEN_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GEN_ARGS=(-G Ninja)
fi

cmake -S "$REPO_DIR" -B "$BUILD_DIR" "${GEN_ARGS[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_GUI=ON \
    "${CMAKE_EXTRA[@]}"

cmake --build "$BUILD_DIR" --parallel
ctest --test-dir "$BUILD_DIR" --output-on-failure

if [[ ! -x "$BUILD_DIR/wxappcreator" ]]; then
    echo "[ERROR] GUI executable wxappcreator was not built (check wxWidgets)."
    exit 1
fi
if [[ ! -x "$BUILD_DIR/wxappcreator-cli" ]]; then
    echo "[ERROR] CLI executable wxappcreator-cli was not built."
    exit 1
fi

RAW_VER="$(tr -d '[:space:]' < "$REPO_DIR/VERSION")"
DEB_VER="$RAW_VER"

mkdir -p "$OUTPUT_DIR"

stage_payload() {
    local dst="$1"
    mkdir -p "$dst"
    cp "$BUILD_DIR/wxappcreator" "$dst/wxappcreator"
    cp "$BUILD_DIR/wxappcreator-cli" "$dst/wxappcreator-cli"
    chmod 0755 "$dst/wxappcreator" "$dst/wxappcreator-cli"
    if command -v strip >/dev/null 2>&1; then
        strip --strip-unneeded "$dst/wxappcreator" "$dst/wxappcreator-cli" || true
    fi

    for d in libraries modules presets tools art; do
        cp -a "$REPO_DIR/$d" "$dst/"
    done
    if [[ -d "$REPO_DIR/docs" ]]; then
        cp -a "$REPO_DIR/docs" "$dst/"
    fi

    # Copy skeleton excluding local build/git artifacts
    mkdir -p "$dst/skeleton"
    tar -C "$REPO_DIR/skeleton" \
        --exclude='.git' --exclude='.vs' --exclude='Builds' --exclude='obj' \
        -cf - . | tar -C "$dst/skeleton" -xf -

    for f in VERSION LICENSE.md NOTICE CHANGELOG.md README.md; do
        if [[ -f "$REPO_DIR/$f" ]]; then
            cp "$REPO_DIR/$f" "$dst/$f"
        fi
    done
    cp "$SCRIPT_DIR/wxAppCreator.cfg.default" "$dst/wxAppCreator.cfg"
}

archive_if_large() {
    local fpath="$1"
    local sz
    sz="$(stat -c%s "$fpath")"
    if [[ "$sz" -ge 20971520 ]]; then
        if command -v 7z >/dev/null 2>&1; then
            7z a -t7z -mx=9 -mmt=on -y "${fpath}.7z" "$fpath" >/dev/null
            echo "[OK] >= 20 MB ($sz bytes) -> archived to ${fpath}.7z"
        elif command -v 7za >/dev/null 2>&1; then
            7za a -t7z -mx=9 -mmt=on -y "${fpath}.7z" "$fpath" >/dev/null
            echo "[OK] >= 20 MB ($sz bytes) -> archived to ${fpath}.7z"
        else
            echo "[WARN] $fpath is >= 20 MB ($sz bytes) but 7z is not installed."
        fi
    fi
}

# 1. Build .deb package
if command -v dpkg-deb >/dev/null 2>&1; then
    DEB_STAGE="$BUILD_DIR/deb_stage"
    rm -rf "$DEB_STAGE"
    mkdir -p "$DEB_STAGE/DEBIAN" \
             "$DEB_STAGE/opt/wxappcreator" \
             "$DEB_STAGE/usr/local/bin" \
             "$DEB_STAGE/usr/share/applications" \
             "$DEB_STAGE/usr/share/pixmaps"

    stage_payload "$DEB_STAGE/opt/wxappcreator"
    ln -sf /opt/wxappcreator/wxappcreator "$DEB_STAGE/usr/local/bin/wxappcreator"
    ln -sf /opt/wxappcreator/wxappcreator-cli "$DEB_STAGE/usr/local/bin/wxappcreator-cli"
    if [[ -f "$REPO_DIR/art/app.png" ]]; then
        cp "$REPO_DIR/art/app.png" "$DEB_STAGE/usr/share/pixmaps/wxappcreator.png"
    fi

    cat > "$DEB_STAGE/usr/share/applications/wxappcreator.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=wxAppCreator
Comment=Configurable project generator for wxWidgets C++20 applications
Exec=/opt/wxappcreator/wxappcreator
Icon=wxappcreator
Terminal=false
Categories=Development;IDE;
EOF

    cat > "$DEB_STAGE/DEBIAN/control" <<EOF
Package: wxappcreator
Version: ${DEB_VER}
Section: devel
Priority: optional
Architecture: ${ARCH}
Maintainer: Fation Coga <cogaf.git@gmail.com>
Depends: libc6 (>= 2.35), libgtk-3-0, libgl1, git, cmake
Recommends: g++, ninja-build, pkg-config
Description: Configurable project generator for wxWidgets C++20 applications
 Generates ready-to-build wxWidgets C++20 projects with optional modules,
 multi-OS/multi-IDE targets (CMake, VS Code, Code::Blocks, Visual Studio),
 and Dependency Doctor. Includes both GUI (wxappcreator) and CLI (wxappcreator-cli).
EOF

    DEB_OUT="$OUTPUT_DIR/wxappcreator_${DEB_VER}_${ARCH}.deb"
    dpkg-deb --build --root-owner-group "$DEB_STAGE" "$DEB_OUT"
    echo "[OK] Built .deb: $DEB_OUT"
    archive_if_large "$DEB_OUT"
fi

# 2. Build portable .tar.gz with install.sh / uninstall.sh
TAR_NAME="wxAppCreator-${RAW_VER}-linux-${UNAME_ARCH}"
TAR_STAGE="$BUILD_DIR/$TAR_NAME"
rm -rf "$TAR_STAGE"
stage_payload "$TAR_STAGE"

cat > "$TAR_STAGE/install.sh" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
PREFIX="${1:-/opt/wxappcreator}"
SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "Installing wxAppCreator into $PREFIX ..."
sudo mkdir -p "$PREFIX" /usr/local/bin /usr/share/applications /usr/share/pixmaps
sudo cp -a "$SRC_DIR"/. "$PREFIX/"
sudo ln -sf "$PREFIX/wxappcreator" /usr/local/bin/wxappcreator
sudo ln -sf "$PREFIX/wxappcreator-cli" /usr/local/bin/wxappcreator-cli
if [[ -f "$PREFIX/art/app.png" ]]; then
    sudo cp "$PREFIX/art/app.png" /usr/share/pixmaps/wxappcreator.png
fi
sudo tee /usr/share/applications/wxappcreator.desktop >/dev/null <<DESK
[Desktop Entry]
Type=Application
Name=wxAppCreator
Comment=Configurable project generator for wxWidgets C++20 applications
Exec=$PREFIX/wxappcreator
Icon=wxappcreator
Terminal=false
Categories=Development;IDE;
DESK
echo "Done. Run 'wxappcreator' or 'wxappcreator-cli'."
EOF

cat > "$TAR_STAGE/uninstall.sh" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
PREFIX="${1:-/opt/wxappcreator}"
sudo rm -rf "$PREFIX" /usr/local/bin/wxappcreator /usr/local/bin/wxappcreator-cli \
    /usr/share/applications/wxappcreator.desktop /usr/share/pixmaps/wxappcreator.png
echo "Uninstalled wxAppCreator."
EOF
chmod 0755 "$TAR_STAGE/install.sh" "$TAR_STAGE/uninstall.sh"

TAR_OUT="$OUTPUT_DIR/${TAR_NAME}.tar.gz"
tar -C "$BUILD_DIR" -czf "$TAR_OUT" "$TAR_NAME"
echo "[OK] Built .tar.gz: $TAR_OUT"
archive_if_large "$TAR_OUT"
