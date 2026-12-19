#!/usr/bin/env bash
# Prepare the Windows target SDK on Linux. Never run a downloaded Windows tool.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
cache=$root/build-mingw-sdk
prefix=$cache/qt
for tool in 7z curl sha256sum make tar x86_64-w64-mingw32-{gcc,g++,ar,windres,objdump}; do
    command -v "$tool" >/dev/null || { echo "Missing $tool. See README.md for setup." >&2; exit 1; }
done
host=${QT_HOST_PATH:-/usr}
moc=$host/libexec/moc
if [[ $host == /usr ]]; then moc=/usr/lib/qt6/libexec/moc; fi
if [[ ! -x $moc || $("$moc" -v 2>&1) != "moc 6.8.2" ]]; then
    echo "Qt 6.8.2 host tools required. Install qt6-base-dev on Debian Trixie or set QT_HOST_PATH." >&2
    exit 1
fi

mkdir -p "$cache/downloads"
cd "$cache/downloads"
fetch() {
    local name=$1 url=$2 digest=$3
    if ! echo "$digest  $name" | sha256sum --check --status 2>/dev/null; then
        echo "Fetching $name"
        curl --proto '=https' --proto-redir '=https' -fLSs --retry 3 "$url" -o "$name.part"
        echo "$digest  $name.part" | sha256sum --check
        mv "$name.part" "$name"
    fi
}

base=https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_682/qt6_682
suffix=Windows-Windows_10_22H2-Mingw-Windows-Windows_10_22H2-X86_64.7z
version=6.8.2-0-202501260838
fetch qtbase.7z "$base/qt.qt6.682.win64_mingw/${version}qtbase-$suffix" \
    577dae1a94c480259960854dd2480d4ded03ab8473f5b73b3dbd1542df27d308
fetch qtsvg.7z "$base/qt.qt6.682.win64_mingw/${version}qtsvg-$suffix" \
    817d062619a1e98bbd10e067a8ee82e85a6232f5e3ca9f7787da134c61b476b3
fetch qtmultimedia.7z "$base/qt.qt6.682.addons.qtmultimedia.win64_mingw/${version}qtmultimedia-$suffix" \
    4342667e27003d68b6eadc448efd6b546e9be356ccfe75d87a49f2e7b1c749a6
fetch zlib.tar.gz https://zlib.net/fossils/zlib-1.3.1.tar.gz \
    9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23

for archive in qtbase.7z qtsvg.7z qtmultimedia.7z; do
    7z x -y "-o$prefix" "$archive" >/dev/null
done
tar -xzf zlib.tar.gz -C "$cache"
cd "$cache/zlib-1.3.1"
make -f win32/Makefile.gcc PREFIX=x86_64-w64-mingw32- -j"${CMAKE_BUILD_PARALLEL_LEVEL:-2}" libz.a
cp libz.a "$prefix/lib/"
cp zlib.h zconf.h "$prefix/include/"
touch "$prefix/.ready-6.8.2"
echo "MinGW SDK ready in $prefix"
