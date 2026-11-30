# libsmacker
Greg Kennedy, libsmacker 1.2.0 (LGPL-2.1-or-later per upstream header).
Source: https://sourceforge.net/projects/libsmacker/files/libsmacker-1.2/libsmacker-1.2.0r43.tar.gz/download

The upstream source files could not be downloaded in the packaging environment. CMake fetches the fixed release on first configure. For offline builds extract its `smacker.c`, `smacker.h`, `smk_malloc.h` and `COPYING` into this directory (or set `MMQT_SMACKER_SOURCE_DIR`). No separate build or package installation is needed. Preserve upstream notices. The LGPL license accompanies this folder; binary redistribution must satisfy LGPL, including ability to relink with a modified library for static linking. The source package of this application alone is not a complete license compliance plan for a future binary distribution.
