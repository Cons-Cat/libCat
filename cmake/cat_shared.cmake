# This file is flagrantly "vibe-coded". It may not be up to the standards of
# most libCat code.

# `cat-impl-shared` -- `libcat.so` opt-in (`CAT_BUILD_SHARED`).
#
# Canonical libCat artifact is `libcat.a` (`cat-impl`). This file adds a
# parallel SHARED variant: anything that links `cat` can instead link
# `cat-impl-shared`, or via the `CAT_USE_SHARED` switch keep linking `cat` and
# have it transparently resolve to the `.so`.
#
# `clang-repl` originally motivated the target -- its `%lib` directive uses
# `dlopen`, which cannot load a static archive. The wrapper script generated at
# the bottom of this file (`${CMAKE_BINARY_DIR}/clang-repl-libcat`) packages the
# JIT flow end-to-end.
#
# Reuses `cat-impl`'s sources and essential flags verbatim, plus four
# specialisations:
#   * `-fPIC` everywhere -- mandatory for a shared object.
#   * `-fno-lto`, because lld would otherwise internalise libCat's
#     entire public API (no static consumer is visible at link time).
#   * compiler-rt's PIC builtins archive, for `__cpu_model` referenced
#     by `__builtin_cpu_supports` in the SIMD shims. Under `-nostdlib`
#     `dlopen` would otherwise reject the `.so` for an undefined
#     symbol.
#   * `libcat.ld` via `-T`, defining the `__cat_tls_*` linker-script
#     symbols `tls_local_exec.cpp` reads (same `dlopen` failure mode
#     without it).
#
# Usage requirements (essentials, include dirs, link options, `_start.cpp`,
# linker-script `LINK_DEPENDS`) propagate via INTERFACE, so consumers get a
# complete build environment with no flag duplication.
# `CMAKE_EXPORT_COMPILE_COMMANDS` is forced on so the `clang-repl-libcat`
# wrapper has a flag database to read.

# Reject `CAT_NO_CPUID` outright in shared builds. The shared path needs a
# populated `__cpu_model` so the `.so`'s own `$simd_switch` picks the right tier.
if (CAT_NO_CPUID OR CMAKE_CXX_FLAGS MATCHES "(^|[ \t])-DCAT_NO_CPUID([ \t=]|$)")
  message(FATAL_ERROR
    "CAT_BUILD_SHARED is incompatible with CAT_NO_CPUID. The shared library "
    "needs runtime CPU-feature detection to dispatch its own SIMD code paths. "
    "Drop `-DCAT_NO_CPUID` (cache or CMAKE_CXX_FLAGS), or build `cat-impl` "
    "(the static archive) instead of `cat-impl-shared`.")
endif()

# Source-list / compiler-rt / CXX_EXTENSIONS probe in one block: every helper
# (`_clang_major`, `_compiler_rt_builtins`, `_cxx_extensions`, `_impl_sources`)
# stays scoped. The target itself (`cat-impl-shared`) is a global side-effect.
block(PROPAGATE _compiler_rt_builtins _clang_major)
  string(REGEX MATCH "^[0-9]+" _clang_major "${CMAKE_CXX_COMPILER_VERSION}")
  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" --rtlib=compiler-rt -print-libgcc-file-name
    OUTPUT_VARIABLE _compiler_rt_builtins
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if (NOT _compiler_rt_builtins OR NOT EXISTS "${_compiler_rt_builtins}")
    message(WARNING
      "CAT_BUILD_SHARED: could not locate compiler-rt builtins via "
      "`${CMAKE_CXX_COMPILER} --rtlib=compiler-rt -print-libgcc-file-name`. "
      "`libcat.so` will likely fail to link with undefined `__cpu_model`.")
  endif()

  # Reuse `cat-impl`'s source list verbatim so adding a `.cpp` to the archive
  # automatically rebuilds it into the shared object too.
  get_property(_impl_sources TARGET cat-impl PROPERTY SOURCES)
  add_library(cat-impl-shared SHARED ${_impl_sources})

  get_target_property(_cxx_extensions cat CXX_EXTENSIONS)
  if (_cxx_extensions STREQUAL "_cxx_extensions-NOTFOUND")
    set(_cxx_extensions ON)
  endif()
  set_target_properties(cat-impl-shared PROPERTIES
    OUTPUT_NAME cat
    CXX_EXTENSIONS "${_cxx_extensions}"
    POSITION_INDEPENDENT_CODE ON)
endblock()
target_compile_features(cat-impl-shared PUBLIC ${CAT_CXX_STANDARD_FEATURE})

# `PUBLIC` for the props that are usage requirements (essentials, include dirs,
# link options): the `.so`'s own TUs need them, and any consumer that links
# `cat-impl-shared` does too. `PRIVATE` for the build-only specialisations
# (internal warnings / codegen, `-fno-lto`, `-fvisibility=default`) so they
# never leak into a downstream's compile command.
target_compile_options(cat-impl-shared
  PUBLIC
    $<TARGET_PROPERTY:cat,INTERFACE_COMPILE_OPTIONS>
  PRIVATE
    ${CAT_CXX_FLAGS_INTERNAL}
    # Override `-flto=auto` from `CAT_CXX_FLAGS_INTERNAL` so lld does not
    # internalise the public API at link time.
    -fno-lto
    # Release-without-sanitizers adds `-fvisibility=hidden`
    # `-fvisibility-inlines-hidden` (in the top-level CMakeLists, alongside
    # `-flto=auto`) to keep `libcat.a`'s symbol set tight, which strips libCat's
    # entire ABI from the `.so` if not undone here. Trailing
    # `-fvisibility=default` wins for the non-inline definitions `clang-repl`
    # actually needs to look up. `-fvisibility-inlines-hidden` has no inverse
    # switch, but inline functions are inlined at the JIT call site so their
    # visibility is moot. `Debug`/`RelWithDebInfo` / any sanitizer build never
    # sees the hidden flag in the first place, so this override is a no-op
    # there.
    -fvisibility=default)

target_include_directories(cat-impl-shared PUBLIC
  $<TARGET_PROPERTY:cat,INTERFACE_INCLUDE_DIRECTORIES>)

# `CAT_BUILD_SHARED` PUBLIC switches the cpuid globals (`__cpu_model`,
# `__cpu_features2`, `cat::detail::simd_dispatch_priority`, and
# `__cpu_indicator_init` itself) from hidden to default visibility (see
# `<cat/cpuid>`). The static-archive path keeps hidden visibility so LTO can
# DSE the dead writes the always-inlined init produces; the shared path
# instead relies on standard ELF symbol preemption to unify the `.so`'s and
# the consumer executable's copies onto the executable's `__cpu_model`. The
# consumer's `_start.cpp` runs the single canonical `__cpu_indicator_init` as
# part of `call_main`, before any `.so` code that reads cpuid runs.
target_compile_definitions(cat-impl-shared PUBLIC CAT_BUILD_SHARED)

target_link_options(cat-impl-shared
  PUBLIC
    $<TARGET_PROPERTY:cat,INTERFACE_LINK_OPTIONS>
    # `libcat.ld` is needed at BOTH ends:
    #   * the `.so`'s own link, so it has internal `__cat_tls_*` for its
    #     own (typically empty) TLS layout. `clang-repl` `dlopen`s the
    #     `.so` standalone and would otherwise see undefined
    #     `__cat_tls_*` references from `tls_local_exec.cpp`.
    #   * a downstream executable's link, so its `__cat_tls_*` describe the
    #     executable's `.tdata` / `.tbss` (where `thread_local` data from
    #     consumer TUs lives). At runtime ELF symbol resolution prefers the
    #     executable's copies, so libCat's `tls_local_exec.cpp` always
    #     reports the executable's TLS size when called from the `.so`.
    "-Wl,-T,${CMAKE_SOURCE_DIR}/src/libcat.ld"
    # libCat's full self-contained `libcat.ld` keeps `.tdata` page-aligned
    # away from RELRO-backed sections, but `lld` still complains on links
    # that pull in a `.so` (the `.so`'s `.got` entries widen the RELRO
    # region). The same flag is added for ASan in the top-level CMakeLists.
    # Repeating it here keeps `CAT_USE_SHARED` builds working without
    # sanitizers.
    -Wl,-z,norelro
  PRIVATE
    -fno-lto
    # Shared objects have no program entry. `libcat.ld` still says
    # `ENTRY(_start)` for executables that reuse the script. This lld
    # rejects `--no-entry`, so pin the entry address to 0 instead.
    -Wl,-e,0)

# Pull libC / libM into both `libcat.so`'s `DT_NEEDED` AND any consumer
# executable's link line. libCat shims a small set of libC / libM symbols.
# (`memset`, `memcpy`, `strlen`, `sqrt`, `sqrtf`, `pow`, `powf`) in
# `src/libraries/{string,math}/implementations/`, but consumers can still end up
# referencing other libC / libM symbols (e.g. compiler-emitted `printf`, `sin`,
# `cos`, `log`). Explicit `-lm -lc` makes those resolvable both at the `.so`'s
# own link and at the consumer's. PUBLIC is required because `lld` does not
# follow a shared library's `DT_NEEDED` entries when resolving the consumer's
# undefined symbols, so each consumer needs `-lm -lc` repeated on its own link
# line. These are libraries rather than options so that they follow `libcat.so`
# on that line. Otherwise libC's `__cxa_atexit` and so on would be selected
# rather than libCat's.
target_link_libraries(cat-impl-shared PUBLIC m c)

# `libcat.so` reaches `thread_local` storage through TLS descriptors rather
# than `__tls_get_addr`. For blocks in static TLS, the dynamic loader's
# descriptor resolver only returns an offset from the thread pointer, so it
# works in raw `clone` children that lack GlibC's thread control block (see
# `tls_descriptor.cpp`). It is also faster.
target_compile_options(cat-impl-shared PRIVATE -mtls-dialect=gnu2)

# `_start.cpp` lives on `cat`'s `INTERFACE_SOURCES` (each consumer compiles it
# with their own `CAT_NO_ARGC_ARGV`). Mirror the entry on `cat-impl-shared` so
# consumers that link the `.so` directly (or via `cat`-with- `CAT_USE_SHARED`)
# still get a valid program entry point.
target_sources(cat-impl-shared INTERFACE
  $<TARGET_PROPERTY:cat,INTERFACE_SOURCES>)

set_property(TARGET cat-impl-shared APPEND PROPERTY INTERFACE_LINK_DEPENDS
  "${CMAKE_SOURCE_DIR}/src/libcat.ld")

if (_compiler_rt_builtins AND EXISTS "${_compiler_rt_builtins}")
  target_link_libraries(cat-impl-shared PRIVATE "${_compiler_rt_builtins}")
endif()

# Ensure the `.so`'s own relink picks up the script.
set_target_properties(cat-impl-shared PROPERTIES
  LINK_DEPENDS "${CMAKE_SOURCE_DIR}/src/libcat.ld")

if (CAT_PCH)
  # `REUSE_FROM cat-impl` is rejected because Clang treats `-fPIC` as a
  # PCH-relevant frontend choice (`is pie differs in precompiled file`), so
  # `cat-impl-shared` gets its own PCH built with the same `-fPIC` flag the rest
  # of its TUs use. The extra PCH compile costs once but every
  # `cat-impl-shared` source then skips re-parsing libCat's headers, which is a
  # much bigger saving across the implementation TUs.
  target_precompile_headers(cat-impl-shared PRIVATE ${CAT_PCH_HEADERS})
  target_compile_options(cat-impl-shared PRIVATE
    "SHELL:-Xclang -fno-pch-timestamp")
  set_target_properties(cat-impl-shared PROPERTIES PCH_WARN_INVALID ON)
endif()

# The wrapper derives its `--Xcc` flag set from `compile_commands.json`, so make
# sure CMake emits one. Forced because the wrapper hard-fails without it.
if (NOT CMAKE_EXPORT_COMPILE_COMMANDS)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL
    "Export compile_commands.json (required by clang-repl-libcat)." FORCE)
  message(VERBOSE
    "CAT_BUILD_SHARED: enabling CMAKE_EXPORT_COMPILE_COMMANDS for clang-repl-libcat.")
endif()

file(REAL_PATH "${CMAKE_CXX_COMPILER}" _cxx_real_path)
cmake_path(GET _cxx_real_path PARENT_PATH _cxx_dir)
find_program(CAT_CLANG_REPL_EXECUTABLE
  NAMES "clang-repl-${_clang_major}" clang-repl
  HINTS "${_cxx_dir}"
  DOC "`clang-repl` matching ${CMAKE_CXX_COMPILER}.")
if (NOT CAT_CLANG_REPL_EXECUTABLE)
  message(WARNING
    "CAT_BUILD_SHARED: `clang-repl-${_clang_major}` / `clang-repl` not "
    "found on PATH. The clang-repl-libcat wrapper will be generated but "
    "won't run until clang-repl is installed.")
  set(CAT_CLANG_REPL_EXECUTABLE "clang-repl-${_clang_major}")
endif()

# When sanitizers are on, `libcat.so` carries unresolved ASan symbols
# (`__asan_init`, `__asan_register_elf_globals`, ...). `clang-repl` itself is
# not asanified, so those references stay unresolved unless the ASan runtime is
# `LD_PRELOAD`' d into the REPL process. The wrapper handles this automatically
# when `CAT_ASAN_RUNTIME_PATH` is non-empty. The path.
# is already probed and verified at the top of the root CMakeLists.txt;
# clear it here when sanitizers are off so the generated wrapper does not
# preload asan into a non-asanified `libcat.so`.
if (NOT CAT_USE_ASAN)
  set(CAT_ASAN_RUNTIME_PATH "")
endif()

configure_file(
  "${CMAKE_SOURCE_DIR}/cmake/clang_repl_libcat.in.sh"
  "${CMAKE_BINARY_DIR}/clang-repl-libcat"
  @ONLY)
file(CHMOD "${CMAKE_BINARY_DIR}/clang-repl-libcat"
  PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE)

# `USES_TERMINAL` puts the command in Ninja's `console` pool so stdin / stdout
# pass through unbuffered -- required for an interactive REPL. The explicit
# `add_dependencies` ensures `libcat.so` exists before the wrapper tries to
# `%lib`-load it (the wrapper's existence is configure- time, but the `.so` only
# appears after `cat-impl-shared` builds).
add_custom_target(cat-repl
  COMMAND "${CMAKE_COMMAND}" -E env
    "CAT_REPL_CONFIG=$<CONFIG>"
    "${CMAKE_BINARY_DIR}/clang-repl-libcat"
    --
  USES_TERMINAL
  COMMENT "Launching clang-repl with libCat preloaded.")
add_dependencies(cat-repl cat-impl-shared)
