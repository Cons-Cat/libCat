# Collect all of the files needed to build the `cat` library in
# `../CMakeLists.txt`.

set(CATLIB ${CMAKE_SOURCE_DIR}/src/libraries)

# Per-library subdirs on the include path.
set(CAT_INCLUDE_SUBDIRS
  meta compare limits runtime new cpuid sanitizer arithmetic
  simd debug variant scaredy maybe match notype unique container
  array span list string path tui format memory allocator utility io file
  linux thread atomic socket x11 bit bitset bitvec stepanov math type_list
  tuple vec map ring enum iterable dyn random timer chrono mutex quantity
  stacktrace demangle exception signal_guard coroutine complex devec semaphore
  scan cli version windows)
set(CAT_INCLUDE_SUBDIRS ${CAT_INCLUDE_SUBDIRS} PARENT_SCOPE)

target_include_directories(cat INTERFACE "${CMAKE_SOURCE_DIR}/src/")
foreach(_subdir IN LISTS CAT_INCLUDE_SUBDIRS)
  target_include_directories(cat INTERFACE "${CATLIB}/${_subdir}/")
endforeach()

# `libcat.ld` defines `__cat_tls_*` symbols against the linkee's own TLS, so
# `.a` consumers need `-Wl,-T,libcat.ld` at link time. `.so` bakes the same
# definitions in during its own link, so its consumers don't. Hanging this on
# `cat-impl` (rather than `cat`) means `CAT_USE_SHARED` automatically swaps the
# `-T` along with the impl.
if (NOT WIN32)
  set(LIBCAT_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/src/libcat.ld")
  target_link_options(cat-impl INTERFACE "-Wl,-T,${LIBCAT_LINKER_SCRIPT}")
  set_property(TARGET cat-impl APPEND PROPERTY INTERFACE_LINK_DEPENDS
    "${LIBCAT_LINKER_SCRIPT}")
endif()

# `_start.cpp` stays on `cat` `INTERFACE` because consumers select between its
# argc/argv vs. no-args branches via `CAT_NO_ARGC_ARGV`. All other impls are
# flag-independent and live in `cat-impl` (`libcat.a`).
target_sources(cat INTERFACE
  "${CATLIB}/runtime/implementations/_start.cpp")

# TODO: Group and annotate these lines by their corresponding header.
# Sources that every target platform compiles.
set(CAT_COMMON_SOURCES
  ${CATLIB}/new/implementations/new.cpp
  ${CATLIB}/runtime/implementations/exit.cpp
  ${CATLIB}/runtime/implementations/get_command_arguments.cpp
  ${CATLIB}/string/implementations/memchr.cpp
  ${CATLIB}/string/implementations/memcmp.cpp
  ${CATLIB}/string/implementations/memcpy.cpp
  ${CATLIB}/string/implementations/memmove.cpp
  ${CATLIB}/string/implementations/memset.cpp
  ${CATLIB}/string/implementations/print.cpp
  ${CATLIB}/string/implementations/println.cpp
  ${CATLIB}/string/implementations/eprint.cpp
  ${CATLIB}/string/implementations/eprintln.cpp
  ${CATLIB}/string/implementations/strlen.cpp
  ${CATLIB}/memory/implementations/fill_memory_impl.cpp
  ${CATLIB}/memory/implementations/copy_memory.cpp
  ${CATLIB}/memory/implementations/copy_memory_backward.cpp
  ${CATLIB}/memory/implementations/find_disjoint_memory.cpp
  ${CATLIB}/memory/implementations/is_memory_equal.cpp
  ${CATLIB}/memory/implementations/find_byte.cpp
  ${CATLIB}/memory/implementations/find_memory_substr.cpp
  ${CATLIB}/debug/implementations/assert_failure.cpp
  ${CATLIB}/debug/implementations/scoped_assert_handler.cpp
)

# Sources that only Linux targets compile.
set(CAT_LINUX_SOURCES
  ${CATLIB}/runtime/implementations/__stack_chk_fail.cpp
  ${CATLIB}/runtime/implementations/__cxa_atexit.cpp
  ${CATLIB}/runtime/implementations/__cxa_guard.cpp
  ${CATLIB}/runtime/implementations/__cxa_thread_atexit.cpp
  ${CATLIB}/runtime/implementations/tls_local_exec.cpp
  ${CATLIB}/runtime/implementations/tls_descriptor.cpp
  ${CATLIB}/runtime/implementations/__cxa_pure_virtual.cpp
  ${CATLIB}/runtime/implementations/setjmp.cpp
  ${CATLIB}/runtime/implementations/longjmp.cpp
  ${CATLIB}/runtime/implementations/__udivmodti4.cpp
  ${CATLIB}/runtime/implementations/__divti3.cpp
  ${CATLIB}/runtime/implementations/__multi3.cpp
  ${CATLIB}/runtime/implementations/__mulsc3.cpp
  ${CATLIB}/runtime/implementations/__divsc3.cpp
  ${CATLIB}/runtime/implementations/__muldc3.cpp
  ${CATLIB}/runtime/implementations/__divdc3.cpp
  ${CATLIB}/runtime/implementations/__ashlti3.cpp
  ${CATLIB}/runtime/implementations/__clzti2.cpp
  ${CATLIB}/runtime/implementations/__floattisf.cpp
  ${CATLIB}/runtime/implementations/__eqtf2.cpp
  ${CATLIB}/runtime/implementations/signal_guard_top.cpp
  ${CATLIB}/exception/implementations/cfi_interpreter.cpp
  ${CATLIB}/exception/implementations/eh_frame_hdr.cpp
  ${CATLIB}/exception/implementations/fde_parser.cpp
  ${CATLIB}/exception/implementations/register_context.cpp
  ${CATLIB}/exception/implementations/unwind.cpp
  ${CATLIB}/exception/implementations/cxa_exception.cpp
  ${CATLIB}/exception/implementations/personality.cpp
  ${CATLIB}/exception/implementations/typeinfo.cpp
  ${CATLIB}/math/implementations/acos.cpp
  ${CATLIB}/math/implementations/asin.cpp
  ${CATLIB}/math/implementations/atan.cpp
  ${CATLIB}/math/implementations/atan2.cpp
  ${CATLIB}/math/implementations/cos.cpp
  ${CATLIB}/math/implementations/cosh.cpp
  ${CATLIB}/math/implementations/exp.cpp
  ${CATLIB}/math/implementations/fma.cpp
  ${CATLIB}/math/implementations/lgamma.cpp
  ${CATLIB}/math/implementations/log.cpp
  ${CATLIB}/math/implementations/pow.cpp
  ${CATLIB}/math/implementations/round.cpp
  ${CATLIB}/math/implementations/sin.cpp
  ${CATLIB}/math/implementations/sincos.cpp
  ${CATLIB}/math/implementations/sinh.cpp
  ${CATLIB}/math/implementations/sqrt.cpp
  ${CATLIB}/math/implementations/tan.cpp
  ${CATLIB}/math/implementations/tanh.cpp
  ${CATLIB}/chrono/implementations/clock_tsc.cpp
  ${CATLIB}/bit/implementations/popcount.cpp
  ${CATLIB}/format/implementations/ftoa_dragonbox.cpp
  ${CATLIB}/format/implementations/format.cpp
  ${CATLIB}/format/implementations/find_debug_escape.cpp
  ${CATLIB}/linux/implementations/syscall0.cpp
  ${CATLIB}/linux/implementations/syscall1.cpp
  ${CATLIB}/linux/implementations/syscall2.cpp
  ${CATLIB}/linux/implementations/syscall3.cpp
  ${CATLIB}/linux/implementations/syscall4.cpp
  ${CATLIB}/linux/implementations/syscall5.cpp
  ${CATLIB}/linux/implementations/syscall6.cpp
  ${CATLIB}/linux/implementations/syscall0_volatile.cpp
  ${CATLIB}/linux/implementations/syscall1_volatile.cpp
  ${CATLIB}/linux/implementations/syscall2_volatile.cpp
  ${CATLIB}/linux/implementations/syscall3_volatile.cpp
  ${CATLIB}/linux/implementations/syscall4_volatile.cpp
  ${CATLIB}/linux/implementations/syscall5_volatile.cpp
  ${CATLIB}/linux/implementations/syscall6_volatile.cpp
  ${CATLIB}/linux/implementations/sys_read.cpp
  ${CATLIB}/linux/implementations/sys_write.cpp
  ${CATLIB}/linux/implementations/sys_open.cpp
  ${CATLIB}/linux/implementations/sys_close.cpp
  ${CATLIB}/linux/implementations/read_self_statm.cpp
  ${CATLIB}/linux/implementations/read_self_anon_smaps.cpp
  ${CATLIB}/allocator/implementations/allocator_musl.cpp
  ${CATLIB}/allocator/implementations/allocator_page.cpp
  ${CATLIB}/linux/implementations/sys_stat.cpp
  ${CATLIB}/linux/implementations/sys_fstat.cpp
  ${CATLIB}/linux/implementations/inode.cpp
  ${CATLIB}/linux/implementations/sys_lstat.cpp
  ${CATLIB}/linux/implementations/sys_lseek.cpp
  ${CATLIB}/linux/implementations/sys_mmap.cpp
  ${CATLIB}/linux/implementations/sys_mprotect.cpp
  ${CATLIB}/linux/implementations/sys_munmap.cpp
  ${CATLIB}/linux/implementations/sys_mremap.cpp
  ${CATLIB}/linux/implementations/sys_msync.cpp
  ${CATLIB}/linux/implementations/sys_madvise.cpp
  ${CATLIB}/linux/implementations/sys_brk.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigaction.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigprocmask.cpp
  ${CATLIB}/linux/implementations/sys_ioctl.cpp
  ${CATLIB}/linux/implementations/sys_pread64.cpp
  ${CATLIB}/linux/implementations/sys_pwrite64.cpp
  ${CATLIB}/linux/implementations/sys_readv.cpp
  ${CATLIB}/linux/implementations/sys_writev.cpp
  ${CATLIB}/linux/implementations/sys_access.cpp
  ${CATLIB}/linux/implementations/sys_pipe.cpp
  ${CATLIB}/linux/implementations/sys_sched_yield.cpp
  ${CATLIB}/linux/implementations/sys_dup.cpp
  ${CATLIB}/linux/implementations/sys_dup2.cpp
  ${CATLIB}/linux/implementations/sys_nanosleep.cpp
  ${CATLIB}/linux/implementations/sys_getpid.cpp
  ${CATLIB}/linux/implementations/sys_socket.cpp
  ${CATLIB}/linux/implementations/sys_connect.cpp
  ${CATLIB}/linux/implementations/sys_accept.cpp
  ${CATLIB}/linux/implementations/sys_sendto.cpp
  ${CATLIB}/linux/implementations/sys_recv.cpp
  ${CATLIB}/linux/implementations/sys_sendmsg.cpp
  ${CATLIB}/linux/implementations/sys_recvmsg.cpp
  ${CATLIB}/linux/implementations/sys_shutdown.cpp
  ${CATLIB}/linux/implementations/sys_bind.cpp
  ${CATLIB}/linux/implementations/sys_listen.cpp
  ${CATLIB}/linux/implementations/sys_getsockname.cpp
  ${CATLIB}/linux/implementations/sys_getpeername.cpp
  ${CATLIB}/linux/implementations/sys_socketpair.cpp
  ${CATLIB}/linux/implementations/sys_setsockopt.cpp
  ${CATLIB}/linux/implementations/sys_getsockopt.cpp
  ${CATLIB}/linux/implementations/sys_exit.cpp
  ${CATLIB}/linux/implementations/sys_wait4.cpp
  ${CATLIB}/linux/implementations/sys_uname.cpp
  ${CATLIB}/linux/implementations/sys_fcntl.cpp
  ${CATLIB}/linux/implementations/sys_flock.cpp
  ${CATLIB}/linux/implementations/sys_fsync.cpp
  ${CATLIB}/linux/implementations/sys_fdatasync.cpp
  ${CATLIB}/linux/implementations/sys_truncate.cpp
  ${CATLIB}/linux/implementations/sys_ftruncate.cpp
  ${CATLIB}/linux/implementations/sys_getdents.cpp
  ${CATLIB}/linux/implementations/sys_getcwd.cpp
  ${CATLIB}/linux/implementations/sys_chdir.cpp
  ${CATLIB}/linux/implementations/sys_fchdir.cpp
  ${CATLIB}/linux/implementations/sys_rename.cpp
  ${CATLIB}/linux/implementations/sys_mkdir.cpp
  ${CATLIB}/linux/implementations/sys_rmdir.cpp
  ${CATLIB}/linux/implementations/sys_creat.cpp
  ${CATLIB}/linux/implementations/sys_link.cpp
  ${CATLIB}/linux/implementations/sys_unlink.cpp
  ${CATLIB}/linux/implementations/sys_symlink.cpp
  ${CATLIB}/linux/implementations/sys_readlink.cpp
  ${CATLIB}/linux/implementations/sys_chmod.cpp
  ${CATLIB}/linux/implementations/sys_fchmod.cpp
  ${CATLIB}/linux/implementations/sys_chown.cpp
  ${CATLIB}/linux/implementations/sys_fchown.cpp
  ${CATLIB}/linux/implementations/sys_lchown.cpp
  ${CATLIB}/linux/implementations/sys_umask.cpp
  ${CATLIB}/linux/implementations/sys_getrlimit.cpp
  ${CATLIB}/linux/implementations/sys_getuid.cpp
  ${CATLIB}/linux/implementations/sys_getgid.cpp
  ${CATLIB}/linux/implementations/sys_setuid.cpp
  ${CATLIB}/linux/implementations/sys_setgid.cpp
  ${CATLIB}/linux/implementations/sys_geteuid.cpp
  ${CATLIB}/linux/implementations/sys_getegid.cpp
  ${CATLIB}/linux/implementations/sys_setpgid.cpp
  ${CATLIB}/linux/implementations/sys_getppid.cpp
  ${CATLIB}/linux/implementations/sys_getpgrp.cpp
  ${CATLIB}/linux/implementations/sys_setsid.cpp
  ${CATLIB}/linux/implementations/sys_setreuid.cpp
  ${CATLIB}/linux/implementations/sys_setregid.cpp
  ${CATLIB}/linux/implementations/sys_getgroups.cpp
  ${CATLIB}/linux/implementations/sys_setgroups.cpp
  ${CATLIB}/linux/implementations/sys_setresuid.cpp
  ${CATLIB}/linux/implementations/sys_getresuid.cpp
  ${CATLIB}/linux/implementations/sys_setresgid.cpp
  ${CATLIB}/linux/implementations/sys_getresgid.cpp
  ${CATLIB}/linux/implementations/sys_getpgid.cpp
  ${CATLIB}/linux/implementations/sys_setfsuid.cpp
  ${CATLIB}/linux/implementations/sys_setfsgid.cpp
  ${CATLIB}/linux/implementations/sys_getsid.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigpending.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigtimedwait.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigqueueinfo.cpp
  ${CATLIB}/linux/implementations/sys_rt_sigsuspend.cpp
  ${CATLIB}/linux/implementations/sys_sigaltstack.cpp
  ${CATLIB}/linux/implementations/sys_utime.cpp
  ${CATLIB}/linux/implementations/sys_statfs.cpp
  ${CATLIB}/linux/implementations/sys_fstatfs.cpp
  ${CATLIB}/linux/implementations/sys_mlock.cpp
  ${CATLIB}/linux/implementations/sys_munlock.cpp
  ${CATLIB}/linux/implementations/sys_mlockall.cpp
  ${CATLIB}/linux/implementations/sys_munlockall.cpp
  ${CATLIB}/linux/implementations/sys_arch_prctl.cpp
  ${CATLIB}/linux/implementations/sys_setrlimit.cpp
  ${CATLIB}/linux/implementations/sys_gettid.cpp
  ${CATLIB}/linux/implementations/sys_tkill.cpp
  ${CATLIB}/linux/implementations/sys_futex.cpp
  ${CATLIB}/linux/implementations/sys_sched_setaffinity.cpp
  ${CATLIB}/linux/implementations/sys_sched_getaffinity.cpp
  ${CATLIB}/linux/implementations/sys_sched_setparam.cpp
  ${CATLIB}/linux/implementations/sys_sched_getparam.cpp
  ${CATLIB}/linux/implementations/sys_sched_setscheduler.cpp
  ${CATLIB}/linux/implementations/sys_sched_getscheduler.cpp
  ${CATLIB}/linux/implementations/sys_sched_get_priority_max.cpp
  ${CATLIB}/linux/implementations/sys_sched_get_priority_min.cpp
  ${CATLIB}/linux/implementations/sys_sched_rr_get_interval.cpp
  ${CATLIB}/linux/implementations/sys_sched_setattr.cpp
  ${CATLIB}/linux/implementations/sys_sched_getattr.cpp
  ${CATLIB}/linux/implementations/sys_getdents64.cpp
  ${CATLIB}/linux/implementations/sys_set_tid_address.cpp
  ${CATLIB}/linux/implementations/sys_clock_gettime.cpp
  ${CATLIB}/linux/implementations/sys_clock_getres.cpp
  ${CATLIB}/linux/implementations/sys_clock_nanosleep.cpp
  ${CATLIB}/linux/implementations/sys_exit_group.cpp
  ${CATLIB}/linux/implementations/sys_tgkill.cpp
  ${CATLIB}/linux/implementations/sys_waitid.cpp
  ${CATLIB}/linux/implementations/sys_openat.cpp
  ${CATLIB}/linux/implementations/sys_mkdirat.cpp
  ${CATLIB}/linux/implementations/sys_fchownat.cpp
  ${CATLIB}/linux/implementations/sys_newfstatat.cpp
  ${CATLIB}/linux/implementations/sys_unlinkat.cpp
  ${CATLIB}/linux/implementations/sys_renameat.cpp
  ${CATLIB}/linux/implementations/sys_linkat.cpp
  ${CATLIB}/linux/implementations/sys_symlinkat.cpp
  ${CATLIB}/linux/implementations/sys_readlinkat.cpp
  ${CATLIB}/linux/implementations/sys_fchmodat.cpp
  ${CATLIB}/linux/implementations/sys_faccessat.cpp
  ${CATLIB}/linux/implementations/sys_set_robust_list.cpp
  ${CATLIB}/linux/implementations/sys_get_robust_list.cpp
  ${CATLIB}/linux/implementations/sys_utimensat.cpp
  ${CATLIB}/linux/implementations/sys_fallocate.cpp
  ${CATLIB}/linux/implementations/sys_timerfd_create.cpp
  ${CATLIB}/linux/implementations/sys_timerfd_settime.cpp
  ${CATLIB}/linux/implementations/sys_timerfd_gettime.cpp
  ${CATLIB}/linux/implementations/sys_accept4.cpp
  ${CATLIB}/linux/implementations/sys_dup3.cpp
  ${CATLIB}/linux/implementations/sys_pipe2.cpp
  ${CATLIB}/linux/implementations/sys_rt_tgsigqueueinfo.cpp
  ${CATLIB}/linux/implementations/sys_renameat2.cpp
  ${CATLIB}/linux/implementations/sys_getrandom.cpp
  ${CATLIB}/linux/implementations/sys_mlock2.cpp
  ${CATLIB}/linux/implementations/sys_statx.cpp
  ${CATLIB}/linux/implementations/io_uring.cpp
  ${CATLIB}/linux/implementations/sys_io_uring_setup.cpp
  ${CATLIB}/linux/implementations/sys_io_uring_enter.cpp
  ${CATLIB}/linux/implementations/sys_io_uring_register.cpp
  ${CATLIB}/linux/implementations/sys_openat2.cpp
  ${CATLIB}/linux/implementations/sys_futex_waitv.cpp
  ${CATLIB}/linux/implementations/sys_cachestat.cpp
  ${CATLIB}/linux/implementations/sys_fchmodat2.cpp
  ${CATLIB}/linux/implementations/sys_map_shadow_stack.cpp
  ${CATLIB}/linux/implementations/sys_futex_wake.cpp
  ${CATLIB}/linux/implementations/sys_futex_wait.cpp
  ${CATLIB}/linux/implementations/sys_futex_requeue.cpp
  ${CATLIB}/linux/implementations/sys_mseal.cpp
  ${CATLIB}/linux/implementations/has_syscall.cpp
  ${CATLIB}/linux/implementations/wait_pid.cpp
  ${CATLIB}/linux/implementations/clonearguments.cpp
  ${CATLIB}/linux/implementations/create_socket_local.cpp
  ${CATLIB}/file/implementations/file.cpp
  ${CATLIB}/file/implementations/get_executable_path.cpp
  ${CATLIB}/file/implementations/mapped_file.cpp
  ${CATLIB}/socket/implementations/socket.cpp
  ${CATLIB}/x11/implementations/x11.cpp
  ${CATLIB}/linux/implementations/is_a_tty.cpp
  ${CATLIB}/linux/implementations/tty_get_attributes.cpp
  ${CATLIB}/linux/implementations/tty_set_attributes.cpp
  ${CATLIB}/linux/implementations/read_char.cpp
  ${CATLIB}/linux/implementations/block_all_signals.cpp
  ${CATLIB}/linux/implementations/raise.cpp
  ${CATLIB}/linux/implementations/raise_here.cpp
  ${CATLIB}/linux/implementations/process.cpp
  ${CATLIB}/debug/implementations/breakpoint.cpp
  ${CATLIB}/debug/implementations/default_assert_handler.cpp
  ${CATLIB}/linux/implementations/cpu_temperature.cpp
  ${CATLIB}/stacktrace/implementations/stacktrace.cpp
  ${CATLIB}/stacktrace/implementations/dwarf_line.cpp
  ${CATLIB}/stacktrace/implementations/format_stacktrace.cpp
  ${CATLIB}/signal_guard/implementations/signal_guard.cpp
  ${CATLIB}/demangle/implementations/demangle.cpp
  ${CATLIB}/linux/implementations/vdso.cpp
  ${CATLIB}/linux/implementations/vdso_clock.cpp
  ${CATLIB}/linux/implementations/vdso_time.cpp
  ${CATLIB}/linux/implementations/vdso_getrandom.cpp
)

# Sources that only Windows targets compile.
set(CAT_WINDOWS_SOURCES
  ${CATLIB}/windows/implementations/__chkstk.cpp
  ${CATLIB}/windows/implementations/default_assert_handler.cpp
  ${CATLIB}/windows/implementations/write_file.cpp
)

# `cmake/format.cmake` formats every platform's sources.
set(CAT_COMMON_SOURCES ${CAT_COMMON_SOURCES} PARENT_SCOPE)
set(CAT_LINUX_SOURCES ${CAT_LINUX_SOURCES} PARENT_SCOPE)
set(CAT_WINDOWS_SOURCES ${CAT_WINDOWS_SOURCES} PARENT_SCOPE)

target_sources(cat-impl PRIVATE ${CAT_COMMON_SOURCES})

if (WIN32)
  target_sources(cat-impl PRIVATE ${CAT_WINDOWS_SOURCES})

  # Generate an import library for `ntdll.dll`, so that libCat does not need
  # the Windows SDK.
  set(CAT_NTDLL_DEF "${CATLIB}/windows/ntdll.def")
  set(CAT_NTDLL_LIB "${CMAKE_CURRENT_BINARY_DIR}/ntdll.lib")
  add_custom_command(
    OUTPUT "${CAT_NTDLL_LIB}"
    COMMAND "${CMAKE_AR}" /nologo /machine:x64 "/def:${CAT_NTDLL_DEF}"
      "/out:${CAT_NTDLL_LIB}"
    DEPENDS "${CAT_NTDLL_DEF}"
    VERBATIM)
  add_custom_target(cat-ntdll DEPENDS "${CAT_NTDLL_LIB}")
  add_dependencies(cat-impl cat-ntdll)
  target_link_libraries(cat-impl INTERFACE "${CAT_NTDLL_LIB}")
else()
  target_sources(cat-impl PRIVATE ${CAT_LINUX_SOURCES})
endif()

# DWARF parsing is currently extremely sensitive to optimizations.
# Optimizing it during debug builds tremendously accelerates stacktraces.
set_source_files_properties(
  ${CATLIB}/stacktrace/implementations/dwarf_line.cpp
  TARGET_DIRECTORY cat-impl
  PROPERTIES
    COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>"
    SKIP_PRECOMPILE_HEADERS ON)

# We compile demangling separately because it's a cold code path that
# bloats massively under speed optimizations.
#
# TODO: Should it use attribute `[[clang::minsize]]` instead?
# That won't help `-O0` but it would be simpler.
set_source_files_properties(
  ${CATLIB}/demangle/implementations/demangle.cpp
  TARGET_DIRECTORY cat-impl
  PROPERTIES
    COMPILE_OPTIONS -Os
    SKIP_PRECOMPILE_HEADERS ON)

set(CAT_HEADER_FILES
  ${CATLIB}/new/cat/new
  ${CATLIB}/dyn/cat/dyn
  ${CATLIB}/allocator/cat/allocator
  ${CATLIB}/allocator/implementations/meta_alloc.tpp
  ${CATLIB}/allocator/implementations/get.tpp
  ${CATLIB}/allocator/implementations/free.tpp
  ${CATLIB}/allocator/implementations/format_allocator.tpp
  ${CATLIB}/allocator/implementations/allocator_resizeable.tpp
  ${CATLIB}/allocator/cat/allocator_parameters
  # Allocator adaptors:
  ${CATLIB}/allocator/cat/allocator_resizeable
  ${CATLIB}/allocator/cat/allocator_named
  # Allocators:
  ${CATLIB}/allocator/cat/allocator_null
  ${CATLIB}/allocator/cat/allocator_inplace
  ${CATLIB}/allocator/cat/allocator_linear
  ${CATLIB}/allocator/cat/allocator_huge_page
  ${CATLIB}/allocator/cat/allocator_musl
  ${CATLIB}/allocator/cat/allocator_page
  ${CATLIB}/allocator/cat/allocator_pool
  ${CATLIB}/arithmetic/cat/arithmetic
  ${CATLIB}/arithmetic/cat/detail/quantity.hpp
  ${CATLIB}/arithmetic/cat/overflow_reference.hpp
  ${CATLIB}/arithmetic/cat/precision_reference.hpp
  ${CATLIB}/arithmetic/cat/arithmetic_interface
  ${CATLIB}/complex/cat/complex
  ${CATLIB}/complex/cat/detail/complex_math.hpp
  ${CATLIB}/complex/cat/detail/complex_overflow_reference.hpp
  ${CATLIB}/complex/cat/detail/complex_precision_reference.hpp
  ${CATLIB}/complex/cat/detail/complex_reference.hpp
  ${CATLIB}/complex/implementations/format_complex.tpp
  ${CATLIB}/quantity/cat/quantity
  ${CATLIB}/quantity/cat/physical_quantities
  ${CATLIB}/quantity/cat/metric_units
  ${CATLIB}/quantity/cat/astronomical_units
  ${CATLIB}/quantity/cat/astronomical_constants
  ${CATLIB}/quantity/cat/british_imperial_units
  ${CATLIB}/quantity/cat/physical_constants
  ${CATLIB}/quantity/cat/high_energy_physics_units
  ${CATLIB}/quantity/cat/digital_units
  ${CATLIB}/quantity/cat/imperial_units
  ${CATLIB}/quantity/cat/natural_units
  ${CATLIB}/quantity/cat/pixel_units
  ${CATLIB}/quantity/cat/typographic_units
  ${CATLIB}/quantity/cat/us_customary_units
  ${CATLIB}/quantity/cat/time_units
  ${CATLIB}/arithmetic/implementations/format_overflow_reference.tpp
  ${CATLIB}/arithmetic/implementations/format_precision_reference.tpp
  ${CATLIB}/array/cat/array
  ${CATLIB}/atomic/cat/atomic
  ${CATLIB}/atomic/cat/memory_order_reference.hpp
  ${CATLIB}/bit/cat/bit
  ${CATLIB}/bit/cat/detail/bit_iterable.hpp
  ${CATLIB}/bit/cat/detail/bit_ptr.hpp
  ${CATLIB}/bit/cat/detail/bit_reference.hpp
  ${CATLIB}/bit/cat/detail/bit_span.hpp
  ${CATLIB}/bit/implementations/bit_checked.tpp
  ${CATLIB}/bit/implementations/format_bit_value.tpp
  ${CATLIB}/bit/implementations/format_bit_reference.tpp
  ${CATLIB}/bit/implementations/narrow_cast_byte.tpp
  ${CATLIB}/bit/implementations/popcount.cpp
  ${CATLIB}/bitset/cat/bitset
  ${CATLIB}/bitset/cat/bitset_enum
  ${CATLIB}/bitset/cat/bitset_shared
  ${CATLIB}/bitset/implementations/format_bitset.tpp
  ${CATLIB}/bitvec/cat/bitvec
  ${CATLIB}/bitvec/cat/raii_bitvec
  ${CATLIB}/container/cat/container
  ${CATLIB}/container/cat/detail/container_flags.hpp
  ${CATLIB}/container/cat/detail/exception_defer.hpp
  ${CATLIB}/container/cat/detail/initializer_list.hpp
  ${CATLIB}/container/cat/detail/vec_flags.hpp
  ${CATLIB}/container/implementations/container_interface.tpp
  ${CATLIB}/compare/cat/compare
  ${CATLIB}/coroutine/cat/coroutine
  ${CATLIB}/cpuid/cat/cpuid
  ${CATLIB}/debug/cat/debug
  ${CATLIB}/debug/implementations/assert.tpp
  ${CATLIB}/debug/implementations/format_source_location.tpp
  ${CATLIB}/debug/implementations/verify.tpp
  ${CATLIB}/io/cat/io
  ${CATLIB}/file/cat/file
  ${CATLIB}/format/cat/format
  ${CATLIB}/format/cat/detail/ftoa_dragonbox.hpp
  ${CATLIB}/format/cat/detail/ftoa_dragonbox_fwd.hpp
  ${CATLIB}/format/cat/detail/itoa_jeaiii.hpp
  ${CATLIB}/format/implementations/format_bool.tpp
  ${CATLIB}/format/implementations/format_c_string.tpp
  ${CATLIB}/format/implementations/format_char.tpp
  ${CATLIB}/format/implementations/format_char_array.tpp
  ${CATLIB}/format/implementations/format_enum.tpp
  ${CATLIB}/format/implementations/format_float.tpp
  ${CATLIB}/format/implementations/format_integer.tpp
  ${CATLIB}/format/implementations/format_iterable.tpp
  ${CATLIB}/format/implementations/format_maybe.tpp
  ${CATLIB}/format/implementations/format_monostate.tpp
  ${CATLIB}/format/implementations/format_pointer.tpp
  ${CATLIB}/format/implementations/format_quantity.tpp
  ${CATLIB}/format/implementations/format_string.tpp
  ${CATLIB}/format/implementations/format_tuple.tpp
  ${CATLIB}/format/implementations/format_variant.tpp
  ${CATLIB}/format/implementations/to_chars_integer.tpp
  ${CATLIB}/iterable/cat/iterable
  ${CATLIB}/iterable/cat/detail/iterable_interface.hpp
  ${CATLIB}/iterable/implementations/as_rvalue.tpp
  ${CATLIB}/iterable/implementations/bounds.tpp
  ${CATLIB}/iterable/implementations/count.tpp
  ${CATLIB}/iterable/implementations/dot.tpp
  ${CATLIB}/iterable/implementations/drop.tpp
  ${CATLIB}/iterable/implementations/drop_last.tpp
  ${CATLIB}/iterable/implementations/drop_last_while.tpp
  ${CATLIB}/iterable/implementations/drop_while.tpp
  ${CATLIB}/iterable/implementations/filter.tpp
  ${CATLIB}/iterable/implementations/find.tpp
   ${CATLIB}/iterable/implementations/fill.tpp
   ${CATLIB}/iterable/implementations/fold.tpp
  ${CATLIB}/iterable/implementations/for_each.tpp
  ${CATLIB}/iterable/implementations/inner_product.tpp
  ${CATLIB}/iterable/implementations/is_all.tpp
  ${CATLIB}/iterable/implementations/is_any.tpp
  ${CATLIB}/iterable/implementations/is_none.tpp
  ${CATLIB}/iterable/implementations/iterable_interface.tpp
  ${CATLIB}/iterable/implementations/max.tpp
  ${CATLIB}/iterable/implementations/min.tpp
  ${CATLIB}/iterable/implementations/popcount.tpp
  ${CATLIB}/iterable/implementations/product.tpp
  ${CATLIB}/iterable/implementations/reverse.tpp
  ${CATLIB}/iterable/implementations/reverse_inplace.tpp
  ${CATLIB}/iterable/implementations/slice_view.tpp
  ${CATLIB}/iterable/implementations/sum.tpp
  ${CATLIB}/iterable/implementations/take.tpp
  ${CATLIB}/iterable/implementations/take_last.tpp
  ${CATLIB}/iterable/implementations/take_last_while.tpp
  ${CATLIB}/iterable/implementations/take_while.tpp
  ${CATLIB}/iterable/implementations/to.tpp
  ${CATLIB}/iterable/implementations/transform.tpp
  ${CATLIB}/stepanov/cat/stepanov
  ${CATLIB}/stepanov/cat/insert_iterators
  ${CATLIB}/limits/cat/limits
  ${CATLIB}/linux/cat/inode
  ${CATLIB}/linux/cat/io_uring
  ${CATLIB}/linux/cat/raii_io_uring
  ${CATLIB}/linux/cat/linux
  ${CATLIB}/linux/cat/raii_process
  ${CATLIB}/linux/cat/detail/vdso.hpp
  ${CATLIB}/linux/cat/detail/io_uring.hpp
  ${CATLIB}/linux/cat/detail/syscalls_nix.hpp
  ${CATLIB}/windows/cat/windows
  ${CATLIB}/windows/cat/detail/syscalls_nt.hpp
  ${CATLIB}/list/cat/list
  ${CATLIB}/list/cat/raii_list
  ${CATLIB}/list/cat/forward_list
  ${CATLIB}/list/cat/raii_forward_list
  ${CATLIB}/match/cat/match
  ${CATLIB}/math/cat/math
  ${CATLIB}/math/implementations/format_infinity_type.tpp
  ${CATLIB}/math/cat/detail/abs.hpp
  ${CATLIB}/math/cat/detail/clamp.hpp
  ${CATLIB}/math/cat/detail/div.hpp
  ${CATLIB}/math/cat/detail/dot.hpp
  ${CATLIB}/math/cat/detail/emulated_fwd.hpp
  ${CATLIB}/math/cat/detail/exp.hpp
  ${CATLIB}/math/cat/detail/fma.hpp
  ${CATLIB}/math/cat/detail/inner_product.hpp
  ${CATLIB}/math/cat/detail/ldexp.hpp
  ${CATLIB}/math/cat/detail/lgamma.hpp
  ${CATLIB}/math/cat/detail/log.hpp
  ${CATLIB}/math/cat/detail/minmax.hpp
  ${CATLIB}/math/cat/detail/modulo.hpp
  ${CATLIB}/math/cat/detail/nroot.hpp
  ${CATLIB}/math/cat/detail/pow.hpp
  ${CATLIB}/math/cat/detail/predicates.hpp
  ${CATLIB}/math/cat/detail/product.hpp
  ${CATLIB}/math/cat/detail/round_to_multiple.hpp
  ${CATLIB}/math/cat/detail/round.hpp
  ${CATLIB}/math/cat/detail/sqrt.hpp
  ${CATLIB}/math/cat/detail/sum.hpp
  ${CATLIB}/math/cat/detail/trigonometry.hpp
  ${CATLIB}/maybe/cat/detail/compact.hpp
  ${CATLIB}/maybe/cat/maybe
  ${CATLIB}/maybe/implementations/narrow_cast.tpp
  ${CATLIB}/memory/cat/memory
  ${CATLIB}/memory/cat/detail/movsb.hpp
  ${CATLIB}/memory/implementations/find_disjoint_memory.tpp
  ${CATLIB}/memory/implementations/is_memory_equal.tpp
  ${CATLIB}/memory/implementations/scan_memory.tpp
  ${CATLIB}/memory/implementations/scan_memory_avx2.tpp
  ${CATLIB}/memory/implementations/scan_memory_chunk.tpp
  ${CATLIB}/memory/implementations/scan_memory_medium.tpp
  ${CATLIB}/memory/implementations/scan_memory_small.tpp
  ${CATLIB}/memory/implementations/copy_memory.tpp
  ${CATLIB}/memory/implementations/copy_memory_backward.tpp
  ${CATLIB}/memory/implementations/copy_memory_backward_large.tpp
  ${CATLIB}/memory/implementations/copy_memory_backward_medium.tpp
  ${CATLIB}/memory/implementations/copy_memory_backward_small.tpp
  ${CATLIB}/memory/implementations/copy_memory_large.tpp
  ${CATLIB}/memory/implementations/copy_memory_medium.tpp
  ${CATLIB}/memory/implementations/copy_memory_small.tpp
  ${CATLIB}/memory/implementations/fill_memory_medium.tpp
  ${CATLIB}/memory/implementations/fill_memory_small.tpp
  ${CATLIB}/memory/implementations/find_memory.tpp
  ${CATLIB}/memory/implementations/is_memory_overlapping.tpp
  ${CATLIB}/meta/cat/meta
  ${CATLIB}/notype/cat/notype
  ${CATLIB}/path/cat/file_path
  ${CATLIB}/path/cat/file_path_inplace
  ${CATLIB}/path/cat/file_path_view
  ${CATLIB}/path/cat/raii_file_path
  ${CATLIB}/random/cat/random
  ${CATLIB}/random/cat/splitmix
  ${CATLIB}/random/cat/detail/bernoulli_distribution.hpp
  ${CATLIB}/random/cat/detail/binomial_distribution.hpp
  ${CATLIB}/random/cat/detail/bounded_random.hpp
  ${CATLIB}/random/cat/detail/cauchy_distribution.hpp
  ${CATLIB}/random/cat/detail/chi_squared_distribution.hpp
  ${CATLIB}/random/cat/detail/discard_block_engine.hpp
  ${CATLIB}/random/cat/detail/discrete_distribution.hpp
  ${CATLIB}/random/cat/detail/distribution_batch.hpp
  ${CATLIB}/random/cat/detail/distribution_helpers.hpp
  ${CATLIB}/random/cat/detail/exponential_distribution.hpp
  ${CATLIB}/random/cat/detail/extreme_value_distribution.hpp
  ${CATLIB}/random/cat/detail/fill_random.hpp
  ${CATLIB}/random/implementations/fill_random.tpp
  ${CATLIB}/random/cat/detail/fisher_f_distribution.hpp
  ${CATLIB}/random/cat/detail/gamma_distribution.hpp
  ${CATLIB}/random/cat/detail/geometric_distribution.hpp
  ${CATLIB}/random/cat/detail/independent_bits_engine.hpp
  ${CATLIB}/random/cat/detail/integer_distribution_helpers.hpp
  ${CATLIB}/random/cat/detail/is_random_generator.hpp
  ${CATLIB}/random/cat/detail/linux_random.hpp
  ${CATLIB}/random/cat/detail/lognormal_distribution.hpp
  ${CATLIB}/random/cat/detail/negative_binomial_distribution.hpp
  ${CATLIB}/random/cat/detail/normal_distribution.hpp
  ${CATLIB}/random/cat/detail/pcg.hpp
  ${CATLIB}/random/cat/detail/piecewise_constant_distribution.hpp
  ${CATLIB}/random/cat/detail/piecewise_linear_distribution.hpp
  ${CATLIB}/random/cat/detail/poisson_distribution.hpp
  ${CATLIB}/random/cat/detail/rdrand.hpp
  ${CATLIB}/random/cat/detail/rdseed.hpp
  ${CATLIB}/random/cat/detail/random_batch.hpp
  ${CATLIB}/random/cat/detail/random_seed.hpp
  ${CATLIB}/random/cat/detail/sampling_distribution_helpers.hpp
  ${CATLIB}/random/cat/detail/shuffle_order_engine.hpp
  ${CATLIB}/random/cat/detail/splitmix.hpp
  ${CATLIB}/random/cat/detail/student_t_distribution.hpp
  ${CATLIB}/random/cat/detail/uniform_float_distribution.hpp
  ${CATLIB}/random/cat/detail/uniform_int_distribution.hpp
  ${CATLIB}/random/cat/detail/weibull_distribution.hpp
  ${CATLIB}/random/cat/detail/xoshiro_jump.hpp
  ${CATLIB}/random/cat/detail/xoshiro.hpp
  ${CATLIB}/ring/cat/ring
  ${CATLIB}/runtime/cat/runtime
  ${CATLIB}/runtime/cat/detail/complex_builtins.hpp
  ${CATLIB}/runtime/cat/detail/thread_local.hpp
  ${CATLIB}/sanitizer/cat/sanitizer
  ${CATLIB}/scaredy/cat/scaredy
  ${CATLIB}/scaredy/implementations/format_scaredy.tpp
  ${CATLIB}/simd/cat/simd
  ${CATLIB}/simd/cat/detail/simd_arithmetic_policies.hpp
  ${CATLIB}/simd/cat/detail/simd_overflow_reference.hpp
  ${CATLIB}/simd/cat/detail/simd_precision_policy.hpp
  ${CATLIB}/simd/cat/detail/simd_precision_reference.hpp
  ${CATLIB}/simd/cat/detail/simd_abi_hooks.hpp
  ${CATLIB}/simd/cat/detail/simd_extras.hpp
  ${CATLIB}/simd/cat/detail/simd_fwd.hpp
  ${CATLIB}/simd/cat/detail/simd_impl.hpp
  ${CATLIB}/simd/cat/detail/simd_limits.hpp
  ${CATLIB}/simd/cat/simd_ops
  ${CATLIB}/simd/cat/simd_iterator
  ${CATLIB}/simd/implementations/simd_mask_bitset.tpp
  ${CATLIB}/simd/implementations/format_simd_overflow_reference.tpp
  ${CATLIB}/simd/implementations/format_simd_precision_reference.tpp
  ${CATLIB}/simd/cat/detail/simd_broadcast_traits.hpp
  ${CATLIB}/simd/cat/detail/simd_range_iterator.hpp
  ${CATLIB}/simd/cat/detail/simd_avx512.hpp
  ${CATLIB}/simd/cat/detail/simd_avx512_mask_ops.hpp
  ${CATLIB}/simd/cat/detail/simd_avx.hpp
  ${CATLIB}/simd/cat/detail/simd_avx2.hpp
  ${CATLIB}/simd/cat/detail/simd_avx2_mask_ops.hpp
  ${CATLIB}/simd/cat/detail/simd_aliases.hpp
  ${CATLIB}/simd/cat/detail/simd_mask_lane_sseavx.hpp
  ${CATLIB}/simd/cat/detail/simd_sse2.hpp
  ${CATLIB}/simd/cat/detail/simd_sse42.hpp
  ${CATLIB}/simd/cat/detail/simd_sse3.hpp
  ${CATLIB}/simd/cat/detail/simd_ssse3.hpp
  ${CATLIB}/simd/cat/detail/simd_sse.hpp
  ${CATLIB}/simd/cat/detail/simd_sse_mask_ops.hpp
  ${CATLIB}/simd/cat/detail/simd_sse_movmsk.hpp
  ${CATLIB}/simd/cat/detail/simd_sse_unary_full.hpp
  ${CATLIB}/simd/cat/detail/simd_avx2_unary_full.hpp
  ${CATLIB}/simd/cat/detail/simd_avx2_compress.hpp
  ${CATLIB}/simd/cat/detail/simd_switch_priority.hpp
  ${CATLIB}/simd/cat/simd_switch
  ${CATLIB}/scan/cat/scan_str
  ${CATLIB}/scan/cat/from_chars
  ${CATLIB}/cli/cat/cli
  ${CATLIB}/socket/cat/socket
  ${CATLIB}/span/cat/span
  ${CATLIB}/span/implementations/span.tpp
  ${CATLIB}/string/cat/string
  ${CATLIB}/string/cat/str_literal
  ${CATLIB}/string/cat/detail/print.hpp
  ${CATLIB}/string/cat/detail/str_flags.hpp
  ${CATLIB}/string/cat/detail/str_vec_flags.hpp
  ${CATLIB}/string/cat/detail/str_inplace.hpp
  ${CATLIB}/string/cat/detail/str_literal.hpp
  ${CATLIB}/string/cat/detail/str_span.hpp
  ${CATLIB}/string/cat/detail/str_vec.hpp
  ${CATLIB}/string/cat/detail/raii_str_vec.hpp
  ${CATLIB}/stacktrace/cat/stacktrace
  ${CATLIB}/stacktrace/implementations/dwarf_line.hpp
  ${CATLIB}/signal_guard/cat/signal_guard
  ${CATLIB}/demangle/cat/demangle
  ${CATLIB}/exception/cat/exception
  ${CATLIB}/exception/implementations/format_exception.tpp
  ${CATLIB}/exception/implementations/cfi_program.hpp
  ${CATLIB}/exception/cat/detail/cxa_abi.hpp
  ${CATLIB}/exception/cat/detail/dwarf_cfi.hpp
  ${CATLIB}/exception/cat/detail/eh_frame_hdr.hpp
  ${CATLIB}/exception/cat/detail/register_context.hpp
  ${CATLIB}/exception/cat/detail/unwind.hpp
  ${CATLIB}/mutex/cat/mutex
  ${CATLIB}/mutex/cat/mutex_native
  ${CATLIB}/mutex/cat/mutex_spin
  ${CATLIB}/mutex/cat/detail/parking_lot.hpp
  ${CATLIB}/mutex/cat/detail/word_lock.hpp
  ${CATLIB}/semaphore/cat/semaphore
  ${CATLIB}/thread/cat/thread
  ${CATLIB}/thread/cat/raii_thread
  ${CATLIB}/thread/cat/detail/machine_pause.hpp
  ${CATLIB}/thread/cat/detail/pthread.hpp
  ${CATLIB}/timer/cat/timer
  ${CATLIB}/chrono/cat/chrono
  ${CATLIB}/chrono/cat/detail/is_clock.hpp
  ${CATLIB}/tui/cat/tui
  ${CATLIB}/tuple/cat/tuple
  ${CATLIB}/tuple/cat/detail/tuple_fwd.hpp
  ${CATLIB}/type_list/cat/type_list
  ${CATLIB}/unique/cat/unique
  ${CATLIB}/utility/cat/defer
  ${CATLIB}/utility/cat/propagate
  ${CATLIB}/utility/cat/utility
  ${CATLIB}/variant/cat/variant
  ${CATLIB}/devec/cat/devec
  ${CATLIB}/devec/cat/raii_devec
  ${CATLIB}/vec/cat/vec
  ${CATLIB}/vec/cat/vec_inplace
  ${CATLIB}/vec/cat/raii_vec
  ${CATLIB}/vec/cat/detail/vec_storage.hpp
  ${CATLIB}/vec/implementations/scan_vec.tpp
  ${CATLIB}/map/cat/map
  ${CATLIB}/map/cat/hash
  ${CATLIB}/map/cat/raii_map
  ${CATLIB}/map/cat/set
  ${CATLIB}/map/cat/raii_set
  ${CATLIB}/map/cat/detail/dyn_map.hpp
  ${CATLIB}/map/cat/detail/hash_interface.hpp
  ${CATLIB}/map/cat/detail/map_flags.hpp
  ${CATLIB}/map/cat/detail/map_ref.hpp
  ${CATLIB}/map/cat/detail/map_view.hpp
  ${CATLIB}/map/cat/detail/wyhash.hpp
  ${CATLIB}/x11/cat/raii_x11
  ${CATLIB}/x11/cat/x11
  ${CATLIB}/linux/implementations/syscall.tpp
  ${CATLIB}/linux/implementations/timespec.tpp
  ${CATLIB}/linux/implementations/clock_timerfd.tpp
  ${CATLIB}/linux/implementations/process.tpp
  ${CATLIB}/linux/implementations/futex.tpp
  ${CATLIB}/meta/implementations/constant_evaluate.tpp
  ${CATLIB}/meta/implementations/common_reference.tpp
  ${CATLIB}/string/implementations/format_str_vec.tpp
  ${CATLIB}/version/cat/version
  ${CATLIB}/string/implementations/format_str_inplace.tpp
  ${CATLIB}/string/implementations/format_raii_str_vec.tpp
  ${CATLIB}/bit/implementations/is_aligned.tpp
  ${CATLIB}/bit/implementations/align_up.tpp
  ${CATLIB}/bit/implementations/align_down.tpp
  ${CATLIB}/bit/implementations/assume_aligned.tpp
  ${CATLIB}/tuple/implementations/tuple_cat.tpp
  ${CATLIB}/tuple/implementations/magic_get.tpp
  ${CATLIB}/variant/implementations/visit.tpp
  ${CATLIB}/variant/implementations/variant_get.tpp
  ${CATLIB}/enum/cat/enum
  PARENT_SCOPE
)

# LTO must not infer nounwind for ABI entry points that transfer to catch pads.
set_source_files_properties(
  ${CATLIB}/exception/implementations/cxa_exception.cpp
  TARGET_DIRECTORY cat-impl
  PROPERTIES COMPILE_OPTIONS "-fno-lto")
