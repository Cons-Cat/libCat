#include <cat/detail/itoa_jeaiii.hpp>

#include <cat/debug>
#include <cat/string>

// TODO: Prompt and print a stack trace, like the Linux handler.

namespace {

[[noreturn]]
void
fail_assert(cat::source_location const& callsite) noexcept {
   using namespace cat;

   char line_buffer[16];
   char* const p_end = detail::u32toa_jeaiii(
      static_cast<uint4::raw_type>(callsite.line()), line_buffer
   );
   str_view const line_string(line_buffer, idx(p_end - line_buffer));

   auto _ = eprint("assert failed on line ");
   auto _ = eprint(line_string);
   auto _ = eprint(", in:\n    ");
   auto _ = eprint(callsite.file_name());
   auto _ = eprint("\ncalled from:\n    ");
   auto _ = eprintln(callsite.function_name());
   terminate();
}

}  // namespace

void
cat::default_assert_handler(source_location const& callsite) noexcept(
   !__has_feature(cxx_exceptions)
) {
   fail_assert(callsite);
}

void
cat::nothrow_assert_handler(source_location const& callsite) noexcept {
   fail_assert(callsite);
}
