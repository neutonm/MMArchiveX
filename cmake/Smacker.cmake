# No system libsmacker installation is required. Prefer a checked-in source tree.
option(MMQT_NATIVE_SMACKER "Build the native Smacker decoder" ON)
set(MMQT_SMACKER_SOURCE_DIR "${PROJECT_SOURCE_DIR}/third_party/libsmacker" CACHE PATH "Directory containing libsmacker 1.2.0 source files")
if(MMQT_NATIVE_SMACKER)
  if(EXISTS "${MMQT_SMACKER_SOURCE_DIR}/smacker.c" AND EXISTS "${MMQT_SMACKER_SOURCE_DIR}/smacker.h" AND EXISTS "${MMQT_SMACKER_SOURCE_DIR}/smk_malloc.h")
    set(smk_dir "${MMQT_SMACKER_SOURCE_DIR}")
  else()
    include(FetchContent)
    if(POLICY CMP0135)
      cmake_policy(SET CMP0135 NEW)
    endif()
    # Populate only: upstream is compiled by our own static-library target.
    FetchContent_Declare(libsmacker
      URL https://downloads.sourceforge.net/project/libsmacker/libsmacker-1.2/libsmacker-1.2.0r43.tar.gz
      URL_HASH SHA256=e259b0ea31d205f490d840c5612ab8fb9c8f6f738cbafd0cbb8ddb2e89ad42ab
      SOURCE_SUBDIR _mmqt_no_upstream_cmake)
    FetchContent_MakeAvailable(libsmacker)
    set(smk_dir "${libsmacker_SOURCE_DIR}")
  endif()
  add_library(mmqt_smacker STATIC "${smk_dir}/smacker.c")
  set_target_properties(mmqt_smacker PROPERTIES AUTOMOC OFF C_STANDARD 99 C_STANDARD_REQUIRED OFF)
  target_include_directories(mmqt_smacker PUBLIC "${smk_dir}")
  # Upstream uses plain char for negative error codes; ARM GCC can default to unsigned char.
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mmqt_smacker PRIVATE -fsigned-char)
  endif()
  # Explicit target to turn a first online build into a self-contained source tree.
  if(NOT "${smk_dir}" STREQUAL "${MMQT_SMACKER_SOURCE_DIR}")
    add_custom_target(vendor_smacker
      COMMAND ${CMAKE_COMMAND} -E make_directory "${MMQT_SMACKER_SOURCE_DIR}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${smk_dir}/smacker.c" "${MMQT_SMACKER_SOURCE_DIR}/smacker.c"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${smk_dir}/smacker.h" "${MMQT_SMACKER_SOURCE_DIR}/smacker.h"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${smk_dir}/smk_malloc.h" "${MMQT_SMACKER_SOURCE_DIR}/smk_malloc.h"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${smk_dir}/COPYING" "${MMQT_SMACKER_SOURCE_DIR}/COPYING"
      COMMENT "Copying libsmacker source and license into third_party for offline builds")
  else()
    add_custom_target(vendor_smacker COMMAND ${CMAKE_COMMAND} -E echo "libsmacker source is already available locally")
  endif()
  if(EXISTS "${smk_dir}/COPYING")
    install(FILES "${smk_dir}/COPYING" DESTINATION share/licenses/MMArchiveX RENAME libsmacker-COPYING)
  endif()
endif()
