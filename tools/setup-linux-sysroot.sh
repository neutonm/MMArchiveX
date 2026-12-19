#!/usr/bin/env bash
# Extract a target SDK without installing foreign packages or running maintainer scripts.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
case ${1:-} in
    amd64) arch=$1 cpu=x86_64 ;;
    arm64) arch=$1 cpu=aarch64 ;;
    *) echo "Usage: $0 amd64|arm64" >&2; exit 2 ;;
esac
cache=$root/build-sysroots
mkdir -p "$cache"
target=$cache/trixie-$arch
plugins=$target/usr/lib/$cpu-linux-gnu/qt6/plugins
if [[ -f $plugins/platforms/libqwayland-generic.so && -f $plugins/imageformats/libqsvg.so && -f $target/usr/lib/$cpu-linux-gnu/libwayland-cursor.so.0 ]]; then exit 0; fi
work=$(mktemp -d "$cache/.setup-$arch-XXXXXX")
trap 'rm -rf -- "$work"' EXIT
cd "$work"
mkdir -p lists/partial archives/partial sysroot empty
touch status
echo "deb [arch=$arch signed-by=/usr/share/keyrings/debian-archive-keyring.gpg] https://deb.debian.org/debian trixie main" > sources.list
cat >apt.conf <<CONFIG
Dir::Etc::Parts "$work/empty";
Dir::Etc::main "-";
Dir::Etc::sourcelist "$work/sources.list";
Dir::Etc::sourceparts "$work/empty";
Dir::State::status "$work/status";
Dir::State::lists "$work/lists";
Dir::Cache "$work";
Dir::Cache::archives "$work/archives";
APT::Architecture "$arch";
APT::Architectures { "$arch"; };
Acquire::Languages "none";
Acquire::Retries "3";
CONFIG
export APT_CONFIG=$work/apt.conf
apt-get update
if [[ -d $target ]]; then
    # Upgrade sysroots created before the AppImage plugins were included.
    (cd archives && apt-get download qt6-wayland qt6-svg-plugins libqt6svg6 \
        libqt6waylandclient6 libqt6waylandcompositor6 libqt6wlshellintegration6 libwayland-egl1 libwayland-cursor0)
    for pkg in archives/*.deb; do dpkg-deb -x "$pkg" "$target"; done
    exit 0
fi
apt-get --download-only --no-install-recommends -y install qt6-wayland qt6-svg-plugins \
    libc6-dev zlib1g-dev qt6-base-dev qt6-multimedia-dev libqt6opengl6-dev libgl-dev
for pkg in archives/*.deb; do dpkg-deb -x "$pkg" sysroot; done
for dir in lib lib64; do
    if [[ ! -e sysroot/$dir && -d sysroot/usr/$dir ]]; then ln -s "usr/$dir" "sysroot/$dir"; fi
done
mv -T sysroot "$target"
