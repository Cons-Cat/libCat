#include <cat/allocator_linear>
#include <cat/allocator_null>
#include <cat/allocator_page>
#include <cat/map>
#include <cat/raii_map>
#include <cat/raii_set>
#include <cat/set>

#include "../allocator_failing.hpp"
#include "../unit_tests.hpp"

namespace {

int4 destructor_count = 0;

struct tracked {
   int4 value;
   bool live = true;

   tracked(int4 in_value) : value(in_value) {
   }

   tracked(tracked&& other) : value(other.value) {
      other.live = false;
   }

   // `.update()` requires this.
   auto
   operator=(tracked&& other) -> tracked& {
      value = other.value;
      other.live = false;
      return *this;
   }

   ~tracked() {
      if (live) {
         ++destructor_count;
      }
   }
};

// Every key collides, which exercises probing and overflow bits.
struct constant_hash {
   static constexpr auto
   operator()(int4) -> uint8 {
      return 0u;
   }
};

// Keys are equal when they are equal modulo 100.
struct modulo_hash {
   static constexpr auto
   operator()(int4 key) -> uint8 {
      return cat::hash(key % 100);
   }
};

struct modulo_equal {
   static constexpr auto
   operator()(int4 left, int4 right) -> bool {
      return left % 100 == right % 100;
   }
};

struct seeded_hash {
   uint8 seed = 0u;

   constexpr auto
   operator()(int4 key) const -> uint8 {
      return cat::hash(key, seed);
   }
};

struct throwing_destructor {
   ~throwing_destructor() noexcept(false) {
   }
};

// A group's destructor never throws, even if its entries' destructors may.
static_assert(cat::is_nothrow_destructible<cat::detail::map_group<int4, int4>>);
static_assert(
   cat::is_nothrow_destructible<cat::detail::map_group<int4, tracked>>
);
static_assert(cat::is_nothrow_destructible<
              cat::detail::map_group<int4, throwing_destructor>>);
static_assert(cat::is_nothrow_destructible<
              cat::detail::map_slot<int4, throwing_destructor>>);
static_assert(!cat::is_nothrow_destructible<throwing_destructor>);
static_assert(
   cat::is_nothrow_destructible<cat::raii::map_big<int4, throwing_destructor>>
);
static_assert(cat::is_nothrow_destructible<cat::raii::map_big<int4, tracked>>);

static_assert(
   cat::is_nothrow_destructible<cat::map_big<int4, throwing_destructor>>
);

struct throwing_move_hash {
   throwing_move_hash() = default;
   throwing_move_hash(throwing_move_hash const&) = default;

   throwing_move_hash(throwing_move_hash&&) noexcept(false) {
   }

   auto
   operator=(throwing_move_hash&&) noexcept(false) -> throwing_move_hash& {
      return *this;
   }

   static constexpr auto
   operator()(int4 key) -> uint8 {
      return cat::hash(key);
   }
};

// Moving a map may throw iff moving its `Hash` or `KeyEqual` may throw.
static_assert(cat::is_nothrow_move_constructible<cat::map_big<int4, int4>>);
static_assert(cat::is_nothrow_move_assignable<cat::map_big<int4, int4>>);
static_assert(cat::is_nothrow_move_constructible<cat::map_big<int4, tracked>>);
static_assert(
   cat::is_nothrow_move_constructible<cat::map_big<int4, int4, seeded_hash>>
);
static_assert(!cat::is_nothrow_move_constructible<
              cat::map_big<int4, int4, throwing_move_hash>>);
static_assert(!cat::is_nothrow_move_assignable<
              cat::map_big<int4, int4, throwing_move_hash>>);
static_assert(
   cat::is_nothrow_move_constructible<cat::raii::map_big<int4, int4>>
);
static_assert(cat::is_nothrow_move_assignable<cat::raii::map_big<int4, int4>>);

// Not trivially copyable, so groups of these use the user-provided move
// constructor.
struct nothrow_move {
   nothrow_move(nothrow_move&&) noexcept {
   }

   ~nothrow_move() {
   }
};

// A group's move constructor may throw iff its entries' may.
static_assert(cat::is_nothrow_move_constructible<
              cat::detail::map_group<int4, nothrow_move>>);
static_assert(
   !cat::is_nothrow_move_constructible<cat::detail::map_group<int4, tracked>>
);

consteval auto
map_consteval_insert_lookup() -> bool {
   cat::map_big<int4, int4> map;
   for (int4 i = 0; i < 100; ++i) {
      if (!map.insert<cat::allocator_page>(pager, i, i * 2).has_value()) {
         return false;
      }
   }
   bool const found = map[42].value() == 84 && !map[100].has_value();
   map.free<cat::allocator_page>(pager);
   return found;
}

}  // namespace

$test(map_insert_lookup) {
   cat::map_big<int4, int4> map;
   cat::verify(!map[0].has_value());
   cat::verify(!map.contains(0));

   // Enough entries to grow several times.
   constexpr int4 count = 5'000;
   for (int4 i = 0; i < count; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i * 3).has_value());
   }
   cat::verify(map.size() == count);

   for (int4 i = 0; i < count; ++i) {
      cat::verify(map[i].value() == i * 3);
      cat::verify(map.contains(i));
   }
   cat::verify(!map[count].has_value());
   cat::verify(!map[-1].has_value());

   // A key that is already present is not inserted again.
   cat::verify(!map.insert<cat::allocator_page>(pager, 7, 0).has_value());
   cat::verify(map[7].value() == 21);
   cat::verify(map.size() == count);

   // Lookups give a mutable reference.
   map[7].value() = 100;
   cat::verify(map[7].value() == 100);

   auto const& const_map = map;
   cat::verify(const_map[7].value() == 100);

   map.free<cat::allocator_page>(pager);
   cat::verify(map.size() == 0);
   cat::verify(!map[7].has_value());
}

$test(map_nontrivial_values) {
   destructor_count = 0;
   {
      cat::map_big<int4, tracked> map;
      for (int4 i = 0; i < 1'000; ++i) {
         cat::verify(
            map.insert<cat::allocator_page>(pager, i, tracked(i)).has_value()
         );
      }
      // Rehashing moves entries, which must not destroy their values.
      cat::verify(destructor_count == 0);
      cat::verify(map[500].value().value == 500);
      map.free<cat::allocator_page>(pager);
   }
   cat::verify(destructor_count == 1'000);
}

// `.insert()` only constructs a value from its arguments when it inserts one.
$test(map_insert_constructs_in_place) {
   destructor_count = 0;
   {
      cat::map_big<int4, tracked> map;
      int4 const key = 1;
      cat::verify(map.insert<cat::allocator_page>(pager, key, 10).has_value());
      cat::verify(!map.insert<cat::allocator_page>(pager, key, 20).has_value());
      cat::verify(destructor_count == 0);
      cat::verify(map[key].value().value == 10);

      cat::verify(
         map.update<cat::allocator_page>(pager, key, tracked(30)).has_value()
      );
      cat::verify(map[key].value().value == 30);
      map.free<cat::allocator_page>(pager);
   }
   cat::verify(destructor_count == 1);
}

$test(map_hash_and_key_equal) {
   // Groups, their size index and mask, the size, and the maximum load. The
   // default hash and equality take no space.
   static_assert(sizeof(cat::map_big<int4, int4>) == 56);

   cat::map_big<int4, int4, constant_hash> colliding;
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(
         colliding.insert<cat::allocator_page>(pager, i, i + 1).has_value()
      );
   }
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(colliding[i].value() == i + 1);
   }
   cat::verify(!colliding[1'000].has_value());
   colliding.free<cat::allocator_page>(pager);

   cat::map_big<int4, int4, modulo_hash, modulo_equal> modulo;
   cat::verify(modulo.insert<cat::allocator_page>(pager, 5, 1).has_value());
   cat::verify(!modulo.insert<cat::allocator_page>(pager, 105, 2).has_value());
   cat::verify(modulo[205].value() == 1);
   cat::verify(!modulo[6].has_value());
   modulo.free<cat::allocator_page>(pager);

   cat::map_big<int4, int4, seeded_hash> seeded(seeded_hash{12'345u});
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(seeded.insert<cat::allocator_page>(pager, i, -i).has_value());
   }
   cat::verify(seeded[99].value() == -99);
   seeded.free<cat::allocator_page>(pager);
}

$test(map_growth_matches_boost) {
   cat::map_big<int4, int4> map;
   cat::verify(map.capacity() == 0u);
   auto insert_until = [&](int4 count) {
      for (int4 i = int4(map.size()); i < count; ++i) {
         cat::verify(map.insert<cat::allocator_page>(pager, i, i).has_value());
      }
   };

   // Tables of up to 2 groups may be completely full.
   insert_until(1);
   cat::verify(map.capacity() == 29u);
   insert_until(29);
   cat::verify(map.capacity() == 29u);
   insert_until(30);
   cat::verify(map.capacity() == 59u);

   // Larger tables are loaded to at most 0.875.
   insert_until(51);
   cat::verify(map.capacity() == 59u);
   insert_until(52);
   cat::verify(map.capacity() == 119u);
   map.free<cat::allocator_page>(pager);
}

$test(map_remove) {
   cat::map_big<int4, int4> map;
   cat::verify(!map.remove(0).has_value());
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i * 2).has_value());
   }
   for (int4 i = 0; i < 1'000; i += 2) {
      cat::verify(map.remove(i).has_value());
   }
   cat::verify(map.size() == 500u);
   cat::verify(!map.remove(0).has_value());
   cat::verify(!map.remove(1'000).has_value());
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(map.contains(i) == (i % 2 == 1));
   }
   cat::verify(map[999].value() == 1'998);

   // Removed keys can be inserted again.
   for (int4 i = 0; i < 1'000; i += 2) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, -i).has_value());
   }
   cat::verify(map.size() == 1'000u);
   cat::verify(map[500].value() == -500);
   map.free<cat::allocator_page>(pager);

   destructor_count = 0;
   cat::map_big<int4, tracked> tracked_map;
   for (int4 i = 0; i < 10; ++i) {
      cat::verify(tracked_map.insert<cat::allocator_page>(pager, i, tracked(i))
                     .has_value());
   }
   cat::verify(tracked_map.remove(3).has_value());
   cat::verify(destructor_count == 1);
   tracked_map.free<cat::allocator_page>(pager);
   cat::verify(destructor_count == 10);
}

$test(map_remove_colliding) {
   // Every key collides, so entries sit past emptied slots, and every removal
   // lowers the maximum load.
   cat::map_big<int4, int4, constant_hash> map;
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i).has_value());
   }
   for (int4 i = 0; i < 100; i += 3) {
      cat::verify(map.remove(i).has_value());
   }
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.contains(i) == (i % 3 != 0));
   }

   // Repeatedly inserting and removing must keep working as anti-drift
   // lowers the maximum load and eventually forces a rehash.
   for (int4 i = 100; i < 1'100; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i).has_value());
      cat::verify(map.remove(i).has_value());
      cat::verify(!map.contains(i));
   }
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.contains(i) == (i % 3 != 0));
   }
   map.free<cat::allocator_page>(pager);
}

$test(map_update) {
   cat::map_big<int4, int4> map;
   // A missing key is inserted.
   cat::verify(map.update<cat::allocator_page>(pager, 1, 10).has_value());
   cat::verify(map[1].value() == 10);
   // A present key has its value replaced.
   cat::verify(map.update<cat::allocator_page>(pager, 1, 20).has_value());
   cat::verify(map[1].value() == 20);
   cat::verify(map.size() == 1u);

   // Updates grow the map like insertions.
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(map.update<cat::allocator_page>(pager, i, i).has_value());
   }
   for (int4 i = 0; i < 1'000; ++i) {
      cat::verify(map.update<cat::allocator_page>(pager, i, i + 1).has_value());
   }
   cat::verify(map.size() == 1'000u);
   cat::verify(map[999].value() == 1'000);
   map.cfree<cat::allocator_page>(pager);
   cat::verify(map.size() == 0u);
   cat::verify(map.capacity() == 0u);
   cat::verify(!map[1].has_value());
}

$test(map_reserve_rehash) {
   cat::map_big<int4, int4> map;
   // `reserve()` makes room without growing later.
   cat::verify(map.reserve<cat::allocator_page>(pager, 100u).has_value());
   cat::verify(map.capacity() == 119u);
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i).has_value());
   }
   cat::verify(map.capacity() == 119u);
   map.free<cat::allocator_page>(pager);

   for (int4 i = 0; i < 10; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i * 7).has_value());
   }
   cat::verify(map.reserve<cat::allocator_page>(pager, 1'000u).has_value());
   cat::verify(map.capacity() == 1'919u);

   // `rehash()` shrinks to the smallest capacity that holds every entry.
   cat::verify(map.rehash<cat::allocator_page>(pager, 0u).has_value());
   cat::verify(map.capacity() == 29u);
   cat::verify(map.size() == 10u);
   for (int4 i = 0; i < 10; ++i) {
      cat::verify(map[i].value() == i * 7);
   }

   // An empty map's storage is freed.
   for (int4 i = 0; i < 10; ++i) {
      cat::verify(map.remove(i).has_value());
   }
   cat::verify(map.rehash<cat::allocator_page>(pager, 0u).has_value());
   cat::verify(map.capacity() == 0u);
   cat::verify(!map[0].has_value());
   cat::verify(map.insert<cat::allocator_page>(pager, 1, 1).has_value());
   cat::verify(map.capacity() == 29u);
   map.free<cat::allocator_page>(pager);
}

$test(map_consteval) {
   static_assert(map_consteval_insert_lookup());
}

namespace {

auto
dyn_map_insert(cat::dyn_map<int4, int4> map, int4 key) -> bool {
   return map.insert(pager, key, key * 2).has_value();
}

auto
map_view_sum(cat::map_view<int4, int4 const> view, int4 count) -> int4 {
   int4 sum = 0;
   for (int4 i = 0; i < count; ++i) {
      sum += view[i].value_or(0);
   }
   return sum;
}

}  // namespace

namespace {

template <typename Map>
concept can_change_keys = requires(Map map) {
                             map.insert(pager, 5, 5);
                             map.update(pager, 5, 5);
                             map.remove(5);
                          };

// Drive every `dyn_map` operation on a `Map` through type erasure, and check
// that the erased map agrees with the concrete one.
template <typename Map>
void
verify_dyn_map() {
   Map map;
   cat::dyn_map<int4, int4> dyn = map;
   cat::verify(dyn.size() == 0u);
   cat::verify(!dyn.contains(0));
   cat::verify(!dyn[0].has_value());
   cat::verify(!dyn.remove(0).has_value());

   // Grow past every inline capacity under test, several times over. The
   // earliest entry must survive each reallocation.
   constexpr int4 count = 300;
   for (int4 i = 0; i < count; ++i) {
      cat::verify(dyn.insert(pager, i, i * 2).has_value());
      cat::verify(dyn.size() == i + 1);
      cat::verify(dyn[i].value() == i * 2);
      cat::verify(dyn[0].value() == 0);
   }
   cat::verify(map.size() == dyn.size());

   // Duplicates are rejected and keep their value.
   cat::verify(!dyn.insert(pager, 7, -1).has_value());
   cat::verify(dyn[7].value() == 14);

   // `update()` replaces present keys and inserts missing ones.
   cat::verify(dyn.update(pager, 7, -7).has_value());
   cat::verify(dyn.update(pager, count, -count).has_value());
   cat::verify(dyn.size() == count + 1);
   cat::verify(map[7].value() == -7);
   cat::verify(map[count].value() == -count);

   // Lookups give a mutable reference into the concrete map.
   dyn[8].value() = 80;
   cat::verify(map[8].value() == 80);

   // Writes through the concrete map are seen through the `dyn_map`.
   cat::verify(
      map.template insert<cat::allocator_page>(pager, -1, 1).has_value()
   );
   cat::verify(dyn.contains(-1));
   cat::verify(dyn.remove(-1).has_value());

   // Remove every even key, then shrink back down to only odd keys.
   for (int4 i = 0; i <= count; i += 2) {
      cat::verify(dyn.remove(i).has_value());
      cat::verify(!dyn.remove(i).has_value());
   }
   cat::verify(dyn.size() == count / 2);
   for (int4 i = 0; i <= count; ++i) {
      cat::verify(dyn.contains(i) == (i % 2 == 1));
      cat::verify(map.contains(i) == dyn.contains(i));
   }

   // Removed keys can be inserted again.
   for (int4 i = 0; i <= count; i += 2) {
      cat::verify(dyn.insert(pager, i, i).has_value());
   }
   cat::verify(dyn.size() == count + 1);
   cat::verify(dyn[count].value() == count);

   map.template free<cat::allocator_page>(pager);
   cat::verify(dyn.size() == 0u);
   cat::verify(!dyn.contains(1));
}

// A minimal map that is not a `basic_map`, to show that `dyn_map` erases the
// kind of map and not only its configuration.
struct assoc_array {
   cat::array<int4, 8u> keys;
   cat::array<int4, 8u> values;
   idx count = 0u;

   auto
   find(int4 key) const -> cat::maybe<idx> {
      for (idx i = 0u; i < count; ++i) {
         if (keys[i] == key) {
            return i;
         }
      }
      return cat::nullopt;
   }

   auto
   operator[](int4 key) [[clang::lifetimebound]] -> cat::maybe<int4&> {
      cat::maybe<idx> const i = find(key);
      if (!i.has_value()) {
         return cat::nullopt;
      }
      return values[i.value()];
   }

   auto
   operator[](int4 key) const [[clang::lifetimebound]]
   -> cat::maybe<int4 const&> {
      cat::maybe<idx> const i = find(key);
      if (!i.has_value()) {
         return cat::nullopt;
      }
      return values[i.value()];
   }

   auto
   insert(cat::allocator_dyn, int4 key, int4 value) -> cat::maybe<void> {
      if (find(key).has_value() || count == 8u) {
         return cat::nullopt;
      }
      keys[count] = key;
      values[count] = value;
      ++count;
      return cat::monostate;
   }

   auto
   update(cat::allocator_dyn allocator, int4 key, int4 value)
      -> cat::scaredy_alloc<void> {
      if (cat::maybe<int4&> found = (*this)[key]; found.has_value()) {
         found.value() = value;
         return cat::monostate;
      }

      // The key is absent here, so this only fails when the array is full.
      if (insert(allocator, key, value).is_empty()) {
         return cat::allocator_errors::bad_alloc;
      }
      return cat::monostate;
   }

   auto
   remove(int4 key) -> cat::maybe<void> {
      cat::maybe<idx> const i = find(key);
      if (!i.has_value()) {
         return cat::nullopt;
      }
      count = idx(count - 1u);
      keys[i.value()] = keys[count];
      values[i.value()] = values[count];
      return cat::monostate;
   }

   auto
   contains(int4 key) const -> bool {
      return find(key).has_value();
   }

   auto
   size() const -> idx {
      return count;
   }
};

}  // namespace

$test(dyn_map_and_view) {
   // Maps with different `map_flags` bind to the same `dyn_map`.
   cat::map<int4, int4> small;
   cat::map_big<int4, int4> big;
   static_assert(!cat::is_same<decltype(small), decltype(big)>);
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(dyn_map_insert(small, i));
      cat::verify(dyn_map_insert(big, i));
   }
   cat::verify(!dyn_map_insert(small, 0));
   cat::verify(small[99].value() == 198);
   cat::verify(map_view_sum(small, 100) == map_view_sum(big, 100));
   big.free<cat::allocator_page>(pager);
   small.free<cat::allocator_page>(pager);
}

$test(map_view) {
   cat::map_big<int4, int4> map;
   cat::map_view<int4, int4> view = map;
   cat::verify(view.size() == 0u);
   cat::verify(!view.contains(0));
   cat::verify(!view[0].has_value());

   // A view sees insertions made after it was created, including growth.
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.insert<cat::allocator_page>(pager, i, i).has_value());
   }
   cat::verify(view.size() == 100u);
   cat::verify(view.contains(5));
   cat::verify(!view.contains(100));

   // A mutable view mutates values but not keys.
   view[5].value() = -1;
   cat::verify(map[5].value() == -1);
   static_assert(!can_change_keys<cat::map_view<int4, int4>>);
   static_assert(can_change_keys<cat::dyn_map<int4, int4>>);

   // A `const` map only gives a `const` view.
   auto const& const_map = map;
   cat::map_view<int4, int4 const> const_view = const_map;
   cat::verify(const_view[5].value() == -1);
   static_assert(
      cat::is_same<decltype(const_view[5]), cat::maybe<int4 const&>>
   );
   static_assert(
      !cat::is_convertible<decltype(const_map), cat::map_view<int4, int4>>
   );

   // A mutable map also gives a `const` view.
   cat::map_view<int4, int4 const> also_const = map;
   cat::verify(also_const[6].value() == 6);

   map.free<cat::allocator_page>(pager);
   cat::verify(view.size() == 0u);
   cat::verify(!const_view.contains(5));
}

$test(map_view_configurations) {
   // Every kind and configuration of map is viewed through one type.
   cat::map<int4, int4> small;
   cat::map_small<int4, int4, 1u> tiny;
   cat::map_big<int4, int4, constant_hash> colliding;
   cat::map<int4, int4, modulo_hash, modulo_equal> modulo;
   assoc_array array;
   for (int4 i = 0; i < 8; ++i) {
      cat::verify(small.insert<cat::allocator_page>(pager, i, i).has_value());
      cat::verify(tiny.insert<cat::allocator_page>(pager, i, i).has_value());
      cat::verify(
         colliding.insert<cat::allocator_page>(pager, i, i).has_value()
      );
      cat::verify(modulo.insert<cat::allocator_page>(pager, i, i).has_value());
      cat::verify(array.insert(pager, i, i).has_value());
   }
   for (cat::map_view<int4, int4 const> view :
        {cat::map_view<int4, int4 const>(small),
         cat::map_view<int4, int4 const>(tiny),
         cat::map_view<int4, int4 const>(colliding),
         cat::map_view<int4, int4 const>(modulo),
         cat::map_view<int4, int4 const>(array)}) {
      cat::verify(view.size() == 8u);
      cat::verify(map_view_sum(view, 8) == 28);
      cat::verify(!view.contains(8));
   }
   // Key equality is respected through the view.
   cat::verify(cat::map_view<int4, int4 const>(modulo)[107].value() == 7);

   small.free<cat::allocator_page>(pager);
   tiny.free<cat::allocator_page>(pager);
   colliding.free<cat::allocator_page>(pager);
   modulo.free<cat::allocator_page>(pager);
}

$test(map_view_from_dyn_map) {
   cat::map<int4, int4> map;
   cat::dyn_map<int4, int4> dyn = map;
   cat::verify(dyn.insert(pager, 1, 10).has_value());

   // A `dyn_map` narrows into a `map_view` of the same map, not of itself.
   // Viewing a temporary `dyn_map` is only sound because of this.
   cat::map_view<int4, int4> view = cat::dyn_map<int4, int4>(map);
   cat::verify(view.size() == 1u);
   view[1].value() = 11;
   cat::verify(map[1].value() == 11);

   // `const` views narrow from `dyn_map`s and mutable views alike.
   cat::map_view<int4, int4 const> const_view = cat::dyn_map<int4, int4>(map);
   cat::verify(const_view[1].value() == 11);
   cat::verify(const_view.size() == 1u);
   cat::map_view<int4, int4 const> from_view = view;
   cat::verify(from_view[1].value() == 11);
   static_assert(!cat::is_convertible<
                 cat::map_view<int4, int4 const>, cat::map_view<int4, int4>>);

   // Views are two pointers, like `dyn_map`.
   static_assert(sizeof(cat::map_view<int4, int4>) == 2u * sizeof(void*));
   static_assert(sizeof(cat::map_view<int4, int4 const>) == 2u * sizeof(void*));
   static_assert(cat::is_trivially_copyable<cat::map_view<int4, int4>>);
   map.free<cat::allocator_page>(pager);
}

$test(dyn_map_configurations) {
   // `inline_storage` is not implemented yet, so these only differ by type.
   // `dyn_map` must still treat all of them alike.
   static_assert(
      cat::map<int4, int4>::flags.container.inline_storage_count == 4u
   );
   static_assert(
      cat::map_small<int4, int4, 64u>::flags.container.inline_storage_count
      == 64u
   );
   static_assert(!cat::is_same<cat::map<int4, int4>, cat::map_big<int4, int4>>);

   verify_dyn_map<cat::map<int4, int4>>();
   verify_dyn_map<cat::map_small<int4, int4, 1u>>();
   verify_dyn_map<cat::map_small<int4, int4, 64u>>();
   verify_dyn_map<cat::map_big<int4, int4>>();
   verify_dyn_map<cat::map_big<int4, int4, constant_hash>>();
   verify_dyn_map<cat::map<int4, int4, seeded_hash>>();
}

$test(dyn_map_key_equal) {
   cat::map<int4, int4, modulo_hash, modulo_equal> map;
   cat::dyn_map<int4, int4> dyn = map;
   cat::verify(dyn.insert(pager, 5, 1).has_value());
   cat::verify(!dyn.insert(pager, 105, 2).has_value());
   cat::verify(dyn[205].value() == 1);
   cat::verify(dyn.update(pager, 305, 3).has_value());
   cat::verify(dyn.size() == 1u);
   cat::verify(map[5].value() == 3);
   cat::verify(dyn.remove(405).has_value());
   cat::verify(!dyn.contains(5));
   map.free<cat::allocator_page>(pager);
}

$test(dyn_map_nontrivial_values) {
   destructor_count = 0;
   cat::map_small<int4, tracked, 2u> map;
   cat::dyn_map<int4, tracked> dyn = map;
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(dyn.insert(pager, i, tracked(i)).has_value());
   }
   // Moving values through the vtable and growing destroy nothing.
   cat::verify(destructor_count == 0);
   cat::verify(dyn[50].value().value == 50);

   // A rejected insertion destroys only its argument.
   cat::verify(!dyn.insert(pager, 0, tracked(-1)).has_value());
   cat::verify(destructor_count == 1);

   cat::verify(dyn.update(pager, 0, tracked(-1)).has_value());
   cat::verify(dyn[0].value().value == -1);
   // Assigning the new value destroys nothing.
   cat::verify(destructor_count == 1);
   cat::verify(dyn.remove(1).has_value());
   cat::verify(destructor_count == 2);

   map.free<cat::allocator_page>(pager);
   cat::verify(destructor_count == 101);
}

$test(dyn_map_allocation_failure) {
   cat::span<cat::byte> page = pager.alloc_multi<cat::byte>(4_uki).verify();
   cat::allocator_linear arena = cat::make_allocator_linear(page);

   cat::map<int4, int4> map;
   cat::dyn_map<int4, int4> dyn = map;
   int4 inserted = 0;
   while (dyn.insert(arena, inserted, inserted).has_value()) {
      ++inserted;
      cat::verify(inserted < 10'000);
   }

   // A failed insertion leaves the map unchanged.
   cat::verify(inserted > 0);
   cat::verify(dyn.size() == inserted);
   cat::verify(!dyn.contains(inserted));
   for (int4 i = 0; i < inserted; ++i) {
      cat::verify(dyn[i].value() == i);
   }

   // Updating present keys never allocates, so it still succeeds.
   cat::verify(dyn.update(arena, 0, -1).has_value());
   cat::verify(dyn[0].value() == -1);
   cat::verify(!dyn.update(arena, inserted, 0).has_value());
   cat::verify(dyn.size() == inserted);

   pager.free(page);
}

$test(dyn_map_handle) {
   // A `dyn_map` is two pointers, the map and its vtable, so it is passed in
   // registers.
   static_assert(sizeof(cat::dyn_map<int4, int4>) == 2u * sizeof(void*));
   static_assert(cat::is_trivially_copyable<cat::dyn_map<int4, int4>>);

   // Only mutable lvalue maps of the same `Key` and `T` bind.
   using map_type = cat::map<int4, int4>;
   static_assert(cat::is_convertible<map_type&, cat::dyn_map<int4, int4>>);
   static_assert(
      !cat::is_convertible<map_type const&, cat::dyn_map<int4, int4>>
   );
   static_assert(!cat::is_convertible<map_type&&, cat::dyn_map<int4, int4>>);

   map_type first;
   map_type second;
   cat::dyn_map<int4, int4> dyn = first;

   // Copies refer to the same map.
   cat::dyn_map<int4, int4> copy = dyn;
   cat::verify(copy.insert(pager, 1, 1).has_value());
   cat::verify(dyn.contains(1));
   cat::verify(first.contains(1));

   // Assignment rebinds to another map.
   dyn = cat::dyn_map<int4, int4>(second);
   cat::verify(!dyn.contains(1));
   cat::verify(dyn.insert(pager, 2, 2).has_value());
   cat::verify(!first.contains(2));
   cat::verify(second.contains(2));
   cat::verify(copy.size() == 1u);

   first.free<cat::allocator_page>(pager);
   second.free<cat::allocator_page>(pager);
}

$test(dyn_map_other_map_kinds) {
   assoc_array array;
   cat::map_big<int4, int4> hash;
   for (cat::dyn_map<int4, int4> dyn :
        {cat::dyn_map<int4, int4>(array), cat::dyn_map<int4, int4>(hash)}) {
      for (int4 i = 0; i < 8; ++i) {
         cat::verify(dyn.insert(pager, i, i * i).has_value());
      }
      cat::verify(dyn.update(pager, 3, -3).has_value());
      cat::verify(dyn.remove(4).has_value());
      cat::verify(dyn.size() == 7u);
      cat::verify(dyn[3].value() == -3);
      cat::verify(dyn[7].value() == 49);
      cat::verify(!dyn.contains(4));
   }
   // The array is full, so it rejects a new key, unlike the hash map.
   cat::verify(cat::dyn_map<int4, int4>(array).insert(pager, 4, 0).has_value());
   cat::verify(
      !cat::dyn_map<int4, int4>(array).insert(pager, 9, 0).has_value()
   );
   cat::verify(cat::dyn_map<int4, int4>(hash).insert(pager, 9, 0).has_value());
   hash.free<cat::allocator_page>(pager);
}

namespace {

// A value that can be moved, but not move-assigned.
struct unassignable {
   int4 value;

   unassignable(int4 in_value) : value(in_value) {
   }

   unassignable(unassignable&&) = default;
   auto
   operator=(unassignable&&) -> unassignable& = delete;
};

template <typename Map>
concept can_update = requires(Map map) { map.update(pager, 0, 0); };

}  // namespace

$test(dyn_map_unassignable_values) {
   // Binding a map does not require that values are move-assignable, only
   // calling `.update()` does.
   cat::map<int4, unassignable> map;
   cat::dyn_map<int4, unassignable> dyn = map;
   static_assert(!can_update<cat::dyn_map<int4, unassignable>>);
   static_assert(can_update<cat::dyn_map<int4, int4>>);
   for (int4 i = 0; i < 50; ++i) {
      cat::verify(dyn.insert(pager, i, unassignable(i)).has_value());
   }
   cat::verify(dyn[49].value().value == 49);
   cat::verify(dyn.remove(49).has_value());
   cat::verify(dyn.size() == 49u);
   cat::map_view<int4, unassignable const> view = dyn;
   cat::verify(view[48].value().value == 48);
   map.free<cat::allocator_page>(pager);
}

namespace {

// Insert through a `map_ref` with static allocator dispatch.
auto
map_ref_fill(cat::map_ref<int4, int4> map, int4 count) -> bool {
   for (int4 i = 0; i < count; ++i) {
      if (!map.insert<cat::allocator_page>(pager, i, i * 3).has_value()) {
         return false;
      }
   }
   return true;
}

auto
map_ref_view(cat::map_ref<int4, int4> map) -> cat::map_view<int4, int4> {
   return map;
}

consteval auto
map_ref_consteval() -> bool {
   cat::map<int4, int4> map;
   cat::map_ref<int4, int4> ref = map;
   for (int4 i = 0; i < 50; ++i) {
      if (!ref.insert<cat::allocator_page>(pager, i, i).has_value()) {
         return false;
      }
   }
   bool const found = ref[49].value() == 49 && map.size() == 50u;
   ref.free<cat::allocator_page>(pager);
   return found;
}

}  // namespace

$test(map_ref) {
   // Maps of every `map_flags` bind to the same `map_ref`.
   cat::map<int4, int4> small;
   cat::map_small<int4, int4, 1u> tiny;
   cat::map_big<int4, int4> big;
   cat::verify(map_ref_fill(small, 300));
   cat::verify(map_ref_fill(tiny, 300));
   cat::verify(map_ref_fill(big, 300));
   cat::verify(small[299].value() == 897);
   cat::verify(tiny.size() == 300u);

   // A `map_ref` is a single pointer, unlike `dyn_map`.
   static_assert(sizeof(cat::map_ref<int4, int4>) == sizeof(void*));
   static_assert(cat::is_trivially_copyable<cat::map_ref<int4, int4>>);

   // Only mutable lvalue maps with the same hash, key equality, and storage
   // bind.
   using ref_type = cat::map_ref<int4, int4>;
   static_assert(cat::is_convertible<cat::map<int4, int4>&, ref_type>);
   static_assert(!cat::is_convertible<cat::map<int4, int4> const&, ref_type>);
   static_assert(!cat::is_convertible<cat::map<int4, int4>&&, ref_type>);
   static_assert(
      !cat::is_convertible<cat::map<int4, int4, constant_hash>&, ref_type>
   );
   static_assert(cat::is_convertible<
                 cat::map<int4, int4, constant_hash>&,
                 cat::map_ref<int4, int4, constant_hash>>);

   // Every operation of `basic_map` works through it.
   cat::map_ref<int4, int4> ref = small;
   cat::verify(!ref.insert(pager, 0, 0).has_value());
   cat::verify(ref.update(pager, 0, -1).has_value());
   cat::verify(small[0].value() == -1);
   ref[1].value() = -2;
   cat::verify(small[1].value() == -2);
   cat::verify(ref.remove(2).has_value());
   cat::verify(!ref.contains(2));
   cat::verify(ref.size() == 299u);
   cat::verify(ref.reserve<cat::allocator_page>(pager, 1'000u).has_value());
   cat::verify(ref.capacity() == small.capacity());
   cat::verify(ref.capacity() >= 1'000u);
   cat::verify(ref.rehash(pager, 0u).has_value());
   cat::verify(ref.capacity() == 479u);
   cat::verify(ref[299].value() == 897);

   // Copies refer to the same map.
   cat::map_ref<int4, int4> copy = ref;
   cat::verify(copy.insert(pager, 1'000, 1).has_value());
   cat::verify(small.contains(1'000));

   ref.cfree(pager);
   cat::verify(small.size() == 0u);
   cat::verify(small.capacity() == 0u);
   cat::map_ref<int4, int4>(tiny).free<cat::allocator_page>(pager);
   cat::map_ref<int4, int4>(big).free<cat::allocator_page>(pager);
   cat::verify(tiny.size() == 0u);
}

$test(map_ref_conversions) {
   cat::map<int4, int4> map;
   cat::verify(map.insert<cat::allocator_page>(pager, 1, 1).has_value());

   // Views and `dyn_map`s bind the referenced map, so they outlive the
   // `map_ref` they were made from.
   cat::map_view<int4, int4> view = map_ref_view(map);
   cat::dyn_map<int4, int4> dyn = cat::map_ref<int4, int4>(map);
   cat::map_view<int4, int4 const> const_view = cat::map_ref<int4, int4>(map);
   view[1].value() = 2;
   cat::verify(dyn.insert(pager, 2, 2).has_value());
   cat::verify(const_view[1].value() == 2);
   cat::verify(const_view.size() == 2u);
   cat::verify(map[2].value() == 2);

   map.free<cat::allocator_page>(pager);
}

$test(map_ref_consteval) {
   static_assert(map_ref_consteval());
}

$test(map_moved_from_is_reusable) {
   cat::map_big<int4, int4> source;
   cat::verify(source.insert<cat::allocator_page>(pager, 1, 2).has_value());

   cat::map_big<int4, int4> moved = cat::move(source);
   cat::verify(source.size() == 0u && !source.contains(1));
   cat::verify(source.insert<cat::allocator_page>(pager, 3, 4).has_value());
   cat::verify(source[3].value() == 4);

   moved.free<cat::allocator_page>(pager);
   moved = cat::move(source);
   cat::verify(moved[3].value() == 4 && source.size() == 0u);
   moved.free<cat::allocator_page>(pager);
}

$test(raii_map_move_assign) {
   cat::allocator_dyn allocator(pager);
   cat::raii::map_big<int4, int4> left(allocator);
   cat::raii::map_big<int4, int4> right(allocator);
   cat::verify(left.insert(1, 1).has_value());
   cat::verify(right.insert(2, 2).has_value());

   left = cat::move(right);
   cat::verify(!left.contains(1) && left[2].value() == 2);
   cat::verify(right.insert(3, 3).has_value());
}

#ifdef __cpp_exceptions
#include "../injected_failure.hpp"

namespace {
using allocator_type = __typeof_unqual(g_tests_alloc);
}  // namespace

// If moving entries throws while a `map` grows, the `map` is cleared and
// leaks nothing.
$test(map_throwing_rehash) {
   for (iword failure = 1; failure <= 64; failure += 3) {
      fragile::live = 0;
      cat::map_big<int4, fragile> map;
      for (int4 i = 0; i < 20; ++i) {
         cat::verify(
            map.insert<allocator_type>(g_tests_alloc, i, fragile(i)).has_value()
         );
      }

      fragile::arm(failure);
      throws_injected_failure([&] {
         for (int4 i = 20; i < 200; ++i) {
            auto _ = map.insert<allocator_type>(g_tests_alloc, i, fragile(i));
         }
      });
      fragile::disarm();
      cat::verify(fragile::live == iword(map.size()));

      map.free<allocator_type>(g_tests_alloc);
      cat::verify(fragile::live == 0);
   }
}
#endif

$test(make_map) {
   cat::map<int4, int4> empty = cat::make_map<int4, int4>();
   cat::verify(empty.size() == 0u && empty.capacity() == 0u);

   // A duplicate key keeps its first value.
   cat::map<int4, int4> map = cat::make_map<int4, int4>(
      pager,
      {
         {1, 10},
         {2, 20},
         {1, 30}
   }
   )
                                 .verify();
   cat::verify(map.size() == 2u);
   cat::verify(map[1].verify() == 10 && map[2].verify() == 20);
   map.free(pager);

   cat::map<int4, int4> reserved =
      cat::make_map_reserved<int4, int4>(pager, 100u).verify();
   idx const capacity = reserved.capacity();
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(reserved.insert(pager, i, i).has_value());
   }
   cat::verify(reserved.capacity() == capacity);
   reserved.free(pager);

   cat::allocator_dyn allocator(pager);
   auto raii_empty = cat::raii::make_map<int4, int4>(allocator).verify();
   cat::verify(raii_empty.insert(1, 2).has_value());

   auto raii_map = cat::raii::make_map<int4, int4>(
      allocator,
      {
         {1, 10},
         {1, 30}
   }
   )
                      .verify();
   cat::verify(raii_map.size() == 1u && raii_map[1].verify() == 10);

   auto raii_reserved =
      cat::raii::make_map_reserved<int4, int4>(allocator, 100u).verify();
   cat::verify(raii_reserved.capacity() >= 100u);
   cat::verify(raii_reserved.reserve(1'000u).has_value());
   cat::verify(raii_reserved.capacity() >= 1'000u);
}

template <typename Map>
concept can_assign_through_lookup =
   requires(Map& map, int4& value) { map[1] = value; };

$test(map_clear) {
   cat::map_big<int4, int4> map;
   cat::verify(map.is_empty());
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.insert(pager, i, i).has_value());
   }
   idx const capacity = map.capacity();
   cat::verify(!map.is_empty());

   // `.clear()` keeps storage, and every slot may be inserted into again.
   map.clear();
   cat::verify(map.is_empty() && map.capacity() == capacity);
   cat::verify(!map.contains(5) && map[5].is_empty());
   for (int4 i = 0; i < 100; ++i) {
      cat::verify(map.insert(pager, i, -i).has_value());
   }
   cat::verify(map.capacity() == capacity && map[7].verify() == -7);
   map.free(pager);

   // Entries are destroyed.
   destructor_count = 0;
   cat::map_big<int4, tracked> tracked_map;
   for (int4 i = 0; i < 10; ++i) {
      cat::verify(tracked_map.insert(pager, i, tracked(i)).has_value());
   }
   tracked_map.clear();
   cat::verify(destructor_count == 10);
   tracked_map.free(pager);

   // A `raii` map's `.clear()` does not deallocate either.
   cat::allocator_dyn allocator(pager);
   cat::raii::map_big<int4, int4> raii_map(allocator);
   cat::verify(raii_map.insert(1, 2).has_value());
   raii_map.clear();
   cat::verify(raii_map.is_empty() && raii_map.capacity() > 0u);
   cat::verify(raii_map.insert(1, 3).has_value());
   raii_map.free();
   cat::verify(raii_map.is_empty() && raii_map.capacity() == 0u);

   // `map[key] = value` would only rebind a temporary, so it is ill-formed.
   // Assign through `.value()`, or call `.update()`.
   static_assert(!can_assign_through_lookup<cat::map_big<int4, int4>>);
   static_assert(!can_assign_through_lookup<cat::raii::map_big<int4, int4>>);
}

$test(map_alignment) {
   using group = cat::detail::map_group<int4, int4>;
   using aligned_map = cat::map<
      int4, int4, __typeof_unqual(cat::hash),
      cat::detail::binary_comparator<cat::detail::equal_to_op>,
      cat::vec_big<group>, cat::container_flags::alignment(64u)>;
   // A map's alignment reaches the `basic_vec` that stores its groups.
   static_assert(cat::is_base_of<
                 cat::detail::map_base<
                    int4, int4, __typeof_unqual(cat::hash),
                    cat::detail::binary_comparator<cat::detail::equal_to_op>,
                    cat::vec_big<group, cat::container_flags::alignment(64u)>>,
                 aligned_map>);
   static_assert(
      cat::is_same<
         cat::detail::map_storage<cat::vec_big<group>, {}>, cat::vec_big<group>>
   );

   aligned_map map;
   cat::verify(map.insert<cat::allocator_page>(pager, 1, 2).has_value());
   cat::verify(map[1].value() == 2);
   map.free<cat::allocator_page>(pager);
}

namespace {

// Whether `map` holds exactly the keys `[0, count)`, each mapped to `value_of`
// that key.
template <typename Map, typename ValueOf>
auto
map_holds(Map& map, int4 count, ValueOf&& value_of) -> bool {
   if (map.size() != idx(count)) {
      return false;
   }

   for (int4 key = 0; key < count; ++key) {
      if (!map[key].has_value() || map[key].value().value != value_of(key)) {
         return false;
      }
   }

   return true;
}

}  // namespace

$test(map_allocation_failure) {
   cat::allocator_null null_alloc;
   cat::map_big<int4, counted> values;
   cat::verify(!values.insert(null_alloc, 1, 1_i4).has_value());
   cat::verify(!values.update(null_alloc, 1, counted(1)).has_value());
   cat::verify(!values.reserve(null_alloc, 1u).has_value());
   cat::verify(values.size() == 0u && counted::live == 0);

   allocator_failing allocator;
   for (int4 key = 0; key < 100; ++key) {
      values.insert(allocator, key, key).verify();
   }

   // Inserting fits in the free slots, until the map must grow and fails.
   allocator.fail_after(0u);
   int4 key = 100;
   while (values.insert(allocator, key, key).has_value()) {
      ++key;
      cat::verify(key < 1'000);
   }

   cat::verify(!values.contains(key));
   cat::verify(map_holds(values, key, [](int4 entry) {
      return entry;
   }));

   // Growing fails and keeps the entries.
   idx const capacity = values.capacity();
   cat::verify(!values.reserve(allocator, idx(capacity * 2u)).has_value());
   cat::verify(!values.rehash(allocator, idx(capacity * 4u)).has_value());
   cat::verify(!values.update(allocator, key, counted(key)).has_value());
   cat::verify(values.capacity() == capacity);

   // Updating an existing key needs no allocation.
   values.update(allocator, 5, counted(50)).verify();
   cat::verify(values.remove(6).has_value());
   allocator.never_fail();
   cat::verify(values[5].value().value == 50_i4 && !values.contains(6));
   cat::verify(counted::live == iword(values.size()));

   values.free(allocator);
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(map_allocation_failure_sweeps) {
   allocator_failing allocator;
   cat::map_big<int4, counted> values;
   auto refill = [&] {
      values.free(allocator);
      for (int4 key = 0; key < 50; ++key) {
         values.insert(allocator, key, key).verify();
      }
   };
   auto identity = [](int4 key) {
      return key;
   };

   // Growing many times keeps every entry inserted before a failure.
   refill();
   int4 inserted = 50;
   sweep_allocation_failures(
      allocator,
      [&] {
         for (inserted = 50; inserted < 2'000; ++inserted) {
            if (!values.insert(allocator, inserted, inserted).has_value()) {
               return false;
            }
         }

         return true;
      },
      [&] {
         cat::verify(map_holds(values, inserted, identity));
         cat::verify(allocator.live_allocations == 1u);
         cat::verify(counted::live == iword(values.size()));
         refill();
      }
   );

   cat::verify(map_holds(values, 2'000, identity));

   // A failed rehash keeps the old table.
   refill();
   sweep_allocation_failures(
      allocator,
      [&] {
         return values.rehash(allocator, 4'096u).has_value();
      },
      [&] {
         cat::verify(map_holds(values, 50, identity));
         cat::verify(allocator.live_allocations == 1u);
      }
   );

   cat::verify(values.capacity() >= 4'096u && map_holds(values, 50, identity));

   // A failed clone frees the copy, including the entries it copied.
   refill();
   sweep_allocation_failures(
      allocator,
      [&] {
         cat::scaredy_alloc<cat::map_big<int4, counted>> copy =
            values.clone(allocator);
         if (!copy.has_value()) {
            return false;
         }

         cat::verify(map_holds(copy.value(), 50, identity));
         cat::verify(copy.value().capacity() == values.capacity());
         copy.value().free(allocator);
         return true;
      },
      [&] {
         cat::verify(map_holds(values, 50, identity));
         cat::verify(allocator.live_allocations == 1u && counted::live == 50);
      }
   );

   values.free(allocator);
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(map_clone) {
   // Removed entries and probe overflows are copied with the layout, so the
   // copy finds the same keys.
   cat::map_big<int4, int4> values;
   for (int4 key = 0; key < 1'000; ++key) {
      values.insert(g_tests_alloc, key, key * 2).verify();
   }

   for (int4 key = 0; key < 1'000; key += 3) {
      values.remove(key).verify();
   }

   cat::map_big<int4, int4> copy = values.clone(g_tests_alloc).verify();
   cat::verify(copy.size() == values.size());
   cat::verify(copy.capacity() == values.capacity());
   for (int4 key = 0; key < 1'000; ++key) {
      cat::verify(copy.contains(key) == (key % 3 != 0));
      if (key % 3 != 0) {
         cat::verify(copy[key].value() == key * 2);
      }
   }

   // The copy is independent, and can grow.
   copy[1].value() = -1;
   copy.remove(2).verify();
   for (int4 key = 1'000; key < 2'000; ++key) {
      copy.insert(g_tests_alloc, key, key).verify();
   }

   cat::verify(values[1].value() == 2 && values.contains(2));
   cat::verify(!values.contains(1'500) && copy[1'500].value() == 1'500);

   // An empty map and a map in inline storage clone too.
   cat::map_big<int4, int4> empty;
   cat::map_big<int4, int4> empty_copy = empty.clone(g_tests_alloc).verify();
   cat::verify(empty_copy.is_empty() && empty_copy.capacity() == 0u);

   cat::map<int4, int4> small;
   small.insert(g_tests_alloc, 7, 49).verify();
   cat::map<int4, int4> small_copy = small.clone(g_tests_alloc).verify();
   cat::verify(small_copy.size() == 1u && small_copy[7].value() == 49);

   values.free(g_tests_alloc);
   copy.free(g_tests_alloc);
   small.free(g_tests_alloc);
   small_copy.free(g_tests_alloc);
}

$test(raii_map_allocation_failure) {
   allocator_failing allocator;
   {
      cat::raii::map_small<int4, counted, allocator_failing, 0u> values(
         allocator
      );
      for (int4 key = 0; key < 100; ++key) {
         values.insert(key, key).verify();
      }

      allocator.fail_after(0u);
      cat::verify(!values.reserve(idx(values.capacity() * 2u)).has_value());
      allocator.never_fail();
      cat::verify(values.size() == 100u && counted::live == 100);
      cat::verify(values.get_allocator() == values.get_allocator());

      cat::raii::map_small<int4, counted, allocator_failing, 0u> other(
         allocator
      );
      other.insert(1, 1).verify();
      cat::verify(allocator.live_allocations == 2u);

      // A failed clone leaks nothing.
      allocator.fail_after(0u);
      cat::verify(!values.clone().has_value());
      allocator.never_fail();
      cat::verify(allocator.live_allocations == 2u && counted::live == 101);

      cat::raii::map_small<int4, counted, allocator_failing, 0u> copy =
         values.clone().verify();
      auto dynamic_copy = values.clone(g_tests_alloc).verify();
      cat::verify(copy.size() == 100u && dynamic_copy.size() == 100u);
      cat::verify(copy[42].value().value == 42_i4);
      cat::verify(dynamic_copy[42].value().value == 42_i4);
      cat::verify(allocator.live_allocations == 3u && counted::live == 301);
      copy.free();
      dynamic_copy.free();

      // Move-assigning frees the destination's table.
      other = move(values);
      cat::verify(allocator.live_allocations == 1u && other.size() == 100u);
      cat::verify(counted::live == 100);
   }

   // The destructors freed everything.
   cat::verify(allocator.live_allocations == 0u && counted::live == 0);
}

$test(map_observers) {
   // Like `std::unordered_map`, maps and sets expose their hash and key
   // equality functions.
   cat::map_big<int4, int4> map;
   cat::set_big<int4> set;
   cat::allocator_dyn allocator(g_tests_alloc);
   cat::raii::map_big<int4, int4> managed_map(allocator);
   cat::raii::set_big<int4> managed_set(allocator);
   cat::verify(map.hash_function()(7) == cat::hash(7));
   cat::verify(set.hash_function()(7) == cat::hash(7));
   cat::verify(managed_map.hash_function()(7) == cat::hash(7));
   cat::verify(managed_set.hash_function()(7) == cat::hash(7));
   cat::verify(map.key_eq()(1, 1) && !map.key_eq()(1, 2));
   cat::verify(set.key_eq()(1, 1) && !managed_set.key_eq()(1, 2));
   cat::verify(managed_map.key_eq()(3, 3));
}

static_assert(cat::is_nothrow_swappable<cat::map_big<int4, int4>>);
// Swapping a map swaps its hash, like `std::unordered_map`.
static_assert(
   !cat::is_nothrow_swappable<cat::map_big<int4, int4, throwing_move_hash>>
);

$test(map_swap) {
   cat::map_big<int4, int4> left;
   cat::map_big<int4, int4> right;
   cat::verify(left.insert<cat::allocator_page>(pager, 1, 10).has_value());
   cat::verify(right.insert<cat::allocator_page>(pager, 2, 20).has_value());
   cat::verify(right.insert<cat::allocator_page>(pager, 3, 30).has_value());

   left.swap(right);
   cat::verify(left.size() == 2u);
   cat::verify(left[2].value() == 20);
   cat::verify(!left.contains(1));
   cat::verify(right.size() == 1u);
   cat::verify(right[1].value() == 10);

   cat::swap(left, right);
   cat::verify(left.size() == 1u);
   cat::verify(right.size() == 2u);
   left.free<cat::allocator_page>(pager);
   right.free<cat::allocator_page>(pager);
}

$test(raii_map_swap) {
   cat::allocator_dyn allocator(pager);
   cat::raii::map_big<int4, int4> left(allocator);
   cat::raii::map_big<int4, int4> right(allocator);
   cat::verify(left.insert(1, 10).has_value());
   cat::verify(right.insert(2, 20).has_value());

   left.swap(right);
   cat::verify(left.contains(2));
   cat::verify(!left.contains(1));
   cat::verify(right.contains(1));
}
