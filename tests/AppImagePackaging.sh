#!/usr/bin/env bash
# Inspect both payloads on one host, without FUSE or a target emulator.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
unpack=$(command -v unsquashfs || echo "$root/build-appimage/squashfs/usr/bin/unsquashfs")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export LC_ALL=C
for arch in aarch64 x86_64; do
    image="$root/dist/MMArchiveX-$arch.AppImage"
    test -x "$image"
    runtime=$("$root/tools/appimage-runtime.sh" "$arch")
    offset=$(stat -c %s "$runtime")
    cmp -n "$offset" "$runtime" "$image"
    app=$work/$arch
    "$unpack" -o "$offset" -quiet -no-progress -processors 2 -d "$app" "$image"
    test -x "$app/AppRun"
    test -x "$app/usr/bin/mmarch"
    test -s "$app/usr/share/licenses/MMArchiveX/mmarch-LICENSE"
    test -s "$app/mmarchivex.desktop"
    test -s "$app/mmarchivex.svg"
    test -s "$app/usr/bin/qt.conf"
    test -s "$app/usr/share/licenses/LICENSE"
    for plugin in platforms/libqxcb platforms/libqwayland-generic multimedia/libffmpegmediaplugin imageformats/libqsvg; do
        test -s "$app/usr/plugins/$plugin.so"
    done
    for lib in Qt6Core Qt6Widgets Qt6Multimedia avcodec avformat; do
        compgen -G "$app/usr/lib/lib$lib.so.*" >/dev/null
    done
    test ! -e "$app/usr/lib/libc.so.6"
    # shellcheck disable=SC2016
    [[ $(patchelf --print-rpath "$app/usr/bin/MMArchiveX") == '$ORIGIN/../lib' ]]
    if [[ $arch == "$(uname -m)" ]]; then
        ldd "$app/usr/bin/MMArchiveX" > "$work/imports"
        if grep -F 'not found' "$work/imports"; then exit 1; fi
        grep -F "libQt6Core.so.6 => $app/" "$work/imports"
        "$image" --appimage-version
        echo "mmarch round trip" > "$work/input.txt"
        backend=$app/usr/bin/mmarch
        "$backend" create test.lod mmiconslod "$work" "$work/input.txt"
        [[ $("$backend" list "$work/test.lod") == input.txt ]]
        mkdir "$work/extracted"
        "$backend" extract "$work/test.lod" "$work/extracted"
        cmp "$work/input.txt" "$work/extracted/input.txt"
    fi
    echo "$arch AppImage checks passed"
done
