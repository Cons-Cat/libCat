#include <cat/allocator_linear>
#include <cat/allocator_null>
#include <cat/allocator_page>
#include <cat/array>
#include <cat/iterable>
#include <cat/string>
#include <cat/vec>

#include "../allocator_failing.hpp"
#include "../unit_tests.hpp"

namespace {

struct linear_arena {
   cat::span<cat::byte> page =
      g_tests_alloc.alloc_multi<cat::byte>(4_uki).verify();
   cat::allocator_linear alloc = cat::make_allocator_linear(page);

   ~linear_arena() {
      g_tests_alloc.free(page);
   }
};

template <typename String>
concept can_reserve_manual_str_vec = requires(
   String& string, cat::allocator_ref<cat::allocator_linear> allocator
) { string.reserve(allocator, 1u); };

template <typename String>
concept can_reserve_raii_str_vec =
   requires(String& string) { string.reserve(1u); };

}  // namespace

$test(str_vec_maybe_niche) {
   static_assert(sizeof(cat::maybe<cat::str_vec>) == sizeof(cat::str_vec));
   static_assert(sizeof(cat::maybe<cat::zstr_vec>) == sizeof(cat::zstr_vec));
   static_assert(sizeof(cat::maybe<cat::wstr_vec>) == sizeof(cat::wstr_vec));
   static_assert(sizeof(cat::maybe<cat::wzstr_vec>) == sizeof(cat::wzstr_vec));
   static_assert(
      sizeof(cat::maybe<cat::raii::str_vec<>>) == sizeof(cat::raii::str_vec<>)
   );
   static_assert(
      sizeof(cat::maybe<cat::raii::zstr_vec<>>) == sizeof(cat::raii::zstr_vec<>)
   );
   static_assert(
      sizeof(cat::maybe<cat::raii::wstr_vec<>>) == sizeof(cat::raii::wstr_vec<>)
   );
   static_assert(
      sizeof(cat::maybe<cat::raii::wzstr_vec<>>)
      == sizeof(cat::raii::wzstr_vec<>)
   );

   static_assert(
      sizeof(cat::scaredy_alloc<cat::str_vec>) == sizeof(cat::str_vec)
   );
   static_assert(
      sizeof(cat::scaredy_alloc<cat::raii::str_vec<>>)
      == sizeof(cat::raii::str_vec<>)
   );
   cat::scaredy_alloc<cat::str_vec> failed = cat::allocator_errors::bad_alloc;
   cat::verify(failed.is_empty());

   cat::maybe<cat::str_vec> manual_empty;
   cat::maybe<cat::wstr_vec> manual_wide_empty;
   cat::maybe<cat::raii::str_vec<>> raii_empty;
   cat::maybe<cat::raii::wstr_vec<>> raii_wide_empty;
   cat::verify(manual_empty.is_empty());
   cat::verify(manual_wide_empty.is_empty());
   cat::verify(raii_empty.is_empty());
   cat::verify(raii_wide_empty.is_empty());
}

$test(str_vec_flags_and_aliases) {
   constexpr auto pointer_layout = cat::vec_flags::pointer_size_layout;
   constexpr cat::str_vec_flags copied_flags = pointer_layout;
   constexpr cat::str_vec_flags null_terminated =
      cat::str_flags::null_terminated;
   constexpr auto piped_flags = null_terminated | cat::vec_flags::fixed_size;
   static_assert(copied_flags.vec.uses_pointer_size_layout);
   static_assert(!copied_flags.str.is_null_terminated);
   static_assert(piped_flags.vec.is_fixed_size);
   static_assert(piped_flags.str.is_null_terminated);
   static_assert(cat::is_same<
                 cat::str_vec_fixed<>,
                 cat::basic_str_vec<
                    char, pointer_layout
                             | cat::container_flags::inline_storage(22u)
                             | cat::vec_flags::fixed_size>>);
   static_assert(
      cat::is_same<
         cat::str_vec_big<>,
         cat::basic_str_vec<
            char, cat::vec_flags::initial_growth(4u) | pointer_layout>>
   );
   static_assert(
      cat::is_same<
         cat::str_vec_small<8u>,
         cat::basic_str_vec<
            char, cat::container_flags::inline_storage(8u) | pointer_layout>>
   );
   static_assert(
      cat::is_same<
         cat::raii::str_vec_small<cat::allocator_dyn, 8u>,
         cat::raii::basic_str_vec<
            char, cat::container_flags::inline_storage(8u) | pointer_layout,
            cat::allocator_dyn>>
   );
   static_assert(cat::is_same<
                 cat::wzstr_vec_fixed<
                    pointer_layout | cat::container_flags::inline_storage(8u)>,
                 cat::basic_str_vec<
                    wchar_t, cat::str_flags::null_terminated
                                | pointer_layout
                                | cat::container_flags::inline_storage(8u)
                                | cat::vec_flags::fixed_size>>);
   static_assert(cat::is_same<
                 cat::raii::str_vec_fixed<>,
                 cat::raii::basic_str_vec<
                    char,
                    pointer_layout
                       | cat::container_flags::inline_storage(22u)
                       | cat::vec_flags::fixed_size,
                    cat::allocator_dyn>>);
   static_assert(cat::is_same<
                 cat::raii::zstr_vec<
                    cat::allocator_dyn,
                    pointer_layout | cat::container_flags::inline_storage(8u)>,
                 cat::raii::basic_str_vec<
                    char,
                    cat::str_flags::null_terminated
                       | pointer_layout
                       | cat::container_flags::inline_storage(8u),
                    cat::allocator_dyn>>);
   static_assert(!can_reserve_manual_str_vec<cat::str_vec_fixed<>>);
   static_assert(!can_reserve_raii_str_vec<cat::raii::str_vec_fixed<>>);

   linear_arena arena;
   cat::str_vec_small<8u> small;
   small.push_back(arena.alloc, 'a').verify();
   cat::verify(small.capacity() == 8u);
   small.free(arena.alloc);

   constexpr auto growth =
      cat::vec_flags::pointer_size_layout | cat::vec_flags::initial_growth(8u);
   auto grown =
      cat::make_str_vec<cat::allocator_linear, growth>(arena.alloc, "a")
         .verify();
   cat::verify(grown.capacity() == 8u);
   grown.free(arena.alloc);
}

$test(string_fill) {
   linear_arena arena;
   auto string = cat::make_str_vec_filled(arena.alloc, 3u, 'a').verify();
   auto zstring = cat::make_zstr_vec_filled(arena.alloc, 3u, 'b').verify();
   auto wide = cat::make_wstr_vec_filled(arena.alloc, 3u, L'c').verify();
   auto raii = cat::raii::make_str_vec_filled(arena.alloc, 3u, 'd').verify();

   string.fill('e');
   zstring.fill('f');
   wide.fill(L'g');
   raii.fill('h');
   cat::verify(string == "eee");
   cat::verify(zstring == "fff");
   cat::verify(wide == L"ggg");
   cat::verify(raii == "hhh");

   string.free(arena.alloc);
   zstring.free(arena.alloc);
   wide.free(arena.alloc);

   char text[] = "cat";
   cat::str_span span(text, 3u);
   cat::zstr_span zspan(text, 4u);
   span.fill('x');
   cat::verify(cat::str_view(text, 3u) == "xxx");
   zspan.fill('y');
   cat::verify(cat::str_view(text, 3u) == "yyy");
   cat::verify(text[3] == '\0');
}

$test(str_vec_make_append_and_views) {
   linear_arena arena;
   cat::str_vec string =
      cat::make_str_vec(arena.alloc, cat::str_view("cat")).verify();
   $defer {
      string.free(arena.alloc);
   };

   cat::verify(string.size() == 3u);
   cat::verify(string == "cat");
   cat::str_span mutable_span = string;
   mutable_span[0] = 'b';
   cat::verify(string == "bat");

   string.append(arena.alloc, cat::str_view("s")).verify();
   cat::verify(string == "bats");

   cat::zstr_vec zstring =
      cat::make_zstr_vec(arena.alloc, cat::str_view("cat")).verify();
   $defer {
      zstring.free(arena.alloc);
   };

   cat::verify(zstring.size() == 3u);
   cat::verify(zstring.data()[zstring.size()] == '\0');
   cat::verify(zstring == "cat");

   zstring.append(arena.alloc, cat::zstr_view("s")).verify();
   cat::verify(zstring.size() == 4u);
   cat::verify(zstring.data()[zstring.size()] == '\0');
   cat::verify(zstring == "cats");

   cat::wstr_vec wide_string =
      cat::make_wstr_vec(arena.alloc, cat::wstr_view(L"cat")).verify();
   $defer {
      wide_string.free(arena.alloc);
   };

   cat::verify(wide_string.size() == 3u);
   cat::verify(wide_string == L"cat");
   cat::wstr_span mutable_wide_span = wide_string;
   mutable_wide_span[0] = L'b';
   cat::verify(wide_string == L"bat");

   wide_string.append(arena.alloc, cat::wstr_view(L"s")).verify();
   cat::verify(wide_string == L"bats");

   cat::wzstr_vec wide_zstring =
      cat::make_wzstr_vec(arena.alloc, cat::wstr_view(L"cat")).verify();
   $defer {
      wide_zstring.free(arena.alloc);
   };

   cat::verify(wide_zstring.size() == 3u);
   cat::verify(wide_zstring.data()[wide_zstring.size()] == L'\0');
   cat::verify(wide_zstring == L"cat");

   wide_zstring.append(arena.alloc, cat::wzstr_view(L"s")).verify();
   cat::verify(wide_zstring.size() == 4u);
   cat::verify(wide_zstring.data()[wide_zstring.size()] == L'\0');
   cat::verify(wide_zstring == L"cats");
}

$test(str_vec_append_range_variants) {
   linear_arena arena;
   cat::array<char, 3u> narrow{'c', 'a', 't'};
   cat::array<wchar_t, 3u> wide{L'c', L'a', L't'};

   auto verify_manual_narrow = [&]<typename Vector> {
      Vector string;
      string.append_range(arena.alloc, narrow).verify();
      string.append_range(arena.alloc, narrow).verify();
      cat::verify(string == "catcat");
      string.free(arena.alloc);
   };
   verify_manual_narrow.template operator()<cat::str_vec>();
   verify_manual_narrow.template operator()<cat::zstr_vec>();

   auto verify_manual_wide = [&]<typename Vector> {
      Vector string;
      string.append_range(arena.alloc, wide).verify();
      string.append_range(arena.alloc, wide).verify();
      cat::verify(string == L"catcat");
      string.free(arena.alloc);
   };
   verify_manual_wide.template operator()<cat::wstr_vec>();
   verify_manual_wide.template operator()<cat::wzstr_vec>();

   auto verify_raii_narrow = [&]<typename Vector> {
      Vector string{cat::allocator_dyn(arena.alloc)};
      string.append_range(narrow).verify();
      string.append_range(narrow).verify();
      cat::verify(string == "catcat");
   };
   verify_raii_narrow.template operator()<cat::raii::str_vec<>>();
   verify_raii_narrow.template operator()<cat::raii::zstr_vec<>>();

   auto verify_raii_wide = [&]<typename Vector> {
      Vector string{cat::allocator_dyn(arena.alloc)};
      string.append_range(wide).verify();
      string.append_range(wide).verify();
      cat::verify(string == L"catcat");
   };
   verify_raii_wide.template operator()<cat::raii::wstr_vec<>>();
   verify_raii_wide.template operator()<cat::raii::wzstr_vec<>>();
}

$test(str_vec_iterable_range_modifiers) {
   linear_arena arena;
   cat::array<char, 3u> source{'c', 'a', 't'};
   cat::raii::zstr_vec<cat::allocator_linear> string(arena.alloc);
   auto consonants = cat::ref(source) | cat::filter([](char value) -> bool {
                        return value != 'a';
                     });
   string.append_range(consonants).verify();
   cat::verify(string == "ct");

   string.insert_range(1u, source).verify();
   cat::verify(string == "ccatt");

   auto vowels = cat::ref(source) | cat::filter([](char value) -> bool {
                    return value == 'a';
                 });
   string.replace_with_range(1u, 4u, vowels).verify();
   cat::verify(string == "cat");
   cat::verify(string.data()[string.size()] == '\0');
}

$test(str_vec_contiguous_range_modifiers) {
   linear_arena arena;
   cat::array<char, 3u> source{'c', 'a', 't'};
   cat::array<char, 2u> insertion{'o', 'w'};
   cat::array<char, 1u> replacement{'!'};
   cat::raii::zstr_vec<cat::allocator_linear> string(arena.alloc);

   string.append_range(source).verify();
   string.insert_range(1u, insertion).verify();
   string.replace_with_range(2u, 4u, replacement).verify();

   cat::verify(string == "co!t");
   cat::verify(string.data()[string.size()] == '\0');
}

$test(str_vec_variadic_concat) {
   linear_arena arena;

   cat::str_inplace inplace = "c";
   cat::zstr_inplace<1u> z_inplace = cat::make_zstr_inplace<1u>("d");
   cat::str_vec manual =
      cat::make_str_vec(arena.alloc, cat::str_view("e")).verify();
   $defer {
      manual.free(arena.alloc);
   };
   cat::raii::zstr_vec managed =
      cat::raii::make_zstr_vec(arena.alloc, cat::str_view("f")).verify();

   cat::str_vec concatenated = cat::make_str_vec(
      arena.alloc, cat::str_view("a"), cat::zstr_view("b"), inplace, z_inplace,
      manual, managed
   )
                                  .verify();
   $defer {
      concatenated.free(arena.alloc);
   };
   cat::verify(concatenated == "abcdef");

   cat::zstr_vec z_concatenated = cat::make_zstr_vec(
      arena.alloc, cat::str_view("a"), cat::zstr_view("b"), inplace, z_inplace,
      manual, managed
   )
                                     .verify();
   $defer {
      z_concatenated.free(arena.alloc);
   };
   cat::verify(z_concatenated.size() == 6u);
   cat::verify(z_concatenated.data()[z_concatenated.size()] == '\0');
   cat::verify(z_concatenated == "abcdef");

   cat::raii::str_vec managed_concatenated = cat::raii::make_str_vec(
      arena.alloc, cat::str_view("a"), cat::zstr_view("b"), inplace, z_inplace,
      manual, managed
   )
                                                .verify();
   cat::verify(managed_concatenated == "abcdef");

   cat::wstr_inplace wide_inplace = L"c";
   cat::wzstr_inplace<1u> wide_z_inplace = cat::make_wzstr_inplace<1u>(L"d");
   cat::wstr_vec wide_manual =
      cat::make_wstr_vec(arena.alloc, cat::wstr_view(L"e")).verify();
   $defer {
      wide_manual.free(arena.alloc);
   };
   cat::raii::wzstr_vec wide_managed =
      cat::raii::make_wzstr_vec(arena.alloc, cat::wstr_view(L"f")).verify();

   cat::wstr_vec wide_concatenated = cat::make_wstr_vec(
      arena.alloc, cat::wstr_view(L"a"), cat::wzstr_view(L"b"), wide_inplace,
      wide_z_inplace, wide_manual, wide_managed
   )
                                        .verify();
   $defer {
      wide_concatenated.free(arena.alloc);
   };
   cat::verify(wide_concatenated == L"abcdef");

   cat::raii::wzstr_vec wide_managed_concatenated = cat::raii::make_wzstr_vec(
      arena.alloc, cat::wstr_view(L"a"), cat::wzstr_view(L"b"), wide_inplace,
      wide_z_inplace, wide_manual, wide_managed
   )
                                                       .verify();
   cat::verify(wide_managed_concatenated.size() == 6u);
   cat::verify(
      wide_managed_concatenated.data()[wide_managed_concatenated.size()]
      == L'\0'
   );
   cat::verify(wide_managed_concatenated == L"abcdef");
}

$test(zstr_vec_mutation_preserves_terminator) {
   linear_arena arena;
   cat::zstr_vec string;
   $defer {
      string.free(arena.alloc);
   };

   cat::verify(string.size() == 0u);

   string.push_back(arena.alloc, 'a').verify();
   string.push_back(arena.alloc, 'b').verify();
   cat::verify(string.size() == 2u);
   cat::verify(string.data()[string.size()] == '\0');
   cat::verify(string == "ab");

   cat::verify(string.pop_back().verify() == 'b');
   cat::verify(string.size() == 1u);
   cat::verify(string.data()[string.size()] == '\0');

   string.erase(0u);
   cat::verify(string.size() == 0u);
   cat::verify(string.data()[string.size()] == '\0');

   string.append(arena.alloc, cat::str_view("xyz")).verify();
   string.erase(1u, 3u);
   cat::verify(string == "x");
   cat::verify(string.data()[string.size()] == '\0');

   string.clear();
   cat::verify(string.size() == 0u);
   cat::verify(string.data()[string.size()] == '\0');
}

$test(str_vec_clone_move_and_failure) {
   linear_arena arena;
   cat::str_vec source =
      cat::make_str_vec(arena.alloc, cat::str_view("copy")).verify();
   $defer {
      source.free(arena.alloc);
   };

   cat::str_vec cloned = source.clone(arena.alloc).verify();
   $defer {
      cloned.free(arena.alloc);
   };
   cat::verify(cloned == "copy");

   cat::str_vec moved = cat::move(cloned);
   $defer {
      moved.free(arena.alloc);
   };
   cat::verify(moved == "copy");
   cat::verify(cloned.data() == nullptr);

   cat::allocator_null null_alloc;
   cat::str_vec_big<> failed;
   $defer {
      failed.free(null_alloc);
   };
   cat::verify(failed.push_back(null_alloc, 'x').is_empty());
   cat::zstr_vec_big<> zfailed;
   cat::verify(zfailed.push_back(null_alloc, 'x').is_empty());

   cat::wstr_vec_big<> wide_failed;
   $defer {
      wide_failed.free(null_alloc);
   };
   cat::verify(wide_failed.push_back(null_alloc, L'x').is_empty());
   cat::wzstr_vec_big<> wzfailed;
   cat::verify(wzfailed.push_back(null_alloc, L'x').is_empty());
}

$test(raii_str_vec_lifecycle) {
   linear_arena arena;
   cat::raii::str_vec string =
      cat::raii::make_str_vec(arena.alloc, cat::str_view("ra")).verify();

   string.push_back('i').verify();
   string.append(cat::str_view("i")).verify();
   cat::verify(string == "raii");

   cat::raii::str_vec cloned = string.clone(arena.alloc).verify();
   cat::verify(cloned == "raii");

   cat::str_vec released = cat::move(cloned).release();
   $defer {
      released.free(arena.alloc);
   };
   cat::verify(released == "raii");

   string.clear();
   cat::verify(string.size() == 0u);
   string.free();
   cat::verify(string.data() == nullptr);

   cat::raii::wstr_vec wide_string =
      cat::raii::make_wstr_vec(arena.alloc, cat::wstr_view(L"ra")).verify();
   wide_string.push_back(L'i').verify();
   wide_string.append(cat::wstr_view(L"i")).verify();
   cat::verify(wide_string == L"raii");

   cat::raii::wstr_vec wide_cloned = wide_string.clone(arena.alloc).verify();
   cat::verify(wide_cloned == L"raii");

   cat::wstr_vec wide_released = cat::move(wide_cloned).release();
   $defer {
      wide_released.free(arena.alloc);
   };
   cat::verify(wide_released == L"raii");
}

$test(raii_zstr_vec_lifecycle) {
   linear_arena arena;
   cat::raii::zstr_vec string = cat::raii::make_zstr_vec(arena.alloc).verify();

   cat::verify(string.size() == 0u);
   cat::verify(string.data()[0u] == '\0');

   string.append(cat::str_view("hi")).verify();
   cat::verify(string.size() == 2u);
   cat::verify(string.data()[string.size()] == '\0');
   cat::verify(string == "hi");

   cat::raii::zstr_vec filled =
      cat::raii::make_zstr_vec_filled(arena.alloc, 4u, 'x').verify();
   cat::verify(filled.size() == 4u);
   cat::verify(filled.data()[filled.size()] == '\0');
   cat::verify(filled == "xxxx");

   filled.clear();
   cat::verify(filled.size() == 0u);
   cat::verify(filled.data()[filled.size()] == '\0');

   cat::raii::wzstr_vec wide_string =
      cat::raii::make_wzstr_vec(arena.alloc).verify();

   cat::verify(wide_string.size() == 0u);
   cat::verify(wide_string.data()[0u] == L'\0');

   wide_string.append(cat::wstr_view(L"hi")).verify();
   cat::verify(wide_string.size() == 2u);
   cat::verify(wide_string.data()[wide_string.size()] == L'\0');
   cat::verify(wide_string == L"hi");

   cat::raii::wzstr_vec wide_filled =
      cat::raii::make_wzstr_vec_filled(arena.alloc, 4u, L'x').verify();
   cat::verify(wide_filled.size() == 4u);
   cat::verify(wide_filled.data()[wide_filled.size()] == L'\0');
   cat::verify(wide_filled == L"xxxx");
}

$test(str_vec_collection) {
   static_assert(cat::is_random_access_collection<cat::str_vec>);
   static_assert(cat::is_random_access_collection<cat::zstr_vec>);
   static_assert(cat::is_random_access_collection<cat::wstr_vec>);
   static_assert(cat::is_random_access_collection<cat::wzstr_vec>);
   static_assert(cat::is_random_access_collection<cat::raii::str_vec<>>);
   static_assert(cat::is_random_access_collection<cat::raii::zstr_vec<>>);
   static_assert(cat::is_random_access_collection<cat::raii::wstr_vec<>>);
   static_assert(cat::is_random_access_collection<cat::raii::wzstr_vec<>>);

   linear_arena arena;
   cat::str_vec string =
      cat::make_str_vec(arena.alloc, cat::str_view("cat")).verify();
   $defer {
      string.free(arena.alloc);
   };

   cat::verify((string | cat::count()) == 3u);
   cat::verify(cat::read_at(string, 2u) == 't');

   cat::wstr_vec wide_string =
      cat::make_wstr_vec(arena.alloc, cat::wstr_view(L"cat")).verify();
   $defer {
      wide_string.free(arena.alloc);
   };

   cat::verify((wide_string | cat::count()) == 3u);
   cat::verify(cat::read_at(wide_string, 2u) == L't');
}

$test(str_vec_allocation_failure) {
   allocator_failing allocator;
   cat::str_vec_big<> text;
   cat::zstr_vec_big<> terminated;
   text.append(allocator, cat::str_view("libCat")).verify();
   terminated.append(allocator, cat::str_view("libCat")).verify();
   text.shrink_to_fit(allocator).verify();
   terminated.shrink_to_fit(allocator).verify();

   // Failing to grow keeps the characters, and the null terminator.
   allocator.fail_after(0u);
   cat::verify(!text.push_back(allocator, 'x').has_value());
   cat::verify(!text.append(allocator, cat::str_view("more")).has_value());
   cat::verify(!text.reserve(allocator, idx(text.capacity() + 1u)).has_value());
   cat::verify(!text.resize(allocator, idx(text.size() + 1u)).has_value());
   cat::verify(!text.clone(allocator).has_value());
   cat::verify(!terminated.push_back(allocator, 'x').has_value());
   cat::verify(
      !terminated.append(allocator, cat::str_view("more")).has_value()
   );
   cat::verify(!terminated.clone(allocator).has_value());
   allocator.never_fail();
   cat::verify(text == "libCat");
   cat::verify(terminated == "libCat");
   cat::verify(terminated.data()[terminated.size()] == '\0');

   text.free(allocator);
   terminated.free(allocator);
   cat::verify(allocator.live_allocations == 0u);

   {
      cat::raii::str_vec_big<allocator_failing> managed(allocator);
      managed.append(cat::str_view("managed")).verify();
      managed.shrink_to_fit().verify();
      allocator.fail_after(0u);
      cat::verify(!managed.clone().has_value());
      cat::verify(!managed.push_back('!').has_value());
      allocator.never_fail();
      cat::verify(managed == "managed");

      cat::raii::str_vec_big<> dynamic_copy =
         managed.clone(g_tests_alloc).verify();
      cat::verify(dynamic_copy == "managed");
      cat::verify(allocator.live_allocations == 1u);
   }

   // The destructor freed everything.
   cat::verify(allocator.live_allocations == 0u);
}

$test(str_vec_find) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(4_uki).verify();
   cat::allocator_linear linear = cat::make_allocator_linear(page);
   cat::allocator_dyn allocator = linear;

   cat::raii::str_vec<> string(allocator);
   cat::verify(string.append("a,bc,").has_value());
   cat::verify(string.find(',').value() == 1u);
   cat::verify(string.find(',', 2u).value() == 4u);
   cat::verify(string.find('z').is_empty());
   cat::verify(string.find("bc").value() == 2u);
   cat::verify(string.find("bc", 3u).is_empty());

   g_tests_alloc.free(page);
}

$test(str_vec_resize_uninit) {
   cat::zstr_vec string;
   string.resize_uninit(g_tests_alloc, 40u).verify();
   cat::verify(string.size() == 40u);
   cat::verify(string.data()[40u] == '\0');
   string.resize_uninit(g_tests_alloc, 3u).verify();
   cat::verify(string.data()[3u] == '\0');
   string.free(g_tests_alloc);

   cat::raii::zstr_vec<__typeof_unqual(g_tests_alloc)> managed(g_tests_alloc);
   managed.resize_uninit(50u).verify();
   cat::verify(managed.size() == 50u);
   cat::verify(managed.data()[50u] == '\0');
}
