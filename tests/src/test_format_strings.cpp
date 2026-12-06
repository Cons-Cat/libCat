#include <cat/allocator_inplace>
#include <cat/allocator_linear>
#include <cat/allocator_page>
#include <cat/allocator_pool>
#include <cat/atomic>
#include <cat/bitset>
#include <cat/format>
#include <cat/list>
#include <cat/random>
#include <cat/simd>
#include <cat/thread>
#include <cat/vec>

#include "../unit_tests.hpp"

struct large_format_value {
   int value;
   char padding[32];

   large_format_value(int in_value) : value(in_value), padding{} {
   }

   large_format_value(large_format_value const&) = delete;
};

namespace cat {
template <typename CharT>
struct formatter<::large_format_value, CharT> : formatter_base<CharT> {
   template <is_allocator Allocator>
   auto
   format(
      allocator_ref<Allocator> allocator, ::large_format_value const& value,
      format_context context
   ) const -> scaredy_format<void> {
      scaredy_format<void> result = context.append("large(");
      if (result.is_empty()) {
         return result;
      }
      result = formatter<int, CharT>{}.format(allocator, value.value, context);
      if (result.is_empty()) {
         return result;
      }
      return context.append(')');
   }

   auto
   format(
      allocator_dyn allocator, ::large_format_value const& value,
      format_context context
   ) const -> scaredy_format<void> {
      return format<allocator_dyn>(allocator, value, context);
   }
};
}  // namespace cat

$test(format_strings) {
   // Initialize an allocator.
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(4_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // Test `int4` conversion.
   cat::str_vec int_string = cat::fmt(allocator, "{}", 10).verify();
   cat::verify(int_string == "10");
   cat::verify(int_string.size() == 2);

   cat::verify(
      cat::fmt(allocator, "{}", cat::limits<int>::min()).verify()
      == "-2147483648"
   );
   cat::verify(
      cat::fmt(allocator, "{}", cat::limits<unsigned long long>::max()).verify()
      == "18446744073709551615"
   );
   cat::verify(cat::fmt(allocator, "{}", 5ll).verify() == "5");
   cat::verify(
      cat::fmt(allocator, "{}", static_cast<short>(-7)).verify() == "-7"
   );

   // TODO: `constexpr` string comparison.
   // TODO: Test out of memory error handling.
   // TODO: Test formatting maximum value of integers.
   // TODO: Test `int1`, `uint1`, `int2`, `uint2`, `uint4`, `int8`, and
   // `uint8`.

   static_assert(cat::to_chars(136) == "136");
   static_assert(cat::to_chars(-1'650) == "-1650");
   static_assert(cat::to_chars(0) == "0");
   static_assert(cat::to_chars(cat::limits<int>::min()) == "-2147483648");
   static_assert(
      cat::to_chars(cat::limits<long long>::min()) == "-9223372036854775808"
   );
   static_assert(
      cat::to_chars(cat::limits<unsigned long long>::max())
      == "18446744073709551615"
   );
   static_assert(cat::to_chars(static_cast<signed char>(-128)) == "-128");
   static_assert(cat::to_chars(cat::int4(-42)) == "-42");
   cat::verify(cat::to_chars(cat::limits<int>::min()) == "-2147483648");
   cat::verify(
      cat::to_chars(cat::limits<long long>::min()) == "-9223372036854775808"
   );
   cat::verify(cat::to_chars(static_cast<unsigned short>(65'535u)) == "65535");
   cat::verify(cat::to_chars(cat::uint8(7u)) == "7");

   // Test formatting `int`.
   allocator.reset();
   cat::str_vec formatted_string_int =
      cat::fmt(allocator, "bb{}aa{}cc", 52, 130).verify();
   // TODO: `formatted_string_int` has an incorrect `.size()`, but the content
   // is correct.
   cat::verify(formatted_string_int == "bb52aa130cc");
   // cat::println(formatted_string_int);

   // Test formatting `float`.
   allocator.reset();
   cat::str_vec string_float = cat::fmt(allocator, "{}", 1.234f).verify();
   cat::verify(string_float == "1.234E0", string_float);
   // cat::println(string_float);

   cat::str_vec formatted_string_float =
      cat::fmt(allocator, "a{}b", 1.234f).verify();
   cat::verify(formatted_string_float == "a1.234E0b");
   // cat::println(formatted_string_float);

   cat::str_vec formatted_string_double =
      cat::fmt(allocator, "a{}b", 1.234).verify();
   cat::verify(formatted_string_double == "a1.234E0b");
   // cat::println(formatted_string_double);
}

$test(format_classes) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::array<int, 3u> numbers{1, 2, 3};
   cat::verify(cat::fmt(allocator, "{}", numbers).verify() == "[1, 2, 3]");

   allocator.reset();
   cat::array<cat::str_view, 2u> words{"cat", "dog"};
   cat::verify(
      cat::fmt(allocator, "{}", words).verify() == R"(["cat", "dog"])"
   );

   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   allocator.reset();
   {
      cat::vec<int> empty_vec;
      cat::verify(cat::fmt(allocator, "{}", empty_vec).verify() == "[]");
   }

   allocator.reset();
   {
      cat::vec<int> vec_numbers;
      vec_numbers.push_back(allocator_ref, 1).verify();
      vec_numbers.push_back(allocator_ref, 2).verify();
      vec_numbers.push_back(allocator_ref, 3).verify();
      cat::verify(
         cat::fmt(allocator, "{}", vec_numbers).verify() == "[1, 2, 3]"
      );
   }

   allocator.reset();
   {
      cat::vec<cat::str_view> vec_words;
      vec_words.push_back(allocator_ref, cat::str_view("cat")).verify();
      vec_words.push_back(allocator_ref, cat::str_view("dog")).verify();
      cat::verify(
         cat::fmt(allocator, "{}", vec_words).verify() == R"(["cat", "dog"])"
      );
   }

   allocator.reset();
   {
      cat::list<int> empty_list;
      cat::verify(cat::fmt(allocator, "{}", empty_list).verify() == "[]");
   }

   allocator.reset();
   {
      cat::list<int> list_numbers;
      list_numbers.push_back(allocator_ref, 1).verify();
      list_numbers.push_back(allocator_ref, 2).verify();
      list_numbers.push_back(allocator_ref, 3).verify();
      cat::verify(
         cat::fmt(allocator, "{}", list_numbers).verify() == "[1, 2, 3]"
      );
   }

   allocator.reset();
   {
      cat::list<cat::str_view> list_words;
      list_words.push_back(allocator_ref, cat::str_view("cat")).verify();
      list_words.push_back(allocator_ref, cat::str_view("dog")).verify();
      cat::verify(
         cat::fmt(allocator, "{}", list_words).verify() == R"(["cat", "dog"])"
      );
   }
   allocator.reset();
   {
      cat::str_vec empty_str_vec;
      cat::verify(cat::fmt(allocator, "{}", empty_str_vec).verify() == "");
      cat::verify(
         cat::fmt(allocator, "{:?}", empty_str_vec).verify() == R"("")"
      );
   }

   allocator.reset();
   {
      cat::str_vec text =
         cat::make_str_vec(allocator_ref, cat::str_view("cat")).verify();
      cat::verify(cat::fmt(allocator, "{}", text).verify() == "cat");
      cat::verify(cat::fmt(allocator, "{:?}", text).verify() == R"("cat")");
   }

   allocator.reset();
   {
      cat::zstr_vec text =
         cat::make_zstr_vec(allocator_ref, cat::str_view("cat")).verify();
      cat::verify(cat::fmt(allocator, "{}", text).verify() == "cat");
      cat::verify(cat::fmt(allocator, "{:?}", text).verify() == R"("cat")");
   }

   allocator.reset();
   {
      cat::raii::str_vec<cat::allocator_linear> text =
         cat::raii::make_str_vec(allocator_ref, cat::str_view("cat")).verify();
      cat::verify(cat::fmt(allocator, "{}", text).verify() == "cat");
      cat::verify(cat::fmt(allocator, "{:?}", text).verify() == R"("cat")");
   }

   allocator.reset();
   cat::str_inplace<8u> inplace = cat::make_str_inplace<8u>("cat");
   cat::verify(cat::fmt(allocator, "{}", inplace).verify() == "cat");
   cat::verify(cat::fmt(allocator, "{:?}", inplace).verify() == R"("cat")");

   allocator.reset();
   cat::zstr_inplace<8u> zinplace = cat::make_zstr_inplace<8u>("cat");
   cat::verify(cat::fmt(allocator, "{}", zinplace).verify() == "cat");
   cat::verify(cat::fmt(allocator, "{:?}", zinplace).verify() == R"("cat")");

   allocator.reset();
   auto values = cat::make_tuple(1, cat::str_view("two"), true);
   cat::verify(
      cat::fmt(allocator, "{}", values).verify() == R"((1, "two", true))"
   );

   allocator.reset();
   cat::maybe<int> some = 7;
   cat::maybe<int> none;
   cat::verify(
      cat::fmt(allocator, "{} {}", some, none).verify() == "7 nullopt"
   );

   allocator.reset();
   cat::variant<int, cat::str_view> active = cat::str_view("value");
   cat::variant<int, cat::str_view> empty;
   empty.reset();
   cat::verify(
      cat::fmt(allocator, "{} {}", active, empty).verify() == "value <empty>"
   );

   allocator.reset();
   large_format_value large(42);
   cat::verify(
      cat::fmt(allocator, "{} {} {}", large, 'x', "text").verify()
      == "large(42) x text"
   );

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{:}", large).verify() == "large(42)");

   allocator.reset();
   cat::maybe<void> engaged_void = cat::monostate;
   cat::maybe<void> empty_void;
   cat::verify(
      cat::fmt(allocator, "{} {}", engaged_void, empty_void).verify()
      == "monostate nullopt"
   );

   allocator.reset();
   int* p_null = nullptr;
   cat::verify(cat::fmt(allocator, "{}", p_null).verify() == "0x0");

   void* p_short = __builtin_bit_cast(void*, cat::uword(0x10u));
   cat::verify(cat::fmt(allocator, "{}", p_short).verify() == "0x10");

   void* p_full = __builtin_bit_cast(void*, cat::uword(0xfedcba98'76543210u));
   cat::verify(
      cat::fmt(allocator, "{}", p_full).verify() == "0xfedcba9876543210"
   );
}

$test(fmt_specs_and_braces) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::verify(cat::fmt(allocator, "a{:}b", 7).verify() == "a7b");

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{}", "cat").verify() == "cat");

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{:?}", "cat").verify() == R"("cat")");

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{:?}", 'x').verify() == "'x'");

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{}", 'x').verify() == "x");

   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{:?}", R"(a"b
)")
         .verify()
      == R"("a\"b\n")"
   );

   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{:?}", R"(xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"yy)")
         .verify()
      == R"("xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"yy")"
   );

   allocator.reset();
   cat::verify(
      cat::fmt(
         allocator, "{:?}",
         "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
      )
         .verify()
      == R"("xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx")"
   );

   allocator.reset();
   auto unknown_debug_int = cat::fmt(allocator, "{:?}", 1);
   cat::verify(unknown_debug_int.is_empty());
   cat::verify(
      unknown_debug_int.error() == cat::format_errors::unknown_format_specifier
   );

   allocator.reset();
   cat::verify(cat::fmt(allocator, "x{{y}}z").verify() == "x{y}z");

   allocator.reset();
   cat::verify(cat::fmt(allocator, "{{{}{{}}}}", 1).verify() == "{1{}}");

   allocator.reset();
   auto unknown = cat::fmt(allocator, "{:x}", 1);
   cat::verify(unknown.is_empty());
   cat::verify(unknown.error() == cat::format_errors::unknown_format_specifier);

   allocator.reset();
   auto unmatched_open = cat::fmt(allocator, "{", 1);
   cat::verify(unmatched_open.is_empty());
   cat::verify(
      unmatched_open.error() == cat::format_errors::unmatched_open_brace
   );

   allocator.reset();
   auto unmatched_close = cat::fmt(allocator, "}", 1);
   cat::verify(unmatched_close.is_empty());
   cat::verify(
      unmatched_close.error() == cat::format_errors::unmatched_open_brace
   );

   allocator.reset();
   auto missing_arg = cat::fmt(allocator, "{} {}", 1);
   cat::verify(missing_arg.is_empty());
   cat::verify(
      missing_arg.error() == cat::format_errors::argument_type_mismatch
   );

   allocator.reset();
   auto extra_arg = cat::fmt(allocator, "{}", 1, 2);
   cat::verify(extra_arg.is_empty());
   cat::verify(extra_arg.error() == cat::format_errors::argument_type_mismatch);

   allocator.reset();
   large_format_value large(9);
   auto bad_custom = cat::fmt(allocator, "{:d}", large);
   cat::verify(bad_custom.is_empty());
   cat::verify(
      bad_custom.error() == cat::format_errors::unknown_format_specifier
   );
}

$test(fmt_long_pattern_substitutes) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::str_vec const formatted = cat::fmt(
      allocator,
      "{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:{}:"
      "{}:{}:{}:{}:{}:{}:{}:{}",
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
      21, 22, 23
   )
                                     .verify();

   cat::verify(
      (formatted
       == "0:1:2:3:4:5:6:7:8:9:10:11:12:13:14:15:16:17:18:19:20:21:22:23")
   );
}

$test(fmt_growth_failure) {
   // 20 digits fit in a `str_vec`'s inline storage, so this needs no arena.
   cat::span storage = g_tests_alloc.alloc_multi<cat::byte>(24u).verify();
   $defer {
      g_tests_alloc.free(storage);
   };
   auto allocator = make_allocator_linear(storage);
   cat::verify(cat::fmt(allocator, "{}", uint8::max()).has_value());

   // 40 digits do not fit inline, and the arena is too small to hold them,
   // so growing the `str_vec` fails.
   allocator.reset();
   auto result = cat::fmt(allocator, "{}{}", uint8::max(), uint8::max());
   cat::verify(result.is_empty());
}

$test(fmt_public_type_families) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(32_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::atomic<int4> atomic_value{int4{11}};
   cat::verify(
      cat::fmt(allocator, "{}", atomic_value).verify() == "atomic(11)"
   );

   allocator.reset();
   cat::atomic_flag flag;
   cat::verify(cat::fmt(allocator, "{}", flag).verify() == "flag(false)");
   auto _ = flag.test_and_set();
   allocator.reset();
   cat::verify(cat::fmt(allocator, "{}", flag).verify() == "flag(true)");

   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{} {}", cat::infinity, -cat::infinity).verify()
      == "inf -inf"
   );

   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{}", cat::monostate).verify() == "monostate"
   );

   allocator.reset();
   cat::source_location const location = cat::source_location::current();
   cat::str_vec const location_text =
      cat::fmt(allocator, "{}", location).verify();
   cat::str_vec const location_expected = cat::fmt(
      allocator, "{}:{}:{}:{}", location.file_name(), location.line(),
      location.column(), location.function_name()
   )
                                             .verify();
   cat::verify(location_text == location_expected);

   allocator.reset();
   cat::scaredy<int4, uint4> scaredy_ok = int4{4};
   cat::scaredy<int4, uint4> scaredy_err = uint4{8};
   cat::verify(
      cat::fmt(allocator, "{} {}", scaredy_ok, scaredy_err).verify()
      == "ok(4) err(8)"
   );

   allocator.reset();
   cat::allocator_null null_alloc;
   cat::verify(
      cat::fmt(allocator, "{}", null_alloc).verify() == "allocator(0/0)"
   );

   allocator.reset();
   cat::str_vec const linear_text =
      cat::fmt(allocator, "{}", allocator).verify();
   cat::verify(linear_text.size() >= 11u);
   cat::verify(linear_text[0] == 'a');
   cat::verify(linear_text[1] == 'l');
   cat::verify(linear_text[2] == 'l');
   cat::verify(linear_text[3] == 'o');
   cat::verify(linear_text[4] == 'c');
   cat::verify(linear_text[9] == '(');
   cat::verify(linear_text.find('/').has_value());

   allocator.reset();
   cat::manual::thread worker;
   cat::verify(cat::fmt(allocator, "{}", worker).verify() == "0");
   cat::verify(cat::fmt(allocator, "{}", worker.get_id()).verify() == "0");
   cat::thread::id const null_id;
   cat::verify(cat::fmt(allocator, "{}", null_id).verify() == "0");
   cat::str_vec const this_id =
      cat::fmt(allocator, "{}", cat::this_thread::get_id()).verify();
   cat::verify(this_id != "0");

   allocator.reset();
   cat::uniform_int_distribution<int4> uniform_ints(2, 9);
   cat::verify(
      cat::fmt(allocator, "{}", uniform_ints).verify() == "(a=2, b=9)"
   );
   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{}", uniform_ints.param()).verify()
      == "param(a=2, b=9)"
   );

   allocator.reset();
   cat::bernoulli_distribution bernoulli(0.25);
   cat::str_vec const bernoulli_text =
      cat::fmt(allocator, "{}", bernoulli).verify();
   cat::str_vec const bernoulli_expected =
      cat::fmt(allocator, "(p={})", bernoulli.p()).verify();
   cat::verify(bernoulli_text == bernoulli_expected);

   allocator.reset();
   cat::normal_distribution normal(1.5, 0.5);
   cat::str_vec const normal_text = cat::fmt(allocator, "{}", normal).verify();
   cat::str_vec const normal_expected = cat::fmt(
      allocator, "(mean={}, stddev={})", normal.mean(), normal.stddev()
   )
                                           .verify();
   cat::verify(normal_text == normal_expected);

   allocator.reset();
   cat::poisson_distribution poisson(3.0);
   cat::str_vec const poisson_text =
      cat::fmt(allocator, "{}", poisson).verify();
   cat::str_vec const poisson_expected =
      cat::fmt(allocator, "(mean={})", poisson.mean()).verify();
   cat::verify(poisson_text == poisson_expected);

   allocator.reset();
   cat::seed_sequence seeds({1u, 2u, 3u});
   cat::verify(
      cat::fmt(allocator, "{}", seeds).verify() == "seed_sequence[1, 2, 3]"
   );
}

$test(fmt_bit_containers_and_proxies) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(32_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::bit_value set_bit = true;
   cat::bit_value clear_bit = false;
   cat::verify(
      cat::fmt(allocator, "{} {}", set_bit, clear_bit).verify() == "true false"
   );

   allocator.reset();
   cat::bitset<4u> bits{};
   bits[1] = true;
   bits[3] = true;
   cat::verify(
      cat::fmt(allocator, "{}", bits).verify() == "[false, true, false, true]"
   );

   // Bits spanning several `uint1` elements format in logical order.
   allocator.reset();
   cat::bitset<10u, cat::uint1> wide_bits{};
   wide_bits[0] = true;
   wide_bits[8] = true;
   wide_bits[9] = true;
   cat::verify(
      cat::fmt(allocator, "{}", wide_bits).verify()
      == "[true, false, false, false, false, false, false, false, true, true]"
   );

   allocator.reset();
   cat::array<cat::uint4, 1u> words{};
   cat::bit_span span_bits(words.data(), 0u, 4u);
   span_bits[0] = true;
   span_bits[2] = true;
   cat::verify(
      cat::fmt(allocator, "{}", span_bits).verify()
      == "[true, false, true, false]"
   );

   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{} {}", cat::bool2(true), cat::bool4(false)).verify()
      == "true false"
   );

   allocator.reset();
   cat::int4 number = 42;
   cat::verify(cat::fmt(allocator, "{}", number.wrap()).verify() == "42");

   allocator.reset();
   cat::float4 floating = 1.5f;
   cat::str_vec const precise_text =
      cat::fmt(allocator, "{}", floating.precise()).verify();
   cat::str_vec const precise_expected =
      cat::fmt(allocator, "{}", floating).verify();
   cat::verify(precise_text == precise_expected);

   allocator.reset();
   cat::int4 atomic_storage = 7;
   cat::atomic_ref_seq_cst<cat::int4> atomic_ref(atomic_storage);
   cat::verify(
      cat::fmt(allocator, "{}", atomic_ref).verify() == "atomic_ref(7)"
   );

   allocator.reset();
   cat::fixed_size_simd<cat::int4, 4u> lanes(1, 2, 3, 4);
   cat::verify(
      cat::fmt(allocator, "{}", lanes.wrap()).verify() == "[1, 2, 3, 4]"
   );
   allocator.reset();
   cat::fixed_size_simd<cat::float4, 2u> floats(1.25f, 2.5f);
   cat::str_vec const simd_precise =
      cat::fmt(allocator, "{}", floats.precise()).verify();
   cat::str_vec const simd_expected =
      cat::fmt(allocator, "{}", floats).verify();
   cat::verify(simd_precise == simd_expected);
}

$test(fmt_to_output_iterator) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   cat::vec<char> output;
   cat::verify(
      cat::fmt_to(allocator, cat::as_back_inserter(output), "x{}y", 42)
         .has_value()
   );
   cat::verify(cat::str_view(output.data(), output.size()) == "x42y");

   // A second call continues where the first one stopped.
   cat::verify(
      cat::fmt_to(allocator, cat::as_back_inserter(output), "-{}", true)
         .has_value()
   );
   cat::verify(cat::str_view(output.data(), output.size()) == "x42y-true");
}

$test(fmt_to_streams_past_staging_buffer) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // Longer than the fixed staging buffer, so it drains mid-format.
   cat::array<char, 300u> letters;
   for (cat::idx i; i < letters.size(); ++i) {
      letters[i] = 'z';
   }

   cat::vec<char> output;
   cat::verify(
      cat::fmt_to(
         allocator, cat::as_back_inserter(output), "[{}]",
         cat::str_view(letters.data(), letters.size())
      )
         .has_value()
   );
   cat::verify(output.size() == 302u);
   cat::verify(output[0u] == '[');
   cat::verify(output[1u] == 'z');
   cat::verify(output[300u] == 'z');
   cat::verify(output[301u] == ']');
}

$test(fmt_into_str_vec_storage) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(16_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // Longer than inline storage, the sink's staging buffer, and the memory
   // buffer, so the `str_vec` grows several times while it is written.
   cat::array<char, 1'000u> letters;
   for (cat::idx i; i < letters.size(); ++i) {
      letters[i] = char('a' + (i.raw % 26u));
   }
   cat::str_view const long_text(letters.data(), letters.size());

   cat::str_vec formatted = cat::fmt(allocator, "<{}>", long_text).verify();
   cat::verify(formatted.size() == 1'002u);
   cat::verify(formatted[0u] == '<');
   cat::verify(cat::str_view(formatted).find(long_text).value() == 1u);
   cat::verify(formatted[1'001u] == '>');
   formatted.free(allocator);

   // `fmt_to()` appends to a `str_vec` in place.
   cat::str_vec appended = cat::fmt(allocator, "x{}", 1).verify();
   cat::verify(
      cat::fmt_to(allocator, cat::as_back_inserter(appended), "-{}", 22)
         .has_value()
   );
   cat::verify(appended == "x1-22");
   appended.free(allocator);

   // A null-terminated string keeps its terminator.
   cat::zstr_vec terminated;
   cat::verify(
      cat::fmt_to(allocator, cat::as_back_inserter(terminated), "{}{}", 4, 2)
         .has_value()
   );
   cat::verify(terminated == "42");
   cat::verify(terminated.data()[2u] == '\0');
   terminated.free(allocator);
}

$test(fmt_to_non_contiguous_output) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(64_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // A `list` cannot be formatted into in place, so this stages through the
   // sink's fixed buffer and drains it more than once.
   cat::array<char, 300u> letters;
   for (cat::idx i; i < letters.size(); ++i) {
      letters[i] = 'q';
   }

   cat::list<char> output;
   cat::verify(
      cat::fmt_to(
         allocator, cat::as_back_inserter(output), "[{}]{}",
         cat::str_view(letters.data(), letters.size()), 7
      )
         .has_value()
   );
   cat::verify(output.size() == 303u);
   cat::verify(output.front() == '[');
   cat::verify(output.back() == '7');
}

$test(format_utf8_strings) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(4_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // When `char` / `str_*` strings are UTF-8 under Clang (`-fexec-charset`),
   // the type system considers them interconvertible.

   // Puppydog (kukkur), kitty (billi):
   cat::str_vec const greeting =
      cat::fmt(allocator, "कुक्कुर {}", "बिल्ली").verify();
   cat::verify(greeting == "कुक्कुर बिल्ली");
   cat::verify(cat::fmt(allocator, "{:?}", "कुक्कुर").verify() == R"("कुक्कुर")");

   // My pwetty kitty (ladle billu ^-^):
   cat::u8str_view const utf8_word = u8"लाड़ला बिल्लू";
   cat::verify(cat::fmt(allocator, "{}", utf8_word).verify() == "लाड़ला बिल्लू");
   cat::verify(
      cat::fmt(allocator, "{:?}", utf8_word).verify() == R"("लाड़ला बिल्लू")"
   );

   // Miaow:
   cat::u8str_inplace inplace = u8"म्याऊँ";
   cat::verify(cat::fmt(allocator, "{}", inplace).verify() == "म्याऊँ");
}

// A string that spills out of `str_vec`'s inline storage grows into the whole
// buffer of an `allocator_inplace`, which only holds one allocation.
$test(fmt_into_allocator_inplace) {
   auto allocator = cat::make_allocator_inplace<128u>();
   cat::str_view const name = "assert_handler_global_scope_worker_inherits";
   auto maybe_string = cat::fmt(allocator, "No test matches `{}`.\n", name);
   cat::verify(
      maybe_string.verify()
      == "No test matches `assert_handler_global_scope_worker_inherits`.\n"
   );
}
