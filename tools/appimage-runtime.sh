#!/usr/bin/env bash
set -euo pipefail
case ${1:-} in
    aarch64) digest=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 ;;
    x86_64) digest=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d ;;
    *) echo "Expected aarch64 or x86_64" >&2; exit 2 ;;
esac
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
mkdir -p "$root/build-appimage"
cd "$root/build-appimage"
version=20251108
runtime=runtime-$version-$1
if ! echo "$digest  $runtime" | sha256sum -c --status 2>/dev/null; then
    curl --proto '=https' --proto-redir '=https' -fsSL --retry 3 \
        "https://github.com/AppImage/type2-runtime/releases/download/$version/runtime-$1" -o "$runtime.part"
    echo "$digest  $runtime.part" | sha256sum -c >&2
    mv "$runtime.part" "$runtime"
fi
if ! command -v mksquashfs >/dev/null && [[ ! -x squashfs/usr/bin/mksquashfs ]]; then
    apt-get download squashfs-tools >&2
    dpkg-deb -x squashfs-tools_*.deb squashfs
fi
echo "$PWD/$runtime"
