#include <cat/detail/itoa_jeaiii.hpp>

#include <cat/allocator_page>
#include <cat/debug>
#include <cat/exception>
#include <cat/format>
#include <cat/iterable>
#include <cat/linux>
#include <cat/stacktrace>
#include <cat/string>

namespace {

// Spelling out the overloads of `cat::detail::assert_failed()` makes them
// addressable below.
using assert_failed_function =
   void (*_Nonnull)(cat::assert_handler, cat::source_location const&);
using assert_failed_message_function = void (*_Nonnull)(
   cat::str_view const&, cat::assert_handler, cat::source_location const&
);

// Compare an address to the above functions' addresses.
[[nodiscard]]
auto
is_assert_internal_function(void* _Nullable p_function) -> bool {
   return p_function == __builtin_bit_cast(void*, &cat::default_assert_handler)
          || p_function
                == __builtin_bit_cast(void*, &cat::nothrow_assert_handler)
          || p_function
                == __builtin_bit_cast(
                   void*, static_cast<assert_failed_function>(
                             &cat::detail::assert_failed
                          )
                )
          || p_function
                == __builtin_bit_cast(
                   void*, static_cast<assert_failed_message_function>(
                             &cat::detail::assert_failed
                          )
                );
}

// A stack trace taken inside `default_assert_handler()` walks out through the
// assert handler machinery before it reaches the code that failed.
[[nodiscard]]
auto
is_assert_frame(
   cat::detail::symbolizer const* _Nullable p_symbolizer,
   cat::stacktrace_entry entry
) noexcept(!__has_feature(cxx_exceptions)) -> bool {
   cat::detail::frame_origin const origin =
      cat::detail::resolve_stacktrace_frame(p_symbolizer, entry);
   // `verify()` and `assert()` might be inlined or duplicated by LTO, so we
   // might have to find them in DWARF tables.
   // TODO: Can we eliminate `.or_assert()` calls as well?
   return origin.file.find("libraries/debug/").has_value()
          || is_assert_internal_function(origin.p_function);
}

}  // namespace

void
cat::detail::print_assert_location(source_location const& callsite) noexcept {
   // Format the line number into a stack buffer. Avoid `fmt` so assert does not
   // pull the full formatter or Dragonbox into every binary.
   char line_buffer[16];
   char* const p_end =
      u32toa_jeaiii(static_cast<uint4::raw_type>(callsite.line()), line_buffer);
   str_view const line_string(line_buffer, idx(p_end - line_buffer));

   auto _ = eprint("assert failed on line ");
   auto _ = eprint(line_string);
   auto _ = eprint(", in:\n    ");
   // TODO: Truncate to only the last one or two directories.
   auto _ = eprint(callsite.file_name());
   auto _ = eprint("\ncalled from:\n    ");
   // Any failures to print text will cascade to the last `eprint()` call, so
   // only handle failure there.
   eprintln(callsite.function_name()).or_exit();
}

namespace {

// The prompt's choices, in the order that they are numbered.
enum class assert_choice : unsigned char {
   resume,
   debug,
#ifndef CAT_NO_STACKTRACE
   stack_trace,
   verbose_stack_trace,
#endif
   abort,
#ifdef __cpp_exceptions
   raise,
#endif
};

#ifndef CAT_NO_STACKTRACE
// Tail call optimization puts `cat::fmt()` calls into the stack trace.
[[clang::disable_tail_calls]]
#endif
void
prompt_assert(
   cat::source_location const& callsite, [[maybe_unused]] bool can_throw
) noexcept(!__has_feature(cxx_exceptions)) {
   using namespace cat;

   // We can't propagate internal errors out of assert handlers, so they fail
   // fast.
   detail::print_assert_location(callsite);

   if (nix::is_a_tty(nix::stdin).is_empty()) {
      eprint("Program is not running in an interactive tty!\n").or_exit();
      exit(1);
   }

   // TODO: Colorize this input prompt.
#ifdef CAT_NO_STACKTRACE
   constexpr str_view prompt = "Press: 1 (Continue), 2 (Debug), 3 (Abort)";
   constexpr str_view throw_prompt = ", 4 (Throw)";
#else
   constexpr str_view prompt = "Press: 1 (Continue), 2 (Debug), 3 (Stack "
                               "trace), 4 (Verbose stack trace), 5 (Abort)";
   constexpr str_view throw_prompt = ", 6 (Throw)";
#endif
#ifdef __cpp_exceptions
   assert_choice const last_choice =
      can_throw ? assert_choice::raise : assert_choice::abort;
#else
   assert_choice const last_choice = assert_choice::abort;
#endif
   auto const print_prompt = [&] {
      auto _ = print(prompt);
      if (last_choice != assert_choice::abort) {
         auto _ = print(throw_prompt);
      }
      // Any failures to print text will cascade to the last `print()` call, so
      // only handle failure there.
      print("\n").or_exit();
   };
   print_prompt();

   while (true) {
      unsigned char const input = nix::read_char().or_exit();
      // ASCII trick that converts an inputted `char` to a digit.
      uint1 const digit = input - 49_u1;

      // The value of `digit` is one less than what was inputted.
      if (input < '1' || digit.raw > static_cast<unsigned char>(last_choice)) {
         eprint("Invalid input!\n").or_exit();
         continue;
      }

      switch (static_cast<assert_choice>(digit.raw)) {
         case assert_choice::resume:
            // Ignore the assert failure.
            return;
         case assert_choice::debug:
            // Break into a debugger.
            breakpoint();
            return;
#ifndef CAT_NO_STACKTRACE
         case assert_choice::stack_trace:
            {
               // Print a trace, then ask again.
               allocator_page allocator;
               scaredy_alloc<stacktrace> const trace =
                  stacktrace::current(allocator);
               if (trace.has_value()) {
                  detail::symbolizer* _Nullable const p_symbolizer =
                     detail::load_symbolizer();
                  span<stacktrace_entry const> trace_frames(trace.value());
                  auto const trace_failure =
                     trace_frames
                     | drop_while([p_symbolizer](stacktrace_entry entry) {
                          return is_assert_frame(p_symbolizer, entry);
                       });
                  eprint_fmt(allocator, "\n{}\n", trace_failure).or_exit();
                  detail::unload_symbolizer(p_symbolizer);
               } else {
                  eprint("\nStack trace is unavailable!\n\n").or_exit();
               }
               print_prompt();
               continue;
            }
         case assert_choice::verbose_stack_trace:
            {
               // Print a verbose stack trace, then ask again.
               allocator_page allocator;
               scaredy_alloc<stacktrace> const trace =
                  stacktrace::current(allocator);
               if (trace.has_value()) {
                  detail::symbolizer* _Nullable const p_symbolizer =
                     detail::load_symbolizer();
                  span<stacktrace_entry const> trace_frames(trace.value());
                  auto const trace_failure =
                     trace_frames
                     | drop_while([p_symbolizer](stacktrace_entry entry) {
                          return is_assert_frame(p_symbolizer, entry);
                       });
                  eprint_fmt(allocator, "\n{:?}\n", trace_failure).or_exit();
                  detail::unload_symbolizer(p_symbolizer);
               } else {
                  eprint("\nStack trace is unavailable!\n\n").or_exit();
               }
               print_prompt();
               continue;
            }
#endif
         case assert_choice::abort:
            {
               // Abort the program.
               eprint("\nProgram aborted!\n").or_exit();
               exit(1);
            }
#ifdef __cpp_exceptions
         case assert_choice::raise:
            // Unwind out of the failed assert's caller.
            throw exception("assert failed!", callsite);
#endif
      }
      __builtin_unreachable();
   }
}

}  // namespace

#ifndef CAT_NO_STACKTRACE
// Tail call optimization puts `cat::fmt()` calls into the stack trace.
[[clang::disable_tail_calls]]
#endif
void
cat::default_assert_handler(source_location const& callsite) noexcept(
   !__has_feature(cxx_exceptions)
) {
   prompt_assert(callsite, true);
}

#ifndef CAT_NO_STACKTRACE
// Tail call optimization puts `cat::fmt()` calls into the stack trace.
[[clang::disable_tail_calls]]
#endif
void
cat::nothrow_assert_handler(source_location const& callsite) noexcept {
   prompt_assert(callsite, false);
}
