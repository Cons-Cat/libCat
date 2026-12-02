#include <cat/allocator_linear>
#include <cat/allocator_null>
#include <cat/allocator_page>
#include <cat/array>
#include <cat/forward_list>
#include <cat/insert_iterators>
#include <cat/iterable>
#include <cat/list>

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

consteval auto
constexpr_list_func() -> int4 {
   cat::list<int> list;
   auto _ = list.push_back<cat::allocator_page>(pager, 1);
   auto _ = list.push_back<cat::allocator_page>(pager, 2);
   auto _ = list.push_front<cat::allocator_page>(pager, 3);
   list.reverse();
   int4 result = list.front() + list.back();
   list.free<cat::allocator_page>(pager);
   return result;
}

consteval auto
constexpr_forward_list_func() -> int4 {
   cat::forward_list<int> list;
   auto _ = list.push_front<cat::allocator_page>(pager, 1);
   auto _ = list.push_front<cat::allocator_page>(pager, 2);
   auto _ = list.emplace_front<cat::allocator_page>(pager, 3);
   int4 result = list.front();
   list.pop_front<cat::allocator_page>(pager);
   result += list.front();
   list.free<cat::allocator_page>(pager);
   return result;
}

}  // namespace

$test(list_constexpr_usage) {
   static_assert(constexpr_list_func() == 5);
   static_assert(constexpr_forward_list_func() == 5);
}

$test(manual_list_modifiers) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   int values[] = {2, 3, 3};
   int prefix[] = {0, 1};
   cat::list<int> list;
   list.assign(allocator_ref, 2u, 5).verify();
   cat::verify(list.size() == 2);
   cat::verify(list.front() == 5);
   cat::verify(list.back() == 5);

   list.assign_range(allocator_ref, cat::span<int const>(values, 3u)).verify();
   cat::verify(list.size() == 3);
   cat::verify(list.front() == 2);
   cat::verify(list.back() == 3);

   list.prepend_range(allocator_ref, cat::span<int const>(prefix, 2u)).verify();
   cat::verify(list.size() == 5);
   cat::verify(list.front() == 0);
   cat::verify(*(list.begin() + 3u) == 3);

   int suffix[] = {4, 4, 5};
   list.append_range(allocator_ref, cat::span<int const>(suffix, 3u)).verify();
   cat::verify(list.back() == 5);
   cat::verify(list.size() == 8);

   cat::verify(list.remove(allocator_ref, 4) == 2);
   cat::verify(list.size() == 6);
   cat::verify(list.remove_if(allocator_ref, [](int value) -> bool {
      return value == 0;
   }) == 1);
   cat::verify(list.front() == 1);

   cat::verify(list.unique_inplace(allocator_ref) == 1);
   cat::verify(list.size() == 4);
   list.reverse();
   cat::verify(list.front() == 5);
   cat::verify(list.back() == 1);

   list.resize(allocator_ref, 5u, 9).verify();
   cat::verify(list.size() == 5);
   cat::verify(list.back() == 9);
   list.resize(allocator_ref, 2u).verify();
   cat::verify(list.size() == 2);

   cat::list<int> clone = list.clone(allocator_ref).verify();
   cat::verify(clone.size() == list.size());
   cat::verify(clone.front() == list.front());

   clone.free(allocator_ref);
   list.free(allocator_ref);
}

$test(manual_forward_list_modifiers) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   cat::forward_list<int> list =
      cat::make_forward_list<int>(allocator_ref, 2, 3, 4).verify();
   cat::verify(list.size() == 3);
   cat::verify(list.front() == 2);

   cat::forward_list<int> clone = list.clone(allocator_ref).verify();
   cat::verify(clone.size() == 3);
   cat::verify(clone.front() == 2);
   cat::verify(*(clone.begin() + 1u) == 3);
   cat::verify(*(clone.begin() + 2u) == 4);

   list.clear();
   cat::verify(list.size() == 0);
   clone.free(allocator_ref);
   list.free(allocator_ref);
}

$test(list_reverse_inplace) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   cat::list<int> manual =
      cat::make_list<int>(allocator_ref, 1, 2, 3, 4).verify();
   manual | cat::reverse_inplace();
   cat::verify(manual.front() == 4);
   cat::verify(manual.back() == 1);
   manual.reverse();
   cat::verify(manual.front() == 1);
   cat::verify(manual.back() == 4);

   cat::raii::list managed =
      cat::raii::make_list<int>(allocator, 5, 6, 7).verify();
   managed | cat::reverse_inplace();
   cat::verify(managed.front() == 7);
   cat::verify(managed.back() == 5);
   managed.reverse();
   cat::verify(managed.front() == 5);
   cat::verify(managed.back() == 7);

   manual.free(allocator_ref);
}

$test(forward_list_reverse_inplace) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   cat::forward_list<int> manual =
      cat::make_forward_list<int>(allocator_ref, 1, 2, 3, 4).verify();
   manual | cat::reverse_inplace();
   auto manual_iterator = manual.begin();
   cat::verify(*manual_iterator == 4);
   cat::verify(*++manual_iterator == 3);
   cat::verify(*++manual_iterator == 2);
   cat::verify(*++manual_iterator == 1);
   manual.reverse();
   cat::verify(manual.front() == 1);

   cat::raii::forward_list managed =
      cat::raii::make_forward_list<int>(allocator, 5, 6, 7).verify();
   managed | cat::reverse_inplace();
   auto managed_iterator = managed.begin();
   cat::verify(*managed_iterator == 7);
   cat::verify(*++managed_iterator == 6);
   cat::verify(*++managed_iterator == 5);
   managed.reverse();
   cat::verify(managed.front() == 5);

   manual.free(allocator_ref);
}

$test(raii_list_modifiers_release) {
   linear_arena arena;
   auto& allocator = arena.alloc;

   cat::raii::list list = cat::raii::make_list<int>(allocator, 1, 2).verify();
   int tail[] = {2, 3, 3, 4};
   list.append_range(cat::span<int const>(tail, 4u)).verify();
   cat::verify(list.size() == 6);

   cat::verify(list.remove(2) == 2);
   cat::verify(list.unique_inplace() == 1);
   cat::verify(list.size() == 3);
   list.reverse();
   cat::verify(list.front() == 4);
   cat::verify(list.back() == 1);

   list.assign(3u, 7).verify();
   cat::verify(list.size() == 3);
   cat::verify(list.front() == 7);
   list.resize(5u, 8).verify();
   cat::verify(list.back() == 8);
   list.resize(2u).verify();
   cat::verify(list.size() == 2);

   cat::list<int> released = list.release();
   cat::verify(released.size() == 2);
   cat::verify(list.size() == 0);
   released.free(allocator);

   cat::raii::list freed_list =
      cat::raii::make_list<int>(allocator, 1, 2, 3).verify();
   freed_list.free();
   cat::verify(freed_list.size() == 0);
}

$test(list_iterable_range_modifiers) {
   linear_arena arena;
   cat::array<int, 2u> source{2, 3};
   cat::raii::list list = cat::raii::make_list<int>(arena.alloc, 1, 4).verify();

   list.prepend_range(source).verify();
   cat::verify(list.size() == 4u);
   cat::verify(*list.begin() == 2);
   cat::verify(*(list.begin() + 1u) == 3);
   cat::verify(*(list.begin() + 2u) == 1);

   auto forward = cat::raii::make_forward_list<int>(arena.alloc, 1, 4).verify();
   auto threes = cat::ref(source) | cat::filter([](int value) -> bool {
                    return value == 3;
                 });
   forward.append_range(threes).verify();
   cat::verify(forward.size() == 3u);
   cat::verify(*(forward.begin() + 2u) == 3);
}

$test(list_factories) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   auto allocator_ref = cat::allocator_ref<cat::allocator_linear>(allocator);

   cat::list manual_list = cat::make_list<int>(allocator_ref, 1, 2, 3).verify();
   cat::verify(manual_list.size() == 3);
   cat::verify(manual_list.front() == 1);
   cat::verify(manual_list.back() == 3);

   cat::list manual_fill =
      cat::make_list_filled<int>(allocator_ref, 3u, 6).verify();
   cat::verify(manual_fill.size() == 3);
   cat::verify(manual_fill.front() == 6);
   cat::verify(manual_fill.back() == 6);

   cat::forward_list manual_forward_list =
      cat::make_forward_list<int>(allocator_ref, 4, 5).verify();
   cat::verify(manual_forward_list.size() == 2);
   cat::verify(manual_forward_list.front() == 4);
   cat::verify(*(++manual_forward_list.begin()) == 5);

   cat::forward_list manual_forward_list_fill =
      cat::make_forward_list_filled<int>(allocator_ref, 2u, 9).verify();
   cat::verify(manual_forward_list_fill.size() == 2);
   cat::verify(manual_forward_list_fill.front() == 9);

   manual_forward_list_fill.free(allocator_ref);
   manual_forward_list.free(allocator_ref);
   manual_fill.free(allocator_ref);
   manual_list.free(allocator_ref);
}

$test(raii_list_maybe_niche) {
   static_assert(
      sizeof(cat::maybe<cat::raii::list<int4>>) == sizeof(cat::raii::list<int4>)
   );
   cat::maybe<cat::raii::list<int4>> empty_list;
   cat::verify(empty_list.is_empty());

   static_assert(
      sizeof(cat::scaredy_alloc<cat::raii::list<int4>>)
      == sizeof(cat::raii::list<int4>)
   );
   static_assert(
      sizeof(cat::scaredy_alloc<cat::raii::forward_list<int4>>)
      == sizeof(cat::raii::forward_list<int4>)
   );
   cat::scaredy_alloc<cat::raii::list<int4>> failed_list =
      cat::allocator_errors::bad_alloc;
   cat::verify(failed_list.is_empty());

   linear_arena arena;
   auto engaged = cat::raii::make_list<int4>(arena.alloc);
   cat::verify(engaged.has_value());
}

$test(list) {
   linear_arena arena;
   auto& allocator = arena.alloc;
   cat::allocator_dyn dynamic_allocator = g_tests_alloc;
   auto dynamic_ref = cat::allocator_ref<cat::allocator_dyn>(dynamic_allocator);

   cat::raii::list list_1 = cat::raii::make_list<int4>(allocator).verify();
   auto _ = list_1.push_front(3).verify();
   auto _ = list_1.push_front(2).verify();
   auto _ = list_1.push_front(1).verify();
   cat::verify(list_1.front() == 1);
   cat::verify(list_1.back() == 3);

   int i = 1;
   for (auto& node : list_1) {
      cat::verify(node == i);
      ++i;
   }

   list_1.pop_front();
   cat::verify(list_1.front() == 2);
   list_1.pop_back();
   cat::verify(list_1.back() == 2);

   cat::raii::list list_2 = cat::raii::make_list<int4>(allocator).verify();
   auto _ = list_2.push_front(0).verify();
   auto _ = list_2.push_back(4).verify();
   cat::verify(list_2.front() == 0);
   cat::verify(list_2.back() == 4);

   for (auto&& node : list_2) {
      auto _ = node;
      asm volatile("nop");
   }

   cat::raii::list<int4, cat::allocator_linear> list_3 =
      cat::raii::make_list<int4, cat::allocator_linear>(allocator).verify();
   auto _ = list_3.emplace_front(1).verify();
   auto _ = list_3.emplace_front(2).verify();
   auto _ = list_3.emplace_back(3).verify();
   cat::verify(list_3.front() == 2);
   cat::verify(list_3.back() == 3);
   cat::verify((*(++list_3.begin())) == 1);

   for (auto&& node : list_3) {
      auto _ = node;
      asm volatile("nop");
   }

   auto _ = list_1.emplace_front(0).verify();
   auto _ = list_1.cbegin();
   auto _ = list_1.cend();
   auto _ = list_1.rbegin();
   auto _ = list_1.rend();
   auto iter = list_1.crbegin();
   auto _ = list_1.crend();
   cat::verify(*iter == 2);
   ++iter;
   cat::verify(*iter == 0);

   list_1.pop_front();
   for (int i = 0; i < 10; ++i) {
      list_1.pop_front();
   }

   list_1.clear();
   list_2.clear();
   cat::verify(list_2.size() == 0);

   auto _ = list_1.push_front(3).verify();
   auto _ = list_1.push_front(2).verify();
   auto _ = list_1.push_front(1).verify();
   auto _ = list_1.push_front(0).verify();
   cat::raii::list list_5 = list_1.clone(allocator).verify();

   auto list_it_1 = list_1.begin();
   auto list_it_5 = list_5.begin();

   while (list_it_1 != list_1.end()) {
      cat::verify(*list_it_1 == *list_it_5);
      ++list_it_1;
      ++list_it_5;
   }

   list_1.clear();
   cat::verify(*(list_5.begin()) == 0);
   cat::verify(*(list_5.begin() + 1u) == 1);
   cat::verify(*(list_5.begin() + 2u) == 2);
   cat::verify(*(list_5.begin() + 3u) == 3);

   list_1.push_front(2).verify();
   list_1.push_front(1).verify();
   list_1.push_front(0).verify();
   cat::raii::list list_4 = cat::move(list_1);
   cat::verify(list_4.size() == 3);
   cat::verify(list_4.front() == 0);
   cat::verify(*(list_4.begin() + 1u) == 1);
   cat::verify(*(list_4.begin() + 2u) == 2);

   cat::raii::list list_init_1 =
      cat::raii::make_list<int, cat::allocator_dyn>(dynamic_ref, 1).verify();
   cat::verify(list_init_1.size() == 1);
   auto list_it = list_init_1.begin();
   cat::verify(*list_it == 1);

   cat::raii::list list_init_2 =
      cat::raii::make_list<int, cat::allocator_dyn>(dynamic_ref, 1, 2, 3)
         .verify();
   cat::verify(list_init_2.size() == 3);
   list_it = list_init_2.begin();
   cat::verify(*list_it == 1);
   cat::verify(*++list_it == 2);
   cat::verify(*++list_it == 3);

   cat::raii::list swap_left =
      cat::raii::make_list<int, cat::allocator_dyn>(dynamic_ref, 7, 8).verify();
   cat::raii::list swap_right =
      cat::raii::make_list<int, cat::allocator_dyn>(dynamic_ref, 9, 10, 11)
         .verify();
   cat::swap(swap_left, swap_right);
   cat::verify(swap_left.size() == 3);
   cat::verify(swap_left.front() == 9);
   cat::verify(swap_left.back() == 11);
   cat::verify(swap_right.size() == 2);
   cat::verify(swap_right.front() == 7);
   cat::verify(swap_right.back() == 8);

   cat::raii::list list_fill =
      cat::raii::make_list_filled<int, cat::allocator_dyn>(dynamic_ref, 4u, 1)
         .verify();
   cat::verify(list_fill.size() == 4);
   {
      auto it = list_fill.begin();
      for (idx i = 0; i < list_fill.size(); ++i) {
         cat::verify(*it == 1);
         ++it;
      }
   }

   cat::allocator_null null_alloc = cat::make_allocator_null();
   cat::raii::list null_list = cat::raii::make_list<int>(null_alloc).value();
   cat::verify(null_list.size() == 0);
   cat::verify(null_list.push_back(1).is_empty());
   cat::verify(null_list.push_front(1).is_empty());
   cat::verify(null_list.emplace_back(1).is_empty());
   cat::verify(null_list.emplace_front(1).is_empty());

   cat::raii::forward_list forward_list_1 =
      cat::raii::make_forward_list<int4, cat::allocator_dyn>(dynamic_ref)
         .verify();
   cat::verify(forward_list_1.size() == 0);
   auto _ = forward_list_1.push_front(0).verify();
   auto _ = forward_list_1.emplace_front(1).verify();
   cat::verify(forward_list_1.size() == 2);

   cat::verify(*forward_list_1.begin() == 1);
   cat::verify(*(forward_list_1.begin() + 1u) == 0);

   cat::raii::forward_list forward_list_fill =
      cat::raii::make_forward_list_filled<int, cat::allocator_dyn>(
         dynamic_ref, 4u, 1
      )
         .verify();
   cat::verify(forward_list_fill.size() == 4);
   {
      auto it = forward_list_fill.begin();
      for (idx i = 0; i < forward_list_fill.size(); ++i) {
         cat::verify(*it == 1);
         ++it;
      }
   }

   cat::raii::forward_list forward_list_2 =
      forward_list_1.clone(allocator).verify();
   auto forward_it_1 = forward_list_1.begin();
   auto forward_it_2 = forward_list_2.begin();

   cat::verify(forward_list_1.size() == 2);
   cat::verify(forward_list_2.size() == 2);
   for (idx i = 0; i < forward_list_2.size(); ++i) {
      cat::verify(*forward_it_1 == *forward_it_2);
      ++forward_it_1;
      ++forward_it_2;
   }

   forward_list_1.pop_front();

   cat::raii::list back_list = cat::raii::make_list<int4>(allocator).verify();
   auto back_iterator = cat::as_back_inserter(back_list);
   auto front_iterator = cat::as_front_inserter(back_list);
   back_iterator.insert(10).verify();
   cat::verify(back_list.front() == 10);

   front_iterator.insert(2).verify();
   cat::verify(back_list.front() == 2);
   cat::verify(back_list.back() == 10);
}

$test(list_iterable) {
   using flux_test_list = cat::raii::list<int, cat::allocator_musl>;
   using flux_test_forward_list =
      cat::raii::forward_list<int, cat::allocator_musl>;

   static_assert(cat::is_iterable<flux_test_list>);
   static_assert(cat::is_iterable<flux_test_forward_list>);
   static_assert(!cat::is_collection<flux_test_list>);
   static_assert(!cat::is_collection<flux_test_forward_list>);
   static_assert(cat::is_reverse_iterable<flux_test_list>);
   static_assert(!cat::is_reverse_iterable<flux_test_forward_list>);

   cat::allocator_dyn dynamic_allocator = g_tests_alloc;
   auto dynamic_ref = cat::allocator_ref<cat::allocator_dyn>(dynamic_allocator);
   auto list_values =
      cat::raii::make_list<int, cat::allocator_dyn>(dynamic_ref, 1, 2, 3, 4)
         .verify();
   cat::verify((list_values | cat::sum()) == 10);
   auto list_tail = cat::ref(list_values) | cat::reverse() | cat::take(2u);
   cat::verify(list_tail.sum() == 7);
   auto doubled_tail = cat::ref(list_values)
                       | cat::filter([](int value) -> bool {
                            return value > 1;
                         })
                       | cat::transform([](int value) -> int {
                            return value * 2;
                         });
   cat::verify(doubled_tail.sum() == 18);

   auto context = cat::iterate(list_values);
   int first_total = 0;
   auto first = context.run_while([&first_total](int value) -> bool {
      first_total += value;
      return first_total < 3;
   });
   cat::verify(first == cat::iteration_result::incomplete);
   cat::verify(first_total == 3);

   int rest_total = 0;
   auto rest = context.run_while([&rest_total](int value) -> bool {
      rest_total += value;
      return true;
   });
   cat::verify(rest == cat::iteration_result::complete);
   cat::verify(rest_total == 7);

   auto forward_list_values =
      cat::raii::make_forward_list<int, cat::allocator_dyn>(
         dynamic_ref, 4, 5, 6
      )
         .verify();
   cat::verify((forward_list_values | cat::sum()) == 15);
   auto shifted_edges = cat::ref(forward_list_values)
                        | cat::filter([](int value) -> bool {
                             return value != 5;
                          })
                        | cat::transform([](int value) -> int {
                             return value + 1;
                          });
   cat::verify(shifted_edges.sum() == 12);
}

static_assert(cat::is_nothrow_move_constructible<cat::list<int4>>);
static_assert(cat::is_nothrow_move_constructible<cat::forward_list<int4>>);

#if __has_feature(cxx_exceptions)
#include "../injected_failure.hpp"

namespace {
using allocator_type = __typeof_unqual(g_tests_alloc);
}  // namespace

// Freeing a list destroys each element exactly once.
$test(list_element_lifetimes) {
   fragile::live = 0;
   cat::list<fragile> list;
   for (int4 i = 0; i < 4; ++i) {
      cat::verify(
         list.emplace_back<allocator_type>(g_tests_alloc, i).has_value()
      );
   }
   list.pop_back<allocator_type>(g_tests_alloc);
   list.pop_front<allocator_type>(g_tests_alloc);
   cat::verify(fragile::live == 2);
   list.free<allocator_type>(g_tests_alloc);
   cat::verify(fragile::live == 0);
}

$test(list_throwing_insert) {
   fragile::live = 0;
   fragile const source(7);
   cat::list<fragile> list;
   cat::verify(
      list.push_back<allocator_type>(g_tests_alloc, source).has_value()
   );

   fragile::arm(1);
   cat::verify(throws_injected_failure([&] {
      auto _ = list.push_back<allocator_type>(g_tests_alloc, source);
   }));
   fragile::arm(1);
   cat::verify(throws_injected_failure([&] {
      auto _ = list.emplace_front<allocator_type>(g_tests_alloc, source);
   }));
   cat::verify(list.size() == 1u);
   cat::verify(fragile::live == 2);

   fragile::arm(1);
   cat::verify(throws_injected_failure([&] {
      auto _ = list.clone<allocator_type>(g_tests_alloc);
   }));
   cat::verify(fragile::live == 2);

   list.free<allocator_type>(g_tests_alloc);
   cat::verify(fragile::live == 1);
}

$test(forward_list_throwing_insert) {
   fragile::live = 0;
   fragile const source(7);
   cat::forward_list<fragile> list;
   cat::verify(
      list.push_front<allocator_type>(g_tests_alloc, source).has_value()
   );

   fragile::arm(1);
   cat::verify(throws_injected_failure([&] {
      auto _ = list.push_front<allocator_type>(g_tests_alloc, source);
   }));
   cat::verify(list.size() == 1u);
   cat::verify(fragile::live == 2);

   list.free<allocator_type>(g_tests_alloc);
   cat::verify(fragile::live == 1);
}
#endif

$test(list_iterator_range_is_complete) {
   linear_arena arena;
   auto allocator = cat::allocator_ref<cat::allocator_linear>(arena.alloc);
   cat::list<int> list = cat::make_list<int>(allocator, 1, 2, 3).verify();
   $defer {
      list.free(allocator);
   };

   // `[begin(), end())` includes the tail.
   int sum = 0;
   idx count = 0u;
   for (auto it = list.begin(); it != list.end(); ++it) {
      sum += *it;
      ++count;
   }
   cat::verify(count == 3u && sum == 6);
   cat::verify(*--list.end() == 3);

   cat::forward_list<int> forward =
      cat::make_forward_list<int>(allocator, 1, 2, 3).verify();
   count = 0u;
   for (auto it = forward.begin(); it != forward.end(); ++it) {
      ++count;
   }
   cat::verify(count == 3u);
   forward.free(allocator);
}

$test(list_clear_reuses_nodes) {
   linear_arena arena;
   auto allocator = cat::allocator_ref<cat::allocator_linear>(arena.alloc);
   cat::list<int> list = cat::make_list<int>(allocator, 1, 2, 3).verify();

   // `.clear()` keeps nodes, so pushing again does not allocate.
   idx const used = arena.alloc.bytes_used();
   list.clear();
   cat::verify(list.size() == 0u);
   list.push_back(allocator, 4).verify();
   list.push_back(allocator, 5).verify();
   list.push_back(allocator, 6).verify();
   cat::verify(arena.alloc.bytes_used() == used);
   cat::verify(list.front() == 4 && list.back() == 6);
   list.clear();
   list.free(allocator);

   cat::forward_list<int> forward =
      cat::make_forward_list<int>(allocator, 1, 2).verify();
   idx const forward_used = arena.alloc.bytes_used();
   forward.clear();
   forward.push_front(allocator, 3).verify();
   cat::verify(arena.alloc.bytes_used() == forward_used);
   cat::verify(forward.front() == 3 && forward.size() == 1u);
   forward.free(allocator);
}

$test(raii_list_clone_and_clear) {
   cat::allocator_dyn allocator(pager);
   cat::raii::list list = cat::raii::make_list<int>(allocator, 1, 2).verify();
   cat::raii::list cloned = list.clone().verify();
   cat::verify(cloned.size() == 2u && cloned.back() == 2);

   cat::raii::forward_list forward =
      cat::raii::make_forward_list<int>(allocator, 1, 2).verify();
   cat::raii::forward_list forward_cloned = forward.clone().verify();
   cat::verify(forward_cloned.size() == 2u);

   // `.clear()` keeps nodes, while `.free()` frees them.
   list.clear();
   cat::verify(list.size() == 0u);
   list.push_back(3).verify();
   cat::verify(list.front() == 3);
   list.free();
   cat::verify(list.size() == 0u);
}

$test(list_reverse_iteration) {
   linear_arena arena;
   auto allocator = cat::allocator_ref<cat::allocator_linear>(arena.alloc);
   cat::list<int> list = cat::make_list<int>(allocator, 1, 2, 3).verify();
   $defer {
      list.free(allocator);
   };

   // `[rbegin(), rend())` includes the head.
   cat::array<int, 3u> reversed{};
   idx count = 0u;
   for (auto it = list.rbegin(); it != list.rend(); ++it) {
      reversed[count] = *it;
      ++count;
   }
   cat::verify(count == 3u);
   cat::verify(reversed[0u] == 3 && reversed[1u] == 2 && reversed[2u] == 1);
}

namespace {

// Whether `values` holds exactly `count` elements, the `i`th equal to
// `value_at(i)`.
template <typename List, typename ValueAt>
auto
list_holds(List const& values, idx count, ValueAt&& value_at) -> bool {
   if (values.size() != count) {
      return false;
   }

   idx i;
   for (counted const& element : values) {
      if (element.value != value_at(i)) {
         return false;
      }

      ++i;
   }

   return i == count;
}

template <typename List>
void
fill_counted(List& values, allocator_failing& allocator, idx count) {
   values.free(allocator);
   for (idx i; i < count; ++i) {
      values.push_back(allocator, counted(int4(i))).verify();
   }
}

}  // namespace

$test(list_allocation_failure) {
   cat::allocator_null null_alloc;
   cat::list<counted> values;
   cat::verify(!values.push_back(null_alloc, counted(1)).has_value());
   cat::verify(!values.push_front(null_alloc, counted(1)).has_value());
   cat::verify(!values.emplace_back(null_alloc, 1).has_value());
   cat::verify(!values.emplace_front(null_alloc, 1).has_value());
   cat::verify(!values.resize(null_alloc, 1u).has_value());
   cat::verify(values.size() == 0u && counted::live == 0);

   // Failing to allocate a node leaves the elements intact.
   allocator_failing allocator;
   fill_counted(values, allocator, 10u);
   allocator.fail_after(0u);
   cat::verify(!values.push_back(allocator, counted(99)).has_value());
   cat::verify(!values.push_front(allocator, counted(99)).has_value());
   cat::verify(!values.emplace_back(allocator, 99).has_value());
   cat::verify(!values.emplace_front(allocator, 99).has_value());
   cat::verify(!values.clone(allocator).has_value());
   allocator.never_fail();
   cat::verify(list_holds(values, 10u, [](idx i) {
      return int4(i);
   }));
   cat::verify(counted::live == 10);
   values.free(allocator);
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(list_allocation_failure_sweeps) {
   allocator_failing allocator;
   cat::list<counted> values;
   fill_counted(values, allocator, 10u);
   auto original = [](idx i) {
      return int4(i);
   };

   // A failed clone frees the nodes it already copied.
   sweep_allocation_failures(
      allocator,
      [&] {
         cat::scaredy_alloc<cat::list<counted>> copy = values.clone(allocator);
         if (!copy.has_value()) {
            return false;
         }

         cat::verify(list_holds(copy.value(), 10u, original));
         copy.value().free(allocator);
         return true;
      },
      [&] {
         cat::verify(list_holds(values, 10u, original));
         cat::verify(allocator.live_allocations == 10u && counted::live == 10);
      }
   );

   {
      cat::array<counted, 20u> range;
      for (idx i; i < range.size(); ++i) {
         range[i].value = int4(100 + i.raw);
      }

      // A failed append keeps what it appended, in order.
      sweep_allocation_failures(
         allocator,
         [&] {
            return values.append_range(allocator, range).has_value();
         },
         [&] {
            idx const appended = idx(values.size() - 10u);
            cat::verify(appended < 20u);
            cat::verify(list_holds(values, values.size(), [&](idx i) {
               return i < 10u ? int4(i) : int4(90 + i.raw);
            }));
            cat::verify(
               allocator.live_allocations == values.size()
               && counted::live == iword(values.size() + 20u)
            );
            fill_counted(values, allocator, 10u);
         }
      );

      cat::verify(values.size() == 30u);

      // A failed prepend keeps what it prepended, in order, before the
      // original elements.
      fill_counted(values, allocator, 10u);
      sweep_allocation_failures(
         allocator,
         [&] {
            return values.prepend_range(allocator, range).has_value();
         },
         [&] {
            idx const prepended = idx(values.size() - 10u);
            cat::verify(list_holds(values, values.size(), [&](idx i) {
               return i < prepended ? int4(100 + i.raw)
                                    : int4((i - prepended).raw);
            }));
            fill_counted(values, allocator, 10u);
         }
      );

      cat::verify(list_holds(values, 30u, [](idx i) {
         return i < 20u ? int4(100 + i.raw) : int4((i - 20u).raw);
      }));
   }

   // A failed resize leaves the list unchanged.
   fill_counted(values, allocator, 10u);
   sweep_allocation_failures(
      allocator,
      [&] {
         return values.resize(allocator, 30u, counted(7)).has_value();
      },
      [&] {
         cat::verify(list_holds(values, 10u, original));
         cat::verify(allocator.live_allocations == 10u && counted::live == 10);
      }
   );

   cat::verify(list_holds(values, 30u, [](idx i) {
      return i < 10u ? int4(i) : 7_i4;
   }));

   values.free(allocator);
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(forward_list_allocation_failure_sweeps) {
   cat::allocator_null null_alloc;
   cat::forward_list<counted> values;
   cat::verify(!values.push_front(null_alloc, counted(1)).has_value());
   cat::verify(!values.emplace_front(null_alloc, 1).has_value());
   cat::verify(values.size() == 0u && counted::live == 0);

   allocator_failing allocator;
   auto refill = [&] {
      values.free(allocator);
      for (idx i = 10u; i > 0u;) {
         i = idx(i - 1u);
         values.push_front(allocator, counted(int4(i))).verify();
      }
   };
   auto original = [](idx i) {
      return int4(i);
   };

   refill();
   allocator.fail_after(0u);
   cat::verify(!values.push_front(allocator, counted(99)).has_value());
   cat::verify(!values.emplace_front(allocator, 99).has_value());
   allocator.never_fail();
   cat::verify(list_holds(values, 10u, original));

   sweep_allocation_failures(
      allocator,
      [&] {
         cat::scaredy_alloc<cat::forward_list<counted>> copy =
            values.clone(allocator);
         if (!copy.has_value()) {
            return false;
         }

         cat::verify(list_holds(copy.value(), 10u, original));
         copy.value().free(allocator);
         return true;
      },
      [&] {
         cat::verify(list_holds(values, 10u, original));
         cat::verify(allocator.live_allocations == 10u && counted::live == 10);
      }
   );

   {
      cat::array<counted, 20u> range;
      for (idx i; i < range.size(); ++i) {
         range[i].value = int4(100 + i.raw);
      }

      sweep_allocation_failures(
         allocator,
         [&] {
            return values.append_range(allocator, range).has_value();
         },
         [&] {
            cat::verify(values.size() < 30u);
            cat::verify(list_holds(values, values.size(), [](idx i) {
               return i < 10u ? int4(i) : int4(90 + i.raw);
            }));
            refill();
         }
      );

      cat::verify(values.size() == 30u);
   }

   values.free(allocator);
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(raii_list_allocation_failure) {
   allocator_failing allocator;
   {
      cat::raii::list<counted, allocator_failing> values(allocator);
      cat::raii::forward_list<counted, allocator_failing> forward(allocator);
      for (idx i; i < 10u; ++i) {
         values.push_back(counted(int4(i))).verify();
         forward.push_front(counted(int4(i))).verify();
      }

      // A failed clone leaks nothing.
      allocator.fail_after(3u);
      cat::verify(!values.clone().has_value());
      allocator.fail_after(3u);
      cat::verify(!forward.clone().has_value());
      allocator.never_fail();
      cat::verify(allocator.live_allocations == 20u && counted::live == 20);

      cat::raii::list<counted, allocator_failing> copy =
         values.clone().verify();
      cat::raii::list<counted> dynamic_copy =
         values.clone(g_tests_alloc).verify();
      cat::verify(copy.size() == 10u && dynamic_copy.size() == 10u);
      cat::verify(allocator.live_allocations == 30u);

      cat::list<counted> released = copy.release();
      released.free(allocator);
      cat::verify(allocator.live_allocations == 20u);
   }

   // The destructors freed everything.
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);

   allocator.fail_after(1u);
   cat::verify(!cat::raii::make_list<int, allocator_failing>(allocator, 1, 2, 3)
                   .has_value());
   allocator.fail_after(1u);
   cat::verify(
      !cat::raii::make_forward_list<int, allocator_failing>(allocator, 1, 2, 3)
          .has_value()
   );
   allocator.never_fail();
   cat::verify(allocator.live_allocations == 0u);
}

$test(list_const_iteration) {
   cat::list<int4> values;
   cat::forward_list<int4> forward;
   for (int4 i = 0; i < 4; ++i) {
      values.push_back(g_tests_alloc, i).verify();
      forward.push_front(g_tests_alloc, i).verify();
   }

   cat::list<int4> const& constant = values;
   cat::forward_list<int4> const& forward_constant = forward;
   static_assert(cat::is_same<decltype(*constant.begin()), int4 const&>);
   static_assert(cat::is_same<decltype(*constant.rbegin()), int4 const&>);
   static_assert(
      cat::is_same<decltype(*forward_constant.begin()), int4 const&>
   );

   int4 total = 0;
   for (int4 const& value : constant) {
      total += value;
   }

   int4 reverse_first = *constant.rbegin();
   for (int4 const& value : forward_constant) {
      total += value;
   }

   // A mutable iterator converts to a `const` one.
   cat::list<int4>::const_iterator const first = values.begin();
   cat::verify(total == 12 && reverse_first == 3 && *first == 0);

   values.free(g_tests_alloc);
   forward.free(g_tests_alloc);
}
