# Third-party notices

MMArchiveX uses Qt 6, zlib, mmarch and optionally FFmpeg/FFprobe and libsmacker. Each retains its own license.

- Qt: https://www.qt.io/licensing/
- zlib: https://zlib.net/zlib_license.html
- [mmarch 7.0.1](https://github.com/might-and-magic/mmarch/releases/tag/v7.0.1) by Tom Chen is bundled as a separate executable under the MIT license. See `third_party/mmarch/` for the license and dependency notices. Packaged copies are in `licenses/MMArchiveX/` on Windows and `share/licenses/MMArchiveX/` under the Linux installation prefix.
- FFmpeg: https://ffmpeg.org/legal.html (external executables)
- libsmacker: https://sourceforge.net/projects/libsmacker/ — LGPL; see `third_party/libsmacker/COPYING` and upstream notices.

Static linking to libsmacker requires satisfying its LGPL terms, including the applicable relinking requirements when distributing binaries. The MIT license in LICENSE covers MMArchiveX itself. Review the terms for the Qt libraries, plugins, compiler runtimes and multimedia codecs included in each release.
