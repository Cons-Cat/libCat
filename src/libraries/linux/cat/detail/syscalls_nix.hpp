// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// This file forward declares Linux syscalls and provides their
// corresponding structs and enums.

#include <cat/detail/is_clock.hpp>

#include <cat/linux>
#include <cat/string>
#include <cat/version>

#include "io_uring.hpp"

namespace nix {

enum class [[clang::flag_enum]] memory_protection_flags : unsigned char {
   none = 0b000,        // Data cannot be accessed at all.
   read = 0b001,        // Data is readable.
   write = 0b010,       // Data is writable.
   read_write = 0b011,  // Data is writable and readable.
   execute = 0b100,     // Data can be executed.
};

enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] memory_flags : unsigned int {
   shared = 0b1,           // Writes change the underlying object.
   privately = 0b10,       // Writes only change the calling process.
   fixed = 0b1'0000,       // Map to precisely this address, rather than virtual
                           // memory. This may fail.
   anonymous = 0b10'0000,  // Not backed by a file descriptor.
   // TODO: Make binary/hexa format consistent.
   grows_down = 0x00100,    // Stack-like segment.
   denywrite = 0x00800,     // ETXTBSY.
   executable = 0x01000,    // Mark it as an executable.
   locked = 0x02000,        // Lock the mapping.
   no_reserve = 0x04000,    // Don't check for reservations.
   populate = 0x08000,      // Populate (prefault) pagetables.
   non_blocking = 0x10000,  // Do not block on IO.
   stack = 0x20000,         // allocation_type is for a stack.
   hugetlb = 0x40000,       // Create huge page mapping.
   sync = 0x80000,          // Perform synchronous page faults for the mapping.
   fixed_noreplace = 0x100000,  // `mmap_memory_flags::fixed` but do not unmap
                                // underlying mapping.
   huge_2mb = 21u << 26u,       // Select 2 MiB huge pages.
};

enum class [[clang::flag_enum]] mremap_flags : unsigned int {
   none = 0,            // Resize in place only. Fail if it cannot.
   may_move = 0b1,      // Allow relocating the mapping to a new address.
   fixed = 0b10,        // Relocate to a fixed address (requires `may_move`).
   dont_unmap = 0b100,  // Keep the old mapping mapped (Linux 5.7+).
};

// `flags` argument to `sys_msync()`. Exactly one of `async` or `sync` must
// be set. `invalidate` may be combined with either.
enum class [[clang::flag_enum]] msync_flags : unsigned int {
   async = 1,       // MS_ASYNC
   invalidate = 2,  // MS_INVALIDATE
   sync = 4,        // MS_SYNC
};

// `advice` argument to `sys_madvise()`. These are exclusive values, not
// combinable flags.
enum class [[clang::enum_extensibility(open)]] madvise_advice : unsigned int {
   normal = 0,            // MADV_NORMAL
   random = 1,            // MADV_RANDOM
   sequential = 2,        // MADV_SEQUENTIAL
   willneed = 3,          // MADV_WILLNEED
   dontneed = 4,          // MADV_DONTNEED
   free = 8,              // MADV_FREE
   remove = 9,            // MADV_REMOVE
   dontfork = 10,         // MADV_DONTFORK
   dofork = 11,           // MADV_DOFORK
   mergeable = 12,        // MADV_MERGEABLE
   unmergeable = 13,      // MADV_UNMERGEABLE
   hugepage = 14,         // MADV_HUGEPAGE
   nohugepage = 15,       // MADV_NOHUGEPAGE
   dontdump = 16,         // MADV_DONTDUMP
   dodump = 17,           // MADV_DODUMP
   wipeonfork = 18,       // MADV_WIPEONFORK
   keeponfork = 19,       // MADV_KEEPONFORK
   cold = 20,             // MADV_COLD
   pageout = 21,          // MADV_PAGEOUT
   populate_read = 22,    // MADV_POPULATE_READ
   populate_write = 23,   // MADV_POPULATE_WRITE
   dontneed_locked = 24,  // MADV_DONTNEED_LOCKED
   collapse = 25,         // MADV_COLLAPSE
};

enum class [[clang::enum_extensibility(open)]] wait_id : unsigned char {
   all = 0,
   process_id = 1,
   process_group = 2,
   file_descriptor = 3,
};

enum class [[clang::flag_enum]] wait_options_flags : unsigned int {
   none = 0,
   no_hang = 1,
   untraced = 2,
   stopped = 2,
   exited = 4,
   continued = 8,
   no_wait = 0x1000000,
   no_thread = 0x20000000,
   wait_all = 0x40000000,
   clone = 0x80000000,
};

// Futex command in the low bits of a futex `op` argument.
enum class [[clang::enum_extensibility(open)]] futex_command : unsigned char {
   wait = 0,
   wake = 1,
   fd = 2,
   requeue = 3,
   compare_requeue = 4,
   wake_op = 5,
   lock_pi = 6,
   unlock_pi = 7,
   trylock_pi = 8,
   wait_bitset = 9,
   wake_bitset = 10,
   wait_requeue_pi = 11,
   compare_requeue_pi = 12,
   lock_pi2 = 13,
};

// Bit-or this with `futex_command` to build the `op` argument to `sys_futex()`.
enum class [[clang::flag_enum]] futex_options : unsigned int {
   none = 0,
   private_process = 128,
   clock_realtime = 256,
   // With `futex_command::wake`, `futex_command::wake_bitset`, or
   // `futex_command::unlock_pi`, also unlock the futex word and clear the
   // robust list's pending operation pointer, which the second futex address
   // points to.
   robust_unlock = 512,
   // With `robust_unlock`, the pending operation pointer is 32-bit.
   robust_list_32 = 1'024,
};

enum class [[clang::flag_enum]] futex_wait_flags : unsigned int {
   word_8 = 0,
   word_16 = 1,
   word_32 = 2,
   word_64 = 3,
   // The futex word is followed by a second word that holds its NUMA node, or
   // `futex_no_node`.
   numa = 4,
   // Pick the NUMA node from the memory policy of the futex word's address.
   memory_policy = 8,
   private_process = 128,
};

// The NUMA node of a `futex_wait_flags::numa` futex that has none.
inline constexpr cat::int4 futex_no_node = -1;

// `flags` argument to `sys_futex_waitv()` (syscall `futex_waitv`,
// `man 2 futex_waitv`).
enum class [[clang::flag_enum]] futex_waitv_call_flags : unsigned char {
   none = 0,
};

// Robust priority-inheritance futex fields use these bits in the 32-bit word.
inline constexpr cat::uint4 futex_waiters_flag{0x80000000u};
inline constexpr cat::uint4 futex_owner_died_flag{0x40000000u};
inline constexpr cat::uint4 futex_tid_mask{0x3fffffffu};

// The bits that `futex_command::wait_bitset` and `futex_command::wake_bitset`
// match waiters and wakes with. A wake only wakes waiters whose bitset
// intersects its own.
enum class [[clang::flag_enum]] futex_bitset : unsigned int {
   match_any = 0xffffffffu,
};

enum class [[clang::enum_extensibility(open)]] clock_id : int {
   realtime = 0,
   monotonic = 1,
   process_cpu_time = 2,
   thread_cpu_time = 3,
   monotonic_raw = 4,
   realtime_coarse = 5,
   monotonic_coarse = 6,
   boottime = 7,
   realtime_alarm = 8,
   boottime_alarm = 9,
   tai = 11,
};

enum class [[clang::flag_enum]] clock_nanosleep_flags : unsigned int {
   none = 0,
   absolute = 1,
};

enum class [[clang::flag_enum]] timerfd_flags : unsigned int {
   none = 0,
   nonblocking = 0x800,
   close_exec = 0x80000,
};

enum class [[clang::flag_enum]] timerfd_set_flags : unsigned int {
   none = 0,
   absolute = 1,
   cancel_on_set = 2,
};

// A `timespec` counts whole seconds plus a fractional nanoseconds. This format
// is consumed by syscalls.
struct timespec {
   cat::units::second_int8 seconds;
   cat::units::nanosecond_int8 nanoseconds;

   // Add `seconds` and `nanoseconds` as a quantity of
   // `cat::units::nanoseconds`.
   [[nodiscard]]
   constexpr auto
   to_nanoseconds() const noexcept -> cat::units::nanosecond_int8;
};

using futex_timespec = timespec;

struct itimerspec {
   // Period of a recurring timer. The value 0 arms a one-shot timer instead.
   timespec interval;
   // Time until the next expiration. The value 0 disarms the timer.
   timespec value;
};

template <cat::is_duration Duration>
[[nodiscard]]
constexpr auto
make_timespec(Duration elapsed) noexcept -> timespec;

static_assert(sizeof(timespec) == 16);
static_assert(sizeof(itimerspec) == 32);

// A steady clock never reads backwards when the wall clock is set. The
// guarantees of each clock id are described where this is defined, in
// <cat/linux/implementations/clock_timerfd.tpp>.
[[nodiscard]]
consteval auto
is_steady_clock_id(clock_id clock) noexcept -> bool;

// `cat/chrono` compatible API for Linux `timerfd`.
template <clock_id clock = clock_id::monotonic>
class clock_timerfd {
 public:
   using duration = cat::units::nanosecond_int8;
   using time_point = cat::time_point<clock_timerfd, duration>;

   static constexpr clock_id id = clock;
   static constexpr bool is_steady = is_steady_clock_id(clock);

   [[nodiscard]]
   static auto
   now() noexcept(!__has_feature(cxx_exceptions)) -> cat::maybe<time_point>;

   explicit constexpr clock_timerfd(file_descriptor descriptor) noexcept
       : m_descriptor(descriptor) {
   }

   [[nodiscard]]
   auto
   descriptor() const noexcept -> file_descriptor {
      return m_descriptor;
   }

   auto
   set(
      itimerspec const& value,
      timerfd_set_flags flags = timerfd_set_flags::none,
      itimerspec* _Nullable p_old = nullptr
   ) noexcept -> scaredy_nix<void>;

   template <cat::is_duration Duration>
   auto
   set(
      Duration value, Duration interval = Duration(0),
      timerfd_set_flags flags = timerfd_set_flags::none
   ) noexcept -> scaredy_nix<void> {
      itimerspec const spec = {
         .interval = make_timespec(interval),
         .value = make_timespec(value),
      };
      return set(spec, flags);
   }

   auto
   get(itimerspec& out) const noexcept -> scaredy_nix<void>;

   [[nodiscard]]
   auto
   wait() const noexcept(!__has_feature(cxx_exceptions))
      -> scaredy_nix<cat::uint8>;

   auto
   close() noexcept -> scaredy_nix<void>;

 private:
   file_descriptor m_descriptor;
};

template <clock_id clock = clock_id::monotonic>
[[nodiscard]]
auto
create_clock_timerfd(timerfd_flags flags = timerfd_flags::close_exec) noexcept(
   !__has_feature(cxx_exceptions)
) -> scaredy_nix<clock_timerfd<clock>>;

}  // namespace nix

namespace cat::this_thread {

// Sleep an absolute deadline on a kernel clock. Defined in
// <cat/linux/implementations/clock_timerfd.tpp>.
template <nix::clock_id clock, is_duration Duration>
[[nodiscard]]
auto
sleep_until(time_point<nix::clock_timerfd<clock>, Duration> const& point)
   -> maybe<void>;

}  // namespace cat::this_thread

namespace nix {

// Kernel `sys_futex()` only cares about the address of this 32-bit word.
struct futex_word {
   cat::atomic<cat::uint4> m_value;
};

// `basic_futex` requires a tag for default/robust futexes.

struct futex_plain {};

// https://docs.kernel.org/locking/robust-futexes.html
struct futex_robust {};

template <class Kind = futex_plain>
class basic_futex;

using futex = basic_futex<futex_plain>;
using robust_futex = basic_futex<futex_robust>;

template <class Kind>
class [[clang::preferred_name(futex), clang::preferred_name(robust_futex)]]
basic_futex : public futex_word {
 public:
   // Block only if `value` still equals `expected` (`futex_command::wait`).
   // If not, this immediately returns `linux_error::again`.
   [[nodiscard]]
   auto
   wait(
      cat::uint4 expected, futex_timespec const* _Nullable p_timeout = nullptr
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_nix<void>;

   // Like `wait()`, but only a wake whose bitset intersects `bitset` wakes this
   // (`futex_command::wait_bitset`).
   [[nodiscard]]
   auto
   wait_bitset(
      cat::uint4 expected, futex_bitset bitset,
      futex_timespec const* _Nullable p_deadline = nullptr,
      futex_options options = futex_options::none
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_nix<void>;

   // Wait until a deadline is reached.
   template <clock_id clock, cat::is_clock Clock, cat::is_duration Duration>
      requires((clock == clock_id::monotonic || clock == clock_id::realtime)
               && (cat::is_same<Clock, clock_timerfd<clock>>
                   || requires {
                         requires cat::is_same<
                            typename Clock::native_handle_type,
                            clock_timerfd<clock>>;
                      }))
   [[nodiscard]]
   auto
   wait_until(
      cat::uint4 expected, clock_timerfd<clock> const& timer,
      cat::time_point<Clock, Duration> deadline
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_nix<void>;

   // A constant `count` that is not positive selects this guard instead. Linux
   // wakes one waiter for any count below one.
   void
   wake(cat::int4 count) __attribute__((enable_if(count <= 0, ""))) {
      static_assert(false, "A `nix::futex`'s wake count must be positive!");
   }

   // Wake at most `count` waiters. Returns the number of waiting threads woken.
   [[nodiscard]]
   auto
   wake(cat::int4 count = 1) noexcept -> scaredy_nix<cat::idx>;

   // A constant `count` that is not positive selects this guard instead.
   void
   wake_bitset(cat::int4 count, futex_bitset /*unused*/)
      __attribute__((enable_if(count <= 0, ""))) {
      static_assert(false, "A `nix::futex`'s wake count must be positive!");
   }

   // Wake at most `count` waiters whose bitset intersects `bitset`
   // (`futex_command::wake_bitset`). Returns the number of waiting threads
   // woken.
   [[nodiscard]]
   auto
   wake_bitset(cat::int4 count, futex_bitset bitset) noexcept
      -> scaredy_nix<cat::idx>;

   // Wake as many waiters as possible. Returns the number of waiting threads
   // woken.
   [[nodiscard]]
   auto
   wake_all() noexcept -> scaredy_nix<cat::idx>;

   // TODO: Once timers are implemented, add blocking+timeout variants of
   // `wake()`.

   // Wake at most `wake_limit` waiters at the source and requeues up to
   // `requeue_limit` others to `target` only if the source word equals
   // `expected_source_value`. Otherwise, returns `linux_error::again`.
   [[nodiscard]]
   auto
   compare_requeue(
      cat::uint4 wake_limit, cat::uint4 requeue_limit, futex_word& target,
      cat::uint4 expected_source_value
   ) noexcept -> scaredy_nix<cat::idx>;

   // Robust mutex word layout (`futex_waiters_flag`, `futex_owner_died_flag`).
   [[nodiscard]]
   static constexpr auto
   unlocked() noexcept -> cat::uint4
      requires(cat::is_same<Kind, futex_robust>)
   {
      return 0u;
   }

   [[nodiscard]]
   static constexpr auto
   decode_owner_thread_id(cat::uint4 lock_word) noexcept -> cat::uint4
      requires(cat::is_same<Kind, futex_robust>)
   {
      return lock_word & futex_tid_mask;
   }

   [[nodiscard]]
   static constexpr auto
   has_waiters(cat::uint4 lock_word) noexcept -> bool
      requires(cat::is_same<Kind, futex_robust>)
   {
      return (lock_word & futex_waiters_flag) != 0u;
   }

   [[nodiscard]]
   static constexpr auto
   owner_exited_abnormally(cat::uint4 lock_word) noexcept -> bool
      requires(cat::is_same<Kind, futex_robust>)
   {
      return (lock_word & futex_owner_died_flag) != 0u;
   }
};

static_assert(sizeof(futex_word) == sizeof(cat::uint4));
static_assert(alignof(futex_word) == alignof(cat::uint4));
static_assert(sizeof(futex) == sizeof(cat::uint4));
static_assert(alignof(futex) == alignof(cat::uint4));
static_assert(sizeof(robust_futex) == sizeof(cat::uint4));

// Whence argument to `sys_lseek()`. The `data` and `hole` values are Linux
// extensions for sparse-file traversal.
enum class [[clang::enum_extensibility(open)]] seek_whence : unsigned char {
   beginning = 0,
   current = 1,
   end = 2,
   data = 3,
   hole = 4,
};

// Flags argument to `sys_dup3()`. Mirrors `open_flags::close_exec`.
enum class [[clang::flag_enum]] dup3_flags : unsigned int {
   none = 0,
   close_exec = 0x80000,
};

// Flags argument to `sys_pipe2()`. Same encoding as the matching
// `open_flags` bits.
enum class [[clang::flag_enum]] pipe2_flags : unsigned int {
   none = 0,
   nonblocking = 0x800,
   direct = 0x4000,
   close_exec = 0x80000,
   notification = 0x00800000,
};

// Flags argument to `sys_getrandom()`.
enum class [[clang::flag_enum]] getrandom_flags : unsigned int {
   none = 0,
   nonblocking = 0x0001,
   random = 0x0002,
   insecure = 0x0004,
};

// `mode` argument to `sys_access()`. `exists` (zero) tests for presence.
// The `readable`/`writable`/`executable` bits may be combined.
enum class [[clang::flag_enum]] access_mode : unsigned int {
   exists = 0,
   executable = 1,
   writable = 2,
   readable = 4,
};

// `sa_flags` argument to `sys_rt_sigaction()`. The kernel ABI names
// `unsigned long`, so this enum's underlying type is 8 bytes on x86_64.
enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] signal_action_flags : unsigned long {
   none = 0,
   no_child_stop = 0x00000001,  // SA_NOCLDSTOP
   no_child_wait = 0x00000002,  // SA_NOCLDWAIT
   siginfo = 0x00000004,        // SA_SIGINFO
   unsupported = 0x00000008,    // SA_UNSUPPORTED
   exposed_taglatching = 0x00000010,
   restorer = 0x04000000,         // SA_RESTORER (required on x86_64)
   on_stack = 0x08000000,         // SA_ONSTACK
   restart = 0x10000000,          // SA_RESTART
   no_defer = 0x40000000,         // SA_NODEFER
   reset_handler = 0x80000000ul,  // SA_RESETHAND
};

// `ss_flags` field of `signal_stack` and the corresponding sigaltstack
// argument bits.
enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] signal_stack_flags : unsigned int {
   none = 0,
   on_stack = 1,            // SS_ONSTACK
   disable = 2,             // SS_DISABLE
   auto_disarm = 1u << 31,  // SS_AUTODISARM (Linux extension)
};

// `how` argument to `sys_shutdown()`. Selects which half of a connected
// socket to tear down.
enum class [[clang::enum_extensibility(open)]] shutdown_how : unsigned int {
   read = 0,        // SHUT_RD
   write = 1,       // SHUT_WR
   read_write = 2,  // SHUT_RDWR
};

// `flags` argument to `sys_sendto()`, `sys_sendmsg()`, and `sys_recvmsg()`.
enum class [[clang::flag_enum]] message_flags : unsigned int {
   none = 0,
   out_of_band = 1,         // MSG_OOB
   peek = 2,                // MSG_PEEK
   dont_route = 4,          // MSG_DONTROUTE
   truncated_control = 8,   // MSG_CTRUNC
   proxy = 16,              // MSG_PROXY
   truncated = 32,          // MSG_TRUNC
   dont_wait = 64,          // MSG_DONTWAIT
   end_of_record = 128,     // MSG_EOR
   wait_all = 256,          // MSG_WAITALL
   fin = 512,               // MSG_FIN
   syn = 1'024,             // MSG_SYN
   confirm = 2'048,         // MSG_CONFIRM
   reset = 4'096,           // MSG_RST
   error_queue = 8'192,     // MSG_ERRQUEUE
   no_signal = 16'384,      // MSG_NOSIGNAL
   more = 32'768,           // MSG_MORE
   wait_for_one = 65'536,   // MSG_WAITFORONE
   zerocopy = 67'108'864,   // MSG_ZEROCOPY
   fastopen = 536'870'912,  // MSG_FASTOPEN
};

// `flags` argument to `sys_accept4()`. Same encoding as the matching
// `open_flags` and `pipe2_flags` bits.
enum class [[clang::flag_enum]] accept4_flags : unsigned int {
   none = 0,
   nonblocking = 0x800,
   close_exec = 0x80000,
};

// File-mode permission bits. Matches POSIX `mode_t` octal layout.
enum class [[clang::flag_enum]] file_permissions : unsigned int {
   none = 0,
   other_execute = 0b1,
   other_write = 0b10,
   other_read = 0b100,
   group_execute = 0b1000,
   group_write = 0b1'0000,
   group_read = 0b10'0000,
   user_execute = 0b100'0000,
   user_write = 0b1000'0000,
   user_read = 0x100,
   sticky = 0x200,
   set_group_id = 0x400,
   set_user_id = 0x800,
};

// `cmd` argument to `sys_fcntl()`. Only the most commonly used commands are
// listed. The kernel ABI accepts arbitrary `int` values here.
enum class [[clang::enum_extensibility(open)]] fcntl_command : int {
   duplicate_fd = 0,                 // F_DUPFD
   get_fd_flags = 1,                 // F_GETFD
   set_fd_flags = 2,                 // F_SETFD
   get_status_flags = 3,             // F_GETFL
   set_status_flags = 4,             // F_SETFL
   get_lock = 5,                     // F_GETLK
   set_lock = 6,                     // F_SETLK
   set_lock_wait = 7,                // F_SETLKW
   set_owner = 8,                    // F_SETOWN
   get_owner = 9,                    // F_GETOWN
   set_signal = 10,                  // F_SETSIG
   get_signal = 11,                  // F_GETSIG
   duplicate_fd_close_exec = 1'030,  // F_DUPFD_CLOEXEC
   set_pipe_size = 1'031,            // F_SETPIPE_SZ
   get_pipe_size = 1'032,            // F_GETPIPE_SZ
};

// `operation` argument to `sys_flock()`.
enum class [[clang::flag_enum]] flock_op : int {
   shared = 1,       // LOCK_SH
   exclusive = 2,    // LOCK_EX
   nonblocking = 4,  // LOCK_NB
   unlock = 8,       // LOCK_UN
};

// `flags` argument to `*at()`-family syscalls (`sys_openat`,
// `sys_unlinkat`, `sys_fchmodat`, etc.). Not every flag is meaningful for
// every syscall.
enum class [[clang::flag_enum]] atfile_flags : int {
   none = 0,
   no_follow = 0x100,          // AT_SYMLINK_NOFOLLOW
   remove_directory = 0x200,   // AT_REMOVEDIR
   eaccess = 0x200,            // AT_EACCESS (faccessat only)
   follow = 0x400,             // AT_SYMLINK_FOLLOW
   no_auto_mount = 0x800,      // AT_NO_AUTOMOUNT
   empty_path = 0x1000,        // AT_EMPTY_PATH
   statx_force_sync = 0x2000,  // AT_STATX_FORCE_SYNC (statx only)
   statx_dont_sync = 0x4000,   // AT_STATX_DONT_SYNC (statx only)
};

// Special `dirfd` value meaning "resolve `path` against the current working
// directory" for any `*at()` syscall.
inline constexpr file_descriptor at_fdcwd = {
   __builtin_bit_cast(cat::uint4, cat::int4(-100)),
};

// `mode` argument to `sys_fallocate()`.
enum class [[clang::flag_enum]] fallocate_flags : int {
   none = 0,
   keep_size = 0x01,       // FALLOC_FL_KEEP_SIZE
   punch_hole = 0x02,      // FALLOC_FL_PUNCH_HOLE
   no_hide_stale = 0x04,   // FALLOC_FL_NO_HIDE_STALE
   collapse_range = 0x08,  // FALLOC_FL_COLLAPSE_RANGE
   zero_range = 0x10,      // FALLOC_FL_ZERO_RANGE
   insert_range = 0x20,    // FALLOC_FL_INSERT_RANGE
   unshare_range = 0x40,   // FALLOC_FL_UNSHARE_RANGE
};

// `flags` argument to `sys_renameat2()`.
enum class [[clang::flag_enum]] renameat2_flags : unsigned int {
   none = 0,
   no_replace = 1,  // RENAME_NOREPLACE
   exchange = 2,    // RENAME_EXCHANGE
   whiteout = 4,    // RENAME_WHITEOUT
};

// `flags` argument to `sys_mlockall()`. At least one of `current` or
// `future` must be set. `on_fault` is a Linux 4.4+ extension that defers
// locking until the page is first faulted in.
enum class [[clang::flag_enum]] mlockall_flags : unsigned int {
   none = 0,
   current = 1,   // MCL_CURRENT
   future = 2,    // MCL_FUTURE
   on_fault = 4,  // MCL_ONFAULT
};

// `flags` argument to `sys_mlock2()`.
enum class [[clang::flag_enum]] mlock2_flags : unsigned int {
   none = 0,
   on_fault = 1,  // MLOCK_ONFAULT
};

// `request_id` argument to `sys_prctl()`, with every option up to the Linux 7.3
// UAPI headers. Presumably, this list does not name all future Linux `prctl`
// requests.
enum class [[clang::enum_extensibility(open)]] prctl_request : int {
   set_parent_death_signal = 1,  // PR_SET_PDEATHSIG
   get_parent_death_signal = 2,  // PR_GET_PDEATHSIG
   get_dumpable = 3,             // PR_GET_DUMPABLE
   set_dumpable = 4,             // PR_SET_DUMPABLE

   // Only available to PA-RISC / PowerPC / RISC-V / SuperH.
   get_unaligned_access = 5,  // PR_GET_UNALIGN
   set_unaligned_access = 6,  // PR_SET_UNALIGN

   get_keep_capabilities = 7,  // PR_GET_KEEPCAPS
   set_keep_capabilities = 8,  // PR_SET_KEEPCAPS

   // No longer implemented by any architecture.
   get_floating_point_emulation = 9,   // PR_GET_FPEMU
   set_floating_point_emulation = 10,  // PR_SET_FPEMU

   // Only available to PowerPC.
   get_floating_point_exceptions = 11,  // PR_GET_FPEXC
   set_floating_point_exceptions = 12,  // PR_SET_FPEXC

   get_timing = 13,  // PR_GET_TIMING
   set_timing = 14,  // PR_SET_TIMING
   set_name = 15,    // PR_SET_NAME
   get_name = 16,    // PR_GET_NAME

   // Only available to PowerPC.
   get_endian = 19,  // PR_GET_ENDIAN
   set_endian = 20,  // PR_SET_ENDIAN

   get_secure_computing = 21,          // PR_GET_SECCOMP
   set_secure_computing = 22,          // PR_SET_SECCOMP
   read_capability_bounding_set = 23,  // PR_CAPBSET_READ
   drop_capability_bounding_set = 24,  // PR_CAPBSET_DROP

   // Only available to x86-64 / AArch64.
   get_time_stamp_counter = 25,  // PR_GET_TSC
   set_time_stamp_counter = 26,  // PR_SET_TSC

   get_secure_bits = 27,                      // PR_GET_SECUREBITS
   set_secure_bits = 28,                      // PR_SET_SECUREBITS
   set_timer_slack = 29,                      // PR_SET_TIMERSLACK
   get_timer_slack = 30,                      // PR_GET_TIMERSLACK
   disable_task_performance_events = 31,      // PR_TASK_PERF_EVENTS_DISABLE
   enable_task_performance_events = 32,       // PR_TASK_PERF_EVENTS_ENABLE
   set_machine_check_kill = 33,               // PR_MCE_KILL
   get_machine_check_kill = 34,               // PR_MCE_KILL_GET
   set_memory_map = 35,                       // PR_SET_MM
   set_child_subreaper = 36,                  // PR_SET_CHILD_SUBREAPER
   get_child_subreaper = 37,                  // PR_GET_CHILD_SUBREAPER
   set_no_new_privileges = 38,                // PR_SET_NO_NEW_PRIVS
   get_no_new_privileges = 39,                // PR_GET_NO_NEW_PRIVS
   get_thread_id_address = 40,                // PR_GET_TID_ADDRESS
   set_transparent_huge_pages_disabled = 41,  // PR_SET_THP_DISABLE
   get_transparent_huge_pages_disabled = 42,  // PR_GET_THP_DISABLE

   // No longer implemented by any architecture.
   enable_mpx_management = 43,   // PR_MPX_ENABLE_MANAGEMENT
   disable_mpx_management = 44,  // PR_MPX_DISABLE_MANAGEMENT

   // Only available to MIPS.
   set_floating_point_mode = 45,  // PR_SET_FP_MODE
   get_floating_point_mode = 46,  // PR_GET_FP_MODE

   ambient_capabilities = 47,  // PR_CAP_AMBIENT

   // Only available to AArch64.
   set_scalable_vector_length = 50,  // PR_SVE_SET_VL
   get_scalable_vector_length = 51,  // PR_SVE_GET_VL

   // Only available to x86-64 / AArch64 / PowerPC.
   get_speculation_control = 52,  // PR_GET_SPECULATION_CTRL

   // Only available to x86-64 / AArch64.
   set_speculation_control = 53,  // PR_SET_SPECULATION_CTRL

   // Only available to AArch64.
   reset_pointer_authentication_keys = 54,  // PR_PAC_RESET_KEYS

   // Only available to AArch64 / RISC-V.
   set_tagged_address_control = 55,  // PR_SET_TAGGED_ADDR_CTRL
   get_tagged_address_control = 56,  // PR_GET_TAGGED_ADDR_CTRL

   set_io_flusher = 57,             // PR_SET_IO_FLUSHER
   get_io_flusher = 58,             // PR_GET_IO_FLUSHER
   set_syscall_user_dispatch = 59,  // PR_SET_SYSCALL_USER_DISPATCH

   // Only available to AArch64.
   set_enabled_pointer_authentication_keys = 60,  // PR_PAC_SET_ENABLED_KEYS
   get_enabled_pointer_authentication_keys = 61,  // PR_PAC_GET_ENABLED_KEYS

   core_scheduling = 62,  // PR_SCHED_CORE

   // Only available to AArch64.
   set_scalable_matrix_vector_length = 63,  // PR_SME_SET_VL
   get_scalable_matrix_vector_length = 64,  // PR_SME_GET_VL

   set_memory_deny_write_execute = 65,  // PR_SET_MDWE
   get_memory_deny_write_execute = 66,  // PR_GET_MDWE
   set_memory_merge = 67,               // PR_SET_MEMORY_MERGE
   get_memory_merge = 68,               // PR_GET_MEMORY_MERGE

   // Only available to RISC-V.
   set_vector_control = 69,                   // PR_RISCV_V_SET_CONTROL
   get_vector_control = 70,                   // PR_RISCV_V_GET_CONTROL
   set_instruction_cache_flush_context = 71,  // PR_RISCV_SET_ICACHE_FLUSH_CTX

   // Only available to PowerPC.
   get_dynamic_execution_control = 72,  // PR_PPC_GET_DEXCR
   set_dynamic_execution_control = 73,  // PR_PPC_SET_DEXCR

   // Only available to AArch64 / RISC-V.
   get_shadow_stack_status = 74,   // PR_GET_SHADOW_STACK_STATUS
   set_shadow_stack_status = 75,   // PR_SET_SHADOW_STACK_STATUS
   lock_shadow_stack_status = 76,  // PR_LOCK_SHADOW_STACK_STATUS

   timer_create_restore_ids = 77,              // PR_TIMER_CREATE_RESTORE_IDS
   futex_hash = 78,                            // PR_FUTEX_HASH
   restartable_sequence_slice_extension = 79,  // PR_RSEQ_SLICE_EXTENSION

   // Only available to RISC-V.
   get_control_flow_integrity = 80,  // PR_GET_CFI
   set_control_flow_integrity = 81,  // PR_SET_CFI

   get_auxiliary_vector = 0x41555856,     // PR_GET_AUXV
   set_virtual_memory_area = 0x53564d41,  // PR_SET_VMA
   set_ptracer = 0x59616d61,              // PR_SET_PTRACER
};

// `mask` bits for `sys_statx()` selecting which fields the kernel must fill
// in the output `statx_data`.
enum class [[clang::flag_enum]] statx_mask : unsigned int {
   type = 0x0001,
   mode = 0x0002,
   nlink = 0x0004,
   uid = 0x0008,
   gid = 0x0010,
   atime = 0x0020,
   mtime = 0x0040,
   ctime = 0x0080,
   ino = 0x0100,
   size = 0x0200,
   blocks = 0x0400,
   basic_stats = 0x07ff,
   btime = 0x0800,
   mount_id = 0x1000,
   dio_align = 0x2000,
   subvol = 0x8000,
};

// `utimbuf` is the kernel ABI for `sys_utime()`.
struct utimbuf {
   cat::iword access_time;
   cat::iword modification_time;
};

// `open_how` is the kernel ABI for `sys_openat2()`. `resolve` is a bitmask of
// `RESOLVE_*` flags (e.g. `RESOLVE_NO_SYMLINKS`). See `man 2 openat2`.
struct open_how {
   cat::uint8 flags;
   cat::uint8 mode;
   cat::uint8 resolve;
};

// `policy` argument to `sys_sched_setscheduler()`, and the result of
// `sys_sched_getscheduler()`. `reset_on_fork` may be bit-or'd onto any policy
// so that children revert to `normal` with default parameters.
enum class [[clang::enum_extensibility(
   open
)]] scheduling_policy : unsigned int {
   normal = 0,                  // SCHED_OTHER
   first_in_first_out = 1,      // SCHED_FIFO
   round_robin = 2,             // SCHED_RR
   batch = 3,                   // SCHED_BATCH
   idle = 5,                    // SCHED_IDLE
   deadline = 6,                // SCHED_DEADLINE
   extensible = 7,              // SCHED_EXT (Linux 6.12)
   reset_on_fork = 0x40000000,  // SCHED_RESET_ON_FORK
};

// `scheduling_attributes::flags` for `sys_sched_setattr()`.
enum class [[clang::flag_enum]] scheduling_attribute_flags : cat::uint8::
   raw_type {
   none = 0,
   reset_on_fork = 0x01,          // SCHED_FLAG_RESET_ON_FORK
   reclaim = 0x02,                // SCHED_FLAG_RECLAIM
   deadline_overrun = 0x04,       // SCHED_FLAG_DL_OVERRUN
   keep_policy = 0x08,            // SCHED_FLAG_KEEP_POLICY
   keep_parameters = 0x10,        // SCHED_FLAG_KEEP_PARAMS
   utilization_clamp_min = 0x20,  // SCHED_FLAG_UTIL_CLAMP_MIN
   utilization_clamp_max = 0x40,  // SCHED_FLAG_UTIL_CLAMP_MAX
};

// `scheduling_parameters` is the kernel ABI for `sys_sched_setparam()` and
// `sys_sched_setscheduler()` (`struct sched_param`). `priority` must be 0 for
// the non-realtime policies.
struct scheduling_parameters {
   cat::int4 priority;
};

// `scheduling_attributes` is the kernel ABI for `sys_sched_setattr()` and
// `sys_sched_getattr()` (`struct sched_attr`, version 1). `size` lets the
// kernel tell which version of this struct userspace was compiled against.
struct scheduling_attributes {
   cat::uint4 size = sizeof(scheduling_attributes);
   scheduling_policy policy;
   scheduling_attribute_flags flags;
   // Used by `normal` and `batch`.
   cat::int4 nice;
   // Used by `first_in_first_out` and `round_robin`.
   cat::uint4 priority;
   // Used by `deadline`.
   cat::units::nanosecond_uint8 runtime;
   cat::units::nanosecond_uint8 deadline;
   cat::units::nanosecond_uint8 period;
   // Utilization clamps, in [0, 1024].
   cat::uint4 utilization_min;
   cat::uint4 utilization_max;
};

static_assert(sizeof(scheduling_attributes) == 56);

// `statx_timestamp` and `statx_data` together match the kernel ABI for
// `sys_statx()` (`struct statx`). Total size is 256 bytes.
struct statx_timestamp {
   cat::int8 seconds;
   cat::uint4 nanoseconds;

 private:
   [[maybe_unused]]
   cat::int4 m_padding;
};

static_assert(sizeof(statx_timestamp) == 16);

struct statx_data {
   cat::uint4 mask;
   cat::uint4 block_size;
   cat::uint8 attributes;
   cat::uint4 hard_link_count;
   cat::uint4 user;
   cat::uint4 group;
   cat::uint2 protections_mode;

 private:
   [[maybe_unused]]
   cat::uint2 m_padding_0[1];

 public:
   cat::uint8 inode;
   cat::uint8 file_size;
   cat::uint8 blocks_count;
   cat::uint8 attributes_mask;

   statx_timestamp last_access_time;
   statx_timestamp creation_time;
   statx_timestamp last_change_time;
   statx_timestamp last_modification_time;

   cat::uint4 rdev_major;
   cat::uint4 rdev_minor;
   cat::uint4 device_major;
   cat::uint4 device_minor;
   cat::uint8 mount_id;
   cat::uint8 dio_memory_alignment;
   cat::uint8 dio_offset_alignment;
   cat::uint8 subvolume;
   cat::uint4 atomic_write_unit_min;
   cat::uint4 atomic_write_unit_max;
   cat::uint4 atomic_write_segments_max;

 private:
   [[maybe_unused]]
   cat::uint4 m_padding_1[1];
   [[maybe_unused]]
   cat::uint8 m_padding_2[8];
};

static_assert(sizeof(statx_data) == 256);

// `statfs_data` matches the kernel ABI for `sys_statfs()` /
// `sys_fstatfs()`. Total size is 120 bytes on x86-64.
struct statfs_data {
   cat::iword type;
   cat::iword block_size;
   cat::uword total_blocks;
   cat::uword free_blocks;
   cat::uword available_blocks;
   cat::uword total_files;
   cat::uword free_files;
   cat::int4 file_system_id[2];
   cat::iword name_max;
   cat::iword fragment_size;
   cat::iword flags;

 private:
   [[maybe_unused]]
   cat::iword m_spare[4];
};

static_assert(sizeof(statfs_data) == 120);

// `linux_dirent64` matches the kernel ABI for `sys_getdents64()` (the
// preferred form on 64-bit). Records are variable-length, advance by
// `record_length` to reach the next entry.
enum class [[clang::enum_extensibility(open)]] file_type : unsigned char {
   unknown = 0,
   fifo = 1,
   character_device = 2,
   directory = 4,
   block_device = 6,
   regular = 8,
   symbolic_link = 10,
   socket = 12,
};

struct linux_dirent64 {
   cat::uint8 inode;
   cat::int8 next_offset;
   cat::uint2 record_length;
   file_type type;
   char name[];  // NUL-terminated, length implicit in record_length.
};

// `linux_dirent` matches the kernel ABI for `sys_getdents()` (the legacy
// form). Records are variable-length and do not carry a `file_type`. See
// `linux_dirent64` for the preferred form.
struct linux_dirent {
   cat::uword inode;
   cat::iword next_offset;
   cat::uint2 record_length;
   char name[];  // NUL-terminated, length implicit in record_length.
};

// `kernel_version` is the parsed `major.minor` pair from `uts_name::release`.
using kernel_version = cat::version<cat::uint4, cat::uint4>;

// The host's kernel version. This reads the vDSO, or else `sys_uname()`.
[[nodiscard, gnu::pure]]
auto
get_kernel_version() noexcept -> kernel_version;

namespace detail {
// Parse the host's kernel version from `sys_uname()`.
[[nodiscard]]
auto
get_uname_kernel_version() noexcept -> kernel_version;
}  // namespace detail

namespace detail {
// These runtime feature checks are initialized in `_start()`.
// Each check is stored in a separate variable for dead-store elimination.
#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_cachestat_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_fchmodat2_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_map_shadow_stack_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_futex_wake_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_futex_wait_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_futex_requeue_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_mseal_cache = false;

#ifndef CAT_BUILD_SHARED
[[gnu::visibility("hidden")]]
#endif
constinit inline bool has_sys_io_uring_cache = false;

}  // namespace detail

// `uts_name` is the "UNIX Time Sharing" version name, analogous to the POSIX
// `utsname`.
struct uts_name {
   cat::zstr_inplace_fixed<64> sysname;
   cat::zstr_inplace_fixed<64> nodename;
   cat::zstr_inplace_fixed<64> release;
   cat::zstr_inplace_fixed<64> version;
   cat::zstr_inplace_fixed<64> machine;
   cat::zstr_inplace_fixed<64> domainname;
};

// This describes the ABI specified by Linux:
static_assert(sizeof(uts_name) == 6ull * 65ull);
static_assert(alignof(uts_name) == 1ull);

enum class [[clang::enum_extensibility(open)]] open_mode : unsigned char {
   read_only = 0b0,
   write_only = 0b1,
   // This flag cannot be use on a FIFO.
   read_write = 0b10,
};

enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] open_flags : unsigned int {
   // This will create a new file. If that file already exists, it is no-op
   // unless combined with `open_flags::exclusive`.
   create = 0x40,
   // This flag can only be used in combination with `open_flags::create`. This
   // will make a syscall fail if the file already exists.
   exclusive = 0x80,
   no_control_tty = 0x100,
   truncate = 0x200,
   append_file = 0x400,
   nonblocking = 0x800,
   // Write I/O operations on the `file_descriptor` shall complete as defined by
   // synchronized I/O data integrity completion.
   dsync = 0x1000,
   async = 0x2000,
   direct = 0x4000,
   largefile = 0x8000,
   // This flag is used by `open_file()` implicitly. It specifies that the
   // offset value is 8-bytes.
   large_file = largefile,
   directory = 0x10000,
   nofollow = 0x20000,
   noatime = 0x40000,
   // Close the `file_descriptor` automatically when finished with this
   // operation.
   close_exec = 0x80000,
   sync = 0x101000,
   read_sync = sync,
   path = 0x200000,
   temporary_file = 0x410000,
};

// TODO: Comment wtf these mean.
enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] io_requests : unsigned int {
   none = 0,
   write = 1,
   read = 2,
   tcgets = 0x5401,
   tcsets = 0x5402,
   tcsetsw = 0x5403,
   tcsetsf = 0x5404,
   tcgeta = 0x5405,
   tcseta = 0x5406,
   tcsetaw = 0x5407,
   tcsetaf = 0x5408,
   tcsbrk = 0x5409,
   tcxonc = 0x540A,
   tcflsh = 0x540B,
   tiocexcl = 0x540C,
   tiocnxcl = 0x540D,
   tiocsctty = 0x540E,
   tiocgpgrp = 0x540F,
   tiocspgrp = 0x5410,
   tiocoutq = 0x5411,
   tiocsti = 0x5412,
   tiocgwinsz = 0x5413,
   tiocswinsz = 0x5414,
   tiocmget = 0x5415,
   tiocmbis = 0x5416,
   tiocmbic = 0x5417,
   tiocmset = 0x5418,
   tiocgsoftcar = 0x5419,
   tiocssoftcar = 0x541A,
   fionread = 0x541B,
   tiocinq = fionread,
   tioclinux = 0x541C,
   tioccons = 0x541D,
   tiocgserial = 0x541E,
   tiocsserial = 0x541F,
   tiocpkt = 0x5420,
   fionbio = 0x5421,
   tiocnotty = 0x5422,
   tiocsetd = 0x5423,
   tiocgetd = 0x5424,
   tcsbrkp = 0x5425,
   tiocsbrk = 0x5427,
   tioccbrk = 0x5428,
   tiocgsid = 0x5429,
   tiocgrs485 = 0x542E,
   tiocsrs485 = 0x542F,
   tiocgptn = 0x80045430,
   tiocsptlck = 0x40045431,
   tiocgdev = 0x80045432,
   tcgetx = 0x5432,
   tcsetx = 0x5433,
   tcsetxf = 0x5434,
   tcsetxw = 0x5435,
   tiocsig = 0x40045436,
   tiocvhangup = 0x5437,
   tiocgpkt = 0x80045438,
   tiocgptlck = 0x80045439,
   tiocgexcl = 0x80045440,
   tiocgptpeer = 0x5441,
   tiocgiso7816 = 0x80285442,
   tiocsiso7816 = 0xc0285443,
   fionclex = 0x5450,
   fioclex = 0x5451,
   fioasync = 0x5452,
   tiocserconfig = 0x5453,
   tiocsergwild = 0x5454,
   tiocserswild = 0x5455,
   tiocglcktrmios = 0x5456,
   tiocslcktrmios = 0x5457,
   tiocsergstruct = 0x5458,
   tiocsergetlsr = 0x5459,
   tiocsergetmulti = 0x545A,
   tiocsersetmulti = 0x545B,
   tiocmiwait = 0x545C,
   tiocgicount = 0x545D,
   fioqsize = 0x5460,
   tiocm_le = 0x001,
   tiocm_dtr = 0x002,
   tiocm_rts = 0x004,
   tiocm_st = 0x008,
   tiocm_sr = 0x010,
   tiocm_cts = 0x020,
   tiocm_car = 0x040,
   tiocm_rng = 0x080,
   tiocm_dsr = 0x100,
   tiocm_cd = tiocm_car,
   tiocm_ri = tiocm_rng,
   tiocm_out1 = 0x2000,
   tiocm_out2 = 0x4000,
   tiocm_loop = 0x8000,
   fiosetown = 0x8901,
   siocspgrp = 0x8902,
   fiogetown = 0x8903,
   siocgpgrp = 0x8904,
   siocatmark = 0x8905,
};

namespace detail {
consteval auto
compose_io_request(
   io_requests a, io_requests b, io_requests c, io_requests d
) noexcept -> io_requests {
   return io_requests{
      (cat::to_underlying(a) << 30)
      | (cat::to_underlying(b) << 8)
      | cat::to_underlying(c)
      | (cat::to_underlying(d) << 16)
   };
}
}  // namespace detail

consteval auto
io_request(io_requests a, io_requests b) noexcept -> io_requests {
   return detail::compose_io_request(
      io_requests::none, a, b, io_requests::none
   );
}

consteval auto
io_request_write(io_requests a, io_requests b, io_requests c) noexcept
   -> io_requests {
   return detail::compose_io_request(
      io_requests::write, a, b, io_requests(sizeof(c))
   );
}

consteval auto
io_request_read(io_requests a, io_requests b, io_requests c) noexcept
   -> io_requests {
   return detail::compose_io_request(
      io_requests::read, a, b, io_requests(sizeof(c))
   );
}

consteval auto
io_request_readwrite(io_requests a, io_requests b, io_requests c) noexcept
   -> io_requests {
   return detail::compose_io_request(
      io_requests{
         cat::to_underlying(io_requests::read)
         | cat::to_underlying(io_requests::write)
      },
      a, b, io_requests(sizeof(c))
   );
}

// TODO: Comment wtf these mean.
// NOLINTNEXTLINE The ABI requires this by 4 bytes.
enum class
   [[clang::flag_enum,
     clang::enum_extensibility(open)]] tty_configuration_flags : unsigned int {
   vintr = 0,
   vquit = 1,
   verase = 2,
   vkill = 3,
   veof = 4,
   vtime = 5,
   vmin = 6,
   vswtc = 7,
   vstart = 8,
   vstop = 9,
   vsusp = 10,
   veol = 11,
   vreprint = 12,
   vdiscard = 13,
   vwerase = 14,
   vlnext = 15,
   veol2 = 16,
   ignbrk = 0x1,
   brkint = 0x2,
   ignpar = 0x4,
   parmrk = 0x8,
   inpck = 0x10,
   istrip = 0x20,
   inlcr = 0x40,
   igncr = 0x80,
   icrnl = 0x100,
   iuclc = 0x200,
   ixon = 0x400,
   ixany = 0x800,
   ixoff = 0x1000,
   imaxbel = 0x2000,
   iutf8 = 0x4000,
   opost = 0x1,
   olcuc = 0x2,
   onlcr = 0x4,
   ocrnl = 0x8,
   onocr = 0x10,
   onlret = 0x20,
   ofill = 0x40,
   ofdel = 0x80,
   nldly = 0x100,
   nl0 = 0x0,
   nl1 = 0x100,
   crdly = 0x600,
   cr0 = 0x0,
   cr1 = 0x200,
   cr2 = 0x400,
   cr3 = 0x600,
   tabdly = 0x1800,
   tab0 = 0x0,
   tab1 = 0x800,
   tab2 = 0x1000,
   tab3 = 0x1800,
   bsdly = 0x2000,
   bs0 = 0x0,
   bs1 = 0x2000,
   ffdly = 0x8000,
   ff0 = 0x0,
   ff1 = 0x8000,
   vtdly = 0x4000,
   vt0 = 0x0,
   vt1 = 0x4000,
   b0 = 0x0,
   b50 = 0x1,
   b75 = 0x2,
   b110 = 0x3,
   b134 = 0x4,
   b150 = 0x5,
   b200 = 0x6,
   b300 = 0x7,
   b600 = 0x8,
   b1200 = 0x9,
   b1800 = 0xa,
   b2400 = 0xb,
   b4800 = 0xc,
   b9600 = 0xd,
   b19200 = 0xe,
   b38400 = 0xf,
   b57600 = 0x1001,
   b115200 = 0x1002,
   b230400 = 0x1003,
   b460800 = 0x1004,
   b500000 = 0x1005,
   b576000 = 0x1006,
   b921600 = 0x1007,
   b1000000 = 0x1008,
   b1152000 = 0x1009,
   b1500000 = 0x100a,
   b2000000 = 0x100b,
   b2500000 = 0x100c,
   b3000000 = 0x100d,
   b3500000 = 0x100e,
   b4000000 = 0x100f,
   csize = 0x30,
   cs5 = 0x0,
   cs6 = 0x10,
   cs7 = 0x20,
   cs8 = 0x30,
   cstopb = 0x40,
   cread = 0x80,
   parenb = 0x100,
   parodd = 0x200,
   hupcl = 0x400,
   clocal = 0x800,
   isig = 0x1,
   icanon = 0x2,
   echo = 0x8,
   echoe = 0x10,
   echok = 0x20,
   echonl = 0x40,
   noflsh = 0x80,
   tostop = 0x100,
   iexten = 0x8000,
   ooff = 0,
   oon = 1,
   ioff = 2,
   ion = 3,
   iflush = 0,
   oflush = 1,
   ioflush = 2,
   sanow = 0,
   sadrain = 1,
   saflush = 2,
};

}  // namespace nix

// Enable using these `enum class`es as bit-flags.
template <>
struct cat::enum_flag_trait<nix::memory_protection_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::memory_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::mremap_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::msync_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::open_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::wait_options_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::futex_options> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::futex_wait_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::futex_waitv_call_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::io_requests> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::tty_configuration_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::dup3_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::pipe2_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::getrandom_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::access_mode> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::signal_action_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::signal_stack_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::accept4_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::file_permissions> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::flock_op> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::atfile_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::fallocate_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::renameat2_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::statx_mask> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::mlockall_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::mlock2_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::scheduling_policy> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::scheduling_attribute_flags> : cat::true_trait {
};

template <>
struct cat::enum_flag_trait<nix::message_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::clock_nanosleep_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::timerfd_flags> : cat::true_trait {};

template <>
struct cat::enum_flag_trait<nix::timerfd_set_flags> : cat::true_trait {};

namespace nix {

// Syscall 0.
auto
sys_read(file_descriptor file_descriptor, cat::span<char> buffer) noexcept
   -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_read(
   file_descriptor file_descriptor, char* _Nonnull p_string_buffer,
   cat::idx length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_read(file_descriptor, cat::span<char>(p_string_buffer, length));
}

// Syscall 1.
auto
sys_write(file_descriptor file_descriptor, cat::str_view string) noexcept
   -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_write(
   file_descriptor file_descriptor, char const* _Nonnull p_string_buffer,
   cat::idx length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_write(file_descriptor, cat::str_view(p_string_buffer, length));
}

// Syscall 2.
// libC implements POSIX `creat()` via this when `creat` is unavailable.
auto
sys_open(
   cat::zstr_view file_path, open_mode file_mode,
   open_flags flags = open_flags(0)
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 3.
auto
sys_close(file_descriptor descriptor) noexcept -> scaredy_nix<void>;

// TODO: Flesh this out more.
// TODO: Extract this to an implementation file.
struct file_handle {
   cat::int4 flags;  // TODO: Make this strongly typed.
   char* _Nullable p_read_position;
   char* _Nullable p_read_end;

   cat::int4 (*_Nullable close)(file_handle* _Nonnull);

   char* _Nullable p_write_end;
   char* _Nullable p_write_position;
   unsigned char* _Nullable mustbezero_1;
   char* _Nullable p_write_base;

   cat::uword (*_Nullable read)(
      file_handle* _Nonnull, char* _Nonnull, cat::uword
   );
   cat::uword (*_Nullable write)(
      file_handle* _Nonnull, char const* _Nonnull, cat::uword
   );
   cat::uword (*_Nullable seek)(file_handle* _Nonnull, cat::uword, cat::int4);
   char* _Nullable buf;

   cat::uword buf_size;
   file_handle* _Nullable prev;
   file_handle* _Nullable next;
   cat::int4 file_descriptor;
   cat::int4 pipe_pid;
   long lockcount;
   cat::int4 mode;
   cat::int4 volatile lock;
   cat::int4 lbf;
   void* _Nullable cookie;
   cat::uword off;
   char* _Nullable getln_buf;
   void* _Nullable mustbezero_2;
   char* _Nullable shend;
   cat::uword shlim, shcnt;
   file_handle* _Nullable p_prev_locked;
   file_handle* _Nullable p_next_locked;
   // TODO: Implement locale.

 private:
   [[maybe_unused]] void* _Nullable m_p_locale;
   // Locale* locale;
};

// Syscall 4. Fills `out` with the status of the file at `file_path`.
auto
sys_stat(cat::str_view file_path, file_status& out) noexcept
   -> scaredy_nix<void>;

// Syscall 5.
auto
sys_fstat(file_descriptor file_descriptor) noexcept(
   !__has_feature(cxx_exceptions)
) -> cat::scaredy<file_status, linux_error>;

// Syscall 6. `lstat()` does not follow symbolic links. Fills `out`.
auto
sys_lstat(cat::str_view file_path, file_status& out) noexcept
   -> scaredy_nix<void>;

// TODO: `sys_poll()` (syscall 7).

// Syscall 8. Returns the resulting absolute offset.
auto
sys_lseek(
   file_descriptor file_descriptor, cat::iword offset, seek_whence whence
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 9. `p_start_address` is a hint; passing `nullptr` lets the
// kernel choose the mapping address.
auto
sys_mmap(
   void* _Nullable p_start_address, cat::uword bytes_size,
   memory_protection_flags protections, memory_flags flags,
   file_descriptor file_descriptor, cat::uword page_offset
) -> scaredy_nix<cat::byte* _Nullable>;

// Syscall 10. Change the protection of the page-aligned range
// [`p_address`, `p_address + length`).
auto
sys_mprotect(
   cat::span<cat::byte const> memory, memory_protection_flags protections
) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_mprotect(
   void* _Nonnull p_address, cat::uword length,
   memory_protection_flags protections
) noexcept -> scaredy_nix<void> {
   return sys_mprotect(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address),
         cat::idx(length)
      ),
      protections
   );
}

// Syscall 11.
auto
sys_munmap(cat::span<cat::byte const> memory) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_munmap(void const* _Nonnull p_memory, cat::uword length) noexcept
   -> scaredy_nix<void> {
   return sys_munmap(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_memory),
         cat::idx(length)
      )
   );
}

// Syscall 12. `brk(0)` queries the current program break. A non-null
// argument adjusts it. Returns the resulting break address.
auto
sys_brk(void* _Nullable p_address) noexcept -> scaredy_nix<void* _Nullable>;

struct signals_mask_set {
   // TODO: A `cat::bitset` could simplify this.
   cat::array<unsigned char, 8u> bytes;
};

inline constexpr signals_mask_set all_signals_mask = {
   .bytes = cat::make_array_filled<8u>(static_cast<unsigned char>(-1)),
};

// `signal_info` matches the kernel's `siginfo_t`. The first three fields are
// always populated. The remaining 116 bytes form a tagged union whose active
// member depends on `code`. Layout matches the Linux x86-64 ABI exactly.
struct signal_info {
   cat::int4 signal_number;
   cat::int4 errno_code;
   cat::int4 code;

   // `si_addr`. Only meaningful for `segmentation_violation`, `bus`,
   // `illegal_instruction`, and `floating_point_error`.
   [[nodiscard]]
   auto
   fault_address() const noexcept -> void* _Nullable {
      return __builtin_bit_cast(void*, m_fields[0]);
   }

 private:
   [[maybe_unused]]
   cat::int4 m_padding;
   [[maybe_unused]]
   cat::uint8 m_fields[14];
};

static_assert(sizeof(signal_info) == 128);

// `sigaction` is the kernel ABI for `sys_rt_sigaction()`. On x86-64 the
// `restorer` slot must be populated and `signal_action_flags::restorer` set,
// otherwise the kernel returns to a stale return address after the handler.
struct sigaction {
   using handler_fn = void (*_Nullable)(cat::int4);
   using sigaction_fn =
      void (*_Nullable)(cat::int4, signal_info* _Nonnull, void* _Nullable);

   union {
      handler_fn handler;
      sigaction_fn sigaction_handler;
   };

   signal_action_flags flags;
   void (*_Nullable restorer)();
   signals_mask_set mask;

   // Whether `handler` is `SIG_IGN`, which is the handler `1`.
   [[nodiscard]]
   auto
   is_ignored() const noexcept -> bool {
      return __builtin_bit_cast(cat::uword, handler) == 1u;
   }
};

static_assert(sizeof(sigaction) == 32);

// `signal_stack` matches `stack_t`. Used by `sys_sigaltstack()` to install or
// query the alternate stack delivered to handlers with
// `signal_action_flags::on_stack` set.
struct signal_stack {
   void* _Nullable p_stack;
   signal_stack_flags flags;
   cat::uword size;
};

static_assert(sizeof(signal_stack) == 24);

// Syscall 13. Install a handler for `s`. Pass `nullptr` for `p_act` to query
// the current handler. Pass `nullptr` for `p_old_act` to discard it.
auto
sys_rt_sigaction(
   signal s, sigaction const* _Nullable __restrict p_act,
   sigaction* _Nullable __restrict p_old_act
) noexcept -> scaredy_nix<void>;

// Syscall 14.
auto
// Pass `nullptr` for `p_other_set` to query without modifying, or for
// `p_current_set` to discard the previous mask.
sys_rt_sigprocmask(
   signal_action action,
   signals_mask_set const* _Nullable __restrict p_other_set,
   signals_mask_set* _Nullable __restrict p_current_set
) noexcept -> scaredy_nix<void>;

// Syscall 15 (`rt_sigreturn`) is the kernel-internal signal-handler trampoline
// and is not callable directly from user code.

// Syscall 16.
auto
sys_ioctl(file_descriptor io_descriptor, io_requests request) noexcept
   -> scaredy_nix<void>;

auto
sys_ioctl(
   file_descriptor io_descriptor, io_requests request,
   cat::no_type_ptr p_argument
) noexcept -> scaredy_nix<void>;

// Syscall 17. Read up to `length` bytes from `file_descriptor` at `offset`.
auto
sys_pread64(
   file_descriptor file_descriptor, cat::span<char> buffer, cat::iword offset
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_pread64(
   file_descriptor file_descriptor, char* _Nonnull p_buffer, cat::idx length,
   cat::iword offset
) noexcept -> scaredy_nix<cat::idx> {
   return sys_pread64(
      file_descriptor, cat::span<char>(p_buffer, length), offset
   );
}

// Syscall 18.
auto
sys_pwrite64(
   file_descriptor file_descriptor, cat::str_view buffer, cat::iword offset
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_pwrite64(
   file_descriptor file_descriptor, char const* _Nonnull p_buffer,
   cat::idx length, cat::iword offset
) noexcept -> scaredy_nix<cat::idx> {
   return sys_pwrite64(
      file_descriptor, cat::str_view(p_buffer, length), offset
   );
}

struct io_vector : cat::span<cat::byte> {
   constexpr io_vector() = default;
   io_vector(io_vector const&) = default;
   constexpr io_vector(io_vector&&) = default;
   ~io_vector() noexcept = default;

   // Construct from any reasonable pointer type.
   constexpr io_vector(
      cat::byte* _Nonnull p_in_data [[clang::lifetimebound]], cat::idx in_length
   ) noexcept
       : cat::span<cat::byte>(p_in_data, in_length) {
   }

   // Construct from any reasonable pointer type.
   constexpr io_vector(
      cat::byte* _Nonnull p_start [[clang::lifetimebound]],
      cat::byte* _Nonnull p_end [[clang::lifetimebound]]
   ) noexcept
       : cat::span<cat::byte>(
            p_start,
            cat::idx(
               cat::uintptr<cat::byte>(p_end) - cat::uintptr<cat::byte>(p_start)
            )
         ) {
   }

   constexpr auto
   operator=(io_vector const& io_vector) noexcept -> struct io_vector& {
      m_p_data = io_vector.m_p_data;
      m_size = io_vector.m_size;
      return *this;
   }

   constexpr auto
   operator=(io_vector&& io_vector) -> struct io_vector& {
      m_p_data = io_vector.m_p_data;
      m_size = cat::move(io_vector).m_size;
      return *this;
   }
};

// Syscall 19.
auto
sys_readv(
   file_descriptor file_descriptor, cat::span<io_vector> const& vectors
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_readv(
   file_descriptor file_descriptor, io_vector* _Nonnull p_vectors,
   cat::idx vector_count
) noexcept -> scaredy_nix<cat::idx> {
   return sys_readv(
      file_descriptor, cat::span<io_vector>(p_vectors, vector_count)
   );
}

// Syscall 20.
auto
sys_writev(
   file_descriptor file_descriptor, cat::span<io_vector> const& vectors
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_writev(
   file_descriptor file_descriptor, io_vector* _Nonnull p_vectors,
   cat::idx vector_count
) noexcept -> scaredy_nix<cat::idx> {
   return sys_writev(
      file_descriptor, cat::span<io_vector>(p_vectors, vector_count)
   );
}

// Syscall 21. Check accessibility of `file_path` for the calling process's
// real user/group id. `mode` is `access_mode::exists` to test for presence,
// or any combination of the `readable`/`writable`/`executable` bits.
auto
sys_access(cat::zstr_view file_path, access_mode mode) noexcept
   -> scaredy_nix<void>;

// Syscall 22. `pipefd[0]` becomes the read end and `pipefd[1]` the write end.
auto sys_pipe(file_descriptor (&pipefd)[2]) -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_pipe(cat::array<file_descriptor, 2u>& pipefd) -> scaredy_nix<void> {
   return syscall_volatile<void>(22, pipefd.data());
}

// Syscall 24.
auto
sys_sched_yield() noexcept -> scaredy_nix<void>;

// Syscall 25. Resize the mapping at `p_old_address` from `old_size` to
// `new_size`.
auto
sys_mremap(
   void* _Nonnull p_old_address, cat::idx old_size, cat::idx new_size,
   mremap_flags flags
) -> scaredy_nix<cat::byte*>;

// Syscall 26. Flush the page-aligned range
// [`p_address`, `p_address + length`) to its backing file.
auto
sys_msync(cat::span<cat::byte const> memory, msync_flags flags) noexcept
   -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_msync(
   void const* _Nonnull p_address, cat::idx length, msync_flags flags
) noexcept -> scaredy_nix<void> {
   return sys_msync(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address), length
      ),
      flags
   );
}

// Syscall 28. Advise the kernel about the page-aligned range
// [`p_address`, `p_address + length`).
auto
sys_madvise(cat::span<cat::byte const> memory, madvise_advice advice) noexcept
   -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_madvise(
   void const* _Nonnull p_address, cat::idx length, madvise_advice advice
) noexcept -> scaredy_nix<void> {
   return sys_madvise(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address), length
      ),
      advice
   );
}

// Syscall 32. Duplicate a file descriptor onto the lowest available number.
auto
sys_dup(file_descriptor fd) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 33. Duplicate `oldfd` onto exactly `newfd`, atomically closing
// any descriptor previously at `newfd`.
auto
sys_dup2(file_descriptor oldfd, file_descriptor newfd) noexcept
   -> scaredy_nix<file_descriptor>;

// Syscall 35. Sleep for `request`. `p_remaining` receives leftover time if
// the wait is interrupted.
auto
sys_nanosleep(
   timespec const& request, timespec* _Nullable p_remaining = nullptr
) noexcept -> scaredy_nix<void>;

// Syscall 39.
auto
sys_getpid() -> process_id;

// Syscall 41.
auto
sys_socket(
   cat::int8 protocol_family, cat::int8 type, cat::int8 protocol
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 42.
auto
sys_connect(
   file_descriptor socket_descriptor, void const* _Nonnull p_socket,
   cat::iword socket_size
) noexcept -> scaredy_nix<void>;

// Syscall 43. Pass `nullptr` for `p_socket` and `p_addr_len` to accept
// without retrieving the peer address.
auto
sys_accept(
   file_descriptor socket_descriptor,
   void* _Nullable __restrict p_socket = nullptr,
   cat::iword const* _Nullable __restrict p_addr_len = nullptr
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 44. Pass `nullptr` for `p_destination_socket` when sending on a
// connected socket.
auto
sys_sendto(
   file_descriptor socket_descriptor, cat::str_view buffer,
   message_flags flags = message_flags::none,
   void const* _Nullable p_destination_socket = nullptr,
   cat::iword addr_length = 0
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_sendto(
   file_descriptor socket_descriptor, char const* _Nonnull p_message_buffer,
   cat::idx buffer_length, message_flags flags = message_flags::none,
   void const* _Nullable p_destination_socket = nullptr,
   cat::iword addr_length = 0
) noexcept -> scaredy_nix<cat::idx> {
   return sys_sendto(
      socket_descriptor, cat::str_view(p_message_buffer, buffer_length), flags,
      p_destination_socket, addr_length
   );
}

// Syscall 45. Linux names this `recvfrom`. The libCat name follows the BSD
// `recv` family for backward source compatibility with earlier libCat code.
// libC implements POSIX `recv()` via this.
auto
sys_recv(
   file_descriptor socket_descriptor, cat::span<char> buffer,
   message_flags flags = message_flags::none,
   void* _Nullable __restrict p_addr = nullptr,
   cat::iword* _Nullable __restrict p_addr_length = nullptr
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_recv(
   file_descriptor socket_descriptor, cat::span<char> buffer,
   void* _Nullable __restrict p_addr,
   cat::iword* _Nullable __restrict p_addr_length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_recv(
      socket_descriptor, buffer, message_flags::none, p_addr, p_addr_length
   );
}

[[nodiscard, gnu::always_inline]]
inline auto
sys_recv(
   file_descriptor socket_descriptor, void* _Nonnull p_message_buffer,
   cat::idx buffer_length, message_flags flags = message_flags::none,
   void* _Nullable __restrict p_addr = nullptr,
   cat::iword* _Nullable __restrict p_addr_length = nullptr
) noexcept -> scaredy_nix<cat::idx> {
   return sys_recv(
      socket_descriptor,
      cat::span<char>(static_cast<char*>(p_message_buffer), buffer_length),
      flags, p_addr, p_addr_length
   );
}

[[nodiscard, gnu::always_inline]]
inline auto
sys_recv(
   file_descriptor socket_descriptor, void* _Nonnull p_message_buffer,
   cat::idx buffer_length, void* _Nullable __restrict p_addr,
   cat::iword* _Nullable __restrict p_addr_length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_recv(
      socket_descriptor, p_message_buffer, buffer_length, message_flags::none,
      p_addr, p_addr_length
   );
}

// `msg_header` is the kernel ABI for `sys_sendmsg()` and `sys_recvmsg()`.
// Total size is 56 bytes on x86-64.
struct msg_header {
   void* _Nullable p_name;
   cat::uint4 name_length;

 private:
   [[maybe_unused]]
   cat::uint4 m_padding_0;

 public:
   io_vector* _Nullable p_io_vectors;
   cat::uword io_vectors_count;
   void* _Nullable p_control;
   cat::uword control_length;
   cat::int4 flags;

 private:
   [[maybe_unused]]
   cat::int4 m_padding_1;
};

static_assert(sizeof(msg_header) == 56);

// Syscall 46. Returns the number of bytes sent.
auto
sys_sendmsg(
   file_descriptor socket_descriptor, msg_header const& message,
   message_flags flags = message_flags::none
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 47. Returns the number of bytes received.
auto
sys_recvmsg(
   file_descriptor socket_descriptor, msg_header& message,
   message_flags flags = message_flags::none
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 48. Tear down half or all of a connected socket.
auto
sys_shutdown(file_descriptor socket_descriptor, shutdown_how how) noexcept
   -> scaredy_nix<void>;

// Syscall 49.
auto
sys_bind(
   file_descriptor socket_descriptor, void const* _Nonnull p_socket,
   cat::iword p_addr_len
) noexcept -> scaredy_nix<void>;

// Syscall 50.
auto
sys_listen(file_descriptor socket_descriptor, cat::int8 backlog) noexcept
   -> scaredy_nix<void>;

// Syscall 51. Fill `out_socket` with the local address `socket_descriptor` is
// bound to. `inout_addr_length` is in/out. On input it bounds the buffer, on
// output it holds the actual size.
auto
sys_getsockname(
   file_descriptor socket_descriptor, void* _Nonnull p_out_socket,
   cat::iword& inout_addr_length
) noexcept -> scaredy_nix<void>;

// Syscall 52. Fill `out_socket` with the address of the connected peer.
auto
sys_getpeername(
   file_descriptor socket_descriptor, void* _Nonnull p_out_socket,
   cat::iword& inout_addr_length
) noexcept -> scaredy_nix<void>;

// Syscall 53. Create a connected pair of sockets and write the file
// descriptors into `socket_vector[0]` and `socket_vector[1]`.
auto
sys_socketpair(
   cat::int8 protocol_family, cat::int8 type, cat::int8 protocol,
   file_descriptor (&socket_vector)[2]
) noexcept -> scaredy_nix<void>;

// Syscall 54.
auto
sys_setsockopt(
   file_descriptor socket_descriptor, cat::int4 level, cat::int4 option_name,
   void const* _Nonnull p_option_value, cat::int4 option_length
) noexcept -> scaredy_nix<void>;

// Syscall 55. `inout_option_length` is in/out. On input it bounds the buffer,
// on output it holds the actual size written to `p_option_value`.
auto
sys_getsockopt(
   file_descriptor socket_descriptor, cat::int4 level, cat::int4 option_name,
   void* _Nonnull p_option_value, cat::int4& inout_option_length
) noexcept -> scaredy_nix<void>;

// Syscall 56 (`sys_clone()`) is not provided because it is highly sensitive to
// function inlining. Instead, the `nix::process` abstraction should be used.

// Syscall 60. Terminate the calling thread with `status` as the exit code.
// Use `sys_exit_group()` to terminate the entire thread group.
[[noreturn]]
void
sys_exit(cat::int4 status);

// Syscall 61. Pass `nullptr` for `p_status_output` to discard status, or for
// `p_resource_usage` to discard resource usage.
// libC implements POSIX `wait()`/`waitpid()` via this.
auto
sys_wait4(
   process_id waiting_on_id, cat::int4* _Nullable p_status_output,
   wait_options_flags options, void* _Nullable p_resource_usage
) noexcept -> scaredy_nix<process_id>;

// Syscall 63.
auto
sys_uname(uts_name& out) noexcept -> scaredy_nix<void>;

// Syscall 72. The third argument is command-specific. Pass `nullptr` when
// the command does not consume one.
auto
sys_fcntl(
   file_descriptor file_descriptor, fcntl_command command,
   cat::no_type_ptr p_argument = nullptr
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 73.
auto
sys_flock(file_descriptor file_descriptor, flock_op operation) noexcept
   -> scaredy_nix<void>;

// Syscall 74. Flush all dirty data and metadata for `file_descriptor`.
auto
sys_fsync(file_descriptor file_descriptor) noexcept -> scaredy_nix<void>;

// Syscall 75. Flush only dirty data (skip non-essential metadata).
auto
sys_fdatasync(file_descriptor file_descriptor) noexcept -> scaredy_nix<void>;

// Syscall 76.
auto
sys_truncate(cat::zstr_view file_path, cat::iword length) noexcept
   -> scaredy_nix<void>;

// Syscall 77.
auto
sys_ftruncate(file_descriptor file_descriptor, cat::iword length) noexcept
   -> scaredy_nix<void>;

// Syscall 78. Read directory entries from `file_descriptor` into `p_buffer`.
// Returns the total number of bytes filled. `linux_dirent` records are
// variable-length, advance by `record_length` to reach the next entry. The
// `linux_dirent64` form (`sys_getdents64()`) is preferred on 64-bit.
auto
sys_getdents(file_descriptor file_descriptor, cat::span<char> buffer) noexcept
   -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_getdents(
   file_descriptor file_descriptor, linux_dirent* _Nonnull p_buffer,
   cat::uword length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_getdents(
      file_descriptor,
      cat::span<char>(
         __builtin_bit_cast(char* _Nonnull, p_buffer), cat::idx(length)
      )
   );
}

// Syscall 79. Fill `p_buffer` with the calling process's working directory.
// Returns the number of bytes written, including the terminating NUL.
auto
sys_getcwd(cat::span<char> buffer) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_getcwd(char* _Nonnull p_buffer, cat::uword length) noexcept
   -> scaredy_nix<cat::idx> {
   return sys_getcwd(cat::span<char>(p_buffer, cat::idx(length)));
}

// Syscall 80.
auto
sys_chdir(cat::zstr_view file_path) noexcept -> scaredy_nix<void>;

// Syscall 81.
auto
sys_fchdir(file_descriptor file_descriptor) noexcept -> scaredy_nix<void>;

// Syscall 82.
auto
sys_rename(cat::zstr_view old_path, cat::zstr_view new_path) noexcept
   -> scaredy_nix<void>;

// Syscall 83.
auto
sys_mkdir(cat::zstr_view file_path, file_permissions mode) noexcept
   -> scaredy_nix<void>;

// Syscall 84.
auto
sys_rmdir(cat::zstr_view file_path) noexcept -> scaredy_nix<void>;

// Syscall 85.
auto
sys_creat(cat::zstr_view file_path, file_permissions mode) noexcept
   -> scaredy_nix<file_descriptor>;

// Syscall 86.
auto
sys_link(cat::zstr_view existing_path, cat::zstr_view new_path) noexcept
   -> scaredy_nix<void>;

// Syscall 87.
auto
sys_unlink(cat::zstr_view path_name) noexcept -> scaredy_nix<void>;

// Syscall 88.
auto
sys_symlink(cat::zstr_view target_path, cat::zstr_view link_path) noexcept
   -> scaredy_nix<void>;

// Syscall 89. Returns the number of bytes written to `p_buffer`. The kernel
// does not append a terminating NUL.
auto
sys_readlink(cat::zstr_view file_path, cat::span<char> buffer) noexcept
   -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_readlink(
   cat::zstr_view file_path, char* _Nonnull __restrict p_buffer,
   cat::uword buffer_length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_readlink(
      file_path, cat::span<char>(p_buffer, cat::idx(buffer_length))
   );
}

// Syscall 90.
auto
sys_chmod(cat::zstr_view file_path, file_permissions mode) noexcept
   -> scaredy_nix<void>;

// Syscall 91.
auto
sys_fchmod(file_descriptor file_descriptor, file_permissions mode) noexcept
   -> scaredy_nix<void>;

// Syscall 92.
auto
sys_chown(cat::zstr_view file_path, user_id user, group_id group) noexcept
   -> scaredy_nix<void>;

// Syscall 93.
auto
sys_fchown(
   file_descriptor file_descriptor, user_id user, group_id group
) noexcept -> scaredy_nix<void>;

// Syscall 94. `lchown()` does not follow symbolic links.
auto
sys_lchown(cat::zstr_view file_path, user_id user, group_id group) noexcept
   -> scaredy_nix<void>;

// Syscall 95. Replace the file mode creation mask with `mask` and return the
// previous mask.
auto
sys_umask(file_permissions mask) noexcept -> scaredy_nix<file_permissions>;

// Syscall 97.
enum class [[clang::enum_extensibility(open)]] rlimit_resource : unsigned int {
   // CPU time in seconds.
   cpu_time_seconds = 0,
   // Maximum file size.
   max_file_size = 1,
   // Maximum data segment size.
   max_data_segment_size = 2,
   // Maximum stack size.
   max_stack_size = 3,
   // Maximum core dump file size.
   max_core_file_size = 4,
   // Maximum resident set size.
   max_resident_set_size = 5,
   // Maximum processes and threads for the real user ID.
   max_processes_and_threads_per_real_user = 6,
   // Maximum open file descriptors.
   max_open_files = 7,
   // Maximum locked-in-memory bytes.
   max_locked_memory = 8,
   // Maximum address space.
   max_address_space = 9,
   // Maximum file locks held.
   max_file_locks = 10,
   // Maximum pending signals.
   max_pending_signals = 11,
   // Maximum bytes in POSIX message queues.
   max_posix_message_queue_bytes = 12,
   // Maximum nice priority raise.
   max_nice_priority_ceiling = 13,
   // Maximum realtime scheduling priority.
   max_realtime_priority = 14,
   // Maximum realtime CPU time before SIGXCPU, microseconds.
   max_realtime_cpu_microseconds = 15,
};

struct rlimit {
   cat::uint8 soft;
   cat::uint8 hard;
};

auto
sys_getrlimit(rlimit_resource resource, rlimit& out_limits) noexcept
   -> scaredy_nix<void>;

// Syscall 102.
auto
sys_getuid() -> user_id;

// Syscall 104.
auto
sys_getgid() -> group_id;

// Syscall 105.
auto
sys_setuid(user_id user) noexcept -> scaredy_nix<void>;

// Syscall 106.
auto
sys_setgid(group_id group) noexcept -> scaredy_nix<void>;

// Syscall 107.
auto
sys_geteuid() -> user_id;

// Syscall 108.
auto
sys_getegid() -> group_id;

// Syscall 109. Set the process group of `pid` to `process_group`. Pass
// `process_id{0}` for `pid` to mean "the calling process".
auto
sys_setpgid(process_id pid, process_id process_group) noexcept
   -> scaredy_nix<void>;

// Syscall 110.
auto
sys_getppid() -> process_id;

// Syscall 111.
auto
sys_getpgrp() -> process_id;

// Syscall 112. Create a new session and process group with the calling
// thread as the leader. Returns the new session id.
auto
sys_setsid() noexcept -> scaredy_nix<process_id>;

// Syscall 113.
auto
sys_setreuid(user_id real, user_id effective) noexcept -> scaredy_nix<void>;

// Syscall 114.
auto
sys_setregid(group_id real, group_id effective) noexcept -> scaredy_nix<void>;

// Syscall 115. Fill `list` with the calling process's supplementary group
// ids and return the number written. If `list` is empty, the count is
// returned without writing anything.
auto
sys_getgroups(cat::span<group_id> list) noexcept -> scaredy_nix<cat::idx>;

// Syscall 116. Replace the calling process's supplementary group list
// with `list`.
auto
sys_setgroups(cat::span<group_id const> list) noexcept -> scaredy_nix<void>;

// Syscall 117.
auto
sys_setresuid(user_id real, user_id effective, user_id saved) noexcept
   -> scaredy_nix<void>;

// Syscall 118. All three output slots are required.
auto
sys_getresuid(user_id& real, user_id& effective, user_id& saved) noexcept
   -> scaredy_nix<void>;

// Syscall 119.
auto
sys_setresgid(group_id real, group_id effective, group_id saved) noexcept
   -> scaredy_nix<void>;

// Syscall 120. All three output slots are required.
auto
sys_getresgid(group_id& real, group_id& effective, group_id& saved) noexcept
   -> scaredy_nix<void>;

// Syscall 121. Pass `process_id{0}` to query the calling process.
// libC implements POSIX `getpgrp()` via this.
auto
sys_getpgid(process_id pid) noexcept -> scaredy_nix<process_id>;

// Syscall 122. Set the filesystem user id used for filesystem checks and
// return the previous value. Pass `user_id{cat::uint4_max}` to query.
auto
sys_setfsuid(user_id user) -> user_id;

// Syscall 123. Set the filesystem group id used for filesystem checks and
// return the previous value. Pass `group_id{cat::uint4_max}` to query.
auto
sys_setfsgid(group_id group) -> group_id;

// Syscall 124. Pass `process_id{0}` to query the calling process.
auto
sys_getsid(process_id pid) noexcept -> scaredy_nix<process_id>;

// Syscall 127. Fill `out` with the set of signals pending delivery to the
// calling thread.
auto
sys_rt_sigpending(signals_mask_set& out) noexcept -> scaredy_nix<void>;

// Syscall 128. Block until one of the signals in `set` is pending, then
// dequeue it and return its `signal_number`. `p_timeout == nullptr` waits
// indefinitely. `p_info == nullptr` discards the queued payload.
auto
sys_rt_sigtimedwait(
   signals_mask_set const& set, signal_info* _Nullable p_info,
   futex_timespec const* _Nullable p_timeout
) noexcept -> scaredy_nix<signal>;

// Syscall 129. Send `s` to `pid` along with a queued `info` payload.
auto
sys_rt_sigqueueinfo(process_id pid, signal s, signal_info const& info) noexcept
   -> scaredy_nix<void>;

// Syscall 130. Atomically replace the signal mask with `new_mask` and wait
// for an unmasked signal. Always returns `linux_error::intr` on resume.
auto
sys_rt_sigsuspend(signals_mask_set const& new_mask) noexcept
   -> scaredy_nix<void>;

// Syscall 131. Install a new alternate signal stack and/or query the
// current one. Either pointer may be `nullptr`.
auto
sys_sigaltstack(
   signal_stack const* _Nullable __restrict p_new_stack,
   signal_stack* _Nullable __restrict p_old_stack
) noexcept -> scaredy_nix<void>;

// Syscall 132. Update the access and modification times of `p_file_path`.
// Pass `nullptr` to set both timestamps to the current time.
auto
sys_utime(cat::zstr_view file_path, utimbuf const* _Nullable p_times) noexcept
   -> scaredy_nix<void>;

// Syscall 137. Fill `out` with statistics for the file system that
// contains `p_file_path`.
auto
sys_statfs(cat::zstr_view file_path, statfs_data& out) noexcept
   -> scaredy_nix<void>;

// Syscall 138.
auto
sys_fstatfs(file_descriptor file_descriptor, statfs_data& out) noexcept
   -> scaredy_nix<void>;

// Syscall 142. Set the realtime priority of thread `pid` (or the caller when
// `pid` is `process_id{0}`) without changing its policy.
auto
sys_sched_setparam(
   process_id pid, scheduling_parameters const& parameters
) noexcept -> scaredy_nix<void>;

// Syscall 143.
auto
sys_sched_getparam(process_id pid, scheduling_parameters& out) noexcept
   -> scaredy_nix<void>;

// Syscall 144. `policy` cannot be `deadline`. Use `sys_sched_setattr()` for
// that.
auto
sys_sched_setscheduler(
   process_id pid, scheduling_policy policy,
   scheduling_parameters const& parameters
) noexcept -> scaredy_nix<void>;

// Syscall 145. The result includes `scheduling_policy::reset_on_fork` if it is
// set.
auto
sys_sched_getscheduler(process_id pid) noexcept
   -> scaredy_nix<scheduling_policy>;

// Syscall 146.
auto
sys_sched_get_priority_max(scheduling_policy policy) noexcept
   -> scaredy_nix<cat::int4>;

// Syscall 147.
auto
sys_sched_get_priority_min(scheduling_policy policy) noexcept
   -> scaredy_nix<cat::int4>;

// Syscall 148. Fill `out` with the `round_robin` time quantum of thread `pid`.
auto
sys_sched_rr_get_interval(process_id pid, timespec& out) noexcept
   -> scaredy_nix<void>;

// Syscall 149. Lock the page-aligned range
// [`p_address`, `p_address + length`) into RAM so the kernel may not page
// it out.
auto
sys_mlock(cat::span<cat::byte const> memory) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_mlock(void const* _Nonnull p_address, cat::uword length) noexcept
   -> scaredy_nix<void> {
   return sys_mlock(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address),
         cat::idx(length)
      )
   );
}

// Syscall 150.
auto
sys_munlock(cat::span<cat::byte const> memory) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_munlock(void const* _Nonnull p_address, cat::uword length) noexcept
   -> scaredy_nix<void> {
   return sys_munlock(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address),
         cat::idx(length)
      )
   );
}

// Syscall 151. Lock all pages currently mapped (`mlockall_flags::current`),
// all future mappings (`mlockall_flags::future`), or both.
auto
sys_mlockall(mlockall_flags flags) noexcept -> scaredy_nix<void>;

// Syscall 152. Reverse the effect of `sys_mlockall()`.
auto
sys_munlockall() noexcept -> scaredy_nix<void>;

// Syscall 157. Read or change an attribute of the calling process or thread.
template <typename... Arguments>
   requires(sizeof...(Arguments) <= 4u)
[[gnu::always_inline]]
inline auto
sys_prctl(prctl_request request_id, Arguments... arguments) noexcept
   -> scaredy_nix<cat::int4> {
   if constexpr (sizeof...(Arguments) == 4u) {
      // https://filippo.io/linux-syscall-table/
      return syscall_volatile<cat::int4>(157, request_id, arguments...);
   } else {
      return sys_prctl(request_id, arguments..., cat::uword(0u));
   }
}

// Syscall 160.
auto
sys_setrlimit(rlimit_resource resource, rlimit const& limits) noexcept
   -> scaredy_nix<void>;

// Syscall 186.
auto
sys_gettid() -> process_id;

// Syscall 200.
auto
sys_tkill(process_id pid, signal signal) noexcept -> scaredy_nix<void>;

struct futex_waitv {
   cat::uint8 expected_value;
   futex_word* _Nonnull user_space_address;
   futex_wait_flags wait_flags;
   cat::uint4 kernel_reserved;
};

// Matches Linux `struct robust_list`/`struct robust_list_head`.
struct robust_list {
   robust_list* _Nullable p_next;
};

struct robust_list_head {
   robust_list head;
   cat::iword futex_offset;
   robust_list* _Nullable p_list_op_pending;
};

inline constexpr cat::idx futex_waitv_max_count = 128u;

struct futex_op;

// Syscall 202. `p_second_futex` may be `nullptr` for ops that don't use it
// (the `wake`/`wait` ops). The primary `futex` operand is always required.
auto
// `p_timeout == nullptr` waits forever. `p_second_futex` is only consulted
// by ops that touch a second word (`requeue`, `cmp_requeue`, `wake_op`).
sys_futex(
   futex_word& futex, futex_op operation, cat::uint4 value,
   futex_timespec const* _Nullable p_timeout,
   futex_word* _Nullable p_second_futex, cat::uint4 value3
) noexcept -> scaredy_nix<cat::idx>;

auto
sys_futex(
   futex_word& futex, futex_op operation, cat::uint4 value, cat::uint4 value2,
   futex_word* _Nullable p_second_futex, cat::uint4 value3
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 203. Pin thread `pid` (or the calling thread when `pid` is
// `process_id{0}`) to the CPUs whose bits are set in `mask`. The kernel
// reads `mask.size_bytes()` bytes. Round it up to whatever the host's
// configured CPU count requires.
auto
sys_sched_setaffinity(process_id pid, cat::span<cat::uword const> mask) noexcept
   -> scaredy_nix<void>;

// Syscall 204. Fill `mask` with the CPUs thread `pid` (or the caller when
// `pid` is `process_id{0}`) is permitted to run on. Returns the number of
// bytes the kernel actually wrote.
auto
sys_sched_getaffinity(process_id pid, cat::span<cat::uword> mask) noexcept
   -> scaredy_nix<cat::idx>;

// Syscall 217. The 64-bit form of `sys_getdents()`. Each `linux_dirent64`
// record carries a `file_type`, unlike the legacy form. Returns the total
// number of bytes filled into `p_buffer`.
auto
sys_getdents64(file_descriptor file_descriptor, cat::span<char> buffer) noexcept
   -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_getdents64(
   file_descriptor file_descriptor, linux_dirent64* _Nonnull p_buffer,
   cat::uword length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_getdents64(
      file_descriptor,
      cat::span<char>(
         __builtin_bit_cast(char* _Nonnull, p_buffer), cat::idx(length)
      )
   );
}

// Syscall 218. Stores the current thread id into `tid` and arranges for the
// kernel to clear it at thread exit. Returns the calling thread's id.
auto
sys_set_tid_address(cat::int4& tid) -> process_id;

// Syscall 228. Fill `out` with the current value of `clock`.
auto
sys_clock_gettime(clock_id clock, timespec& out) -> scaredy_nix<void>;

// Syscall 229. Fill `out` with the resolution of `clock`.
auto
sys_clock_getres(clock_id clock, timespec& out) -> scaredy_nix<void>;

// Syscall 230. Sleep on `clock` until `request`. Relative unless `flags`
// includes `clock_nanosleep_flags::absolute`.
auto
sys_clock_nanosleep(
   clock_id clock, clock_nanosleep_flags flags, timespec const& request,
   timespec* _Nullable p_remaining = nullptr
) noexcept -> scaredy_nix<void>;

// Syscall 231. Terminate every thread in the calling thread group with
// `status` as the exit code.
[[noreturn]]
void
sys_exit_group(cat::int4 status);

// Syscall 234.
// libC implements POSIX `raise()` via this.
auto
sys_tgkill(
   process_id thread_group_id, process_id target, signal delivered
) noexcept -> scaredy_nix<void>;

// Syscall 247.
auto
sys_waitid(wait_id type, process_id id, wait_options_flags options) noexcept
   -> scaredy_nix<process_id>;

// Syscall 257. `dirfd` may be `at_fdcwd` or any other directory descriptor.
// `mode` is honored only when `flags` includes `open_flags::create`.
// libC implements POSIX `open()` via this.
auto
sys_openat(
   file_descriptor dirfd, cat::zstr_view file_path, open_mode mode,
   open_flags flags = open_flags(0),
   file_permissions permissions = file_permissions::none
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 258.
// libC implements POSIX `mkdir()` via this when `mkdir` is unavailable.
auto
sys_mkdirat(
   file_descriptor dirfd, cat::zstr_view file_path, file_permissions mode
) noexcept -> scaredy_nix<void>;

// Syscall 260. `flags` accepts `atfile_flags::no_follow` and
// `atfile_flags::empty_path`.
// libC implements POSIX `chown()`/`lchown()` via this when unavailable.
auto
sys_fchownat(
   file_descriptor dirfd, cat::zstr_view file_path, user_id user,
   group_id group, atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 262. The kernel name is `newfstatat`. Resolves `p_file_path`
// relative to `dirfd` (or `at_fdcwd`) and fills `out`.
// libC implements POSIX `stat()`/`lstat()`/`fstatat()` via this.
auto
sys_newfstatat(
   file_descriptor dirfd, cat::zstr_view file_path, file_status& out,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 263. `flags` accepts `atfile_flags::remove_directory` to behave
// like `sys_rmdir()`.
// libC implements POSIX `unlink()`/`rmdir()` via this when unavailable.
auto
sys_unlinkat(
   file_descriptor dirfd, cat::zstr_view file_path,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 264.
// libC implements POSIX `rename()` via this when `rename` is unavailable.
auto
sys_renameat(
   file_descriptor old_dirfd, cat::zstr_view old_path,
   file_descriptor new_dirfd, cat::zstr_view new_path
) noexcept -> scaredy_nix<void>;

// Syscall 265.
// libC implements POSIX `link()` via this when `link` is unavailable.
auto
sys_linkat(
   file_descriptor old_dirfd, cat::zstr_view existing_path,
   file_descriptor new_dirfd, cat::zstr_view new_path,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 266.
// libC implements POSIX `symlink()` via this when `symlink` is unavailable.
auto
sys_symlinkat(
   cat::zstr_view target_path, file_descriptor new_dirfd,
   cat::zstr_view link_path
) noexcept -> scaredy_nix<void>;

// Syscall 267.
// libC implements POSIX `readlink()` via this when `readlink` is unavailable.
auto
sys_readlinkat(
   file_descriptor dirfd, cat::zstr_view file_path, cat::span<char> buffer
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_readlinkat(
   file_descriptor dirfd, cat::zstr_view file_path,
   char* _Nonnull __restrict p_buffer, cat::uword buffer_length
) noexcept -> scaredy_nix<cat::idx> {
   return sys_readlinkat(
      dirfd, file_path, cat::span<char>(p_buffer, cat::idx(buffer_length))
   );
}

// Syscall 268.
// libC implements POSIX `chmod()` via this when `chmod` is unavailable.
auto
sys_fchmodat(
   file_descriptor dirfd, cat::zstr_view file_path, file_permissions mode,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 269. `flags` accepts `atfile_flags::eaccess` (effective uid/gid
// instead of real) and `atfile_flags::no_follow`.
// libC implements POSIX `access()` via this when `access` is unavailable.
auto
sys_faccessat(
   file_descriptor dirfd, cat::zstr_view file_path, access_mode mode,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 273.
auto
sys_set_robust_list(robust_list_head& head, cat::uword length_bytes) noexcept
   -> scaredy_nix<void>;

// Syscall 274. The output slots are required. The returned robust-list head
// pointer itself may be `nullptr` when the target has no robust list.
auto
sys_get_robust_list(
   process_id target, robust_list_head* _Nullable& out_head,
   cat::idx& out_length_bytes
) noexcept -> scaredy_nix<void>;

// Syscall 280. Update access and modification times. `p_times` is a 2-element
// array (`{access, modification}`) or `nullptr` to set both to the current
// time. `p_file_path` may be `nullptr` if `dirfd` itself is the target.
// libC implements POSIX `utime()`/`utimes()` via this.
auto
sys_utimensat(
   file_descriptor dirfd, cat::zstr_view file_path = {},
   futex_timespec const (*_Nullable p_times)[2] = nullptr,
   atfile_flags flags = atfile_flags::none
) noexcept -> scaredy_nix<void>;

// Syscall 283. Create a timer file descriptor for `clock`.
auto
sys_timerfd_create(
   clock_id clock, timerfd_flags flags = timerfd_flags::none
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 285. Manipulate the on-disk allocation of `file_descriptor` over
// the byte range [`offset`, `offset + length`).
auto
sys_fallocate(
   file_descriptor file_descriptor, fallocate_flags mode, cat::iword offset,
   cat::iword length
) noexcept -> scaredy_nix<void>;

// Syscall 286. Arm `file_descriptor` with `value`. `p_old` receives the
// previous setting when non-null.
auto
sys_timerfd_settime(
   file_descriptor file_descriptor, timerfd_set_flags flags,
   itimerspec const& value, itimerspec* _Nullable p_old = nullptr
) noexcept -> scaredy_nix<void>;

// Syscall 287. Fill `out` with the remaining time and interval of
// `file_descriptor`.
auto
sys_timerfd_gettime(file_descriptor file_descriptor, itimerspec& out) noexcept
   -> scaredy_nix<void>;

// Syscall 288. `sys_accept()` plus `accept4_flags::nonblocking` /
// `accept4_flags::close_exec`. Pass `nullptr` for `p_socket` and
// `p_addr_len` to accept without retrieving the peer address.
// libC implements POSIX `accept()` via this when `accept` is unavailable.
auto
sys_accept4(
   file_descriptor socket_descriptor, void* _Nullable __restrict p_socket,
   cat::iword* _Nullable __restrict p_addr_len, accept4_flags flags
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 292. `sys_dup2()` plus `dup3_flags::close_exec`.
// libC implements POSIX `dup2()` via this when `dup2` is unavailable.
auto
sys_dup3(
   file_descriptor oldfd, file_descriptor newfd, dup3_flags flags
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 293.
// libC implements POSIX `pipe()` via this.
auto sys_pipe2(file_descriptor (&pipefd)[2], pipe2_flags flags)
   -> scaredy_nix<void>;

// Syscall 297. Send `s` to thread `tid` inside thread group `tgid` along
// with a queued `info` payload.
auto
sys_rt_tgsigqueueinfo(
   process_id tgid, process_id tid, signal s, signal_info const& info
) noexcept -> scaredy_nix<void>;

// Syscall 314 (Linux 3.14). Set the policy and parameters of thread `pid` (or
// the caller when `pid` is `process_id{0}`).
auto
sys_sched_setattr(
   process_id pid, scheduling_attributes const& attributes
) noexcept -> scaredy_nix<void>;

// Syscall 315 (Linux 3.14).
auto
sys_sched_getattr(process_id pid, scheduling_attributes& out) noexcept
   -> scaredy_nix<void>;

// Syscall 316. `sys_renameat()` plus `renameat2_flags`.
// libC implements POSIX `rename()` via this when `rename`/`renameat` are
// unavailable.
auto
sys_renameat2(
   file_descriptor old_dirfd, cat::zstr_view old_path,
   file_descriptor new_dirfd, cat::zstr_view new_path, renameat2_flags flags
) noexcept -> scaredy_nix<void>;

// Syscall 318. Fill `length` bytes of `p_buffer` with kernel-supplied
// randomness. Returns the number of bytes actually written.
auto
sys_getrandom(
   cat::span<unsigned char> buffer,
   getrandom_flags flags = getrandom_flags::none
) -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_getrandom(
   void* _Nonnull p_buffer, cat::idx length,
   getrandom_flags flags = getrandom_flags::none
) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_nix<cat::idx> {
   return sys_getrandom(
      cat::span<unsigned char>(static_cast<unsigned char*>(p_buffer), length),
      flags
   );
}

// Syscall 325. `sys_mlock()` plus `mlock2_flags::on_fault`.
auto
sys_mlock2(cat::span<cat::byte const> memory, mlock2_flags flags) noexcept
   -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_mlock2(
   void const* _Nonnull p_address, cat::uword length, mlock2_flags flags
) noexcept -> scaredy_nix<void> {
   return sys_mlock2(
      cat::span(
         __builtin_bit_cast(cat::byte const* _Nonnull, p_address),
         cat::idx(length)
      ),
      flags
   );
}

// Syscall 332. Extended `stat`. `mask` selects which fields the kernel must
// fill in `out`. `flags` may include `atfile_flags::no_follow` and the
// statx-only sync controls.
auto
sys_statx(
   file_descriptor dirfd, cat::zstr_view file_path, atfile_flags flags,
   statx_mask mask, statx_data& out
) noexcept -> scaredy_nix<void>;

// Syscall 425 (Linux 5.1). Set up an io_uring instance with `entries` SQEs
// and the parameters in `params`. Returns the ring file descriptor on
// success. The io_uring family can be runtime-disabled via
// `/proc/sys/kernel/io_uring_disabled`. Query `has_sys_io_uring()` before
// relying on it.
auto
sys_io_uring_setup(cat::uint4 entries, io_uring_params& params) noexcept
   -> scaredy_nix<file_descriptor>;

// Syscall 426 (Linux 5.1). Submit `to_submit` SQEs and/or wait for
// `min_complete` CQEs on `ring`. When `flags` includes
// `io_uring_enter_flags::ext_arg`, `p_extended_argument` points at an
// `io_uring_getevents_arg`-shaped struct of `extended_argument_size`
// bytes. Otherwise `p_extended_argument` is interpreted as a `sigset_t`.
// Passing `nullptr` means no extended argument or signal mask is supplied.
auto
sys_io_uring_enter(
   file_descriptor ring, cat::uint4 to_submit, cat::uint4 min_complete,
   io_uring_enter_flags flags,
   void const* _Nullable p_extended_argument = nullptr,
   cat::uword extended_argument_size = 0u
) noexcept -> scaredy_nix<cat::idx>;

// Syscall 427 (Linux 5.1). Register or unregister resources with `ring`.
// `op` selects the operation. `p_arg` and `nr_args` are op-specific. Some
// operations ignore `p_arg`, so `nullptr` is forwarded unchanged.
auto
sys_io_uring_register(
   file_descriptor ring, io_uring_register_op op, void* _Nullable p_arg,
   cat::uint4 nr_args
) noexcept -> scaredy_nix<cat::idx>;

// Runtime probe for the whole io_uring family (setup / enter / register).
// The kernel enables and disables them as a unit, so one query suffices.
[[nodiscard, gnu::always_inline]]
inline auto
has_sys_io_uring() noexcept -> bool {
   return detail::has_sys_io_uring_cache;
}

// Syscall 437. Extended `openat`. The kernel ABI takes a `sizeof(open_how)`
// argument so it can be extended with new fields on a kernel-version basis.
auto
sys_openat2(
   file_descriptor dirfd, cat::zstr_view file_path, open_how const& how
) noexcept -> scaredy_nix<file_descriptor>;

// Syscall 449.
auto
sys_futex_waitv(
   cat::span<futex_waitv const> waiters, futex_waitv_call_flags call_flags,
   futex_timespec const* _Nullable p_timeout, cat::int4 clock_id
) noexcept -> scaredy_nix<cat::idx>;

// `cachestat_range` describes the [`offset`, `offset + length`) byte range
// queried by `sys_cachestat()`.
struct cachestat_range {
   cat::uint8 offset;
   cat::uint8 length;
};

// `cachestat_stats` is filled by `sys_cachestat()` with page counts for the
// queried range.
struct cachestat_stats {
   cat::uint8 nr_cache;
   cat::uint8 nr_dirty;
   cat::uint8 nr_writeback;
   cat::uint8 nr_evicted;
   cat::uint8 nr_recently_evicted;
};

// Syscall 451 (Linux 6.5).
auto
sys_cachestat(
   file_descriptor file_descriptor, cachestat_range const& range,
   cachestat_stats& out, cat::uint4 flags = 0
) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_cachestat() noexcept -> bool {
   return detail::has_sys_cachestat_cache;
}

// Syscall 452 (Linux 6.6).
auto
sys_fchmodat2(
   file_descriptor dirfd, cat::zstr_view path, cat::uint4 mode, cat::int4 flags
) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_fchmodat2() noexcept -> bool {
   return detail::has_sys_fchmodat2_cache;
}

// Syscall 453 (Linux 6.6).
auto
sys_map_shadow_stack(
   cat::uword address, cat::uword size, cat::uint4 flags
) noexcept -> scaredy_nix<void* _Nullable>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_map_shadow_stack() noexcept -> bool {
   return detail::has_sys_map_shadow_stack_cache;
}

// Syscall 454 (Linux 6.7). Wakes up to `nr` waiters parked on `uaddr` whose
// bitset intersects `mask`. Returns the number of waiters woken.
auto
sys_futex_wake(
   futex_word& uaddr, cat::uword mask, cat::int4 nr, cat::uint4 flags
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_futex_wake() noexcept -> bool {
   return detail::has_sys_futex_wake_cache;
}

// Syscall 455 (Linux 6.7). Park on `uaddr` while it equals `value` and the
// caller's bitset intersects `mask`. `p_timeout == nullptr` waits forever.
auto
sys_futex_wait(
   futex_word& uaddr, cat::uword value, cat::uword mask, cat::uint4 flags,
   futex_timespec const* _Nullable p_timeout, cat::int4 clock_id
) noexcept -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_futex_wait() noexcept -> bool {
   return detail::has_sys_futex_wait_cache;
}

// Syscall 456 (Linux 6.7). Wake up to `nr_wake` waiters on the first
// waitv-described futex and requeue up to `nr_requeue` of the remaining
// waiters onto the second.
auto
sys_futex_requeue(
   cat::span<futex_waitv const> waiters, cat::uint4 flags, cat::int4 nr_wake,
   cat::int4 nr_requeue
) noexcept -> scaredy_nix<cat::idx>;

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_futex_requeue() noexcept -> bool {
   return detail::has_sys_futex_requeue_cache;
}

// Syscall 462 (Linux 6.10). Seal the page-aligned range
// [`p_address`, `p_address + length`) so its mapping cannot be modified or
// unmapped.
auto
sys_mseal(cat::span<cat::byte> memory, cat::uword flags = 0u) noexcept
   -> scaredy_nix<void>;

[[nodiscard, gnu::always_inline]]
inline auto
sys_mseal(
   void* _Nonnull p_address, cat::uword length, cat::uword flags = 0u
) noexcept -> scaredy_nix<void> {
   return sys_mseal(
      cat::span(
         __builtin_bit_cast(cat::byte* _Nonnull, p_address), cat::idx(length)
      ),
      flags
   );
}

[[nodiscard, gnu::always_inline]]
inline auto
has_sys_mseal() noexcept -> bool {
   return detail::has_sys_mseal_cache;
}

auto
wait_pid(
   process_id pid, file_status* _Nonnull p_file_status,
   wait_options_flags options
) noexcept -> scaredy_nix<process_id>;

// Create and return a local socket file descriptor.
auto
create_socket_local(cat::int8 type, cat::int8 protocol) noexcept
   -> scaredy_nix<file_descriptor>;

// `tty_io_serial` handles a configuration of tty IO, often referred to as
// termios.
struct tty_io_serial {
   tty_configuration_flags input_flags;
   tty_configuration_flags output_flags;
   tty_configuration_flags control_flags;
   tty_configuration_flags local_flags;

 private:
   // This is for backwards compatibilty with non-serial termio syscalls.
   [[maybe_unused]]
   char m_line_characters;

 public:
   char special_characters[32];

 private:
   // This are for backwards compatibilty with non-serial termio syscalls.
   [[maybe_unused]]
   unsigned int m_input_speed;
   [[maybe_unused]]
   unsigned int m_output_speed;
};

struct tty_window_size {
   cat::uint2 rows, columns, width_pixels, height_pixels;
};

auto
is_a_tty(file_descriptor file_descriptor) noexcept -> scaredy_nix<void>;

auto is_a_tty(tty_descriptor) -> scaredy_nix<void>;

auto
tty_get_attributes(file_descriptor tty) noexcept(!__has_feature(cxx_exceptions))
   -> cat::scaredy<tty_io_serial, linux_error>;

enum class [[clang::enum_extensibility(open)]] tty_set_mode : unsigned short {
   // Update the tty immediately.
   now = 0x5402,
   // Update the tty once all currently written data has been transmitted.
   wait_write = 0x5403,
   // Update the tty once all currently written data has been transmitted, and
   // all recieved data has been read.
   wait_recieve = 0x5404,
};

auto
tty_set_attributes(
   file_descriptor tty, tty_set_mode tty_mode,
   tty_io_serial const& configuration
) noexcept -> scaredy_nix<void>;

auto
read_char() noexcept(!__has_feature(cxx_exceptions)) -> scaredy_nix<char>;

// TODO: Extract this to an implementation file.
struct file_status {
 public:
   [[nodiscard]]
   auto
   is_regular() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0100000u;
   }

   static_assert(!cat::enum_flag_trait<cat::uint4>::value);

   [[nodiscard]]
   auto
   is_directory() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0040000u;
   }

   [[nodiscard]]
   auto
   is_character_device() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0020000u;
   }

   [[nodiscard]]
   auto
   is_block_device() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0060000u;
   }

   [[nodiscard]]
   auto
   is_fifo() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0010000u;
   }

   [[nodiscard]]
   auto
   is_symbolic_link() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0120000u;
   }

   [[nodiscard]]
   auto
   is_socket() const noexcept -> bool {
      return (this->protections_mode & 0170000u) == 0140000u;
   }

   cat::uint8 device_id;
   // The index node for this file.
   cat::uint8 inode;
   cat::uword hard_links_count;

   cat::uint4 protections_mode;
   user_id user;
   group_id groud;

 private:
   [[maybe_unused]]
   cat::uint4 _;

 public:
   cat::uint8 rdev;
   cat::idx file_size;
   cat::idx block_size;
   cat::idx blocks_count;

   using time_spec = struct {
      cat::iword seconds;
      cat::iword nanoseconds;
   };

   time_spec last_access_time;
   time_spec last_modification_time;
   time_spec status_change_time;

 private:
   // The kernel's trailing `long __unused[3]` (24 bytes on x86-64), not 4-byte
   // ints. A 12-byte deficit here lets `stat`/`fstat` overrun callers' stacks.
   [[maybe_unused]]
   cat::iword _[3];
};

static_assert(sizeof(file_status) == 144);

inline namespace manual {
struct process;
}  // namespace manual

auto
block_all_signals() noexcept(!__has_feature(cxx_exceptions))
   -> signals_mask_set;

auto
raise(signal signal, process_id pid) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_nix<void>;

auto
raise_here(signal signal) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_nix<void>;

// `arch_prctl_request::set_fs_base`/`get_fs_base` for x86-64. A custom
// main-thread TLS block can be installed by copying the executable TLS image
// with `detail::install_executable_tls_image_at_thread_pointer` then calling
// `sys_arch_prctl(arch_prctl_request::set_fs_base, thread_pointer.get())`.
enum class [[clang::enum_extensibility(open)]] arch_prctl_request : int {
   set_fs_base = 0x1002,
   get_fs_base = 0x1003,
};

namespace detail {
// The bytes of `thread_local` storage that a thread carries below its thread
// pointer.
[[nodiscard]]
auto
thread_local_bytes_below_thread_pointer() noexcept -> cat::idx;

// Minimum bytes reserved above the stack for `clone_flags::set_tls` TLS setup.
// Covers `p_memsz`, thread-pointer alignment, and a 64-byte line round-up.
[[nodiscard]]
auto
clone_thread_local_buffer_min_bytes() noexcept(!__has_feature(cxx_exceptions))
   -> cat::idx;

void
install_executable_tls_image_at_thread_pointer(
   cat::uintptr<void> p_process_address
) noexcept(!__has_feature(cxx_exceptions));

void
init_parent_process_tls() noexcept(!__has_feature(cxx_exceptions));
}  // namespace detail

[[nodiscard]]
auto
sys_arch_prctl(arch_prctl_request request, void* _Nonnull p_address) noexcept
   -> scaredy_nix<void>;

// Fields of a `/proc/<pid>/statm` file in page units.
struct statm {
   cat::idx total_pages;
   cat::idx resident_pages;
   cat::idx shared_pages;
   cat::idx text_pages;
   cat::idx _;  // Unused since Linux 2.6.
   cat::idx data_pages;
};

// Process-wide anonymous memory from a proc detailed memory-map file.
struct anon_smaps {
   cat::idx resident_bytes;
   cat::idx mapped_bytes;
};

// Read every field of `/proc/self/statm`. Propagates `linux_error` from
// `open(2)`/`read(2)` (`noent`, `mfile`, `nfile`, `nomem`, `intr`, ...).
// Malformed kernel output aborts via `assert`. Process-wide and not idempotent.
// `resident_pages` and `shared_pages` are approximate, because the kernel reads
// them from per-CPU counters that lag behind unmapping, so they may exceed
// `total_pages`. `read_self_anon_smaps` reports exact numbers instead.
[[nodiscard]]
auto
read_self_statm() noexcept(!__has_feature(cxx_exceptions))
   -> cat::scaredy<statm, nix::linux_error>;

// Sum private anonymous rw RSS and non-file-backed mapped size from
// `/proc/self/smaps`, the detailed memory-map file. Propagates `linux_error`
// from `open(2)`/`read(2)` (`noent`, `mfile`, `nfile`, `nomem`, `intr`, ...).
// Process-wide and not idempotent.
[[nodiscard]]
auto
read_self_anon_smaps() -> cat::scaredy<anon_smaps, nix::linux_error>;

}  // namespace nix

#include "implementations/clock_timerfd.tpp"
#include "implementations/futex.tpp"
#include "implementations/process.tpp"
#include "implementations/timespec.tpp"
