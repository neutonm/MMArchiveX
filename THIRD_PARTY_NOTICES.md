# Third-party notices

MMArchiveX uses Qt 6, zlib, mmarch and optionally FFmpeg/FFprobe and libsmacker. Each retains its own license.

- Qt: https://www.qt.io/licensing/
- zlib: https://zlib.net/zlib_license.html
- mmarch: https://github.com/might-and-magic/mmarch (external executable)
- FFmpeg: https://ffmpeg.org/legal.html (external executables)
- libsmacker: https://sourceforge.net/projects/libsmacker/ — LGPL; see `third_party/libsmacker/COPYING` and upstream notices.

Static linking to libsmacker requires satisfying its LGPL terms, including the applicable relinking requirements when distributing binaries. The MIT license in LICENSE covers MMArchiveX itself. Review the terms for the Qt libraries, plugins, compiler runtimes and multimedia codecs included in each release.
