# Cross-Build für Windows mit llvm-mingw (https://github.com/mstorsjo/llvm-mingw).
# Aufruf: cmake -B build-win64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/llvm-mingw.cmake
#         -DLLVM_MINGW=/pfad/zu/llvm-mingw [-DBIFI_MINGW_ARCH=aarch64]
set(CMAKE_SYSTEM_NAME Windows)
if(NOT BIFI_MINGW_ARCH)
  set(BIFI_MINGW_ARCH x86_64)
endif()
set(CMAKE_SYSTEM_PROCESSOR ${BIFI_MINGW_ARCH})
if(NOT LLVM_MINGW)
  set(LLVM_MINGW $ENV{LLVM_MINGW})
endif()
set(_p ${LLVM_MINGW}/bin/${BIFI_MINGW_ARCH}-w64-mingw32-)
set(CMAKE_C_COMPILER ${_p}clang)
set(CMAKE_CXX_COMPILER ${_p}clang++)
set(CMAKE_RC_COMPILER ${_p}windres)
set(CMAKE_FIND_ROOT_PATH ${LLVM_MINGW}/${BIFI_MINGW_ARCH}-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# Laufzeit statisch (libc++, libunwind), damit das Programm ohne DLLs außer System-DLLs läuft.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
