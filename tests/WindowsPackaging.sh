#!/usr/bin/env bash
# Exercise the Linux packaging path with real PE imports and stand-in plugins.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
mkdir -p qt/bin qt/plugins/{platforms,multimedia} install/bin mingw/bin
cc=x86_64-w64-mingw32-gcc
echo 'int value(void) { return 42; }' > lib.c
echo 'int value(void); int main(void) { return value() != 42; }' > app.c
"$cc" -shared lib.c -o qt/bin/Qt6Core.dll
"$cc" app.c qt/bin/Qt6Core.dll -o install/bin/MMArchiveX.exe
cp install/bin/MMArchiveX.exe install/bin/mmarch.exe
"$cc" -shared lib.c -o mingw/bin/helper.dll
"$cc" -shared app.c mingw/bin/helper.dll -o qt/plugins/platforms/qwindows.dll
"$cc" -shared lib.c -o qt/plugins/multimedia/windowsmediaplugin.dll
pack=("$root/tools/package-windows.sh" install qt mingw output)
BUILD_INSTALLER=${BUILD_INSTALLER:-0} "${pack[@]}"
unzip -tq output/MMArchiveX-windows-x64.zip
unzip -Z1 output/MMArchiveX-windows-x64.zip > contents
for file in MMArchiveX.exe mmarch.exe Qt6Core.dll helper.dll qt.conf platforms/qwindows.dll multimedia/windowsmediaplugin.dll; do
    grep -Fxq "MMArchiveX/$file" contents
done
if [[ ${BUILD_INSTALLER:-0} == 1 ]]; then
    installer=output/MMArchiveX-windows-x64-setup.exe
    test -s "$installer"
    if command -v 7z >/dev/null; then
        7z x -oinstalled "$installer" >/dev/null
        unzip -q output/MMArchiveX-windows-x64.zip
        while IFS= read -r -d '' file; do
            cmp "$file" "installed/${file#MMArchiveX/}"
        done < <(find MMArchiveX -type f -print0)
    fi
fi
mv mingw/bin/helper.dll .
if "${pack[@]}" 2>errors; then exit 1; fi
grep -Fi 'Unresolved Windows import helper.dll' errors
