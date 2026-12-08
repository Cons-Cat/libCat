# Toolchain for x86-64 Linux targets, built with `clang++` and `ld.lld`.
# This works from any host that has an LLVM distribution on `PATH`.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-linux-gnu)
set(CMAKE_LINKER_TYPE LLD)

# `CXXFLAGS` from the environment are meant for the host compiler.
unset(ENV{CXXFLAGS})

# libCat does not link a C runtime, so compiler checks cannot link an
# executable.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if (NOT CMAKE_HOST_LINUX)
  find_program(CAT_WSL wsl)
  if (CAT_WSL)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${CAT_WSL}")
  endif()
endif()
