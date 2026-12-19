#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/.." && pwd)
driver="$root/scripts/build.sh"

build_linux() {
    local variant=$1 cpu=$2 arch=$3 sysroot=$4 qt=$5
    shift 5
    if [[ $(uname -m) != "$cpu" && -z $sysroot ]]; then
        sysroot=$root/build-sysroots/trixie-$arch
        if [[ ! -d $sysroot || ${BUILD_APPIMAGE:-1} == 1 ]]; then
            "$root/tools/setup-linux-sysroot.sh" "$arch"
        fi
    fi
    TARGET_ROOT=$sysroot TARGET_QT=$qt "$driver" "$variant" "$@"
    "$root/tools/bundle-mmarch.sh" "$variant"
    if [[ ${BUILD_APPIMAGE:-1} == 1 ]]; then
        "$root/tools/package-appimage.py" "$variant" "$cpu" "$sysroot" "$qt"
    fi
}

build_package() {
    local target=$1 variant binary=MMArchiveX
    shift
    case "$target" in
        windows-x64)
            variant=windows-x86_64
            local mingw_root=${MINGW_ROOT:-/usr/x86_64-w64-mingw32}
            local qt=${MINGW_QT:-$mingw_root}
            if [[ -z ${MINGW_QT:-} && ! -f $qt/lib/cmake/Qt6/Qt6Config.cmake ]]; then
                qt=$root/build-mingw-sdk/qt
                if [[ ! -f $qt/.ready-6.8.2 ]]; then
                    "$root/tools/setup-mingw.sh"
                fi
            fi
            if [[ ! -f $qt/lib/cmake/Qt6/Qt6Config.cmake ]]; then
                echo "Missing shared MinGW Qt SDK in $qt. Set MINGW_QT to the prefix containing lib/cmake/Qt6 and install MinGW zlib." >&2
                return 1
            fi
            TARGET_ROOT=$mingw_root TARGET_QT=$qt "$driver" windows-x86_64 "$@" -DMMQT_STATIC=OFF
            "$root/tools/bundle-mmarch.sh" "$variant"
            "$root/tools/package-windows.sh" "$root/dist/$variant" "$qt" "$mingw_root"
            return ;;
        linux-x64)
            variant=linux-x86_64
            build_linux "$variant" x86_64 amd64 "${X86_SYSROOT:-${X86_64_ROOT:-}}" "${X86_64_QT:-}" "$@" ;;
        linux-arm64)
            variant=linux-arm64
            build_linux "$variant" aarch64 arm64 "${ARM64_ROOT:-}" "${ARM64_QT:-}" "$@" ;;
    esac

    local archive="$root/dist/MMArchiveX-$target.zip"
    (
        cd "$root/dist/$variant"
        test -s "bin/$binary"
        files=("bin/$binary" bin/mmarch)
        if [[ -d share ]]; then files+=(share); fi
        cmake -E tar cf "$archive" --format=zip -- "${files[@]}"
        cmake -E tar tf "$archive" | grep -Fx "bin/$binary"
    )
    echo "Release package: $archive"
}

case ${1:-} in
    windows-x64|linux-x64|linux-arm64)
        target=$1
        shift
        build_package "$target" "$@" ;;
    --help)
        echo "Usage: $0 [windows-x64|linux-x64|linux-arm64] [-D...]" ;;
    ""|-D*)
        # Never reuse a single CMake cache across architectures.
        unset BUILD_DIR
        for target in windows-x64 linux-arm64 linux-x64; do
            build_package "$target" "$@"
        done ;;
    *) echo "Unknown target: $1" >&2; exit 2 ;;
esac
