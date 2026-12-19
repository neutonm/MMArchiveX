# The Bash driver supplies these settings, including for nested try_compile builds.
set(CMAKE_SYSTEM_NAME "$ENV{MMAX_SYSTEM}")
set(CMAKE_SYSTEM_PROCESSOR "$ENV{MMAX_CPU}")
set(triple "$ENV{MMAX_TRIPLE}")
set(CMAKE_C_COMPILER "${triple}-gcc")
set(CMAKE_CXX_COMPILER "${triple}-g++")
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  set(CMAKE_RC_COMPILER "${triple}-windres")
else()
  set(CMAKE_SYSROOT "$ENV{TARGET_ROOT}")
endif()

# Run host tools (Ninja, moc, rcc), but link only target dependencies.
set(CMAKE_FIND_ROOT_PATH "$ENV{TARGET_QT}" "$ENV{TARGET_ROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
