# MMArchiveX

A native, cross-platform alternative to MMArchive for Might and Magic modding. Built with C++17 and Qt 6, using [mmarch](https://github.com/might-and-magic/mmarch) as the archive backend.

![MMArchiveX screenshot](resources/readme-screen1.jpg)

## Features

- Browse, create, modify, optimize and compare archives; transfer resources between tabs.
- Copy or move resources between matching bitmap LWD/LOD archives, or between HWL archives, using Ctrl+C or Ctrl+X in the source tab and Ctrl+V in the destination. Pasting directly between LWD and HWL converts pixels and transparency. HWL stores 5 bits per color channel, and LWD uses a transparent color key. Preview full-color LWD textures and export them as BMP. Export HWL textures and sprites as PNG with transparency.
- Preview images, palettes, fonts, sprites, audio, Smacker and Bink videos.
- Edit text and tab-separated game tables, including multiline cells.
- Explore MM7 indoor and outdoor maps with a textured 3D fly camera, sprites, lights and entity markers; export OBJ meshes.
- Transactional archive writes, optional backups, thumbnails and file associations.

## Run on Linux

Download the AppImage matching `uname -m`. It bundles Qt 6, the X11 and Wayland plugins, image decoders and the Qt FFmpeg multimedia backend. No separate Qt installation is required.

```bash
image="MMArchiveX-$(uname -m).AppImage"
chmod +x "$image"
"./$image"
```

If FUSE is unavailable, run `"./$image" --appimage-extract-and-run`. Keep the file in a stable location if registering file associations. The images target Debian Trixie and compatible systems with a graphical desktop, compatible glibc and system graphics drivers. Older distributions may require a build targeting an older baseline.

The AppImage includes mmarch. No separate backend installation is required. The optional external FFmpeg and FFprobe commands for compatibility playback and thumbnails are separate from the bundled multimedia libraries.

## Build

Requirements: CMake 3.18+, a C++17 compiler, Qt 6.2+ (Widgets, Network, Concurrent, Multimedia, MultimediaWidgets), and zlib. Qt OpenGL/OpenGLWidgets are optional for map previews.

On Debian / Raspberry Pi OS:

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libqt6opengl6-dev zlib1g-dev
```

On Windows, use the Qt SDK with a matching MSVC or MinGW toolchain, CMake, Ninja and zlib. Set `CMAKE_PREFIX_PATH` to the Qt installation if necessary.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run `build/MMArchiveX` (`build/MMArchiveX.exe` on Windows). For an unpackaged developer build, put mmarch beside the application, install it on PATH or choose it in Preferences. FFmpeg/FFprobe on PATH enable compatibility video playback and thumbnails. Native Wayland relative input optionally uses `libwayland-dev`, `wayland-protocols` and `pkg-config`.

The native Smacker decoder uses libsmacker 1.2.0r43. CMake prefers local source in `third_party/libsmacker`, otherwise downloads it during configuration. Run `cmake --build build --target vendor_smacker` after configuration to retain source for offline builds.

Build options: `MMQT_ENABLE_3D`, `MMQT_NATIVE_SMACKER`, `MMQT_WAYLAND_RELATIVE_MOUSE` (all default ON); `BUILD_TESTING` (default OFF).

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For native Windows builds, deploy Qt runtime dependencies with `windeployqt` from the matching Qt SDK. See [third-party notices](THIRD_PARTY_NOTICES.md) before distributing binaries.

## Cross-compiling from Linux

Use Bash, CMake and Ninja. On a matching Linux host, omit `TARGET_ROOT` to build natively and run CTest. For example, on ARM64 with Debian-style SDKs you can run these commands individually.

```bash
scripts/build.sh linux-arm64
TARGET_ROOT="$HOME/sysroots/trixie-amd64" scripts/build.sh linux-x86_64
TARGET_ROOT=/usr/x86_64-w64-mingw32 TARGET_QT=/opt/Qt/mingw_64 scripts/build.sh windows-x86_64
```

On x86-64, use `scripts/build.sh linux-x86_64` for the native build and
`TARGET_ROOT=/opt/sysroots/arm64 scripts/build.sh linux-arm64` for ARM64.

| Target | GCC and G++ prefix | TARGET_ROOT layout |
| --- | --- | --- |
| linux-x86_64 | `x86_64-linux-gnu-` | Linux sysroot containing `usr/include` and `usr/lib` |
| linux-arm64 | `aarch64-linux-gnu-` | Linux sysroot containing `usr/include` and `usr/lib` |
| windows-x86_64 | `x86_64-w64-mingw32-` | MinGW prefix containing `include` and `lib`, with matching windres on PATH |

Supply a target SDK with zlib, Qt 6.2+ development files for the modules listed above, and their dependencies. The scripts use installed SDKs. A cross-compiler alone is insufficient. Use MinGW-built Qt and zlib for Windows. If Qt is installed separately, set `TARGET_QT` to the prefix containing `lib/cmake/Qt6`. It defaults to `$TARGET_ROOT/usr` on Linux and `$TARGET_ROOT` on Windows. Set `QT_HOST_PATH` (default `/usr`) to a matching host Qt installation with runnable moc and rcc.

### Build all three releases

On a 64-bit Raspberry Pi OS or Debian Trixie host with the native and Windows prerequisites described here, install the Linux cross-compiler once (`g++-x86-64-linux-gnu` on ARM64, `g++-aarch64-linux-gnu` on x86-64). Then run:

```bash
./scripts/build-all.sh
```

No SDK paths are required. The script creates Linux AppImages for ARM64 and x86-64 and ZIPs for all three platforms in `dist/`. If `makensis` is available it also creates the Windows installer. Set `BUILD_INSTALLER=0` to skip it.

The first run needs network access. It caches the Windows SDK in `build-mingw-sdk/` and the foreign Linux sysroot in `build-sysroots/`. The Linux setup uses APT with isolated metadata and the Debian archive keyring to download Trixie packages (about 180 MB for amd64). It extracts them with `dpkg-deb` without installing foreign packages on the host. Existing sysroots remain untouched.

The driver accepts `X86_64_ROOT`, `ARM64_ROOT`, `MINGW_ROOT` and optional `X86_64_QT`, `ARM64_QT`, `MINGW_QT`. Both scripts forward extra CMake arguments such as `-DMMQT_ENABLE_3D=OFF`. Cross builds disable native Wayland relative input and tests by default. Use `-DBUILD_TESTING=ON` to compile tests for execution on the target.

The lower-level `scripts/build.sh` stages files in `dist/<target>/`, with the application in `bin/`. It skips packaging. Use a fresh build directory when changing SDKs or compilers. The default directories are `build-<target>` and `build-cross-<target>`. Override with `BUILD_DIR` for a single build. Set `CMAKE_BUILD_PARALLEL_LEVEL` to adjust the default of two jobs.

### Bundled archive backend

The release scripts include mmarch 7.0.1 and its license in both Linux AppImages, all three ZIPs and the Windows installer. MMArchiveX uses a valid custom executable selected in Preferences first, then the copy beside the application, then PATH. If a saved path no longer exists, discovery runs again on launch.

`tools/bundle-mmarch.sh` caches dependencies in `build-mmarch/`. Linux uses the upstream ARM64 and x86-64 executables. For Windows, it builds the published mmarch crate with its locked dependencies for 64-bit MinGW to avoid a separate 32-bit Visual C++ runtime installation. The first Windows build downloads a minimal Rust 1.90.0 toolchain into the project cache, using a locally extracted Debian rustup package if needed. The release scripts check SHA-256 hashes for the Linux binaries and the crate. End users do not need Rust.

### Build Linux AppImages

For a native Trixie build, install the following in addition to the basic build prerequisites above:

```bash
sudo apt install python3 binutils patchelf curl ca-certificates squashfs-tools qt6-qpa-plugins qt6-wayland qt6-svg-plugins
```

The release scripts produce `dist/MMArchiveX-aarch64.AppImage` and `dist/MMArchiveX-x86_64.AppImage`. They cache SHA-256 verified [type 2 runtimes](https://github.com/AppImage/type2-runtime/releases/tag/20251108) and, if needed, extract Debian SquashFS tools under `build-appimage/`. The managed cross sysroot supplies its own Qt plugins. A custom sysroot must also contain those plugins and their dependencies.

Set `BUILD_APPIMAGE=0` for lightweight Linux ZIPs only. These ZIPs require the target's Qt installation. Run `tests/AppImagePackaging.sh` after building both images to inspect their contents without mounting them. Check [third-party notices](THIRD_PARTY_NOTICES.md) before redistribution.

### Cross-compile Linux x86-64 from ARM64

On 64-bit Raspberry Pi OS or Debian Trixie, install the host tools once and build from the project root:

```bash
sudo apt install build-essential cmake ninja-build g++-x86-64-linux-gnu \
  qt6-base-dev qt6-base-dev-tools ca-certificates debian-archive-keyring python3 patchelf curl squashfs-tools
./tools/build-release.sh linux-x64
```

The release script and `./scripts/build-all.sh` create `build-sysroots/trixie-amd64/` automatically. To prepare it separately, run `./tools/setup-linux-sysroot.sh amd64` without sudo. It extracts the amd64 packages `qt6-base-dev`, `qt6-multimedia-dev`, `libqt6opengl6-dev`, `libgl-dev`, `libc6-dev`, `zlib1g-dev` and their dependencies. Leave `X86_SYSROOT` and `X86_64_ROOT` unset to use this cache.

For the reverse direction, install `g++-aarch64-linux-gnu` on an x86-64 host and run `./tools/build-release.sh linux-arm64`. This creates `build-sysroots/trixie-arm64/`.

### Windows builds on Raspberry Pi OS or Debian Trixie

On a 64-bit installation with Qt 6.8.2, install the native tools and MinGW compiler once:

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
  g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 curl ca-certificates 7zip
./tools/build-release.sh windows-x64
```

The first run uses `tools/setup-mingw.sh` if no Windows Qt SDK is configured or installed in the MinGW prefix. It downloads the official Windows Qt 6.8.2 MinGW Base, SVG and Multimedia archives and zlib 1.3.1 sources (about 43 MiB total), verifies SHA-256 hashes, and builds static zlib with MinGW. The local `build-mingw-sdk/` cache is ignored by Git. Later builds reuse it. Run the setup script directly to restore a damaged SDK.

The ARM64 Qt tools generate code locally. Only Windows libraries are linked into the executable. Use `QT_HOST_PATH` for a separate matching host Qt installation. To supply your own Windows Qt SDK instead, set `MINGW_QT` and provide a matching zlib development library. Neither a Linux x86 sysroot nor Wine is needed for a Windows build.

The portable ZIP is `dist/MMArchiveX-windows-x64.zip`. Install `nsis` and set `BUILD_INSTALLER=1` to also build the per-user installer.

### Release packages from an ARM64 Linux host

The release driver follows Amber Launcher's target names and builds from the current working tree. For Linux AppImages and all three ZIPs, run:

```bash
./tools/build-release.sh
```

This builds the portable Windows x64 ZIP first, followed by Linux ARM64 and Linux x64. It stops on the first failure. Each successful build also writes a ZIP under `dist/MMArchiveX-<target>.zip`. To build just one package:

```bash
./tools/build-release.sh windows-x64
./tools/build-release.sh linux-arm64
./tools/build-release.sh linux-x64
```

- The Windows build uses `x86_64-w64-mingw32-g++` with matching `windres` and `objdump`. For a custom SDK, install shared MinGW Qt and zlib under `MINGW_ROOT` (default `/usr/x86_64-w64-mingw32`) or export `MINGW_QT` for a separate shared Qt prefix. The SDK must include release DLLs and plugins.
- `X86_SYSROOT` applies only to Linux x64. Include the amd64 Qt development packages in that sysroot or export `X86_64_QT` for a separate Qt prefix.
- Set `QT_HOST_PATH` if the matching host tools are outside `/usr`. Each command accepts additional CMake options such as `-DMMQT_ENABLE_3D=OFF`.

### Windows deployment

Extract the entire `MMArchiveX-windows-x64.zip` and run `MMArchiveX/MMArchiveX.exe` with its DLLs and plugin folders in place. Users do not need to install Qt. The ZIP and installer include the 64-bit mmarch backend. Keep `mmarch.exe` beside `MMArchiveX.exe`. FFmpeg and FFprobe executables remain optional.

To also generate `dist/MMArchiveX-windows-x64-setup.exe`, install NSIS on the build host and run:

```bash
BUILD_INSTALLER=1 ./tools/build-release.sh windows-x64
```

The installer uses the portable package contents, adds a Start menu shortcut and registers an uninstaller for the current user.

The Linux packager inspects the executable and plugins with MinGW objdump and copies their DLL dependencies from the Qt and MinGW prefixes and compiler runtime directory. It requires the Windows platform and multimedia plugins. Unresolved imports stop packaging. For libraries loaded at runtime, test startup, image previews and media playback on a clean Windows system before publishing. Review the licenses and include applicable notices for the actual SDK and codecs shipped.

Run `BUILD_INSTALLER=1 tests/WindowsPackaging.sh` on Linux with MinGW, CMake, unzip and NSIS to test packaging with small stand-in binaries. This test requires no Qt SDK.

### Optional single-executable builds

Pass `--static` immediately after the target, or run `scripts/build-all.sh --static` with static SDKs for all targets. Example for a Linux host with a static MinGW Qt SDK and static zlib installed in the target prefix:

```bash
TARGET_ROOT=/usr/x86_64-w64-mingw32 \
TARGET_QT=/opt/qt6-static-mingw \
scripts/build.sh windows-x86_64 --static
```

The executable is `dist/windows-x86_64-static/bin/MMArchiveX.exe`. Windows supplies its own system DLLs. No Qt or MinGW DLLs should need to accompany the executable. For native Linux ARM64, use `TARGET_QT=/opt/qt6-static-arm64 scripts/build.sh linux-arm64 --static`. The Linux output is `dist/linux-arm64-static/bin/MMArchiveX`.

- Supply Qt built with `-static` for the target, including static platform, image and multimedia plugins, plus static archives for their dependencies. For Windows include the Windows platform plugin and a multimedia backend that uses Windows APIs or statically linked codecs. A shared Qt SDK cannot be converted by a linker flag.
- The script selects `MMQT_STATIC=ON`, uses separate build directories and disables tests and Wayland relative input by default. If static OpenGL dependencies are unavailable, try `-DMMQT_ENABLE_3D=OFF` to omit the map viewer.
- Before staging, the build runs `scripts/check-static.sh` with target objdump. It rejects unrecognized Windows DLL imports and Linux binaries with a dynamic loader or shared library dependencies. This checks direct imports only. Test startup and media playback on a clean target to catch libraries loaded at runtime.
- The lower-level static build does not run the release packager. Place mmarch beside the executable or choose it in Preferences. FFmpeg and FFprobe remain separate optional helpers. Review [third-party notices](THIRD_PARTY_NOTICES.md) and the licenses of all statically linked components before distributing builds.

## Usage

Open an archive or drag it into the window. Preferences contains backend configuration, file associations and preview options. In map previews hold RMB and use WASD/QE; C toggles backface culling and F4 toggles fullscreen.

Linux ARM64 is tested natively. The Windows x64 MinGW package has passed a startup and shutdown test under Wine on ARM64. Verify functionality on native Windows and Linux x86-64 before release.
