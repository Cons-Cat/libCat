# Toolchain for x86-64 Windows targets, built with `clang-cl` and `lld-link`.
# This works from any host that has an LLVM distribution on `PATH`.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(CMAKE_CXX_COMPILER clang-cl)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_LINKER lld-link)
set(CMAKE_AR llvm-lib)
set(CMAKE_MT llvm-mt)
set(CMAKE_RC_COMPILER llvm-rc)

# `CXXFLAGS` from the environment are meant for the host compiler.
unset(ENV{CXXFLAGS})

# libCat does not link a C runtime or the Windows SDK, so compiler checks cannot
# link an executable.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_CXX_STANDARD_LIBRARIES "" CACHE STRING "" FORCE)
# `/RTC1` needs the C runtime's check functions.
set(CMAKE_MSVC_RUNTIME_CHECKS "")

if (NOT CMAKE_HOST_WIN32)
  find_program(CAT_WINE wine)
  if (CAT_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${CAT_WINE}")
  endif()
endif()
