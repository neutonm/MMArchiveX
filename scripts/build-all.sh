#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ ${1:-} != --static ]]; then
    if [[ -z ${BUILD_INSTALLER+x} ]] && command -v makensis >/dev/null; then
        export BUILD_INSTALLER=1
    fi
    exec "$root/tools/build-release.sh" "$@"
fi

# Fully static builds still need user-supplied static Qt SDKs.
driver=$root/scripts/build.sh
# Each invocation needs its own CMake cache and dependency paths.
unset BUILD_DIR
TARGET_ROOT=${X86_64_ROOT:-} TARGET_QT=${X86_64_QT:-} "$driver" linux-x86_64 "$@"
TARGET_ROOT=${ARM64_ROOT:-} TARGET_QT=${ARM64_QT:-} "$driver" linux-arm64 "$@"
TARGET_ROOT=${MINGW_ROOT:-} TARGET_QT=${MINGW_QT:-} "$driver" windows-x86_64 "$@"
