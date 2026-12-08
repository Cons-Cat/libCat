# This file is flagrantly `"vibe-coded"`. It may not be up to the standards of
# most libCat code.

# Source formatting (`cat-format`, `cat-format-check`).
#
# Module mode (`include()`): locates a `clang-format` whose major matches the
# configured Clang, gathers libCat's sources, public headers from the `cat` /
# `cat-impl` targets, and unit test sources on `cat-tests` plus
# `tests/unit_tests.cpp`, and registers the `cat-format` and `cat-format-check`
# custom targets. Both run `scripts/cat_format_worktree.py` (parallel) with the
# same file list (capped at 4 workers, default. Tune down with `CAT_LIBCAT_JOBS`
# or `-j`, see the script help).
# `APPLY` rewrites mismatches. `CHECK` is `read-only`, `non-zero` on drift.
#
# Requires `python3` on `PATH` for `cat-format` and `cat-format-check`.

if (NOT CMAKE_SCRIPT_MODE_FILE)
  # Module mode:
  # `cat-format` requires a `clang-format` whose major matches the C++ compiler
  # CMake selected, so the formatter and the compiler stay in lockstep with
  # libCat's `.clang-format` rules. Prefer the explicitly versioned binary, and
  # fall back to an unversioned `clang-format` only if it actually reports the
  # same major.
  # `_cf_major` propagates: subsequent `add_custom_target` echo COMMANDs
  # interpolate it into their human-facing diagnostic strings.
  block(PROPAGATE _cf_major)
    string(REGEX MATCH "^[0-9]+" _cf_major "${CMAKE_CXX_COMPILER_VERSION}")
    find_program(CAT_CLANG_FORMAT_PATH
      NAMES "clang-format-${_cf_major}" clang-format
      DOC "`clang-format` binary to use (must match Clang ${_cf_major}).")
    if (CAT_CLANG_FORMAT_PATH)
      execute_process(
        COMMAND "${CAT_CLANG_FORMAT_PATH}" --version
        OUTPUT_VARIABLE  _version
        RESULT_VARIABLE  _result
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
      string(REGEX MATCH "version ([0-9]+)" _drop "${_version}")
      if (NOT _result EQUAL 0 OR NOT CMAKE_MATCH_1 STREQUAL _cf_major)
        message(WARNING
          "Found `${CAT_CLANG_FORMAT_PATH}` but `--version` reports "
          "`${_version}`. libCat requires clang-format "
          "${_cf_major} to match `${CMAKE_CXX_COMPILER}`. Install "
          "`clang-format-${_cf_major}` or configure with "
          "`-DCAT_CLANG_FORMAT_PATH=/path/to/clang-format-${_cf_major}`. "
          "`cat-format` and `cat-format-check` will exit non-zero until this "
          "is resolved.")
        unset(CAT_CLANG_FORMAT_PATH CACHE)
      else()
        message(VERBOSE
          "clang-format: ${CAT_CLANG_FORMAT_PATH} (version ${_cf_major})")
      endif()
    endif()
  endblock()

  # `cat-impl` only compiles the target platform's `.cpp`s, so format every
  # platform's lists from `src/CMakeLists.txt` instead. `_start.cpp` remains on
  # `cat`'s `INTERFACE_SOURCES`. The format target wants both plus the public
  # header set assembled in `src/CMakeLists.txt`.
  get_property(_cat_iface_sources TARGET cat      PROPERTY INTERFACE_SOURCES)
  set(_cat_format_files
    ${CAT_COMMON_SOURCES}
    ${CAT_LINUX_SOURCES}
    ${CAT_WINDOWS_SOURCES}
    ${_cat_iface_sources}
    ${CAT_HEADER_FILES})
  # `tests/` is not on `cat` or `cat-impl`, add so `cat-format` stays
  # consistent with the rest of the tree.
  if (TARGET cat-tests)
    get_target_property(_cat_test_format_SOURCES cat-tests INTERFACE_SOURCES)
    if (NOT _cat_test_format_SOURCES STREQUAL
        "_cat_test_format_SOURCES-NOTFOUND")
      list(APPEND _cat_format_files ${_cat_test_format_SOURCES})
    endif()
  endif()
  list(APPEND _cat_format_files
    "${CMAKE_SOURCE_DIR}/tests/unit_tests.cpp"
    "${CMAKE_SOURCE_DIR}/tests/unit_tests.hpp"
    "${CMAKE_SOURCE_DIR}/tests/tsan_tests.hpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_arithmetic_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_allocator_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_array_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_bit_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_bitset_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_bitvec_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_file_path_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_futex_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_list_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_map_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_ring_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_string_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_vec_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_maybe_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_scaredy_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_span_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_tuple_verify.cpp"
    "${CMAKE_SOURCE_DIR}/tests/src/test_variant_verify.cpp")

  set(_cat_format_worktree
    "${CMAKE_SOURCE_DIR}/scripts/cat_format_worktree.py")
  set(_cat_format_file_list "${_cat_format_files}")
  list(FILTER _cat_format_file_list EXCLUDE REGEX "^$")
  find_program(CAT_PYTHON3
    NAMES python3
    DOC "Python 3 for `cat-format`")
  # `cat-format` rewrites mismatches in place. `cat-format-check` is the
  # `read-only` CI variant. Both use `cat_format_worktree.py` in parallel
  # (capped at 4 workers, default. Tune down with `CAT_LIBCAT_JOBS` or `-j`).
  function(_cat_add_format_target target mode)
    if (NOT CAT_CLANG_FORMAT_PATH)
      add_custom_target(
        ${target}
        COMMAND
          ${CMAKE_COMMAND}
          -E
          echo
          "${target}: cmake did not find clang-format ${_cf_major}. Install clang-format-${_cf_major} or configure with -DCAT_CLANG_FORMAT_PATH=/path/to/clang-format-${_cf_major}"
        COMMAND ${CMAKE_COMMAND} -E false)
    elseif (NOT CAT_PYTHON3)
      add_custom_target(
        ${target}
        COMMAND
          ${CMAKE_COMMAND}
          -E
          echo
          "${target}: `python3` not found on PATH (required for parallel format)"
        COMMAND ${CMAKE_COMMAND} -E false)
    elseif (NOT EXISTS "${_cat_format_worktree}")
      add_custom_target(
        ${target}
        COMMAND
          ${CMAKE_COMMAND}
          -E
          echo
          "cat-format: missing `${_cat_format_worktree}`"
        COMMAND ${CMAKE_COMMAND} -E false)
    else()
      add_custom_target(
        ${target}
        COMMAND
          ${CAT_PYTHON3}
          "${_cat_format_worktree}"
          ${mode}
          ${CAT_CLANG_FORMAT_PATH}
          ${_cat_format_file_list}
        WORKING_DIRECTORY
          "${CMAKE_SOURCE_DIR}"
        DEPENDS
          "${_cat_format_worktree}"
          ${_cat_format_file_list}
        VERBATIM)
    endif()
  endfunction()

  _cat_add_format_target(cat-format       APPLY)
  _cat_add_format_target(cat-format-check CHECK)

endif()
