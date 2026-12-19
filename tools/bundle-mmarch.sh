#!/usr/bin/env bash
# Prepare the matching backend for a release, independently of the user's PATH.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
version=7.0.1
dest=$root/dist/${1:?Expected a release target}
mkdir -p "$root/build-mmarch"
cd "$root/build-mmarch"

fetch() {
    local file=$1 digest=$2 url=$3
    if ! echo "$digest  $file" | sha256sum -c --status 2>/dev/null; then
        curl -fsSL --retry 3 --proto '=https' --proto-redir '=https' "$url" -o "$file.part"
        echo "$digest  $file.part" | sha256sum -c
        mv "$file.part" "$file"
    fi
}

windows_backend() {
    local target=x86_64-pc-windows-gnu rust=1.90.0
    local src=mmarch-$version
    fetch "$src.crate" f5aab4ec0891ac8a38e5db7978b7e9977e7d73f239a9ce3fdf44cd37bbf2b0a6 \
        "https://static.crates.io/crates/mmarch/$src.crate"
    if [[ ! -f $src/Cargo.toml ]]; then tar xzf "$src.crate"; fi

    # Upstream's Windows EXE is 32-bit and depends on the Visual C++ runtime.
    # Keep the MinGW Rust toolchain local to the project.
    export RUSTUP_HOME=$PWD/rustup CARGO_HOME=$PWD/cargo
    if ! command -v rustup >/dev/null; then
        if [[ ! -x bootstrap/usr/bin/rustup ]]; then
            apt-get download rustup
            dpkg-deb -x rustup_*.deb bootstrap
        fi
        export PATH="$PWD/bootstrap/usr/bin:$PATH"
    fi
    if ! rustup run "$rust" rustc --version >/dev/null 2>&1; then
        rustup toolchain install "$rust" --profile minimal --target "$target" --no-self-update
    fi
    export CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER=x86_64-w64-mingw32-gcc
    rustup run "$rust" cargo build --locked --release --target "$target" --manifest-path "$src/Cargo.toml"
    install -Dm755 "$src/target/$target/release/mmarch.exe" "$dest/bin/mmarch.exe"
}

case "$1" in
    linux-arm64) name=mmarch-linux-arm64 digest=68144185d5375ac78761a1bba7b5cecf28a4489612e37bc7d7e666ad965dcc69 ;;
    linux-x86_64) name=mmarch-linux-x64 digest=76382a2f333359894d92acfee73f071ff5b246b7e8bc19c806e1d3475d324581 ;;
    windows-x86_64) windows_backend ;;
    *) echo "Unsupported mmarch target: $1" >&2; exit 2 ;;
esac
if [[ $1 == linux-* ]]; then
    fetch "$name" "$digest" "https://github.com/might-and-magic/mmarch/releases/download/v$version/$name"
    install -Dm755 "$name" "$dest/bin/mmarch"
fi
install -Dm644 "$root/third_party/mmarch/LICENSE" "$dest/share/licenses/MMArchiveX/mmarch-LICENSE"
install -Dm644 "$root/third_party/mmarch/dependencies.txt" "$dest/share/licenses/MMArchiveX/mmarch-dependencies.txt"
