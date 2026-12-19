#!/usr/bin/env bash
# Package a Release install from a Linux host without running Windows Qt tools.
set -euo pipefail
export LC_ALL=C
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
# shellcheck source=scripts/windows-imports.sh
source "$root/scripts/windows-imports.sh"
install=${1:?Expected the Windows install directory}
qt=${2:?Expected the MinGW Qt prefix}
mingw=${3:?Expected the MinGW prefix}
out=${4:-"$root/dist"}
mkdir -p "$out"
out=$(realpath "$out")
work=$(mktemp -d "$out/.windows-XXXXXX")
trap 'rm -rf -- "$work"' EXIT
bundle=$work/MMArchiveX
mkdir "$bundle"
cp "$install/bin/MMArchiveX.exe" "$install/bin/mmarch.exe" "$root/THIRD_PARTY_NOTICES.md" "$root/LICENSE" "$bundle/"
if [[ -d $install/share/licenses ]]; then cp -r "$install/share/licenses" "$bundle/"; fi

plugins=$qt/plugins
if [[ -d $qt/share/qt6/plugins ]]; then plugins=$qt/share/qt6/plugins; fi
if [[ -d $qt/lib/qt6/plugins ]]; then plugins=$qt/lib/qt6/plugins; fi
shopt -s nullglob
declare -a queue=("$bundle/MMArchiveX.exe" "$bundle/mmarch.exe")
for group in platforms multimedia imageformats iconengines styles tls networkinformation; do
    for file in "$plugins/$group/"*.dll; do
        name=${file##*/}
        if [[ $group == platforms && $name != qwindows.dll ]]; then continue; fi
        # SDKs may include both debug and release versions.
        if [[ $name == *d.dll && -f ${file%d.dll}.dll ]]; then continue; fi
        mkdir -p "$bundle/$group"
        cp "$file" "$bundle/$group/"
        queue+=("$bundle/$group/$name")
    done
done
if [[ ! -s $bundle/platforms/qwindows.dll || ! -d $bundle/multimedia ]]; then
    echo "Missing Windows platform or multimedia plugins under $plugins" >&2
    exit 1
fi
printf '[Paths]\nPlugins = .\n' > "$bundle/qt.conf"

# Index target libraries case-insensitively. Prefer the runtime shipped with Qt.
declare -A libraries=() seen=()
gcc_runtime=$(x86_64-w64-mingw32-g++ -print-file-name=libstdc++-6.dll)
for dir in "$qt/bin" "$mingw/bin" "${gcc_runtime%/*}" "$mingw/lib"; do
    for file in "$dir/"*.[dD][lL][lL]; do
        name=${file##*/}
        libraries[${name,,}]=${libraries[${name,,}]:-$file}
    done
done
add_library() {
    local key=${1,,} source
    if is_system_dll "$key" || [[ -n ${seen[$key]:-} ]]; then return; fi
    source=${libraries[$key]:-}
    if [[ -z $source ]]; then
        echo "Unresolved Windows import $1 required by $2" >&2
        exit 1
    fi
    seen[$key]=1
    cp "$source" "$bundle/"
    queue+=("$bundle/${source##*/}")
}
# Qt can load FFmpeg at runtime without ordinary PE imports.
if compgen -G "$bundle/multimedia/*ffmpeg*.dll" >/dev/null; then
    for name in "${!libraries[@]}"; do
        case "$name" in
            avcodec-*.dll|avformat-*.dll|avutil-*.dll|swresample-*.dll|swscale-*.dll)
                add_library "$name" FFmpeg ;;
        esac
    done
fi
for ((i=0; i<${#queue[@]}; i++)); do
    file=${queue[i]}
    headers=$(x86_64-w64-mingw32-objdump -p "$file" | grep -E "file format|DLL Name:")
    if [[ $headers != *"file format pei-x86-64"* ]]; then
        echo "Unexpected binary format: $file" >&2
        exit 1
    fi
    while read -r label field dll; do
        if [[ $label == DLL && $field == Name: ]]; then add_library "$dll" "$file"; fi
    done <<< "$headers"
done
test -n "${seen[qt6core.dll]:?Expected a shared Qt 6 release build}"

cd "$work"
archive=MMArchiveX-windows-x64.zip
cmake -E tar cf "$archive" --format=zip -- MMArchiveX
cmake -E tar tf "$archive" | grep -Fx 'MMArchiveX/platforms/qwindows.dll'
if [[ ${BUILD_INSTALLER:-0} == 1 ]]; then
    # Delete only files shipped by this installer, preserving user files.
    # shellcheck disable=SC2016,SC1003
    (cd MMArchiveX
     find . -type f -printf 'Delete "$INSTDIR/%P"\n'
     find . -mindepth 1 -depth -type d -printf 'RMDir "$INSTDIR/%P"\n'
    ) | tr '/' '\\' > uninstall.nsh
    makensis -V2 -NOCD "$root/tools/windows.nsi"
    mv MMArchiveX-windows-x64-setup.exe "$out/"
fi
mv "$archive" "$out/"
echo "Release package: $out/$archive"
