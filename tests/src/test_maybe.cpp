#include <cat/allocator_linear>
#include <cat/format>
#include <cat/iterable>
#include <cat/maybe>
#include <cat/memory>
#include <cat/scaredy>
#include <cat/string>
#include <cat/tuple>
#include <cat/unique>
#include <cat/utility>

#include "../relocatable_probe.hpp"
#include "../unit_tests.hpp"

struct movable {
   movable() = default;
   movable(movable&&) = default;
   auto
   operator=(movable&&) {};
};

int4 maybe_counter = 0;

struct maybe_non_trivial {
   maybe_non_trivial() {
      ++maybe_counter;
   }

   maybe_non_trivial(maybe_non_trivial const&) {
      ++maybe_counter;
   }

   maybe_non_trivial(maybe_non_trivial&&) {
      ++maybe_counter;
   }

   ~maybe_non_trivial() {
      ++maybe_counter;
   }

   maybe_non_trivial(int, int, char) {
   }
};

struct maybe_const_non_trivial {
   // NOLINTNEXTLINE
   constexpr maybe_const_non_trivial() {
   }

   // NOLINTNEXTLINE
   constexpr maybe_const_non_trivial(maybe_const_non_trivial const&) {
   }

   // NOLINTNEXTLINE
   constexpr maybe_const_non_trivial(maybe_const_non_trivial&&) {
   }
};

struct maybe_explicit_value {
   int4 value;

   constexpr explicit maybe_explicit_value(int4 input) : value(input) {
   }

   constexpr auto
   operator=(int4 input) -> maybe_explicit_value& {
      value = input;
      return *this;
   }
};

struct maybe_assignment_value {
   int4 value;

   constexpr maybe_assignment_value(int4 input = 0) : value(input) {
   }

   constexpr maybe_assignment_value(maybe_assignment_value const&) = default;

   constexpr maybe_assignment_value(maybe_assignment_value&& other)
       : value(other.value) {
      other.value = -1;
   }

   constexpr auto
   operator=(maybe_assignment_value const&)
      -> maybe_assignment_value& = default;

   constexpr auto
   operator=(maybe_assignment_value&& other) -> maybe_assignment_value& {
      value = other.value;
      other.value = -1;
      return *this;
   }
};

auto
maybe_try_success() -> cat::maybe<int> {
   cat::maybe<int> error{0};
   int boo = $prop(error);
   return boo;
}

auto
maybe_try_fail() -> cat::maybe<int> {
   cat::maybe<int> error{cat::nullopt};
   int boo = $prop(error);
   return boo;
}

// Default-construction, `nullopt` assignment, value assignment, `value()` and
// `value_or()` on a value-typed `maybe`.
$test(maybe_basic_value) {
   cat::maybe<int4> foo{cat::nullopt};
   cat::verify(foo.is_empty());

   cat::maybe<int4> inplace_1{};
   cat::verify(inplace_1.is_empty());

   foo = 1;
   cat::verify(foo.has_value());

   foo = cat::nullopt;
   cat::verify(foo.is_empty());

   cat::maybe<int4> moo = 1;
   moo = 2;
   cat::verify(moo.value() == 2);

   moo = cat::nullopt;
   cat::verify(moo.value_or(100) == 100);
}

// `ualign` uses zero as its `maybe` niche.
$test(maybe_ualign_niche) {
   static_assert(sizeof(cat::maybe<cat::ualign>) == sizeof(cat::ualign));

   cat::uword raw = 0u;
   cat::maybe<cat::ualign> align;
   __builtin_memcpy(&align, &raw, sizeof(raw));
   cat::verify(align.is_empty());

   raw = 0x1000u;
   __builtin_memcpy(&align, &raw, sizeof(raw));
   cat::verify(align.has_value());
   cat::verify(align.value() == cat::ualign(0x1000u));
}

$test(maybe_converting_value_construction) {
   static_assert(cat::is_constructible<cat::maybe<cat::idx>, cat::int8>);
   static_assert(!cat::is_convertible<cat::int8, cat::maybe<cat::idx>>);

   cat::maybe<cat::idx> converted{cat::int8(3)};
   cat::verify(converted.value() == 3u);
}

$test(maybe_converting_maybe_construction) {
   using source_type = cat::maybe<int4>;
   using target_type = cat::maybe<maybe_explicit_value>;

   static_assert(cat::is_constructible<target_type, source_type&>);
   static_assert(cat::is_constructible<target_type, source_type const&>);
   static_assert(cat::is_constructible<target_type, source_type&&>);
   static_assert(!cat::is_convertible<source_type&, target_type>);
   static_assert(!cat::is_convertible<source_type const&, target_type>);
   static_assert(!cat::is_convertible<source_type&&, target_type>);
   static_assert([] {
      source_type source = 4;
      target_type converted(source);
      source_type const const_source = 5;
      target_type converted_const(const_source);
      target_type converted_move(source_type{6});
      return converted.value().value == 4 && converted_const.value().value == 5
             && converted_move.value().value == 6;
   }());

   source_type source = 4;
   target_type converted(source);
   cat::verify(converted.value().value == 4);
}

$test(maybe_converting_maybe_assignment) {
   static_assert([] {
      cat::maybe<int4> source = 5;
      cat::maybe<int4> const const_source = 6;
      cat::maybe<maybe_explicit_value> target{cat::in_place, int4(0)};
      target = source;
      target.reset();
      target = const_source;
      target = cat::maybe<int4>{7};
      return target.value().value == 7;
   }());

   cat::maybe<int4> source = 5;
   cat::maybe<maybe_explicit_value> target{cat::in_place, int4(0)};

   target = source;
   cat::verify(target.value().value == 5);

   target.reset();
   target = source;
   cat::verify(target.value().value == 5);
}

$test(maybe_value_assignment_category) {
   static_assert([] {
      maybe_assignment_value source{7};
      cat::maybe<maybe_assignment_value> target{cat::in_place};
      target = source;
      return source.value == 7 && target.value().value == 7;
   }());

   maybe_assignment_value source{7};
   cat::maybe<maybe_assignment_value> target{cat::in_place};

   target = source;
   cat::verify(source.value == 7);
   cat::verify(target.value().value == 7);
}

$test(maybe_empty_reset) {
   static_assert([] {
      cat::maybe<maybe_const_non_trivial> empty;
      empty.reset();
      empty = cat::nullopt;
      return empty.is_empty();
   }());

   maybe_counter = 0;
   {
      cat::maybe<maybe_non_trivial> empty;
      empty.reset();
      empty = cat::nullopt;
      cat::verify(maybe_counter == 0);
      empty.emplace();
      cat::verify(maybe_counter == 1);
   }
   cat::verify(maybe_counter == 2);
}

$test(maybe_reference_assignment_safety) {
   static_assert(!cat::is_assignable<cat::maybe<int&>&, cat::maybe<int>&&>);
   static_assert(
      cat::is_assignable<cat::maybe<int const&>&, cat::maybe<int&>&&>
   );
}

// Reference rebinding semantics: assignment rebinds the held pointer rather
// than assigning through to the referent. P2988R12 `optional<T&>`. Reference
// rebinding semantics.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf
$test(maybe_reference_rebinding) {
   cat::maybe<int4&> ref(cat::nullopt);
   cat::maybe<int4&> ref_2 = cat::nullopt;
   cat::verify(ref.is_empty());
   cat::verify(ref_2.is_empty());

   int4 goo = 1;
   cat::maybe<int4&> boo = goo;
   ref = boo;
   boo = cat::nullopt;
   // Because `boo` was rebinded when assigned `cat::nullopt`, `ref` should
   // still hold a value.
   cat::verify(ref.has_value());
   cat::verify(ref.value() == 1);

   goo = 2;
   cat::verify(ref.value() == 2);

   int4 goo_2 = 3;
   // `ref` is rebinded to `goo_2`, instead of 3 assigning through into `goo`.
   ref = goo_2;
   cat::verify(goo == 2);
   goo = 0;
   cat::verify(ref.value() == 3);

   ref = cat::nullopt;
   cat::verify(ref.is_empty());

   ref_2 = goo;
   cat::verify(ref_2.has_value());
   cat::verify(ref_2.value() == goo);
}

// `maybe<compact<T, predicate, sentinel>>` packs the empty state into the
// otherwise-unused `sentinel` value of `T`.
$test(maybe_compact_predicate) {
   cat::maybe<cat::compact<
      int4,
      [](int4 input) -> bool {
         return input >= 0;
      },
      -1>>
      positive(cat::nullopt);
   cat::verify(positive.is_empty());

   positive = -10;
   cat::verify(positive.is_empty());

   positive = 0;
   cat::verify(positive.has_value());
   auto _ = positive.or_exit();

   positive = 10;
   cat::verify(positive.has_value());

   positive = cat::nullopt;
   cat::verify(positive.is_empty());

   // The default value of `int4` is 0, which the predicate accepts.
   decltype(positive) default_predicate{cat::in_place, 0};
   cat::verify(default_predicate.value() == 0);

   decltype(positive) default_predicate_empty{};
   cat::verify(default_predicate_empty.is_empty());
}

// Compact predicate over a `void` wrapper. `monotype_storage` lets the
// engagement bit live in the predicate's storage instead of a side flag.
$test(maybe_compact_void) {
   cat::maybe<cat::compact<
      cat::monotype_storage<int, 0>,
      [](int input) -> bool {
         return input >= 0;
      },
      -1>>
      predicate_void(cat::nullopt);
   cat::verify(predicate_void.is_empty());
   predicate_void = cat::monostate;
   cat::verify(predicate_void.has_value());
   auto _ = predicate_void.or_exit();
}

// `compact<T, predicate, value>` accepts a literal sentinel that converts to
// `T`. This covers the -1 to `iword` path used by `maybe_non_negative`.
$test(maybe_compact_value_conversion) {
   cat::maybe<cat::compact<
      iword,
      [](iword input) -> bool {
         return input >= 0;
      },
      -1>>
      non_negative(cat::nullopt);
   cat::verify(non_negative.is_empty());

   non_negative = 0;
   cat::verify(non_negative.has_value());
   cat::verify(non_negative.value() == 0);

   non_negative = -1;
   cat::verify(non_negative.is_empty());
}

constexpr auto
test_tuple_allocation_sentinel() -> cat::tuple<int4*, cat::idx> {
   return {nullptr, 0u};
}

class non_structural_slot {
 private:
   int m_state;

 public:
   constexpr non_structural_slot() : m_state(-1) {
   }

   constexpr non_structural_slot(int state) : m_state(state) {
   }

   friend constexpr auto
   operator==(non_structural_slot const& lhs, non_structural_slot const& rhs)
      -> bool {
      return lhs.m_state == rhs.m_state;
   }
};

constexpr auto
test_non_structural_slot_nullopt() -> non_structural_slot {
   return -1;
}

namespace test_maybe_niche {
struct flagged_value {
   int raw;
};

constexpr auto
has_value(flagged_value value) -> bool {
   return value.raw >= 0;
}

constexpr auto
nullopt_value() -> flagged_value {
   return {-1};
}
}  // namespace test_maybe_niche

template <>
struct cat::default_compact_trait<test_maybe_niche::flagged_value>
    : cat::identity_trait<cat::compact<
         test_maybe_niche::flagged_value, &test_maybe_niche::has_value,
         &test_maybe_niche::nullopt_value>> {};

// `sentinel` supports structural NTTP values directly.
$test(maybe_sentinel_tuple) {
   using row = cat::tuple<int4*, cat::idx>;
   cat::maybe<cat::sentinel<row, row{nullptr, 0u}>> slot;
   cat::verify(slot.is_empty());

   int4 x = 7;
   slot = row{&x, 1u};
   cat::verify(slot.has_value());
   cat::verify(slot.value().first() == &x);
   cat::verify(slot.value().second() == 1u);

   slot = cat::nullopt;
   cat::verify(slot.is_empty());
}

$test(maybe_default_compact_trait_extension) {
   using test_maybe_niche::flagged_value;

   static_assert(sizeof(cat::maybe<flagged_value>) == sizeof(flagged_value));

   cat::maybe<flagged_value> value = cat::nullopt;
   cat::verify(value.is_empty());

   value = flagged_value{3};
   cat::verify(value.has_value());
   cat::verify(value.value().raw == 3);

   value = flagged_value{-1};
   cat::verify(value.is_empty());
}

// `sentinel_fn` supports non-structural wrapped types in `maybe`.
$test(maybe_sentinel_fn_non_structural) {
   cat::maybe<
      cat::sentinel_fn<non_structural_slot, test_non_structural_slot_nullopt>>
      slot;
   cat::verify(slot.is_empty());

   slot = non_structural_slot(7);
   cat::verify(slot.has_value());
   cat::verify(slot.value() == non_structural_slot(7));

   slot = cat::nullopt;
   cat::verify(slot.is_empty());
}

// `sentinel<T, value>` is the simpler compact form: `value` represents the
// empty state.
$test(maybe_sentinel_predicate) {
   cat::maybe<cat::sentinel<int4, 0>> nonzero = cat::nullopt;
   cat::verify(nonzero.is_empty());

   nonzero = 1;
   cat::verify(nonzero.has_value());

   nonzero = 0;
   cat::verify(nonzero.is_empty());
}

$test(maybe_span_basic) {
   static_assert(sizeof(cat::maybe_span<int4>) == sizeof(cat::span<int4>));

   int4 values[2] = {1, 2};
   cat::maybe_span<int4> maybe_values = cat::span<int4>(values, 2u);
   cat::verify(maybe_values.has_value());
   cat::verify(maybe_values.value().size() == 2u);
   cat::verify(maybe_values.value()[0] == 1);
   cat::verify(maybe_values.value()[1] == 2);

   // Empty spans are still values if they point to real storage.
   maybe_values = cat::span<int4>(values, 0u);
   cat::verify(maybe_values.has_value());
   cat::verify(maybe_values.value().size() == 0u);
   cat::verify(maybe_values.value().data() == values);

   maybe_values = cat::nullopt;
   cat::verify(maybe_values.is_empty());
}

// `maybe_ptr<T>` is `maybe<sentinel<T*, nullptr>>` (a pointer that can also be
// `nullopt` without growing.
$test(maybe_ptr_basic) {
   int4 get_addr = 0;
   cat::maybe_ptr<int4> opt_ptr = &get_addr;
   cat::verify(opt_ptr.has_value());
   cat::verify(opt_ptr.value() == &get_addr);
   cat::verify(*opt_ptr.value() == 0);
   cat::verify(opt_ptr.get_ptr() == &get_addr);

   opt_ptr = cat::nullopt;
   cat::verify(opt_ptr.is_empty());
   opt_ptr = nullptr;
   cat::verify(opt_ptr.is_empty());
}

// Implicit conversions on assignment. `int4` accepts `int` and `short`.
$test(maybe_converting_assign) {
   cat::maybe<int4> foo;
   foo = 1;
   cat::verify(foo.value() == 1);
   foo = short{2};
   cat::verify(foo.value() == 2);
}

// `transform`, `and_then`, and `or_else` chained against value `maybe`s,
// covering both engaged and disengaged sources.
$test(maybe_monadic_chains) {
   cat::maybe<int4> moo = 2;

   // Type-converting transform.
   cat::verify(
      moo.transform(
         [](int4 input) -> uint8 {
            return static_cast<uint8>(input * 2);
         }
      ).value()
      == 4u
   );

   // `or_else` on an engaged source must not invoke the callable.
   moo.or_else([] {
      cat::exit(1);
   });

   moo = cat::nullopt;
   cat::verify(moo.transform(
      [](int4 input) {
         return input * 2;
      }
   ).is_empty());

   // `and_then` on a disengaged source must not invoke the callable.
   auto _ = moo.and_then([](int4 input) -> cat::maybe<int4> {
      cat::exit(1);
      return input;
   });

   cat::verify(moo.transform([](int4 input) {
                     return input * 2;
                  })
                  .and_then([](int4 input) -> cat::maybe<int4> {
                     return input;
                  })
                  .is_empty());
}

// Same chain shapes against a compact-predicate `maybe` to exercise the
// non-trivial storage path.
$test(maybe_monadic_compact) {
   cat::maybe<cat::compact<
      int4,
      [](int4 input) -> bool {
         return input >= 0;
      },
      -1>>
      positive(cat::nullopt);

   cat::verify(positive
                  .transform([](int4 input) -> int4 {
                     return input * 2;
                  })
                  .is_empty());

   cat::verify(positive
                  .transform([](int4 input) {
                     return input * 2;
                  })
                  .and_then([](int4 input) -> cat::maybe<int4> {
                     return input;
                  })
                  .is_empty());
}

// Chains across function-typed callables, including `maybe<void>` results
// produced by `transform(return_void)`.
$test(maybe_monadic_callables) {
   auto return_int = [](int4 input) -> int4 {
      return input + 1;
   };
   auto return_none = [](int4) -> cat::maybe<int4> {
      return cat::nullopt;
   };
   auto return_opt = [](int4 input) -> cat::maybe<int4> {
      return input;
   };
   auto return_void = [](int4) -> void {
   };
   auto return_opt_void = [](int4) -> cat::maybe<void> {
      return cat::monostate;
   };
   auto nothing = []() -> void {
   };
   auto maybe_nothing = []() -> cat::maybe<void> {
      return cat::nullopt;
   };

   cat::maybe<int4> foo = 1;
   foo.transform(return_int).and_then(return_opt_void).or_else(nothing);

   auto _ = foo.transform(return_int)
               .and_then(return_opt_void)
               .or_else(maybe_nothing);

   cat::maybe<int4> monadic_int;
   monadic_int = return_none(0).and_then(return_opt);
   cat::verify(monadic_int.is_empty());

   monadic_int = return_opt(1).transform(return_int);
   cat::verify(monadic_int.has_value());
   cat::verify(monadic_int.value() == 2);

   cat::maybe<void> monadic_void =
      return_opt(1).transform(return_int).transform(return_void);
   cat::verify(monadic_void.has_value());
}

// `and_then` from a `maybe<T&>` source unwraps the reference for the callable
// without writing through to the referent.
$test(maybe_monadic_reference_source) {
   auto return_opt_void = [](int4) -> cat::maybe<void> {
      return cat::monostate;
   };

   int4 monadic_int_ref = 1;
   cat::maybe<void> monadic_void_ref =
      cat::maybe(monadic_int_ref).and_then(return_opt_void);
   cat::verify(monadic_void_ref.has_value());
}

// Monadic chain that flows a move-only value through `and_then` and
// `transform`.
$test(maybe_monadic_move_only) {
   auto return_none = [](int4) -> cat::maybe<int4> {
      return cat::nullopt;
   };
   auto return_opt = [](int4 input) -> cat::maybe<int4> {
      return input;
   };
   auto return_int = [](int4 input) -> int4 {
      return input + 1;
   };

   cat::maybe<cat::unique<int4>> monadic_move = 1;
   monadic_move = return_none(0).and_then(return_opt);
   cat::verify(monadic_move.is_empty());

   monadic_move = return_opt(1).transform(return_int);
   cat::verify(monadic_move.has_value());
   cat::verify(monadic_move.value().borrow() == 2);
}

// Copy-construction and copy-init between `maybe<T>` instances of the same
// shape.
$test(maybe_copy) {
   cat::maybe<int4> opt_original = 10;
   cat::maybe<int4> opt_copy_1 = cat::maybe(opt_original);
   cat::maybe<int4> opt_copy_2 = opt_original;
   cat::verify(opt_copy_1.value() == 10);
   cat::verify(opt_copy_2.value() == 10);
}

// `get_ptr()` returns the address of the held value when engaged, or
// `nullptr` when disengaged (P4189).
$test(maybe_pointer_access) {
   cat::maybe<int4> foo = 1;
   int4 const& ref_foo = foo.value();
   cat::verify(&ref_foo == &foo.value());
   cat::verify(foo.get_ptr() == &foo.value());
   cat::verify(foo.get_ptr() == __builtin_addressof(foo.value()));

   cat::maybe<int4> empty;
   cat::verify(empty.get_ptr() == nullptr);

   int4 referent = 7;
   cat::maybe<int4&> ref_opt = referent;
   cat::verify(ref_opt.get_ptr() == &referent);
   cat::maybe<int4&> empty_ref;
   cat::verify(empty_ref.get_ptr() == nullptr);
}

// All const/mut combinations of `maybe<T&>` over a non-trivially-destructible
// `T` compile and bind correctly.
$test(maybe_nontrivial_references) {
   maybe_non_trivial nontrivial_val;
   cat::maybe<maybe_non_trivial&> nontrivial_ref_default;
   nontrivial_ref_default = nontrivial_val;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial&> nontrivial_ref = nontrivial_val;

   maybe_non_trivial const const_nontrivial_val;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial&> const mut_const_nontrivial_ref_default;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial&> const mut_const_nontrivial_ref =
      nontrivial_val;

   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const_mut_nontrivial_ref_default;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const_mut_nontrivial_ref =
      nontrivial_val;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const_mut_nontrivial_ref_2 =
      const_nontrivial_val;
   const_mut_nontrivial_ref = const_nontrivial_val;

   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const
      const_const_nontrivial_ref_default;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const const_const_nontrivial_ref =
      nontrivial_val;
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial const&> const const_const_nontrivial_ref_2 =
      const_nontrivial_val;
}

// Top-level `const` qualifier on the `maybe` itself.
$test(maybe_const_qualified) {
   cat::maybe<int4> const constant_val = 1;
   [[maybe_unused]]
   cat::maybe<int4> const constant_null = cat::nullopt;
   [[maybe_unused]]
   auto con = constant_val.value();
   cat::verify(con == 1);
}

// `maybe<int4 const&>` binds both `const` and non-`const` l-values.
$test(maybe_const_references) {
   int4 nonconstant_int = 10;
   int4 const constant_int = 9;
   cat::maybe<int4 const&> constant_ref = constant_int;
   cat::verify(constant_ref.value() == 9);
   constant_ref = nonconstant_int;
   cat::verify(constant_ref.value() == 10);
}

// Move-only value type round-trips into a `maybe`.
$test(maybe_move_only) {
   movable test_move;
   [[maybe_unused]]
   cat::maybe<movable> maybe_movs(cat::move(test_move));
}

// Non-trivial destructor must run when a wrapped value goes out of scope.
$test(maybe_nontrivial_value) {
   [[maybe_unused]]
   cat::maybe<maybe_non_trivial> nontrivial = maybe_non_trivial();
}

// `maybe<void>` construction modes: default, `monostate`, `in_place`, and
// `nullopt`, plus `in_place` for non-trivial value types.
$test(maybe_void_construction) {
   cat::maybe<void> optvoid;
   cat::verify(optvoid.is_empty());
   cat::maybe<void> optvoid_2{cat::monostate};
   cat::verify(optvoid_2.has_value());
   cat::maybe<void> optvoid_4{cat::in_place};
   cat::verify(optvoid_4.has_value());
   cat::maybe<void> optvoid_5{cat::nullopt};
   cat::verify(optvoid_5.is_empty());

   cat::maybe<maybe_non_trivial> in_place_nontrivial_1{cat::in_place};
   auto _ = in_place_nontrivial_1.verify();

   cat::maybe<maybe_non_trivial> in_place_nontrivial_2{
      cat::in_place, 1, 2, 'a'
   };
   auto _ = in_place_nontrivial_2.verify();
}

// Assigning `monostate` engages a `maybe<void>`, `nullopt` disengages it.
$test(maybe_void_assignment) {
   cat::maybe<void> optvoid;
   optvoid = cat::monostate;
   cat::verify(optvoid.has_value());
   optvoid = cat::nullopt;
   cat::verify(optvoid.is_empty());
}

// `maybe` is usable in a `constexpr` context across the value, compact, and
// `maybe_ptr` storage paths.
$test(maybe_constexpr) {
   [] consteval {
      [[maybe_unused]]
      constexpr cat::maybe<int> const_int_default;

      constexpr cat::maybe<maybe_const_non_trivial> const_nontrivial_default;
      cat::verify(const_nontrivial_default.is_empty());

      [[maybe_unused]]
      constexpr cat::maybe<maybe_const_non_trivial> const_nontrivial =
         maybe_const_non_trivial();
      cat::verify(const_nontrivial.has_value());

      [[maybe_unused]]
      constexpr cat::maybe<maybe_const_non_trivial> const_nontrivial_in_place =
         {cat::in_place, maybe_const_non_trivial()};
      cat::verify(const_nontrivial_in_place.has_value());

      constexpr cat::maybe_ptr<void> const_optptr = nullptr;
      cat::maybe_ptr<void> optptr = nullptr;
      optptr = nullptr;
      optptr = const_optptr;
      [[maybe_unused]]
      cat::maybe_ptr<void> optptr2 = optptr;
      [[maybe_unused]]
      cat::maybe_ptr<void> optptr3 = const_optptr;
      cat::maybe_ptr<void> optptr4;

      [[maybe_unused]]
      constexpr cat::maybe_ptr<maybe_non_trivial> const_nontrivial_optptr =
         nullptr;
      [[maybe_unused]]
      constexpr cat::maybe_ptr<maybe_non_trivial>
         const_nontrivial_default_optptr;
      [[maybe_unused]]
      cat::maybe_ptr<maybe_non_trivial> nontrivial_optptr = nullptr;
      [[maybe_unused]]
      cat::maybe_ptr<maybe_non_trivial> nontrivial_default_optptr;
   }();
}

// `.is<T>()` answers type membership questions used by `match()`.
$test(maybe_is_trait) {
   cat::maybe<int4> opt_is = 1;
   cat::verify(opt_is.is<int4>());
   cat::verify(!opt_is.is<uint8>());

   opt_is = cat::nullopt;
   cat::verify(!opt_is.is<int4>());
   cat::verify(!opt_is.is<uint8>());
}

// Pattern-match against value, type, and `nullopt`, using both the free
// function and the member-access syntax.
$test(maybe_match) {
   cat::maybe<int4> opt_match = 1;

   bool matched = false;
   cat::match(opt_match)(is_a(1).then_do([&]() {
      matched = true;
   }));
   cat::match(opt_match)(is_a(2).then_do([&]() {
      matched = false;
   }));
   cat::verify(matched);

   matched = false;
   cat::match(opt_match)(is_a<int4>().then_do([&]() {
      matched = true;
   }));
   cat::match(opt_match)(is_a<uint8>().then_do([&]() {
      matched = false;
   }));
   cat::verify(matched);

   // Engaged maybe should not match `nullopt`.
   matched = true;
   cat::match(opt_match)(is_a(cat::nullopt).then_do([&]() {
      matched = false;
   }));
   cat::verify(matched);

   // Disengaged maybe should match `nullopt`.
   matched = false;
   opt_match = cat::nullopt;
   cat::match(opt_match)(is_a(cat::nullopt).then_do([&]() {
      matched = true;
   }));
   cat::verify(matched);

   matched = false;
   opt_match.match(is_a(cat::nullopt).then_do([&]() {
      matched = true;
   }));
   cat::verify(matched);
}

// `cat::is_maybe` and `cat::is_scaredy` correctly classify `maybe<T>`.
$test(maybe_type_traits) {
   static_assert(cat::is_maybe<cat::maybe<int>>);
   static_assert(cat::is_maybe<cat::maybe<int4>>);
   static_assert(!cat::is_scaredy<cat::maybe<int>>);
   static_assert(!cat::is_scaredy<cat::maybe<int4>>);
}

// The `$prop` macro propagates an empty `maybe`, and passes through values
// otherwise.
$test(maybe_prop_macro) {
   auto _ = maybe_try_success().verify();
   cat::maybe fail = maybe_try_fail();
   cat::verify(fail.is_empty());
}

namespace {

// `tracked` records every destructor call through a counter. The reference
// tests use this to assert that `cat::maybe<T&>` never destroys its referent.
struct tracked {
   int4* p_dtor_counter;

   constexpr tracked(int4& counter [[clang::lifetimebound]])
       : p_dtor_counter(&counter) {
   }

   constexpr ~tracked() {
      ++*p_dtor_counter;
   }
};

auto
returns_void_maybe() -> cat::maybe<void> {
   return cat::monostate;
}

auto
returns_empty_void_maybe() -> cat::maybe<void> {
   return cat::nullopt;
}

}  // namespace

// `cat::maybe<T&>` is trivially-copyable and pointer-sized. P3836R2
// Trivially-copyable `optional<T&>`.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3836r2.html
$test(maybe_reference_layout) {
   static_assert(__is_trivially_copyable(cat::maybe<int4&>));
   static_assert(__is_trivially_copyable(cat::maybe<int4 const&>));
   static_assert(__is_trivially_copyable(cat::maybe<tracked&>));
   static_assert(sizeof(cat::maybe<int4&>) == sizeof(int4*));
   static_assert(sizeof(cat::maybe<tracked&>) == sizeof(tracked*));
}

// Clearing a `maybe<T&>` must not destroy the referent. P2988R12
// `optional<T&>`. Reference rebinding semantics.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf
$test(maybe_reference_no_destroy) {
   int4 dtor_counter = 0;
   {
      tracked t{dtor_counter};
      cat::maybe<tracked&> ref = t;
      cat::verify(ref.has_value());

      // Disengaging via `nullopt` assignment must not run `~tracked`.
      ref = cat::nullopt;
      cat::verify(ref.is_empty());
      cat::verify(dtor_counter == 0);

      // Rebind to the same object, still no destruction.
      ref = t;
      cat::verify(ref.has_value());
      cat::verify(dtor_counter == 0);

      // `.reset()` is also non-destructive.
      ref.reset();
      cat::verify(ref.is_empty());
      cat::verify(dtor_counter == 0);

      // `.emplace()` rebinds without destroying anything.
      ref.emplace(t);
      cat::verify(ref.has_value());
      cat::verify(dtor_counter == 0);
   }
   // Only `t`'s own destructor at end of scope.
   cat::verify(dtor_counter == 1);
}

// Rejection of bindings that would create a temporary referent.
// `is_constructible` properly treats `= delete` overloads as not constructible
// unlike `requires` (a viable-but-deleted overload still satisfies it).
// P2988R12 `optional<T&>`. Dangling-temporary protection.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf
$test(maybe_reference_dangling) {
   // l-value binding succeeds.
   static_assert(cat::is_constructible<cat::maybe<int const&>, int&>);
   static_assert(cat::is_constructible<cat::maybe<int&>, int&>);
   // `int const&` binding to a pr-value would create a temporary (rejected).
   static_assert(!cat::is_constructible<cat::maybe<int const&>, int>);
   // `int&` cannot bind a pr-value at all (also rejected).
   static_assert(!cat::is_constructible<cat::maybe<int&>, int>);

   // Converting between `maybe`s applies the same protection (both the
   // converting constructors and the `operator maybe<U>()` conversion).
   // Rebinding a reference `maybe` from another reference `maybe` is safe.
   static_assert(
      cat::is_constructible<cat::maybe<int const&>, cat::maybe<int&>&>
   );
   static_assert(
      cat::is_constructible<cat::maybe<int const&>, cat::maybe<int&>&&>
   );
   // Binding a reference `maybe` to the storage owned by a value `maybe` would
   // dangle, so it is rejected for both value categories.
   static_assert(
      !cat::is_constructible<cat::maybe<int const&>, cat::maybe<int>&>
   );
   static_assert(
      !cat::is_constructible<cat::maybe<int const&>, cat::maybe<int>&&>
   );
   static_assert(!cat::is_constructible<cat::maybe<int&>, cat::maybe<int>&&>);
}

// `swap` exchanges held pointers, not the referents. P2988R12 `optional<T&>`.
// Swap rebinds pointers.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf
$test(maybe_reference_swap) {
   int4 a = 10;
   int4 b = 20;
   cat::maybe<int4&> opt_a = a;
   cat::maybe<int4&> opt_b = b;

   opt_a.swap(opt_b);
   cat::verify(&opt_a.value() == &b);
   cat::verify(&opt_b.value() == &a);
   // The integers themselves are untouched.
   cat::verify(a == 10);
   cat::verify(b == 20);

   // Swap with a disengaged side just transfers the pointer.
   cat::maybe<int4&> empty;
   opt_a.swap(empty);
   cat::verify(opt_a.is_empty());
   cat::verify(empty.has_value());
   cat::verify(&empty.value() == &b);
}

// `value_or` for `maybe<T&>` returns by value (rather than by reference) to
// avoid dangling on a temporary fallback. P2988R12 `optional<T&>`. `value_or`
// returns by value.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf
$test(maybe_reference_value_or) {
   int4 held = 7;
   cat::maybe<int4&> engaged = held;
   int4 fallback = 99;

   // Engaged: returns the referent by value, decoupled from the reference.
   int4 got = engaged.value_or(fallback);
   cat::verify(got == 7);
   got = 0;
   cat::verify(held == 7);

   cat::maybe<int4&> empty;
   // Disengaged: returns the fallback by value.
   int4 fallback_value = empty.value_or(int4{42});
   cat::verify(fallback_value == 42);

   // The non-reference overload still returns `value_type`.
   cat::maybe<int4> v = 5;
   cat::verify(v.value_or(0) == 5);
   v = cat::nullopt;
   cat::verify(v.value_or(0) == 0);
}

// Range-based for loops over `maybe`. P3168R1 Give `std::optional` range
// support.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p3168r1.html
$test(maybe_range) {
   cat::maybe<int4> engaged = 11;
   int4 sum = 0;
   for (int4& x : engaged) {
      sum = sum + x;
   }
   cat::verify(sum == 11);

   cat::maybe<int4> empty;
   sum = 0;
   for (int4& x : empty) {
      sum = sum + x;
   }
   cat::verify(sum == 0);

   // The iterator pair has size 1 when engaged and 0 when not.
   cat::verify(engaged.end() - engaged.begin() == 1);
   cat::verify(empty.end() - empty.begin() == 0);

   // Reference-typed `maybe` also iterates.
   int4 referent = 33;
   cat::maybe<int4&> ref = referent;
   sum = 0;
   for (int4& x : ref) {
      sum = sum + x;
   }
   cat::verify(sum == 33);

   // Mutating through the iterator writes through to the referent.
   for (int4& x : ref) {
      x = 100;
   }
   cat::verify(referent == 100);
}

// `cat::make_maybe` factory covers both deducing and explicit-type forms.
$test(maybe_make_maybe) {
   auto deduced = cat::make_maybe(int4{42});
   static_assert(cat::is_same<decltype(deduced), cat::maybe<int4>>);
   cat::verify(deduced.value() == 42);

   auto explicit_t = cat::make_maybe<int4>(int4{7});
   static_assert(cat::is_same<decltype(explicit_t), cat::maybe<int4>>);
   cat::verify(explicit_t.value() == 7);

   auto void_maybe = cat::make_maybe<void>();
   static_assert(cat::is_same<decltype(void_maybe), cat::maybe<void>>);
   cat::verify(void_maybe.has_value());
}

// Monadic methods on `maybe<void>`. The callable is invoked with no arguments,
// matching `tl::optional`. P0798R8 Monadic operations for `std::optional`.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p0798r8.html
$test(maybe_void_monadic) {
   cat::maybe<void> engaged = cat::monostate;
   cat::maybe<void> empty;

   // `transform` on engaged `void` invokes `f()` and produces `maybe<U>`.
   bool called = false;
   cat::maybe<int4> mapped = engaged.transform([&]() -> int4 {
      called = true;
      return 7;
   });
   cat::verify(called);
   cat::verify(mapped.value() == 7);

   // `transform` on empty `void` does NOT call `f()`.
   called = false;
   mapped = empty.transform([&]() -> int4 {
      called = true;
      return 7;
   });
   cat::verify(!called);
   cat::verify(mapped.is_empty());

   // `transform` returning `void` promotes to `maybe<void>`.
   called = false;
   cat::maybe<void> mapped_void = engaged.transform([&]() -> void {
      called = true;
   });
   cat::verify(called);
   cat::verify(mapped_void.has_value());

   // `and_then` on engaged `void` invokes `f()` and forwards the result.
   called = false;
   cat::maybe<int4> chained = engaged.and_then([&]() -> cat::maybe<int4> {
      called = true;
      return int4{99};
   });
   cat::verify(called);
   cat::verify(chained.value() == 99);

   // `and_then` on empty `void` does NOT call `f()` and returns `nullopt`.
   called = false;
   chained = empty.and_then([&]() -> cat::maybe<int4> {
      called = true;
      return int4{99};
   });
   cat::verify(!called);
   cat::verify(chained.is_empty());

   // `or_else` returning `maybe<void>` propagates `*this` when engaged.
   cat::maybe<void> propagated = engaged.or_else(returns_empty_void_maybe);
   cat::verify(propagated.has_value());
   propagated = empty.or_else(returns_void_maybe);
   cat::verify(propagated.has_value());
}

// `or_else` propagates `*this` when engaged, fixing a long-standing bug where
// the return was always `nullopt`.
$test(maybe_or_else_propagates) {
   cat::maybe<int4> engaged = 5;
   cat::maybe<int4> propagated = engaged.or_else([]() -> cat::maybe<int4> {
      return int4{99};
   });
   cat::verify(propagated.value() == 5);

   cat::maybe<int4> empty;
   propagated = empty.or_else([]() -> cat::maybe<int4> {
      return int4{99};
   });
   cat::verify(propagated.value() == 99);
}

// Monadic methods across the four value categories.
$test(maybe_monadic_value_categories) {
   auto add_one = [](int4 x) -> int4 {
      return x + 1;
   };

   // l-value.
   cat::maybe<int4> lv = 1;
   cat::verify(lv.transform(add_one).value() == 2);
   // `const` l-value.
   cat::maybe<int4> const clv = 2;
   cat::verify(clv.transform(add_one).value() == 3);
   // r-value.
   cat::verify(cat::maybe<int4>{3}.transform(add_one).value() == 4);
}

// `reset()` on a value `maybe` destroys the held value and disengages.
$test(maybe_reset) {
   cat::maybe<int4> v = 5;
   cat::verify(v.has_value());
   v.reset();
   cat::verify(v.is_empty());

   cat::maybe<void> w = cat::monostate;
   cat::verify(w.has_value());
   w.reset();
   cat::verify(w.is_empty());
}

// `swap()` on value `maybe`s covers the four engagement combinations.
$test(maybe_value_swap) {
   cat::maybe<int4> a = 1;
   cat::maybe<int4> b = 2;
   a.swap(b);
   cat::verify(a.value() == 2);
   cat::verify(b.value() == 1);

   cat::maybe<int4> empty;
   a.swap(empty);
   cat::verify(a.is_empty());
   cat::verify(empty.value() == 2);

   cat::maybe<int4> empty2;
   empty2.swap(a);
   cat::verify(empty2.is_empty());
   cat::verify(a.is_empty());
}

// `cat::maybe<bool>` round-trips, and is immune to the `optional<bool>` from
// `optional<U>` ambiguity that Barry Revzin documented for `std::optional`.
// libCat omits `operator bool()`, so the value constructor
// `maybe<bool>(maybe<int> const&)` is not viable and overload resolution falls
// through to the converting `maybe<U>` constructor, meaning 0 converts to
// `false`, not silently to `true` as it does in `std::optional`.
// https://brevzin.github.io/c++/2023/01/18/optional-construction/
$test(maybe_bool) {
   cat::maybe<bool> default_b;
   cat::verify(default_b.is_empty());

   cat::maybe<bool> true_b = true;
   cat::verify(true_b.has_value());
   cat::verify(true_b.verify() == true);

   cat::maybe<bool> false_b = false;
   cat::verify(false_b.has_value());
   cat::verify(false_b.verify() == false);

   cat::maybe<bool> null_b = cat::nullopt;
   cat::verify(null_b.is_empty());

   true_b = cat::nullopt;
   cat::verify(true_b.is_empty());
   true_b = true;
   cat::verify(true_b.verify() == true);

   cat::maybe<bool> engaged = false;
   cat::verify(engaged.value_or(true) == false);
   cat::maybe<bool> empty;
   cat::verify(empty.value_or(true) == true);

   // `cat::maybe<U>` does not silently convert to `bool`, so the value
   // constructor is not viable when the source is itself a `maybe`. This is
   // what immunizes `cat::maybe<bool>` from the bug.
   static_assert(!cat::is_constructible<bool, cat::maybe<int>>);
   static_assert(!cat::is_implicitly_convertible<cat::maybe<int>, bool>);

   // The converting `maybe<U>` constructor is the only viable candidate, so the
   // inner `int` is converted to `bool`: zero -> false, non-zero -> true.
   // `std::optional` would give `true` regardless because its value constructor
   // would hijack overload resolution via `explicit operator bool()`.
   cat::maybe<int> src_zero = 0;
   cat::maybe<bool> dst_zero(src_zero);
   cat::verify(dst_zero.has_value());
   cat::verify(dst_zero.value() == false);

   cat::maybe<int> src_nonzero = 5;
   cat::maybe<bool> dst_nonzero(src_nonzero);
   cat::verify(dst_nonzero.has_value());
   cat::verify(dst_nonzero.value() == true);

   cat::maybe<int> src_empty;
   cat::maybe<bool> dst_empty(src_empty);
   cat::verify(dst_empty.is_empty());
}

// LWG 3836 / Barry Revzin, "Getting in trouble with mixed construction"
// (https://brevzin.github.io/c++/2023/01/18/optional-construction/). The
// converting `maybe<U>` constructors and assignments are guarded by
// `maybe_converts_from_any_cvref`, so the value constructor wins when the
// element type is itself constructible from the source `maybe`.
$test(maybe_nested_construction) {
   cat::maybe<int> engaged_inner = 42;
   cat::maybe<int> empty_inner;

   // From an engaged `maybe<int>` l-value: the outer must engage and hold the
   // engaged inner, *not* collapse one level via the converting constructor.
   cat::maybe<cat::maybe<int>> outer_lval(engaged_inner);
   cat::verify(outer_lval.has_value());
   cat::verify(outer_lval.value().has_value());
   cat::verify(outer_lval.value().value() == 42);

   // From a disengaged `maybe<int>` l-value: the outer is still engaged, and
   // the wrapped inner is disengaged. Without the guard, the converting
   // constructor would have left the outer disengaged.
   cat::maybe<cat::maybe<int>> outer_empty(empty_inner);
   cat::verify(outer_empty.has_value());
   cat::verify(outer_empty.value().is_empty());

   // Same story for an r-value `maybe<int>`.
   cat::maybe<cat::maybe<int>> outer_rval(cat::maybe<int>{7});
   cat::verify(outer_rval.has_value());
   cat::verify(outer_rval.value().has_value());
   cat::verify(outer_rval.value().value() == 7);

   cat::maybe<cat::maybe<int>> outer_rval_empty(cat::maybe<int>{});
   cat::verify(outer_rval_empty.has_value());
   cat::verify(outer_rval_empty.value().is_empty());

   // Converting copy assignment behaves the same way.
   cat::maybe<cat::maybe<int>> assigned;
   assigned = engaged_inner;
   cat::verify(assigned.has_value());
   cat::verify(assigned.value().has_value());
   cat::verify(assigned.value().value() == 42);

   assigned = empty_inner;
   cat::verify(assigned.has_value());
   cat::verify(assigned.value().is_empty());

   // The guard does not block genuine cross-type conversions, which keeps
   // generic code working: `maybe<long>` is happily constructible from
   // `maybe<int>` because `long` is not constructible from `maybe<int>`.
   static_assert(cat::is_constructible<cat::maybe<long>, cat::maybe<int>&>);
   static_assert(cat::is_constructible<cat::maybe<long>, cat::maybe<int>>);
   cat::maybe<int> src = 99;
   cat::maybe<long> widened(src);
   cat::verify(widened.has_value());
   cat::verify(widened.value() == 99l);

   cat::maybe<long> widened_assigned;
   widened_assigned = src;
   cat::verify(widened_assigned.has_value());
   cat::verify(widened_assigned.value() == 99l);
}

// `cat::maybe<T>` participates in the cat iterable / collection protocol as a
// contiguous range of size 0 or 1, mirroring the C++26 `std::optional` view
// from P3168R1. `maybe<void>` has no traversable value and is not iterable.
//
// P3168R1 Give `std::optional` range support.
// https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p3168r1.html

// Concept-level sanity. Engaged or disengaged, the type is what matters.
static_assert(cat::is_iterable<cat::maybe<int4>>);
static_assert(cat::is_iterable<cat::maybe<int4&>>);
static_assert(cat::is_iterable<cat::maybe_ptr<int4>>);
static_assert(cat::is_iterable<cat::maybe<int4> const>);
static_assert(cat::is_collection<cat::maybe<int4>>);
static_assert(cat::is_bidirectional_collection<cat::maybe<int4>>);
static_assert(cat::is_random_access_collection<cat::maybe<int4>>);
static_assert(cat::is_reverse_iterable<cat::maybe<int4>>);
// `maybe<void>` has no traversable element type, so it is excluded.
static_assert(!cat::is_iterable<cat::maybe<void>>);
static_assert(!cat::is_collection<cat::maybe<void>>);

// `.data()` and `.size()` are the contiguous-range ground truth.
$test(maybe_data_and_size) {
   cat::maybe<int4> engaged = 42;
   cat::verify(engaged.size() == 1u);
   cat::verify(engaged.data() != nullptr);
   cat::verify(*engaged.data() == 42);
   cat::verify(engaged.end() - engaged.begin() == 1);

   cat::maybe<int4> empty;
   cat::verify(empty.size() == 0u);
   cat::verify(empty.data() == nullptr);
   cat::verify(empty.end() - empty.begin() == 0);

   // `maybe<T&>` exposes the referent through `data()`/iteration.
   int4 referent = 7;
   cat::maybe<int4&> ref = referent;
   cat::verify(ref.size() == 1u);
   cat::verify(ref.data() == &referent);
   cat::verify(*ref.data() == 7);
}

// Direct `cat::iterate` against an engaged and a disengaged `maybe`.
$test(maybe_iterate_run_while) {
   cat::maybe<int4> engaged = 11;
   int4 sum = 0;
   cat::iterate(engaged).run_while([&sum](int4 const& x) -> bool {
      sum = sum + x;
      return true;
   });
   cat::verify(sum == 11);

   cat::maybe<int4> empty;
   int4 calls = 0;
   auto const result =
      cat::iterate(empty).run_while([&calls](int4 const&) -> bool {
         ++calls;
         return true;
      });
   cat::verify(result == cat::iteration_result::complete);
   cat::verify(calls == 0);
}

// Terminal algorithms over a `maybe` collapse a 0-or-1 range to a scalar.
$test(maybe_terminal_algorithms) {
   cat::maybe<int4> engaged = 5;
   cat::maybe<int4> empty;

   cat::verify((engaged | cat::sum()) == 5);
   cat::verify((empty | cat::sum()) == 0);

   cat::verify((engaged | cat::count()) == 1u);
   cat::verify((empty | cat::count()) == 0u);

   int4 total = 0;
   engaged | cat::for_each([&total](int4 x) {
      total = total + x;
   });
   cat::verify(total == 5);

   total = 0;
   empty | cat::for_each([&total](int4 x) {
      total = total + x;
   });
   cat::verify(total == 0);
}

// Pipe-and-view composition. The transform fires only when the source is
// engaged.
$test(maybe_pipe_views) {
   cat::maybe<int4> engaged = 6;
   int4 result = engaged
                 | cat::transform([](int4 x) -> int4 {
                      return x * x;
                   })
                 | cat::sum();
   cat::verify(result == 36);

   cat::maybe<int4> empty;
   int4 nothing = empty
                  | cat::transform([](int4 x) -> int4 {
                       return x * x;
                    })
                  | cat::sum();
   cat::verify(nothing == 0);

   // The `filter` view also composes. An engaged value that fails the
   // predicate collapses to an empty pipeline.
   cat::maybe<int4> three = 3;
   int4 filtered = three | cat::filter(cat::is_even) | cat::sum();
   cat::verify(filtered == 0);

   cat::maybe<int4> four = 4;
   filtered = four | cat::filter(cat::is_even) | cat::sum();
   cat::verify(filtered == 4);
}

// Reverse iteration over a `maybe` is the same single-element walk. It just
// has to be well-formed because the type is bidirectional / random-access.
$test(maybe_reverse_iterable) {
   cat::maybe<int4> engaged = 9;
   int4 from_reverse = engaged | cat::reverse() | cat::sum();
   cat::verify(from_reverse == 9);

   cat::maybe<int4> empty;
   from_reverse = empty | cat::reverse() | cat::sum();
   cat::verify(from_reverse == 0);
}

// `cat::next_element` peels a single element off an iteration context and
// hands back a `maybe`, exhausting the context for the second call.
$test(maybe_next_element) {
   cat::maybe<int4> engaged = 21;
   auto ctx = cat::iterate(engaged);
   auto first = cat::next_element(ctx);
   cat::verify(first.has_value());
   cat::verify(first.value() == 21);

   auto second = cat::next_element(ctx);
   cat::verify(second.is_empty());
}

// `cat::or_else(callback)` is a pipe adaptor that dispatches to
// `maybe<T>::or_else(callback)`. An engaged source is propagated unchanged,
// a disengaged source falls through to `callback()`.
$test(maybe_or_else_pipe) {
   cat::maybe<int4> engaged = 5;
   cat::maybe<int4> empty;

   // Engaged sources skip the fallback.
   cat::maybe<int4> kept = engaged | cat::or_else([]() -> cat::maybe<int4> {
                              return 99;
                           });
   cat::verify(kept.has_value());
   cat::verify(kept.value() == 5);

   // Disengaged sources fire the fallback.
   cat::maybe<int4> recovered = empty | cat::or_else([] -> cat::maybe<int4> {
                                   return 99;
                                });
   cat::verify(recovered.has_value());
   cat::verify(recovered.value() == 99);

   // The fallback can return `nullopt` to leave the source disengaged.
   cat::maybe<int4> still_empty = empty | cat::or_else([] -> cat::maybe<int4> {
                                     return cat::nullopt;
                                  });
   cat::verify(still_empty.is_empty());

   // A `void`-returning fallback runs the side effect on an empty source and
   // does not run on an engaged source.
   int4 side_effect = 0;
   engaged | cat::or_else([&side_effect] {
      side_effect = 1;
   });
   cat::verify(side_effect == 0);

   empty | cat::or_else([&side_effect] {
      side_effect = 1;
   });
   cat::verify(side_effect == 1);
}

// The `or_else` adaptor composes inside a larger pipeline. The recovered
// value continues into the next stage just like a regular `maybe`.
$test(maybe_or_else_pipe_chain) {
   cat::maybe<int4> empty;
   cat::maybe<int4> recovered = empty
                                | cat::or_else([] -> cat::maybe<int4> {
                                     return 10;
                                  })
                                | cat::or_else([] -> cat::maybe<int4> {
                                     return 999;
                                  });
   cat::verify(recovered.has_value());
   // First fallback engaged the maybe at 10, so the second never fires.
   cat::verify(recovered.value() == 10);
}

// Equality and ordering on `maybe`, mirroring `std::optional`'s comparison
// operators (https://en.cppreference.com/w/cpp/utility/optional/operator_cmp).
$test(maybe_equality) {
   cat::maybe<int4> a = 5;
   cat::maybe<int4> b = 5;
   cat::maybe<int4> c = 6;
   cat::maybe<int4> empty;
   cat::maybe<int4> empty2;

   // Maybe-vs-maybe.
   cat::verify(a == b);
   cat::verify(!(a == c));
   cat::verify(empty == empty2);
   cat::verify(!(a == empty));
   cat::verify(!(empty == a));

   // C++20 synthesises `!=`.
   cat::verify(a != c);
   cat::verify(a != empty);
   cat::verify(!(a != b));

   // Maybe-vs-value (both orientations via C++20 synthesis).
   cat::verify(a == 5);
   cat::verify(5 == a);
   cat::verify(!(a == 6));
   cat::verify(!(empty == 5));
   cat::verify(empty != 5);

   // Maybe-vs-nullopt.
   cat::verify(empty == cat::nullopt);
   cat::verify(cat::nullopt == empty);
   cat::verify(!(a == cat::nullopt));
   cat::verify(a != cat::nullopt);

   // Cross-type maybe-vs-maybe still goes through the value comparison.
   cat::maybe<int8> wide = 5;
   cat::verify(a == wide);
}

$test(maybe_ordering) {
   cat::maybe<int4> a = 5;
   cat::maybe<int4> bigger = 10;
   cat::maybe<int4> empty;

   // Maybe-vs-maybe. Both engaged: compare values.
   cat::verify((a <=> bigger) < 0);
   cat::verify(a < bigger);
   cat::verify(bigger > a);
   cat::verify(a <= bigger);

   // Engagement asymmetry: disengaged is less than engaged.
   cat::verify(empty < a);
   cat::verify(a > empty);
   cat::verify((empty <=> a) < 0);

   // Both empty: equal.
   cat::maybe<int4> empty2;
   cat::verify((empty <=> empty2) == 0);

   // Maybe-vs-value: `nullopt` is the least element, so an empty maybe is
   // less than any value.
   cat::verify(a == 5);
   cat::verify(empty < 5);
   cat::verify(!(empty > 0));
   cat::verify((empty <=> 0) < 0);
   cat::verify((a <=> 5) == 0);
   cat::verify((a <=> 4) > 0);

   // Maybe-vs-nullopt: nullopt is the least element.
   cat::verify((empty <=> cat::nullopt) == 0);
   cat::verify((a <=> cat::nullopt) > 0);
   cat::verify(a > cat::nullopt);
   cat::verify(!(empty > cat::nullopt));
}

// `maybe<void>` only orders/compares on engagement state.
$test(maybe_void_comparison) {
   cat::maybe<void> engaged = cat::monostate;
   cat::maybe<void> engaged2 = cat::monostate;
   cat::maybe<void> empty;
   cat::maybe<void> empty2;

   cat::verify(engaged == engaged2);
   cat::verify(empty == empty2);
   cat::verify(!(engaged == empty));
   cat::verify(engaged != empty);

   cat::verify(empty == cat::nullopt);
   cat::verify(!(engaged == cat::nullopt));

   cat::verify((engaged <=> engaged2) == 0);
   cat::verify((empty <=> empty2) == 0);
   cat::verify(empty < engaged);
   cat::verify(engaged > empty);
   cat::verify((empty <=> cat::nullopt) == 0);
   cat::verify((engaged <=> cat::nullopt) > 0);
}

static_assert(cat::is_nothrow_default_constructible<cat::maybe<int4>>);
static_assert(cat::is_nothrow_default_constructible<cat::maybe<void>>);

inline int4 g_maybe_ptr_sentinel_target = 0;

struct maybe_incomplete_type;

static_assert(!cat::detail::is_pointer_maybe<maybe_incomplete_type>);
static_assert(cat::detail::is_pointer_maybe<maybe_incomplete_type*>);
static_assert(
   cat::detail::is_pointer_maybe<cat::sentinel<maybe_incomplete_type*, nullptr>>
);

struct maybe_incomplete_holder {
   cat::maybe<maybe_incomplete_type*> plain_ptr;
   cat::maybe_ptr<maybe_incomplete_type> compact_ptr;
};

namespace {

using non_null_niche_ptr_maybe =
   cat::maybe<cat::sentinel<int4*, &g_maybe_ptr_sentinel_target>>;

struct maybe_ptr_base_item {
   int4 base_value = 10;
};

struct maybe_ptr_derived_item : maybe_ptr_base_item {
   int4 derived_value = 20;
};

constinit cat::idx g_maybe_handler_hits{};

void
counting_maybe_assert_handler(cat::source_location const& /*unused*/) {
   ++g_maybe_handler_hits;
}

#ifdef __cpp_exceptions
struct maybe_assert_thrown {};

void
throwing_maybe_assert_handler(cat::source_location const& /*unused*/) {
   throw maybe_assert_thrown{};
}
#endif

auto
make_temp_maybe_ref(int4& target [[clang::lifetimebound]])
   -> cat::maybe<int4&> {
   return target;
}

auto
make_temp_plain_ptr_maybe(int4* p_target [[clang::lifetimebound]])
   -> cat::maybe<int4*> {
   return p_target;
}

auto
make_temp_maybe_ptr(int4* p_target [[clang::lifetimebound]])
   -> cat::maybe_ptr<int4> {
   return p_target;
}

auto
make_temp_sentinel_ptr_maybe(int4* p_target [[clang::lifetimebound]])
   -> non_null_niche_ptr_maybe {
   return p_target;
}

}  // namespace

// `maybe<T&>` observers (`assert`, `verify`, `data`, `begin`, `end`),
// shallow-`const`, `match`, `or_else`, and temporary unwrapping without
// `-Wdangling`.
$test(maybe_reference_observers_and_lifetime) {
   g_maybe_handler_hits = 0u;

   int4 referent = 12;
   cat::maybe<int4&> ref = referent;

   cat::verify(&ref.assert() == &referent);
   cat::verify(&ref.assert(&counting_maybe_assert_handler) == &referent);
   cat::verify(&ref.verify() == &referent);
   cat::verify(&ref.verify(&counting_maybe_assert_handler) == &referent);
   cat::verify(g_maybe_handler_hits == 0u);

   ref.assert() = 15;
   cat::verify(referent == 15);
   ref.verify(&counting_maybe_assert_handler) = 18;
   cat::verify(referent == 18);

   // Disengaged `data()`, `begin()`, and `end()` all yield `nullptr`, and
   // range-for executes zero iterations.
   cat::maybe<int4&> empty_ref;
   cat::verify(empty_ref.data() == nullptr);
   cat::verify(empty_ref.begin() == nullptr);
   cat::verify(empty_ref.end() == nullptr);
   cat::verify(empty_ref.end() - empty_ref.begin() == 0);

   int4 iterations = 0;
   for (int4& element : empty_ref) {
      element = 99;
      ++iterations;
   }
   cat::verify(iterations == 0);

   // `maybe<T&>` is shallow-`const`: observers still yield mutable `T&` /
   // `T*`.
   cat::maybe<int4&> const const_ref = referent;
   static_assert(cat::is_same<decltype(const_ref.value()), int4&>);
   static_assert(cat::is_same<decltype(const_ref.get_ptr()), int4* _Nullable>);
   static_assert(cat::is_same<decltype(const_ref.data()), int4* _Nullable>);
   static_assert(cat::is_same<decltype(const_ref.begin()), int4* _Nullable>);
   static_assert(cat::is_same<decltype(const_ref.end()), int4* _Nullable>);
   static_assert(cat::is_same<decltype(const_ref.assert()), int4&>);
   static_assert(cat::is_same<decltype(const_ref.verify()), int4&>);

   const_ref.value() = 21;
   cat::verify(referent == 21);
   *const_ref.get_ptr() = 22;
   cat::verify(referent == 22);
   const_ref.verify() = 23;
   cat::verify(referent == 23);

   // Temporary unwrapping into local references/pointers must not trigger
   // `-Wdangling`.
   int4 items[2] = {40, 50};
   cat::span<int4> view{items, 2u};
   int4& from_span_verify = view.at(0u).verify();
   int4& from_span_verify_h =
      view.at(0u).verify(&counting_maybe_assert_handler);
   int4& from_span_assert = view.at(1u).assert();
   int4& from_span_assert_h =
      view.at(1u).assert(&counting_maybe_assert_handler);
   int4& from_fn_value = make_temp_maybe_ref(referent).value();
   int4* p_from_temp_ptr = make_temp_maybe_ref(referent).get_ptr();
   int4* p_from_temp_data = make_temp_maybe_ref(referent).data();
   int4* p_from_temp_begin = make_temp_maybe_ref(referent).begin();
   int4* p_from_temp_end = make_temp_maybe_ref(referent).end();

   cat::verify(&from_span_verify == &items[0]);
   cat::verify(&from_span_verify_h == &items[0]);
   cat::verify(&from_span_assert == &items[1]);
   cat::verify(&from_span_assert_h == &items[1]);
   cat::verify(&from_fn_value == &referent);
   cat::verify(p_from_temp_ptr == &referent);
   cat::verify(p_from_temp_data == &referent);
   cat::verify(p_from_temp_begin == &referent);
   cat::verify(p_from_temp_end == &referent + 1);
   cat::verify(g_maybe_handler_hits == 0u);

   // `match()` and `or_else()` on `maybe<T&>`.
   bool matched_ref = false;
   ref.match(
      is_a(cat::nullopt).then_do([&] {
         cat::exit(1);
      }),
      is_a(23).then_do([&] {
         matched_ref = true;
      })
   );
   cat::verify(matched_ref);

   bool matched_empty = false;
   empty_ref.match(is_a(cat::nullopt).then_do([&] {
      matched_empty = true;
   }));
   cat::verify(matched_empty);

   int4 fallback_referent = 77;
   cat::maybe<int4&> kept = ref.or_else([&]() -> cat::maybe<int4&> {
      return fallback_referent;
   });
   cat::verify(&kept.value() == &referent);

   cat::maybe<int4&> recovered = empty_ref.or_else([&]() -> cat::maybe<int4&> {
      return fallback_referent;
   });
   cat::verify(&recovered.value() == &fallback_referent);

   // `maybe<void>` 2-arg handler overloads on disengaged state.
   cat::maybe<void> empty_void;
   empty_void.verify(&counting_maybe_assert_handler);
   cat::verify(g_maybe_handler_hits == 1u);
#ifndef NDEBUG
   empty_void.assert(&counting_maybe_assert_handler);
   cat::verify(g_maybe_handler_hits == 2u);
#endif

#ifdef __cpp_exceptions
   bool caught_verify = false;
   try {
      auto _ = empty_ref.verify(&throwing_maybe_assert_handler);
   } catch (maybe_assert_thrown const&) {
      caught_verify = true;
   }
   cat::verify(caught_verify);

#ifndef NDEBUG
   bool caught_assert = false;
   try {
      auto _ = empty_ref.assert(&throwing_maybe_assert_handler);
   } catch (maybe_assert_thrown const&) {
      caught_assert = true;
   }
   cat::verify(caught_assert);
#endif
#endif
}

// Plain `maybe<T*>` (`!uses_compact_storage`), compact `maybe_ptr<T>`
// (`uses_compact_storage && is_nonnull`), and non-`nullptr`-niche compact
// pointer `maybe<sentinel<T*, &target>>` (`uses_compact_storage &&
// !is_nonnull`).
$test(maybe_pointer_specializations) {
   g_maybe_handler_hits = 0u;
   int4 target = 64;

   // ----- 1. Plain `maybe<int4*>` (`!uses_compact_storage`) -----
   static_assert(sizeof(cat::maybe<int4*>) > sizeof(int4*));
   cat::maybe<int4*> plain_empty;
   cat::verify(plain_empty.is_empty());
   cat::verify(plain_empty.get_ptr() == nullptr);
   cat::verify(plain_empty.data() == nullptr);

   // `nullptr` engages a plain `maybe<int4*>`, distinct from `nullopt`.
   cat::maybe<int4*> plain_null = nullptr;
   cat::verify(plain_null.has_value());
   cat::verify(plain_null.value() == nullptr);
   cat::verify(plain_null.get_ptr() == nullptr);
   cat::verify(plain_null.assert() == nullptr);
   cat::verify(plain_null.verify(&counting_maybe_assert_handler) == nullptr);

   int4 fallback = 99;
   int4* p_local = &target;
   cat::maybe<int4*> plain_engaged = p_local;
   cat::verify(plain_engaged.has_value());
   cat::verify(plain_engaged.value() == &target);
   cat::verify(plain_engaged.get_ptr() == &target);
   cat::verify(plain_engaged.value_or(&fallback) == &target);
   cat::verify(plain_empty.value_or(&fallback) == &fallback);
   cat::verify(plain_engaged.assert() == &target);
   cat::verify(plain_engaged.assert(&counting_maybe_assert_handler) == &target);
   cat::verify(plain_engaged.verify() == &target);
   cat::verify(plain_engaged.verify(&counting_maybe_assert_handler) == &target);

   // `.data()`, `.begin()`, and `.end()` point at the stored pointer inside the
   // `maybe<int4*>`, not the pointee.
   static_assert(cat::is_same<decltype(plain_engaged.data()), int4**>);
   cat::verify(plain_engaged.data() != nullptr);
   cat::verify(*plain_engaged.data() == &target);
   cat::verify(plain_engaged.end() - plain_engaged.begin() == 1);

   plain_engaged = cat::nullopt;
   cat::verify(plain_engaged.is_empty());
   cat::verify(plain_engaged.get_ptr() == nullptr);

   // ----- 2. Non-`nullptr`-niche compact pointer `maybe` -----
   static_assert(sizeof(non_null_niche_ptr_maybe) == sizeof(int4*));
   non_null_niche_ptr_maybe custom_empty;
   cat::verify(custom_empty.is_empty());
   cat::verify(custom_empty.get_ptr() == nullptr);

   // `nullptr` is not the sentinel, so `nullptr` is an engaged value!
   non_null_niche_ptr_maybe custom_null = nullptr;
   cat::verify(custom_null.has_value());
   cat::verify(custom_null.value() == nullptr);
   cat::verify(custom_null.get_ptr() == nullptr);
   cat::verify(custom_null.assert() == nullptr);
   cat::verify(custom_null.assert(&counting_maybe_assert_handler) == nullptr);
   cat::verify(custom_null.verify() == nullptr);
   cat::verify(custom_null.verify(&counting_maybe_assert_handler) == nullptr);

   // Assigning the sentinel address disengages the compact `maybe`.
   custom_null = &g_maybe_ptr_sentinel_target;
   cat::verify(custom_null.is_empty());
   cat::verify(custom_null.get_ptr() == nullptr);

   non_null_niche_ptr_maybe custom_engaged = &target;
   cat::verify(custom_engaged.has_value());
   cat::verify(custom_engaged.value() == &target);
   cat::verify(custom_engaged.get_ptr() == &target);
   cat::verify(custom_engaged.assert() == &target);
   cat::verify(
      custom_engaged.assert(&counting_maybe_assert_handler) == &target
   );
   cat::verify(custom_engaged.verify() == &target);
   cat::verify(
      custom_engaged.verify(&counting_maybe_assert_handler) == &target
   );

   // ----- 3. Compact `maybe_ptr<T>` (`uses_compact_storage && is_nonnull`) ---
   cat::maybe_ptr<int4> mptr_empty;
   cat::verify(mptr_empty.is_empty());
   cat::verify(mptr_empty.get_ptr() == nullptr);

   cat::maybe_ptr<int4> mptr_engaged = &target;
   cat::verify(mptr_engaged.value_or(&fallback) == &target);
   cat::verify(mptr_empty.value_or(&fallback) == &fallback);
   cat::verify(custom_engaged.value_or(&fallback) == &target);
   cat::verify(custom_empty.value_or(&fallback) == &fallback);
   cat::verify(mptr_engaged.assert() == &target);
   cat::verify(mptr_engaged.assert(&counting_maybe_assert_handler) == &target);
   cat::verify(mptr_engaged.verify() == &target);
   cat::verify(mptr_engaged.verify(&counting_maybe_assert_handler) == &target);
   mptr_engaged = nullptr;
   cat::verify(mptr_engaged.is_empty());
   cat::verify(mptr_engaged.get_ptr() == nullptr);

   // Derived-to-base pointer conversions work across pointer `maybe`s.
   maybe_ptr_derived_item derived_item{};
   cat::maybe<maybe_ptr_base_item*> plain_base = &derived_item;
   cat::maybe_ptr<maybe_ptr_base_item> compact_base = &derived_item;
   cat::verify(plain_base.verify()->base_value == 10);
   cat::verify(compact_base.verify()->base_value == 10);

   // Incomplete-pointee holder round-trips null/empty states cleanly.
   maybe_incomplete_holder holder{};
   cat::verify(holder.plain_ptr.is_empty());
   cat::verify(holder.plain_ptr.get_ptr() == nullptr);
   cat::verify(holder.compact_ptr.is_empty());
   cat::verify(holder.compact_ptr.get_ptr() == nullptr);

   // Temporary unwrapping across all three pointer `maybe` regimes without
   // `-Wdangling`.
   int4* p_plain_ver = make_temp_plain_ptr_maybe(&target).verify();
   int4* p_plain_ass = make_temp_plain_ptr_maybe(&target).assert();
   int4* p_plain_val = make_temp_plain_ptr_maybe(&target).value();
   int4* p_plain_get = make_temp_plain_ptr_maybe(&target).get_ptr();

   int4* p_mptr_ver = make_temp_maybe_ptr(&target).verify();
   int4* p_mptr_ass = make_temp_maybe_ptr(&target).assert();
   int4* p_mptr_val = make_temp_maybe_ptr(&target).value();
   int4* p_mptr_get = make_temp_maybe_ptr(&target).get_ptr();

   int4* p_cust_ver = make_temp_sentinel_ptr_maybe(&target).verify();
   int4* p_cust_ass = make_temp_sentinel_ptr_maybe(&target).assert();
   int4* p_cust_val = make_temp_sentinel_ptr_maybe(&target).value();
   int4* p_cust_get = make_temp_sentinel_ptr_maybe(&target).get_ptr();

   cat::verify(p_plain_ver == &target && p_plain_ass == &target);
   cat::verify(p_plain_val == &target && p_plain_get == &target);
   cat::verify(p_mptr_ver == &target && p_mptr_ass == &target);
   cat::verify(p_mptr_val == &target && p_mptr_get == &target);
   cat::verify(p_cust_ver == &target && p_cust_ass == &target);
   cat::verify(p_cust_val == &target && p_cust_get == &target);
   cat::verify(g_maybe_handler_hits == 0u);

#ifdef __cpp_exceptions
   bool caught_plain = false;
   try {
      auto _ = plain_empty.verify(&throwing_maybe_assert_handler);
   } catch (maybe_assert_thrown const&) {
      caught_plain = true;
   }
   cat::verify(caught_plain);

   bool caught_custom = false;
   try {
      auto _ = custom_empty.verify(&throwing_maybe_assert_handler);
   } catch (maybe_assert_thrown const&) {
      caught_custom = true;
   }
   cat::verify(caught_custom);

   bool caught_mptr = false;
   try {
      auto _ = mptr_empty.verify(&throwing_maybe_assert_handler);
   } catch (maybe_assert_thrown const&) {
      caught_mptr = true;
   }
   cat::verify(caught_mptr);
#endif
}

// `consteval` coverage for `maybe<T&>` and all three pointer `maybe` regimes.
$test(maybe_reference_and_pointer_constexpr) {
   constexpr auto ok = [] consteval -> bool {
      int4 x = 31;

      cat::maybe<int4&> empty_ref;
      if (
         !empty_ref.is_empty() || empty_ref.get_ptr() != nullptr
         || empty_ref.data() != nullptr || empty_ref.begin() != nullptr
         || empty_ref.end() != nullptr
      ) {
         return false;
      }

      cat::maybe<int4&> engaged_ref = x;
      if (
         !engaged_ref.has_value() || engaged_ref.value() != 31
         || engaged_ref.get_ptr() != &x || engaged_ref.data() != &x
         || engaged_ref.begin() != &x || engaged_ref.end() != &x + 1
      ) {
         return false;
      }

      cat::maybe<int4*> plain_empty;
      cat::maybe<int4*> plain_null = nullptr;
      cat::maybe<int4*> plain_engaged = &x;
      if (!plain_empty.is_empty() || plain_empty.get_ptr() != nullptr) {
         return false;
      }
      if (
         !plain_null.has_value() || plain_null.value() != nullptr
         || plain_null.get_ptr() != nullptr
      ) {
         return false;
      }
      if (
         !plain_engaged.has_value() || *plain_engaged.value() != 31
         || plain_engaged.get_ptr() != &x
      ) {
         return false;
      }

      cat::maybe_ptr<int4> mptr_empty;
      cat::maybe_ptr<int4> mptr_engaged = &x;
      if (!mptr_empty.is_empty() || mptr_empty.get_ptr() != nullptr) {
         return false;
      }
      if (
         !mptr_engaged.has_value() || *mptr_engaged.value() != 31
         || mptr_engaged.get_ptr() != &x
      ) {
         return false;
      }

      non_null_niche_ptr_maybe custom_empty;
      non_null_niche_ptr_maybe custom_null = nullptr;
      non_null_niche_ptr_maybe custom_engaged = &x;
      if (!custom_empty.is_empty() || custom_empty.get_ptr() != nullptr) {
         return false;
      }
      if (
         !custom_null.has_value() || custom_null.value() != nullptr
         || custom_null.get_ptr() != nullptr
      ) {
         return false;
      }
      if (
         !custom_engaged.has_value() || *custom_engaged.value() != 31
         || custom_engaged.get_ptr() != &x
      ) {
         return false;
      }

      return true;
   }();
   static_assert(ok);
}

// `noexcept` and assignment return-type invariants across `maybe` flavors.
$test(maybe_noexcept_and_assign_types) {
   constexpr bool no_exc = !__has_feature(cxx_exceptions);

   int4 x = 1;
   cat::maybe<int4> val = 1;
   cat::maybe<void> unit = cat::monostate;
   cat::maybe<int4&> ref = x;
   cat::maybe<int4*> plain_ptr = &x;
   cat::maybe_ptr<int4> compact_ptr = &x;
   non_null_niche_ptr_maybe sentinel_ptr = &x;

   // Assignment operators return the derived `maybe<T>&`, not `maybe_base<T>&`.
   static_assert(cat::is_same<decltype(val = 2), cat::maybe<int4>&>);
   static_assert(cat::is_same<decltype(val = cat::nullopt), cat::maybe<int4>&>);
   static_assert(cat::is_same<decltype(ref = x), cat::maybe<int4&>&>);
   static_assert(
      cat::is_same<decltype(ref = cat::nullopt), cat::maybe<int4&>&>
   );
   static_assert(cat::is_same<decltype(plain_ptr = &x), cat::maybe<int4*>&>);
   static_assert(
      cat::is_same<decltype(compact_ptr = &x), cat::maybe_ptr<int4>&>
   );
   static_assert(
      cat::is_same<decltype(sentinel_ptr = &x), non_null_niche_ptr_maybe&>
   );

   // Checked accessors follow `noexcept(!__has_feature(cxx_exceptions))`.
   static_assert(noexcept(val.value()) == no_exc);
   static_assert(noexcept(val.assert()) == no_exc);
   static_assert(
      noexcept(val.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(val.verify()) == no_exc);
   static_assert(
      noexcept(val.verify(&counting_maybe_assert_handler)) == no_exc
   );

   static_assert(noexcept(unit.value()) == no_exc);
   static_assert(noexcept(unit.assert()) == no_exc);
   static_assert(
      noexcept(unit.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(unit.verify()) == no_exc);
   static_assert(
      noexcept(unit.verify(&counting_maybe_assert_handler)) == no_exc
   );

   static_assert(noexcept(ref.value()) == no_exc);
   static_assert(noexcept(ref.assert()) == no_exc);
   static_assert(
      noexcept(ref.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(ref.verify()) == no_exc);
   static_assert(
      noexcept(ref.verify(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(ref.get_ptr()));
   static_assert(noexcept(ref.data()));
   static_assert(noexcept(ref.begin()));
   static_assert(noexcept(ref.end()));

   static_assert(noexcept(plain_ptr.value()) == no_exc);
   static_assert(noexcept(plain_ptr.assert()) == no_exc);
   static_assert(
      noexcept(plain_ptr.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(plain_ptr.verify()) == no_exc);
   static_assert(
      noexcept(plain_ptr.verify(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(plain_ptr.get_ptr()));

   static_assert(noexcept(compact_ptr.value()) == no_exc);
   static_assert(noexcept(compact_ptr.assert()) == no_exc);
   static_assert(
      noexcept(compact_ptr.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(compact_ptr.verify()) == no_exc);
   static_assert(
      noexcept(compact_ptr.verify(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(compact_ptr.get_ptr()));

   static_assert(noexcept(sentinel_ptr.value()) == no_exc);
   static_assert(noexcept(sentinel_ptr.assert()) == no_exc);
   static_assert(
      noexcept(sentinel_ptr.assert(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(sentinel_ptr.verify()) == no_exc);
   static_assert(
      noexcept(sentinel_ptr.verify(&counting_maybe_assert_handler)) == no_exc
   );
   static_assert(noexcept(sentinel_ptr.get_ptr()));
}

template <typename T, typename U>
concept is_assignable_to_temporary =
   requires(T&& target, U&& source) { cat::move(target) = $fwd(source); };

$test(maybe_reference_temporary_assignment) {
   int4 value = 1;
   int4 other = 2;

   // Rebinding an lvalue `maybe<T&>` still works.
   cat::maybe<int4&> reference = value;
   reference = other;
   cat::verify(&reference.verify() == &other);

   // Assigning to a temporary would only rebind the temporary, so it is
   // ill-formed. `.value()` assigns through it.
   static_assert(!is_assignable_to_temporary<cat::maybe<int4&>, int4&>);
   static_assert(
      !is_assignable_to_temporary<cat::maybe<int4&>, cat::maybe<int4&>>
   );
   static_assert(is_assignable_to_temporary<cat::maybe<int4>, int4>);
   cat::maybe<int4&>(value).value() = 3;
   cat::verify(value == 3);
}

namespace {
// A type that is copyable but not trivially copy-assignable, which used to
// delete `maybe`'s own assignment operators.
struct non_trivially_assignable {
   int4 value;

   constexpr non_trivially_assignable(int4 in_value) : value(in_value) {
   }

   constexpr non_trivially_assignable(non_trivially_assignable const&) =
      default;

   constexpr auto
   operator=(non_trivially_assignable const& other)
      -> non_trivially_assignable& {
      value = other.value;
      return *this;
   }
};
}  // namespace

$test(maybe_assign_non_trivially_assignable) {
   using maybe_type = cat::maybe<non_trivially_assignable>;
   static_assert(!cat::is_trivially_copy_assignable<non_trivially_assignable>);
   static_assert(cat::is_copy_assignable<maybe_type>);
   static_assert(cat::is_move_assignable<maybe_type>);

   maybe_type const one = non_trivially_assignable(1);
   maybe_type const empty = cat::nullopt;
   maybe_type target;

   // Empty to engaged.
   target = one;
   cat::verify(target.value().value == 1);
   // Engaged to engaged, by move.
   target = maybe_type(non_trivially_assignable(2));
   cat::verify(target.value().value == 2);
   // Engaged to empty.
   target = empty;
   cat::verify(!target.has_value());
   // Empty to empty.
   target = empty;
   cat::verify(!target.has_value());

   // `maybe` assignment is usable in constant evaluation.
   static_assert([] {
      maybe_type left;
      maybe_type const right = non_trivially_assignable(3);
      left = right;
      return left.value().value == 3;
   }());
}

// Views are trivially copy-assignable, so `maybe` of a view is too.
$test(maybe_assign_views) {
   static_assert(cat::is_trivially_copy_assignable<cat::str_view>);
   static_assert(cat::is_trivially_copy_assignable<cat::zstr_view>);
   static_assert(cat::is_trivially_copy_assignable<cat::maybe<cat::str_view>>);
   static_assert(cat::is_trivially_copy_assignable<cat::maybe<cat::zstr_view>>);
   // Trivially assignable types keep trivial assignment.
   static_assert(cat::is_trivially_copy_assignable<cat::maybe<int4>>);
   static_assert(cat::is_trivially_move_assignable<cat::maybe<int4>>);

   cat::maybe<cat::zstr_view> const hello = cat::zstr_view("hello");
   cat::maybe<cat::zstr_view> target;
   target = hello;
   cat::verify(target.value() == "hello");
   // A `zstr_view` keeps its null terminator through assignment.
   cat::verify(target.value().size() == hello.value().size());
   target = cat::maybe<cat::zstr_view>();
   cat::verify(!target.has_value());
}

$test(maybe_format) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(4_uki).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = make_allocator_linear(page);

   // Value storage.
   cat::maybe<int4> some = 7;
   cat::maybe<int4> none;
   cat::verify(
      cat::fmt(allocator, "{} {}", some, none).verify() == "7 nullopt"
   );

   // A disengaged `maybe` formats the same after it was reset.
   allocator.reset();
   some = cat::nullopt;
   cat::verify(cat::fmt(allocator, "{}", some).verify() == "nullopt");

   // `maybe<void>` formats its `monostate`.
   allocator.reset();
   cat::maybe<void> engaged_void = cat::monostate;
   cat::maybe<void> empty_void;
   cat::verify(
      cat::fmt(allocator, "{} {}", engaged_void, empty_void).verify()
      == "monostate nullopt"
   );

   // Strings are unquoted at the top level.
   allocator.reset();
   cat::maybe<cat::str_view> some_text = cat::str_view("cat");
   cat::maybe<cat::str_view> no_text;
   cat::verify(
      cat::fmt(allocator, "{} {}", some_text, no_text).verify() == "cat nullopt"
   );

   // Reference storage formats the referent, and sees changes to it.
   allocator.reset();
   int4 referent = 3;
   cat::maybe<int4&> some_reference = referent;
   cat::maybe<int4&> no_reference;
   referent = 4;
   cat::verify(
      cat::fmt(allocator, "{} {}", some_reference, no_reference).verify()
      == "4 nullopt"
   );

   allocator.reset();
   cat::maybe<int4 const&> const_reference = referent;
   cat::verify(cat::fmt(allocator, "{}", const_reference).verify() == "4");

   // Compact storage.
   allocator.reset();
   cat::maybe_non_zero<int4> some_non_zero = 5;
   cat::maybe_non_zero<int4> no_non_zero;
   cat::verify(
      cat::fmt(allocator, "{} {}", some_non_zero, no_non_zero).verify()
      == "5 nullopt"
   );

   allocator.reset();
   cat::maybe_non_negative<int4> zero = 0;
   cat::maybe_non_negative<int4> no_non_negative;
   cat::verify(
      cat::fmt(allocator, "{} {}", zero, no_non_negative).verify()
      == "0 nullopt"
   );

   // `idx` opts into compact storage by default.
   allocator.reset();
   cat::maybe<cat::idx> some_idx = 9u;
   cat::maybe<cat::idx> no_idx;
   cat::verify(
      cat::fmt(allocator, "{} {}", some_idx, no_idx).verify() == "9 nullopt"
   );

   allocator.reset();
   int4 pointee = 0;
   cat::maybe_ptr<int4> some_pointer = &pointee;
   cat::maybe_ptr<int4> no_pointer;
   cat::verify(
      cat::fmt(allocator, "{}", some_pointer).verify()
      == cat::fmt(allocator, "{}", &pointee).verify()
   );
   cat::verify(cat::fmt(allocator, "{}", no_pointer).verify() == "nullopt");

   // Nested `maybe` only prints the innermost state.
   allocator.reset();
   cat::maybe<cat::maybe<int4>> nested_some = cat::maybe<int4>(1);
   cat::maybe<cat::maybe<int4>> nested_inner_none = cat::maybe<int4>();
   cat::maybe<cat::maybe<int4>> nested_none;
   cat::verify(
      cat::fmt(
         allocator, "{} {} {}", nested_some, nested_inner_none, nested_none
      )
         .verify()
      == "1 nullopt nullopt"
   );

   // Inside a tuple, debug format propagates so held strings are quoted.
   allocator.reset();
   auto tuple = cat::make_tuple(some_text, no_text, cat::maybe<int4>(2));
   cat::verify(
      cat::fmt(allocator, "{}", tuple).verify() == R"(("cat", nullopt, 2))"
   );

   // A `maybe` of a tuple formats the tuple.
   allocator.reset();
   cat::maybe<cat::tuple<int4, cat::str_view>> some_tuple =
      cat::make_tuple(int4(1), cat::str_view("two"));
   cat::verify(
      cat::fmt(allocator, "{}", some_tuple).verify() == R"((1, "two"))"
   );

   // Specifiers forward to the held value's formatter.
   allocator.reset();
   cat::verify(
      cat::fmt(allocator, "{:?} {:?}", some_text, no_text).verify()
      == R"("cat" nullopt)"
   );

   allocator.reset();
   auto debug_int = cat::fmt(allocator, "{:?}", some);
   cat::verify(debug_int.is_empty());
   cat::verify(
      debug_int.error() == cat::format_errors::unknown_format_specifier
   );

   allocator.reset();
   auto unknown_spec = cat::fmt(allocator, "{:x}", none);
   cat::verify(unknown_spec.is_empty());
   cat::verify(
      unknown_spec.error() == cat::format_errors::unknown_format_specifier
   );

   allocator.reset();
   cat::verify(cat::fmt(allocator, "[{:}]", none).verify() == "[nullopt]");
}

$test(maybe_swap) {
   cat::maybe<int4> left = 1;
   cat::maybe<int4> right = 2;
   left.swap(right);
   cat::verify(left.value() == 2);
   cat::verify(right.value() == 1);

   cat::maybe<int4> empty{cat::nullopt};
   cat::swap(left, empty);
   cat::verify(!left.has_value());
   cat::verify(empty.value() == 2);

   static_assert(cat::is_nothrow_swappable<cat::maybe<int4>>);
}

static_assert(cat::is_trivially_relocatable<cat::maybe<relocatable_probe>>);
static_assert(!cat::is_trivially_relocatable<cat::maybe<self_referential>>);
static_assert(cat::is_trivially_relocatable<cat::maybe<int4&>>);
