#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/.." && pwd)
target=${1:-}
case "$target" in
    linux-x86_64) export MMAX_SYSTEM=Linux MMAX_CPU=x86_64 MMAX_TRIPLE=x86_64-linux-gnu ;;
    linux-arm64)  export MMAX_SYSTEM=Linux MMAX_CPU=aarch64 MMAX_TRIPLE=aarch64-linux-gnu ;;
    windows-x86_64) export MMAX_SYSTEM=Windows MMAX_CPU=x86_64 MMAX_TRIPLE=x86_64-w64-mingw32 ;;
    *)
        echo "Usage: $0 {linux-x86_64|linux-arm64|windows-x86_64} [--static] [CMake options...]"
        echo "Cross builds require TARGET_ROOT and optionally TARGET_QT and QT_HOST_PATH. See README.md."
        if [[ $target == --help ]]; then exit 0; fi
        exit 2 ;;
esac
shift

variant=$target
args=(-DCMAKE_BUILD_TYPE=Release)
tests=ON
if [[ ${1:-} == --static ]]; then
    shift
    variant+=-static
    args+=(-DMMQT_STATIC=ON -DMMQT_WAYLAND_RELATIVE_MOUSE=OFF)
    tests=OFF
fi
build=${BUILD_DIR:-"$root/build-$variant"}
if [[ $(uname -s)-$(uname -m) == "$MMAX_SYSTEM-$MMAX_CPU" && -z ${TARGET_ROOT:-} ]]; then
    args+=("-DBUILD_TESTING=$tests")
    if [[ -n ${TARGET_QT:-} ]]; then args+=("-DCMAKE_PREFIX_PATH=$TARGET_QT"); fi
    native=yes
else
    native=no
    build=${BUILD_DIR:-"$root/build-cross-$variant"}
    : "${TARGET_ROOT:?Set TARGET_ROOT to a Linux sysroot or MinGW target prefix}"
    TARGET_ROOT=$(realpath -e "$TARGET_ROOT")
    export TARGET_ROOT
    if [[ ! -d $TARGET_ROOT || $TARGET_ROOT == / ]]; then
        echo "Invalid target root" >&2
        exit 2
    fi
    prefix=$TARGET_ROOT
    if [[ $MMAX_SYSTEM == Linux ]]; then prefix+=/usr; fi
    export TARGET_QT="${TARGET_QT:-$prefix}"
    TARGET_QT=$(realpath -e "$TARGET_QT")
    for tool in gcc g++; do
        command -v "$MMAX_TRIPLE-$tool" >/dev/null || { echo "Missing $MMAX_TRIPLE-$tool" >&2; exit 2; }
    done
    unset PKG_CONFIG_PATH
    export PKG_CONFIG_LIBDIR="$TARGET_QT/lib/pkgconfig:$prefix/lib/$MMAX_TRIPLE/pkgconfig:$prefix/lib/pkgconfig:$prefix/share/pkgconfig"
    if [[ $MMAX_SYSTEM == Linux ]]; then
        export PKG_CONFIG_SYSROOT_DIR="$TARGET_ROOT"
    else
        unset PKG_CONFIG_SYSROOT_DIR
        command -v "$MMAX_TRIPLE-windres" >/dev/null || { echo "Missing MinGW windres" >&2; exit 2; }
    fi
    # Debian puts host Qt's CMake tools in a multiarch directory.
    if [[ ${QT_HOST_PATH:-/usr} == /usr ]] && command -v qtpaths6 >/dev/null; then
        host_cmake=$(qtpaths6 --query QT_INSTALL_LIBS)/cmake
        args+=("-DQT_HOST_PATH_CMAKE_DIR=$host_cmake")
    fi
    args+=("-DCMAKE_TOOLCHAIN_FILE=$root/cmake/cross.cmake"
           "-DCMAKE_PREFIX_PATH=$TARGET_QT;$prefix"
           "-DQT_HOST_PATH=${QT_HOST_PATH:-/usr}"
           -DMMQT_WAYLAND_RELATIVE_MOUSE=OFF -DBUILD_TESTING=OFF)
fi

cmake -S "$root" -B "$build" -G Ninja "${args[@]}" "$@"
cmake --build "$build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
if [[ $native == yes && $tests == ON ]]; then
    (cd "$build" && ctest --output-on-failure)
fi
cmake --install "$build" --prefix "$root/dist/$variant"
