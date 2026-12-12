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

## Build

Requirements: CMake 3.18+, a C++17 compiler, Qt 6.2+ (Widgets, Concurrent, Multimedia, MultimediaWidgets), and zlib. Qt OpenGL/OpenGLWidgets are optional for map previews.

On Debian / Raspberry Pi OS:

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libqt6opengl6-dev zlib1g-dev
```

On Windows, use the Qt SDK with a matching MSVC or MinGW toolchain, CMake, Ninja and zlib. Set `CMAKE_PREFIX_PATH` to the Qt installation if necessary.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run `build/MMArchiveX` (`build/MMArchiveX.exe` on Windows). Install mmarch on PATH or select its executable in Preferences. FFmpeg/FFprobe on PATH enable compatibility video playback and thumbnails. Native Wayland relative input optionally uses `libwayland-dev`, `wayland-protocols` and `pkg-config`.

The native Smacker decoder uses libsmacker 1.2.0r43. CMake prefers local source in `third_party/libsmacker`, otherwise downloads it during configuration. Run `cmake --build build --target vendor_smacker` after configuration to retain source for offline builds.

Build options: `MMQT_ENABLE_3D`, `MMQT_NATIVE_SMACKER`, `MMQT_WAYLAND_RELATIVE_MOUSE` (all default ON); `BUILD_TESTING` (default OFF).

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For Windows distribution, deploy Qt runtime dependencies with `windeployqt` from the matching Qt SDK. See [third-party notices](THIRD_PARTY_NOTICES.md) before distributing binaries.

## Usage

Open an archive or drag it into the window. Preferences contains backend configuration, file associations and preview options. In map previews hold RMB and use WASD/QE; C toggles backface culling and F4 toggles fullscreen.

Linux ARM64 has been exercised during development. Windows and Linux x86-64 are intended targets; the 1.0.0 source release requires final platform build verification.
