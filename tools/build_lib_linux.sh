#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 4 ]; then
    echo "Usage: $0 <srcDir> <outDir> <toolchain:gcc|clang> <jobs> [extraCmakeArgs...]"
    exit 1
fi

SRC_DIR="$1"
OUT_DIR="$2"
TOOLCHAIN="$3"
JOBS="$4"
shift 4

if [ "$TOOLCHAIN" = "clang" ]; then
    export CC="${CC:-clang}"
    export CXX="${CXX:-clang++}"
else
    export CC="${CC:-gcc}"
    export CXX="${CXX:-g++}"
fi

GEN_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GEN_ARGS=(-G Ninja)
fi

mkdir -p "$OUT_DIR"

if [ -f "$SRC_DIR/CMakeLists.txt" ]; then
    BDIR="$SRC_DIR/_build_linux_${TOOLCHAIN}"
    cmake -S "$SRC_DIR" -B "$BDIR" "${GEN_ARGS[@]}" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DCMAKE_INSTALL_PREFIX="$OUT_DIR" \
        "$@"
    cmake --build "$BDIR" --parallel "$JOBS"
    cmake --install "$BDIR"
elif [ -x "$SRC_DIR/bootstrap.sh" ] && [ -f "$SRC_DIR/boost-build.jam" ]; then
    (
        cd "$SRC_DIR"
        ./bootstrap.sh --prefix="$OUT_DIR"
        ./b2 -j"$JOBS" install --prefix="$OUT_DIR"
    )
elif [ -x "$SRC_DIR/configure" ]; then
    BDIR="$SRC_DIR/_build_linux_${TOOLCHAIN}"
    mkdir -p "$BDIR"
    (
        cd "$BDIR"
        "$SRC_DIR/configure" --prefix="$OUT_DIR"
        make -j"$JOBS"
        make install
    )
else
    echo "[WARN] No CMakeLists.txt, bootstrap.sh, or configure found in $SRC_DIR"
    exit 2
fi
