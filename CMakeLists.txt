cmake_minimum_required(VERSION 3.25)

if (NOT DEFINED CMAKE_LINKER_TYPE AND DEFINED ENV{CMAKE_LINKER_TYPE})
  set(CMAKE_LINKER_TYPE "$ENV{CMAKE_LINKER_TYPE}" CACHE STRING
    "CMake linker type selected by mise.")
endif()

project(cat
  VERSION 0.1.0
  LANGUAGES CXX)

# libCat is Clang-only and uses Clang 23 features. Bail early instead of failing
# later with cryptic flag or intrinsic errors.
if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR
    "libCat only supports Clang. Detected `${CMAKE_CXX_COMPILER_ID}` "
    "(`${CMAKE_CXX_COMPILER}`). Run CMake through `mise x -- cmake`!")
endif()
if (CMAKE_CXX_COMPILER_VERSION VERSION_LESS 23)
  message(FATAL_ERROR
    "libCat requires Clang 23+. Detected Clang ${CMAKE_CXX_COMPILER_VERSION} "
    "(`${CMAKE_CXX_COMPILER}`).")
endif()

# Clang accepts `-fexec-charset`, but only UTF-8. Confirm before relying on it.
# `clang-cl` spells both of these as `/utf-8`.
if (NOT MSVC)
  include(CheckCXXCompilerFlag)
  check_cxx_compiler_flag(-fexec-charset=UTF-8 CAT_HAS_FEXEC_CHARSET_UTF8)
  if (NOT CAT_HAS_FEXEC_CHARSET_UTF8)
    message(FATAL_ERROR
      "libCat requires `-fexec-charset=UTF-8` "
      "(`${CMAKE_CXX_COMPILER}` rejected it).")
  endif()
  check_cxx_compiler_flag(-finput-charset=UTF-8 CAT_HAS_FINPUT_CHARSET_UTF8)
  if (NOT CAT_HAS_FINPUT_CHARSET_UTF8)
    message(FATAL_ERROR
      "libCat requires `-finput-charset=UTF-8` "
      "(`${CMAKE_CXX_COMPILER}` rejected it).")
  endif()
endif()

# TODO: Windows targets do not support these runtime features yet.
if (WIN32)
  set(CAT_NO_EXCEPTIONS ON)
  set(CAT_NO_VDSO ON)
  set(CAT_NO_SIGNAL_HANDLER ON)
  set(CAT_THREAD_LOCAL_SIZE 0)
endif()

# Unconditional ASan-runtime probe. One source of truth for the opt-in check
# below, the RPATH block further down, and `cat_shared.cmake`'s REPL preload.
# `-print-file-name` echoes the bare filename on miss, so `IS_ABSOLUTE` is the
# "found" test.
block(PROPAGATE CAT_ASAN_RUNTIME_PATH)
  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libclang_rt.asan-x86_64.so
    OUTPUT_VARIABLE _runtime
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if (IS_ABSOLUTE "${_runtime}" AND EXISTS "${_runtime}")
    set(CAT_ASAN_RUNTIME_PATH "${_runtime}")
  else()
    set(CAT_ASAN_RUNTIME_PATH "")
  endif()
endblock()

unset(CAT_USE_SANITIZERS CACHE)
set(CAT_USE_ASAN OFF)
set(CAT_USE_UBSAN OFF)
set(CAT_USE_TSAN OFF)
separate_arguments(_cat_cxx_flags NATIVE_COMMAND "${CMAKE_CXX_FLAGS}")
foreach(_flag IN LISTS _cat_cxx_flags)
  if (_flag MATCHES "^-fsanitize=(.+)$")
    string(REPLACE "," ";" _sanitizers "${CMAKE_MATCH_1}")
    if ("address" IN_LIST _sanitizers)
      set(CAT_USE_ASAN ON)
    endif()
    if ("undefined" IN_LIST _sanitizers)
      set(CAT_USE_UBSAN ON)
    endif()
    if ("thread" IN_LIST _sanitizers)
      set(CAT_USE_TSAN ON)
    endif()
  endif()
endforeach()

# `CAT_THREAD_LOCAL_SIZE` controls the `thread_local` storage buffer.
# It configures or disables the `thread_local` language feature.
#
# A value of 0 disables `thread_local` entirely.
# A value greater than 0 explicitly sets the `thread_local` storage buffer size.
# If the value is unset (default), the linker solves the correct size.
set(CAT_THREAD_LOCAL_SIZE "" CACHE STRING
  "Override the `thread_local` storage buffer size.")
if (NOT CAT_THREAD_LOCAL_SIZE STREQUAL "")
  if (NOT CAT_THREAD_LOCAL_SIZE MATCHES "^[0-9]+$")
    message(FATAL_ERROR
      "CAT_THREAD_LOCAL_SIZE must be a non-negative integer or empty, not "
      "`${CAT_THREAD_LOCAL_SIZE}`.")
  endif()
  add_compile_definitions(CAT_THREAD_LOCAL_SIZE=${CAT_THREAD_LOCAL_SIZE})
endif()

if (CAT_USE_ASAN AND CAT_USE_TSAN)
  message(FATAL_ERROR
    "`-fsanitize=address` and `-fsanitize=thread` are mutually exclusive!")
endif()

if (CAT_USE_ASAN)
  if (NOT CAT_ASAN_RUNTIME_PATH)
    message(FATAL_ERROR
      "`-fsanitize=address` was requested but "
      "`libclang_rt.asan-x86_64.so` could not be located for "
      "`${CMAKE_CXX_COMPILER}`. Install the matching Clang ASan runtime or "
      "remove `address` from `-fsanitize`.")
  endif()
  message(VERBOSE "ASan: using ${CAT_ASAN_RUNTIME_PATH}")
endif()

if (CAT_USE_TSAN)
  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" -print-file-name=libclang_rt.tsan-x86_64.so
    OUTPUT_VARIABLE CAT_TSAN_RUNTIME_PATH
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if (NOT IS_ABSOLUTE "${CAT_TSAN_RUNTIME_PATH}"
      OR NOT EXISTS "${CAT_TSAN_RUNTIME_PATH}")
    message(FATAL_ERROR
      "`-fsanitize=thread` was requested but "
      "`libclang_rt.tsan-x86_64.so` could not be located for "
      "`${CMAKE_CXX_COMPILER}`. Install the matching Clang TSan runtime or "
      "remove `thread` from `-fsanitize`.")
  endif()
  message(VERBOSE "TSan: using ${CAT_TSAN_RUNTIME_PATH}")
endif()

# sccache compiler launcher. Enabled by default and paired with
# `-fno-pch-timestamp` below for ~100% hit rates across build dirs.
find_program(CAT_SCCACHE_EXECUTABLE sccache DOC "Path to the sccache binary.")
option(CAT_USE_SCCACHE
  "Use sccache as the compiler launcher for C and C++." ON)

if (CAT_USE_SCCACHE)
  if (NOT CAT_SCCACHE_EXECUTABLE)
    message(FATAL_ERROR
      "CAT_USE_SCCACHE=ON but `sccache` was not found on PATH. "
      "Install it to path or pass -DCAT_SCCACHE_EXECUTABLE=/path/to/sccache.")
  endif()
  message(VERBOSE "sccache: using ${CAT_SCCACHE_EXECUTABLE} as compiler launcher")
  set(CMAKE_CXX_COMPILER_LAUNCHER "${CAT_SCCACHE_EXECUTABLE}")
endif()

# Bitcode-aware AR/RANLIB so `libcat.a` stays loadable by LTO and `clang-repl`.
# `clang-cl` archives with `llvm-lib` instead.
if (NOT MSVC)
  include(${CMAKE_SOURCE_DIR}/cmake/llvm_archivers.cmake)
endif()

option(CAT_NO_EXCEPTIONS "Disable C++ exceptions and unwind tables." OFF)
if(NOT CAT_NO_EXCEPTIONS AND CAT_THREAD_LOCAL_SIZE STREQUAL "0")
  message(FATAL_ERROR "C++ exceptions require thread_local storage.")
endif()

option(CAT_NO_VDSO "Disable Linux vDSO runtime hooks." OFF)
option(CAT_USE_PTHREAD
  "Run `cat::thread` on POSIX threads from a dynamically linked `libc.so`." OFF)
# ASan and TSan keep per-thread state that only `pthread_create` sets up, and
# ASan's `__cxa_throw` interceptor crashes without it.
if (CAT_USE_ASAN OR CAT_USE_TSAN)
  set(CAT_USE_PTHREAD ON)
endif()
option(CAT_NO_STACKTRACE
  "Omit frame pointers. Disables reliable `%rbp` stack traces." OFF)
option(CAT_NO_SIGNAL_HANDLER
  "Do not install the fatal signal handler in `_start`." OFF)

# Two flag tiers: `ESSENTIAL` = usage requirements every consumer must honor (on
# `cat` `INTERFACE`). `INTERNAL` = libCat's own warnings/diagnostics/per- config
# codegen (`PRIVATE` on `cat-impl`, re-propagated to in-tree tests/ examples via
# `cat-tests`/`cat-examples`). External users only inherit `ESSENTIAL`.
if (MSVC)
  list(
    APPEND CAT_CXX_FLAGS_ESSENTIAL
    # `clang-cl` has no `gnu++26` spelling of its own.
    /clang:-std=gnu++26
    # Do not reference the C runtime.
    /Zl
    /GS-
    /GR-
    /EHs-c-
    /utf-8
  )
else()
  list(
    APPEND CAT_CXX_FLAGS_ESSENTIAL
    # Disable linking libC symbols.
    -nostdlib
    -nostdlib++
    # Exception support is on by default; RTTI language features stay disabled.
    -fno-rtti
    $<IF:$<BOOL:${CAT_NO_EXCEPTIONS}>,-fno-exceptions,-fexceptions>
    $<IF:$<BOOL:${CAT_NO_EXCEPTIONS}>,-fno-asynchronous-unwind-tables,-fasynchronous-unwind-tables>
    $<$<BOOL:${CAT_NO_EXCEPTIONS}>:-fno-unwind-tables>

    # Ordinary `char` / `str_*` literals are UTF-8. That's an important property for
    # libCat. This is Clang's default on all platforms, but it's an explicit precondition.
    -finput-charset=UTF-8
    -fexec-charset=UTF-8
  )
endif()

if (WIN32)
  # TODO: Windows targets do not support these runtime features yet.
  list(
    APPEND CAT_CXX_FLAGS_ESSENTIAL
    -DCAT_NO_STATIC_CONSTRUCTORS
    -DCAT_NO_SYSCALL_CHECKS
  )
endif()

list(
  APPEND CAT_CXX_FLAGS_ESSENTIAL
  # Enable CPU intrinsics:
  # TODO: These should be optional, like SIMD flags.
  #-mfma
  -mlzcnt
  -mbmi
  -mbmi2
)

if(CAT_NO_VDSO)
  list(APPEND CAT_CXX_FLAGS_ESSENTIAL -DCAT_NO_VDSO)
endif()
if(CAT_NO_STACKTRACE)
  list(APPEND CAT_CXX_FLAGS_ESSENTIAL -DCAT_NO_STACKTRACE)
endif()
if(CAT_NO_SIGNAL_HANDLER)
  list(APPEND CAT_CXX_FLAGS_ESSENTIAL -DCAT_NO_SIGNAL_HANDLER)
endif()

list(
  APPEND CAT_CXX_FLAGS_COMMON
  # Enable most warnings. `clang-cl` spells `-Wall` as `/W4`, because its own
  # `-Wall` means `-Weverything`.
  $<IF:$<BOOL:${MSVC}>,/W4,-Wall>
  -Wextra
  -Wimplicit-fallthrough
  -Wno-unused-function
  -Wno-missing-braces # This breaks `cat::tuple`.

  # libCat needs to violate these.
  -Wno-unqualified-std-cast-call
  -Wno-main
  -Wno-redundant-consteval-if # TODO: Do we need this? Remove if not.
  # Use Clang extensions.
  -Wno-gnu

  # Lifetime analysis.
  -Wdangling
  -Wdangling-gsl
  -Wlifetime-safety
  -Wlifetime-safety-suggestions
  -Wlifetime-safety-experimental-invalidation
)

if(CAT_USE_PTHREAD)
  # TLS descriptors make `thread_local` access in position-independent code
  # faster than `__tls_get_addr`.
  list(APPEND CAT_CXX_FLAGS_ESSENTIAL -DCAT_USE_PTHREAD -mtls-dialect=gnu2)
endif()

if(CAT_USE_ASAN)
  list(APPEND CAT_CXX_FLAGS_ESSENTIAL
    # `pthread_create` is intercepted so ASan learns each pthread stack. `clone`
    # with a user stack does not go through that path, so stack instrumentation
    # still assumes the main thread stack and faults on the mmap stack (e.g.
    # `nix::process::spawn_impl`). Disable stack ASan while keeping heap ASan.
    "SHELL:-mllvm -asan-stack=0"
  )
endif()

list(
  APPEND CAT_CXX_FLAGS_DEBUG
  $<$<NOT:$<BOOL:${MSVC}>>:-ggdb3>
  $<$<NOT:$<BOOL:${MSVC}>>:-gfull>
  # Emit every class in full wherever it is used. Otherwise, Clang only emits a
  # class whose constructors are always inlined, such as `overflow_reference`,
  # as a declaration, which debuggers cannot print.
  -fstandalone-debug
)

if (MSVC)
  list(
    APPEND CAT_CXX_FLAGS_RELEASE
    # Remove unused symbols.
    /Gy /Gw
    $<IF:$<BOOL:${CAT_NO_STACKTRACE}>,/Oy,/Oy->
  )
else()
  list(
    APPEND CAT_CXX_FLAGS_RELEASE
    # Remove unused symbols.
    -ffunction-sections -fdata-sections
    # TODO: Consider why no-plt instead of relro.
    -fno-plt

    # Without stack traces, `%rsp` can be reallocated for lower register pressure.
    $<IF:$<BOOL:${CAT_NO_STACKTRACE}>,-fomit-frame-pointer,-fno-omit-frame-pointer>
  )
endif()

list(
  APPEND CAT_CXX_FLAGS_RELWITHDEBINFO
  ${CAT_CXX_FLAGS_DEBUG}
  ${CAT_CXX_FLAGS_RELEASE}
)

# LTO breaks under Clang with sanitizers, so it's special-cased. Same
# conditional adds `-fvisibility=hidden` only to `Release` (`RelWithDebInfo`
# already captured the list above), keeping `RelWithDebInfo` inspectable in
# tools like `nm` or debuggers.
# TODO: Enable LTO for `clang-cl`.
if (NOT CAT_USE_ASAN AND NOT CAT_USE_UBSAN AND NOT CAT_USE_TSAN AND NOT MSVC)
  list(
    APPEND CAT_CXX_FLAGS_RELEASE
    -flto=auto
  )
  # With `libcat.so`, a consumer's hidden copy of an inline variable, such as
  # `nix::detail::p_io_uring_runtime`, would not preempt `libcat.so`'s, so the
  # executable and `libcat.so` would each use their own.
  if (NOT CAT_USE_SHARED)
    list(
      APPEND CAT_CXX_FLAGS_RELEASE
      -fvisibility=hidden -fvisibility-inlines-hidden
    )
  endif()

  list(
    APPEND CAT_CXX_FLAGS_RELWITHDEBINFO
    -flto=auto
  )
endif()

list(
  APPEND CAT_CXX_FLAGS_INTERNAL
  ${CAT_CXX_FLAGS_COMMON}
  $<$<CONFIG:Debug>:${CAT_CXX_FLAGS_DEBUG}>
  $<$<CONFIG:Release>:${CAT_CXX_FLAGS_RELEASE}>
  $<$<CONFIG:RelWithDebInfo>:${CAT_CXX_FLAGS_RELWITHDEBINFO}>
)

# Kept for tooling (format target, opt-report) that wants the full set.
list(
  APPEND CAT_CXX_FLAGS
  ${CAT_CXX_FLAGS_ESSENTIAL}
  ${CAT_CXX_FLAGS_INTERNAL}
)

if (MSVC)
  list(
    APPEND CAT_LINK_OPTIONS_COMMON
    /NODEFAULTLIB
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:/ENTRY:_start>"
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:/SUBSYSTEM:CONSOLE>"
  )

  list(
    APPEND CAT_LINK_OPTIONS_RELEASE
    # Remove unused symbols and fold identical code.
    /OPT:REF
    /OPT:ICF
  )
else()
  list(
    APPEND CAT_LINK_OPTIONS_COMMON
    # This is required to prevent duplicate symbols.
    -nostdlib
    $<$<NOT:$<BOOL:${CAT_NO_EXCEPTIONS}>>:-Wl,--eh-frame-hdr>
  )

  list(
    APPEND CAT_LINK_OPTIONS_RELEASE
    # Remove unused symbols.
    -Wl,-z,noseparate-code,--gc-sections
    # Bump LTO codegen optimization above lld's default of `-O2`.
    -Wl,--lto-O3
    # Eager binding pairs with `--gc-sections` to fold lazy PLT stubs.
    -Wl,-z,now
    # Identical-code folding for redundant shims.
    -Wl,--icf=safe
    # Drop the 36-byte `.note.gnu.build-id` section. Useful for distros that
    # ship debug symbol packages, but libCat's tests and examples don't.
    -Wl,--build-id=none
    # This drops the 4096-byte aligned `GNU_RELRO` segment and `.relro_padding` outright.
    -Wl,-z,norelro
    # If a Release link does end up with dynamic symbols (sanitizer or
    # `CAT_USE_SHARED` builds), `sysv` hashes are smaller than the default `gnu` style for
    # the small symbol counts libCat consumers produce.
    -Wl,--hash-style=sysv
  )
endif()

# `-static`, `--no-pie`, and `-Wl,-N` (omagic) can't be used under any
# dynamic linking scenario.
if (NOT CAT_USE_SHARED AND NOT CAT_USE_ASAN AND NOT CAT_USE_UBSAN
    AND NOT CAT_USE_PTHREAD AND NOT CAT_USE_TSAN AND NOT WIN32)
  list(
    APPEND CAT_LINK_OPTIONS_RELEASE
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-static>"
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-Wl,--no-pie>"
    # Merge the read-only and read+exec LOAD segments into a single
    # read+write+exec LOAD. Drops one program header (56 bytes) and the
    # page-alignment padding. A consumer that needs W^X can override with
    # `-Wl,-z,relro -Wl,-z,now` on her own target.
    # https://stackoverflow.com/questions/60657147/linker-what-is-nmagic-section-of-linked-file-and-what-is-the-aim-of-section-a
    "$<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:-Wl,-N>"
  )
  # Some code, such as `thread_local` initialization, depends on this.
  list(
    APPEND CAT_CXX_FLAGS_ESSENTIAL
    "$<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>>:-DCAT_STATIC_LINKED>"
  )
endif()

list(
  APPEND CAT_LINK_OPTIONS
  ${CAT_LINK_OPTIONS_COMMON}
  $<$<CONFIG:Release>:${CAT_LINK_OPTIONS_RELEASE}>
  $<$<CONFIG:RelWithDebInfo>:${CAT_LINK_OPTIONS_RELEASE}>
)

# Two-target setup: `cat` (`INTERFACE`) carries usage requirements. `cat-impl`
# (`STATIC`) owns the .cpp sources and produces `libcat.a`. `cat` `INTERFACE` -
# links `cat-impl` (or `cat-impl-shared`, see `CAT_USE_SHARED` below). The
# wiring happens further down once both targets exist. `_start.cpp` is the one
# source that stays on `cat` `INTERFACE` because its body switches on the per-
# consumer `CAT_NO_ARGC_ARGV` define.
add_library(cat INTERFACE)

# C++26 + GNU extensions. `clang-cl` gets `gnu++26` from
# `CAT_CXX_FLAGS_ESSENTIAL` instead.
set(CAT_CXX_STANDARD_FEATURE $<$<NOT:$<BOOL:${MSVC}>>:cxx_std_26>)
target_compile_features(cat INTERFACE ${CAT_CXX_STANDARD_FEATURE})
set_target_properties(cat PROPERTIES CXX_EXTENSIONS ON)

if (CAT_USE_ASAN)
  target_link_options(cat INTERFACE
    -shared-libasan
    # `libcat.ld`'s `INSERT AFTER .text` splits RELRO sections under ASan + lld,
    # which lld rejects unless RELRO is disabled for this link.
    -Wl,-z,norelro
  )

  # Shared ASan lives next to Clang's resource dir, which is not a default
  # loader path. RPATH lets every linked executable run from the build tree or
  # shell.
  # `CAT_ASAN_RUNTIME_PATH` was populated and verified at the top of this file.
  cmake_path(GET CAT_ASAN_RUNTIME_PATH PARENT_PATH _rpath_dir)
  target_link_options(cat INTERFACE "-Wl,-rpath,${_rpath_dir}")
endif()

if (CAT_USE_TSAN)
  # `-nostdlib` drops the libc that the static TSan runtime depends on, so link
  # the shared runtime, which carries its own `DT_NEEDED` on libc.
  target_link_options(cat INTERFACE -shared-libsan -Wl,-z,norelro)
  # The shared runtime only finds the TSan callbacks that a program defines,
  # such as `__tsan_default_options()` and `__tsan_on_report()`, when the
  # executable exports them. Otherwise, it silently uses its own defaults.
  target_link_options(cat INTERFACE "-Wl,--export-dynamic-symbol=__tsan_*")
  cmake_path(GET CAT_TSAN_RUNTIME_PATH PARENT_PATH _rpath_dir)
  target_link_options(cat INTERFACE "-Wl,-rpath,${_rpath_dir}")
endif()

target_compile_options(cat INTERFACE ${CAT_CXX_FLAGS_ESSENTIAL})
target_link_options(cat INTERFACE ${CAT_LINK_OPTIONS})

# TODO: Implement these symbols in libCat directly.
# `target_link_libraries(cat INTERFACE gcc)`.

# `cat-impl` deliberately does NOT link `cat`. That would drag `_start.cpp`
# (`cat`'s `INTERFACE_SOURCES`) into the archive with the wrong
# `CAT_NO_ARGC_ARGV` setting. Its actual usage requirements come in via
# generator expressions so there is still one source of truth on `cat`.
add_library(cat-impl STATIC)
set_target_properties(cat-impl PROPERTIES OUTPUT_NAME cat)
target_compile_features(cat-impl PRIVATE ${CAT_CXX_STANDARD_FEATURE})
set_target_properties(cat-impl PROPERTIES CXX_EXTENSIONS ON)
target_compile_options(cat-impl PRIVATE
  $<TARGET_PROPERTY:cat,INTERFACE_COMPILE_OPTIONS>
  ${CAT_CXX_FLAGS_INTERNAL}
)
target_include_directories(cat-impl PRIVATE
  $<TARGET_PROPERTY:cat,INTERFACE_INCLUDE_DIRECTORIES>
)

add_subdirectory(src/)

option(CAT_PCH "Enable precompiled-headers for libCat headers." ON)
if (CAT_PCH)
  set(CAT_PCH_HEADERS
    "${CMAKE_SOURCE_DIR}/src/libraries/meta/cat/meta"
    "${CMAKE_SOURCE_DIR}/src/libraries/maybe/cat/detail/compact.hpp"
    "${CMAKE_SOURCE_DIR}/src/libraries/utility/cat/defer"
    "${CMAKE_SOURCE_DIR}/src/libraries/tuple/cat/detail/tuple_fwd.hpp"
    "${CMAKE_SOURCE_DIR}/src/libraries/maybe/cat/maybe"
    "${CMAKE_SOURCE_DIR}/src/libraries/runtime/cat/runtime"
    "${CMAKE_SOURCE_DIR}/src/libraries/debug/cat/debug"
    "${CMAKE_SOURCE_DIR}/src/libraries/utility/cat/propagate"
    "${CMAKE_SOURCE_DIR}/src/libraries/string/cat/detail/str_span.hpp"
    "${CMAKE_SOURCE_DIR}/src/libraries/$<IF:$<BOOL:${WIN32}>,windows/cat/windows,linux/cat/linux>")
  # `PRIVATE` on `cat-impl` so external consumers of `cat::cat` don't inherit
  # PCH machinery. In-tree tests/examples opt-in via `REUSE_FROM cat-impl`.
  # `str_span` completes `str_view` used by assertions.
  # `linux` or `windows` amortizes the common implementation header graph.
  target_precompile_headers(cat-impl PRIVATE ${CAT_PCH_HEADERS})
  # Strip the PCH's embedded mtime so sccache / ccache can reuse PCH-consuming
  # TUs across rebuilds. `SHELL:` keeps `-Xclang` glued to its argument.
  target_compile_options(cat-impl PRIVATE
    "SHELL:-Xclang -fno-pch-timestamp"
  )
endif()
set_target_properties(cat-impl PROPERTIES PCH_WARN_INVALID ON)
# Tripwire (deferred): fail configure if `INTERFACE_PRECOMPILE_HEADERS` is ever
# set on `cat`, `cat-impl`, or `cat-impl-shared`. That would export PCH usage
# requirements through `cat::cat[-impl[-shared]]` and bake `cat-impl`'s default
# `gnu::naked` `_start` declaration into every consumer. Fatal for any TU that
# defines `CAT_NO_ARGC_ARGV` (`unit_tests`, `hello`, external no-args
# programs), which would then hit "non-asm statement in naked function" on
# the call to `call_main_noargs()`. `REUSE_FROM cat-impl` is unaffected: it
# writes on the consumer target, not on `cat-impl`'s `INTERFACE`.
function(_cat_assert_no_interface_pch)
  set(_targets cat cat-impl)
  if (TARGET cat-impl-shared)
    list(APPEND _targets cat-impl-shared)
  endif()
  foreach(_t IN LISTS _targets)
    get_target_property(_pch ${_t} INTERFACE_PRECOMPILE_HEADERS)
    if (_pch)
      message(FATAL_ERROR
        "libCat PCH isolation broken: target `${_t}` has "
        "INTERFACE_PRECOMPILE_HEADERS set (value: ${_pch}). Keep PCH on "
        "cat-impl PRIVATE and use `target_precompile_headers(<consumer> "
        "REUSE_FROM cat-impl)` for in-tree opt-in. See the comment block "
        "above this assertion in the top-level CMakeLists.txt.")
    endif()
  endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}"
  CALL _cat_assert_no_interface_pch)

# Optional `libcat.so` (`cat-impl-shared`), linkable as `cat::cat-impl-shared`
# from `find_package(cat)` and consumed by `clang-repl-libcat`. Off by default.
option(CAT_BUILD_SHARED
  "Build libcat.so (cat-impl-shared) and the clang-repl-libcat wrapper." OFF)

# Switches `cat`'s `INTERFACE`-linked impl to `cat-impl-shared`, so every
# `cat`-linker transparently picks up `libcat.so`. Implies `CAT_BUILD_SHARED`.
option(CAT_USE_SHARED
  [=[
Make `cat` link libcat.so instead of libcat.a (implies CAT_BUILD_SHARED).
This primarily exists for testing compatibility with `clang-repl` in CI.
]=] OFF)

# TODO: Find `.eh_frame_hdr` in every loaded image, such as through
# `dl_iterate_phdr`, so that exceptions can cross `libcat.so`. Until then, the
# shared tests compile out the exception tests.
if (CAT_USE_SHARED AND NOT CAT_NO_EXCEPTIONS)
  message(FATAL_ERROR
    "Exception unwinding currently supports a single linked image. "
    "CAT_USE_SHARED requires CAT_NO_EXCEPTIONS=ON.")
endif()
if (CAT_USE_SHARED AND NOT CAT_BUILD_SHARED)
  set(CAT_BUILD_SHARED ON CACHE BOOL
    "Build libcat.so (cat-impl-shared) and the clang-repl-libcat wrapper." FORCE)
  message(VERBOSE "CAT_USE_SHARED=ON: forcing CAT_BUILD_SHARED on.")
endif()

if (CAT_BUILD_SHARED)
  include(${CMAKE_SOURCE_DIR}/cmake/cat_shared.cmake)
else()
  # Give the user an actionable error message when they try to run `cat-repl`
  # without `CAT_BUILD_SHARED=ON`.
  add_custom_target(cat-repl
    COMMAND ${CMAKE_COMMAND} -E echo
      "cat-repl: requires -DCAT_BUILD_SHARED=ON. Reconfigure with:"
    COMMAND ${CMAKE_COMMAND} -E echo
      "  cmake -B ${CMAKE_BINARY_DIR} -DCAT_BUILD_SHARED=ON"
    COMMAND ${CMAKE_COMMAND} -E false
    COMMENT "cat-repl unavailable: CAT_BUILD_SHARED is OFF.")
endif()

# Pick which impl `cat` `INTERFACE`-links. Default is `cat-impl` (`libcat.a`).
if (CAT_USE_SHARED)
  target_link_libraries(cat INTERFACE cat-impl-shared)
else()
  target_link_libraries(cat INTERFACE cat-impl)
endif()

if (CAT_USE_PTHREAD)
  # `-nostdlib` drops libc, so link it explicitly. GlibC's `libc.so` provides
  # the pthread symbols since GlibC 2.34. This must follow libCat on the link
  # line, or libc's `memcpy`, `__cxa_atexit`, and so on would win over libCat's.
  target_link_libraries(cat INTERFACE c)
endif()

# `.gdbinit` symlink helper, shared by `tests/` and `examples/`.
include(${CMAKE_SOURCE_DIR}/cmake/gdb_symlink.cmake)

enable_testing()
# TODO: Build the tests for Windows targets.
if (NOT WIN32)
  add_subdirectory(tests/)
endif()
add_subdirectory(examples/)

# Source-formatting targets (`cat-format`, `cat-format-check`).
include(${CMAKE_SOURCE_DIR}/cmake/format.cmake)

# Source-tidying targets (`cat-tidy`, `cat-tidy-check`).
include(${CMAKE_SOURCE_DIR}/cmake/tidy.cmake)

# Compiler optimization report target (`cat-opt-report`).
include(${CMAKE_SOURCE_DIR}/cmake/opt_report.cmake)

# Compiler-IR target (`cat-ir`).
include(${CMAKE_SOURCE_DIR}/cmake/cat_ir.cmake)

# Syntax-only check target (`cat-syntax`).
include(${CMAKE_SOURCE_DIR}/cmake/cat_syntax.cmake)
