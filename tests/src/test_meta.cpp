#include <cat/compare>
#include <cat/meta>
#include <cat/string>
#include <cat/tuple>

#include "../relocatable_probe.hpp"
#include "../unit_tests.hpp"

namespace {
void
test_is_function() {
}

consteval auto
constexpr_assertions_pass() -> bool {
   cat::verify(true);
   cat::verify(true, cat::default_assert_handler);
   cat::verify(true, "constexpr verify");
   cat::assert(true);
   cat::assert(true, cat::default_assert_handler);
   cat::assert(true, "constexpr assert");
   return true;
}

static_assert(constexpr_assertions_pass());

template <bool>
struct constexpr_assertion_result {};

template <bool condition>
concept can_constexpr_verify =
   requires {
      typename constexpr_assertion_result<[] consteval {
         cat::verify(condition);
         return true;
      }()>;
   };

template <bool condition>
concept can_constexpr_assert =
   requires {
      typename constexpr_assertion_result<[] consteval {
         cat::assert(condition);
         return true;
      }()>;
   };

static_assert(can_constexpr_verify<true>);
static_assert(!can_constexpr_verify<false>);
static_assert(can_constexpr_assert<true>);
static_assert(!can_constexpr_assert<false>);

struct members {
   int member_variable;

   void
   member_function() {
   }
};

template <typename T>
class templated_one {};

template <typename T>
class templated_two {};

}  // namespace

$test(meta_is_structural) {
   using namespace cat;

   struct structural_type {
      int value;
      constexpr auto
      operator==(structural_type const&) const -> bool = default;
   };

   class non_structural_type {
    private:
      [[maybe_unused]]
      int _;
   };

   static_assert(is_structural<int>);
   static_assert(is_structural<int*>);
   static_assert(is_structural<structural_type>);
   static_assert(!is_structural<non_structural_type>);
}

$test(meta_is_same_either_neither) {
   using namespace cat;

   static_assert(is_same<int, int>);
   static_assert(!is_same<int, unsigned int>);
   static_assert(is_same_unqual<int, int const>);
   static_assert(is_same_unqual<int const volatile, int>);
   static_assert(!is_same_unqual<int, unsigned int const>);
   static_assert(!is_same_unqual<int&, int>);

   static_assert(is_either<int, int>);
   static_assert(is_either<int, unsigned int, int>);
   static_assert(is_either<int, char, short, int, long>);
   static_assert(!is_either<int, unsigned int>);
   static_assert(!is_either<int, char, short, long>);
   static_assert(!is_either<int>);

   static_assert(is_neither<int, unsigned int>);
   static_assert(is_neither<int, char, short, long>);
   static_assert(is_neither<int>);
   static_assert(!is_neither<int, int>);
   static_assert(!is_neither<int, unsigned int, int>);
   static_assert(!is_neither<int, char, short, int, long>);
}

$test(meta_enum_class_union) {
   using namespace cat;

   enum enum_type : int {
   };

   enum class enum_class_type : int {
   };

   struct struct_type {};

   class class_type {};

   union union_type {};

   static_assert(!is_enum<int>);
   static_assert(!is_enum<struct_type>);
   static_assert(!is_enum<class_type>);
   static_assert(!is_enum<union_type>);
   static_assert(is_enum<enum_type>);
   static_assert(is_enum<enum_class_type>);

   static_assert(!is_scoped_enum<int>);
   static_assert(!is_scoped_enum<struct_type>);
   static_assert(!is_scoped_enum<class_type>);
   static_assert(!is_scoped_enum<union_type>);
   static_assert(!is_scoped_enum<enum_type>);
   static_assert(is_scoped_enum<enum_class_type>);

   static_assert(!is_class<int>);
   static_assert(!is_class<enum_type>);
   static_assert(!is_class<enum_class_type>);
   static_assert(!is_class<union_type>);
   static_assert(is_class<struct_type>);
   static_assert(is_class<class_type>);

   static_assert(is_union<union_type>);
   static_assert(!is_union<int>);
   static_assert(!is_union<enum_type>);
   static_assert(!is_union<enum_class_type>);
   static_assert(!is_union<struct_type>);
   static_assert(!is_union<class_type>);
}

$test(meta_is_pointer) {
   using namespace cat;

   static_assert(is_pointer<int*>);
   static_assert(is_pointer<int* const>);
   static_assert(!is_pointer<int>);
   static_assert(!is_pointer<int*&>);
}

$test(meta_is_arithmetic) {
   using namespace cat;

   static_assert(is_arithmetic<int>);
   static_assert(is_arithmetic<float>);
   static_assert(!is_arithmetic<void>);
}

$test(meta_reference_traits) {
   using namespace cat;

   static_assert(is_reference<int&>);
   static_assert(is_reference<int const&>);
   static_assert(!is_reference<int>);

   static_assert(is_referenceable<int>);
   static_assert(is_referenceable<int&>);
   static_assert(is_referenceable<int&&>);
   static_assert(!is_referenceable<void>);

   // TODO: Use `is_same`:
   static_assert(!is_reference<remove_reference<int>>);
   static_assert(!is_reference<remove_reference<int&>>);
   static_assert(!is_reference<remove_reference<int&&>>);
   static_assert(!is_reference<remove_reference<int const&>>);
   static_assert(!is_reference<remove_reference<int const&&>>);

   // TODO: Test `decay`.

   static_assert(is_reference<add_lvalue_reference<int>>);
   static_assert(is_reference<add_lvalue_reference<int&>>);
   static_assert(is_reference<add_lvalue_reference<int&&>>);
   static_assert(is_reference<add_lvalue_reference<int const&>>);
   static_assert(is_reference<add_lvalue_reference<int const&&>>);

   static_assert(is_reference<add_rvalue_reference<int>>);
   static_assert(is_reference<add_rvalue_reference<int&>>);
   static_assert(is_reference<add_rvalue_reference<int&&>>);

   static_assert(is_reference<add_rvalue_reference<int>>);
   static_assert(is_reference<add_rvalue_reference<int const&>>);
   static_assert(is_reference<add_rvalue_reference<int const&&>>);

   static_assert(!is_lvalue_reference<int>);
   static_assert(is_lvalue_reference<int&>);
   static_assert(is_lvalue_reference<int const&>);
   static_assert(!is_lvalue_reference<int&&>);
   static_assert(!is_lvalue_reference<int const&&>);

   static_assert(is_lvalue_reference<add_lvalue_reference<int>>);
   static_assert(is_lvalue_reference<add_lvalue_reference<int&>>);
   static_assert(is_lvalue_reference<add_lvalue_reference<int&&>>);

   static_assert(!is_rvalue_reference<int>);
   static_assert(!is_rvalue_reference<int&>);
   static_assert(is_rvalue_reference<int&&>);
   static_assert(is_rvalue_reference<int const&&>);

   static_assert(is_rvalue_reference<add_rvalue_reference<int>>);
   // This is supposed to hold false, even with `std::add_rvalue_reference_t`:
   static_assert(!is_rvalue_reference<add_rvalue_reference<int&>>);
   static_assert(is_rvalue_reference<add_rvalue_reference<int&&>>);
}

$test(meta_value_category) {
   using namespace cat;

   // `is_forwarding_move` matches rvalue-ref types (after `T&&`
   // collapsing) and top-level non-const value types (which deduce as
   // rvalue arguments under perfect-forwarding). Const value types are
   // excluded so a `is_forwarding_move auto&&` parameter cannot shadow
   // a `T const&` overload.
   static_assert(is_forwarding_move<int>);
   static_assert(!is_forwarding_move<int const>);
   static_assert(!is_forwarding_move<int&>);
   static_assert(!is_forwarding_move<int const&>);
   static_assert(is_forwarding_move<int&&>);
   static_assert(is_forwarding_move<int const&&>);
}

// Used by `meta_value_category_forwarding`. A local class cannot declare
// member templates, so the templated forwarding ctor forces this type to
// live at file scope.
namespace {
struct forwarding_sink {
   int kind = 0;
   forwarding_sink() = default;

   forwarding_sink(forwarding_sink const& /*other*/) : kind(1) {
   }

   // This should constrain move constructor so that it doesn't shadow non-const
   // `forwarding_sink&`.
   forwarding_sink(cat::is_forwarding_move auto&& /*other*/) : kind(2) {
   }

   constexpr auto
   access(this cat::is_lvalue_reference auto&& self) -> int {
      return self.kind + 10;
   }

   constexpr auto
   access(this cat::is_forwarding_move auto&& self) -> int {
      return self.kind + 20;
   }
};
}  // namespace

$test(meta_invocable_r) {
   using namespace cat;

   auto make_int = [] -> int {
      return 1;
   };
   auto make_int_nothrow = [] noexcept -> int {
      return 1;
   };
   auto take_int = [](int) {
   };

   // Any result converts to `void`.
   static_assert(is_invocable_r<void, decltype(make_int)>);
   static_assert(is_invocable_r<long, decltype(make_int)>);
   static_assert(!is_invocable_r<int*, decltype(make_int)>);
   static_assert(is_invocable_r<void, decltype(take_int), int>);
   static_assert(!is_invocable_r<void, decltype(take_int), int*>);
   // Binding a reference to the returned temporary would dangle.
   static_assert(!is_invocable_r<int const&, decltype(make_int)>);

   static_assert(!is_nothrow_invocable_r<int, decltype(make_int)>);
   static_assert(is_nothrow_invocable_r<int, decltype(make_int_nothrow)>);
   static_assert(is_nothrow_invocable_r<void, decltype(make_int_nothrow)>);
   static_assert(!is_nothrow_invocable_r<int*, decltype(make_int_nothrow)>);
}

$test(meta_value_category_forwarding) {
   using namespace cat;

   // `is_lvalue_reference` constraining a forwarding-reference parameter
   // binds only to l-value callers, r-value arguments (including const
   // r-values, which can still dangle a returned view) are rejected via
   // SFINAE. This is the canonical "borrowing observer" pattern that
   // `cat::container::subspan` and friends use to refuse to return a view
   // into an r-value. Generic lambdas are the closure exception to the
   // local-class member-template ban, so this fits inside the test.
   auto borrow = []<is_lvalue_reference T>(T&& /*x*/) {
   };

   static_assert(is_invocable<decltype(borrow), int&>);
   static_assert(is_invocable<decltype(borrow), int const&>);
   static_assert(!is_invocable<decltype(borrow), int>);
   static_assert(!is_invocable<decltype(borrow), int const>);
   static_assert(!is_invocable<decltype(borrow), int&&>);
   static_assert(!is_invocable<decltype(borrow), int const&&>);

   int x = 5;
   borrow(x);

   // `is_forwarding_move` keeps the templated forwarding ctor from
   // hijacking the copy ctor: l-value arguments route to the copy ctor
   // (kind 1), r-values route to the forwarding ctor (kind 2). Without the
   // constraint, the template's identity reference binding would beat the
   // copy ctor's cv-adjusted binding for l-values.
   forwarding_sink a;
   forwarding_sink lcopy(a);
   cat::verify(lcopy.kind == 1);

   forwarding_sink const b;
   forwarding_sink lconstcopy(b);  // NOLINT
   cat::verify(lconstcopy.kind == 1);

   forwarding_sink rmove(cat::move(a));
   cat::verify(rmove.kind == 2);

   forwarding_sink rconstmove(cat::move(b));  // NOLINT
   cat::verify(rconstmove.kind == 1);

   forwarding_sink other(42);
   cat::verify(other.kind == 2);

   // The same constraints work on member function parameters via deducing
   // `this`. Two `access` overloads partition l-value and non-const
   // r-value callers: l-value calls dispatch to the `is_lvalue_reference`
   // overload (`kind + 10`) and non-const r-value calls dispatch to the
   // `is_forwarding_move` overload (`kind + 20`). Const r-values
   // (`cat::move(b)`) deliberately fall in the gap and are ill-formed,
   // mirroring the dangling-prevention behavior of `subspan`.
   cat::verify(lcopy.access() == 11);
   cat::verify(b.access() == 10);
   cat::verify(cat::move(rmove).access() == 22);
}

$test(meta_const_volatile) {
   using namespace cat;

   static_assert(is_const<int const>);
   static_assert(!is_const<int>);
   static_assert(!is_const<int const&>);
   static_assert(!is_const<int&&>);
   static_assert(!is_const<int const*>);

   static_assert(is_const<add_const<int>>);
   static_assert(is_const<add_const<int const>>);
   static_assert(!is_const<remove_const<int>>);
   static_assert(!is_const<remove_const<int const>>);

   static_assert(is_const_ref<int const>);
   static_assert(!is_const_ref<int>);
   static_assert(is_const_ref<int const&>);
   static_assert(!is_const_ref<int const*>);

   static_assert(is_const_ref<add_const<int>>);
   static_assert(is_const_ref<add_const<int const>>);
   static_assert(!is_const_ref<remove_const<int>>);
   static_assert(!is_const_ref<remove_const<int const>>);

   static_assert(is_same<add_const<int>, int const>);
   static_assert(is_same<add_const<int&>, int const&>);
   static_assert(is_same<add_const<int&&>, int const&&>);
   static_assert(is_same<add_const<int const>, int const>);
   static_assert(is_same<add_const<int const&>, int const&>);
   static_assert(is_same<add_const<int const&&>, int const&&>);

   static_assert(is_same<add_const<int volatile>, int const volatile>);
   static_assert(is_same<add_const<int volatile&>, int const volatile&>);
   static_assert(is_same<add_const<int volatile&&>, int const volatile&&>);
   static_assert(is_same<add_const<int const volatile>, int const volatile>);
   static_assert(is_same<add_const<int const volatile&>, int const volatile&>);
   static_assert(
      is_same<add_const<int const volatile&&>, int const volatile&&>
   );

   static_assert(is_same<add_volatile<int>, int volatile>);
   static_assert(is_same<add_volatile<int&>, int volatile&>);
   static_assert(is_same<add_volatile<int&&>, int volatile&&>);
   static_assert(is_same<add_volatile<int volatile>, int volatile>);
   static_assert(is_same<add_volatile<int volatile&>, int volatile&>);
   static_assert(is_same<add_volatile<int volatile&&>, int volatile&&>);

   static_assert(is_same<add_volatile<int const>, int const volatile>);
   static_assert(is_same<add_volatile<int const&>, int const volatile&>);
   static_assert(is_same<add_volatile<int const&&>, int const volatile&&>);
   static_assert(is_same<add_volatile<int const volatile>, int const volatile>);
   static_assert(
      is_same<add_volatile<int const volatile&>, int const volatile&>
   );
   static_assert(
      is_same<add_volatile<int const volatile&&>, int const volatile&&>
   );
}

$test(meta_integral_signedness) {
   using namespace cat;

   class class_type {};

   struct signed_type {
      int data;
      constexpr signed_type(int value) : data(value) {};

      constexpr auto
      operator<(signed_type other) const -> bool {
         return data < other.data;
      }
   };

   static_assert(is_signed<int>);
   static_assert(is_signed<signed_type>);
   static_assert(!is_signed<unsigned int>);
   static_assert(!is_signed<class_type>);

   static_assert(is_unsigned<unsigned int>);
   static_assert(is_unsigned<class_type>);
   static_assert(!is_unsigned<int>);
   static_assert(!is_unsigned<signed_type>);

   static_assert(is_integral<int>);
   static_assert(is_integral<int4>);
   static_assert(is_integral<uint8>);
   static_assert(is_integral<int const>);
   static_assert(is_integral<int4 const>);
   static_assert(is_integral<uint8 const>);

   static_assert(is_signed_integral<int>);
   static_assert(is_signed_integral<int4>);
   static_assert(!is_signed_integral<uint8>);
   static_assert(is_signed_integral<int const>);
   static_assert(is_signed_integral<int4 const>);
   static_assert(!is_signed_integral<uint8 const>);

   static_assert(!is_unsigned_integral<int>);
   static_assert(!is_unsigned_integral<int4>);
   static_assert(is_unsigned_integral<uint8>);
   static_assert(!is_unsigned_integral<int const>);
   static_assert(!is_unsigned_integral<int4 const>);
   static_assert(is_unsigned_integral<uint8 const>);
}

$test(meta_copy_type_traits) {
   using namespace cat;

   static_assert(is_same<copy_const_from<int, int>, int>);
   static_assert(is_same<copy_const_from<int const, int>, int const>);
   static_assert(is_same<copy_const_from<int, int const>, int>);
   static_assert(is_same<copy_const_from<int const&, int>, int const>);
   static_assert(is_same<copy_const_from<int const&&, int>, int const>);
   static_assert(is_same<copy_const_from<int&, int const>, int>);
   static_assert(is_same<copy_const_from<int&&, int const>, int>);

   static_assert(is_same<copy_cv_from<int, int>, int>);
   static_assert(is_same<copy_cv_from<int, int const>, int>);
   static_assert(is_same<copy_cv_from<int const, int>, int const>);
   static_assert(is_same<copy_cv_from<int const&, int>, int const>);
   static_assert(is_same<copy_cv_from<int const&&, int>, int const>);
   static_assert(is_same<copy_cv_from<int&, int const>, int>);
   static_assert(is_same<copy_cv_from<int&&, int const>, int>);

   static_assert(is_same<copy_ref_from<int, int>, int>);
   static_assert(is_same<copy_ref_from<int const, int>, int>);
   static_assert(is_same<copy_ref_from<int const&, int>, int&>);
   static_assert(is_same<copy_ref_from<int const&&, int>, int&&>);
   static_assert(is_same<copy_ref_from<int, int const>, int const>);
   static_assert(is_same<copy_ref_from<int&, int const>, int const&>);
   static_assert(is_same<copy_ref_from<int&&, int const>, int const&&>);

   static_assert(is_same<copy_cvref_from<int, int>, int>);
   static_assert(is_same<copy_cvref_from<int const, int>, int const>);
   static_assert(is_same<copy_cvref_from<int const&, int>, int const&>);
   static_assert(is_same<copy_cvref_from<int const&&, int>, int const&&>);
   static_assert(is_same<copy_cvref_from<int, int const>, int>);
   static_assert(is_same<copy_cvref_from<int&, int const>, int&>);
   static_assert(is_same<copy_cvref_from<int&&, int const>, int&&>);
   static_assert(is_same<copy_cvref_from<int const, int&>, int const>);
}

$test(meta_function_enum_and_common_type) {
   using namespace cat;

   auto lambda = []() {
      return 0;
   };

   static_assert(!is_function<int>);
   static_assert(!is_function<int const>);
   static_assert(is_function<int(int)>);
   static_assert(is_function<decltype(test_is_function)>);
   static_assert(!is_function<decltype(lambda)>);

   auto p_decayed_lambda = +[] {
   };
   static_assert(is_pointer<decltype(p_decayed_lambda)>);
   static_assert(is_pointer<decltype(+[] {
   })>);
   static_assert(!is_pointer<decltype([] {
   })>);

   enum enum_type : int {
   };

   enum class enum_class_type : int {
   };

   static_assert(is_same<underlying_type<enum_type>, int>);
   static_assert(is_same<underlying_type<enum_class_type>, int>);

   static_assert(is_sizable<int>);
   static_assert(!is_sizable<void>);

   static_assert(is_same<common_type<int, long int>, long int>);
   static_assert(is_same<common_type<long int>, long int>);
   static_assert(is_same<common_type<int, int>, int>);
   static_assert(is_same<common_type<int const, int>, int>);
   static_assert(
      is_same<common_type<int, long int, unsigned long int>, unsigned long int>
   );
}

$test(meta_common_reference) {
   using namespace cat;

   static_assert(is_same<common_reference<int, int>, int>);
   static_assert(is_same<common_reference<int&, int&>, int&>);
   static_assert(is_same<common_reference<int&&, int&&>, int&&>);
   static_assert(is_same<common_reference<int, int&>, int>);
   static_assert(is_same<common_reference<int&, int>, int>);
   static_assert(is_same<common_reference<int&&, int>, int>);
   static_assert(is_same<common_reference<int, int&&>, int>);

   static_assert(is_same<common_reference<int const, int>, int>);
   static_assert(is_same<common_reference<int const&, int&>, int const&>);
   static_assert(is_same<common_reference<int const&&, int&&>, int const&&>);
   static_assert(is_same<common_reference<int, int const>, int>);
   static_assert(is_same<common_reference<int&, int const&>, int const&>);
   static_assert(is_same<common_reference<int&&, int const&&>, int const&&>);

   static_assert(is_same<common_reference<int&, int&&>, int const&>);
   static_assert(is_same<common_reference<int const&&, int&>, int const&>);
   static_assert(is_same<common_reference<int&, int const&&>, int const&>);
   static_assert(is_same<common_reference<int const&, int&&>, int const&>);
   static_assert(is_same<common_reference<int, int, int&>, int>);

   // `cat::reference_wrapper<T>` participates in `common_reference` as a
   // transparent proxy for `T&`.
   static_assert(is_same<common_reference<reference_wrapper<int>, int&>, int&>);
   static_assert(is_same<common_reference<int&, reference_wrapper<int>>, int&>);
   static_assert(
      is_same<
         common_reference<reference_wrapper<int>, reference_wrapper<int>>, int&>
   );
   static_assert(
      is_same<
         common_reference<reference_wrapper<int const>, int const&>, int const&>
   );
   static_assert(
      is_same<common_reference<reference_wrapper<int>, int const&>, int const&>
   );
   // `is_reference_wrapper` holds for any `cat::reference_wrapper<T>`,
   // including partial specializations.
   static_assert(is_reference_wrapper<reference_wrapper<int>>);
   static_assert(is_reference_wrapper<reference_wrapper<int> const&>);
   static_assert(!is_reference_wrapper<int>);
   static_assert(!is_reference_wrapper<int*>);
   static_assert(is_same<unwrap_reference<int const&>, int const&>);
   static_assert(is_same<unwrap_reference<reference_wrapper<int>>, int&>);
   static_assert(is_same<unwrap_ref_decay<int const&>, int>);
   static_assert(
      is_same<unwrap_ref_decay<reference_wrapper<int> const&>, int&>
   );

   // TODO: This is supposed to work. It is blocked by the `tuple` conversion
   // operator.
   // static_assert(
   //     is_same<common_reference<tuple<int, double>, tuple<int&, double&>>,
   //             tuple<int, double>>);
   // using test_tuple_common_ref = common_reference<tuple<int, double>,
   //     tuple<int&, double&>>;
}

$test(meta_reference_wrapper) {
   using namespace cat;

   struct base {
      int value;

      constexpr auto
      operator<=>(base const&) const = default;
   };

   struct derived : base {};

   derived value{{1}};
   reference_wrapper<base> wrapped(value);
   reference_wrapper deduced(value);
   static_assert(is_same<decltype(deduced), reference_wrapper<derived>>);
   static_assert(is_same<decltype(wrapped)::type, base>);
   static_assert(noexcept(reference_wrapper<base>(value)));
   static_assert(noexcept(wrapped.get()));
   verify(__builtin_addressof(wrapped.get()) == static_cast<base*>(&value));
   verify(wrapped == value);
   verify((wrapped <=> value) == 0);

   auto callback = [](int input) noexcept -> int {
      return input + 1;
   };
   reference_wrapper callback_ref(callback);
   static_assert(noexcept(callback_ref(1)));
   verify(callback_ref(1) == 2);
}

$test(meta_common_comparison) {
   using namespace cat;

   static_assert(is_same<
                 common_comparison_category_t<strong_ordering, weak_ordering>,
                 weak_ordering>);

   static_assert(is_same<
                 common_comparison_category_t<weak_ordering, strong_ordering>,
                 weak_ordering>);

   static_assert(is_same<
                 common_comparison_category_t<partial_ordering, weak_ordering>,
                 partial_ordering>);

   static_assert(is_same<
                 common_comparison_category_t<weak_ordering, partial_ordering>,
                 partial_ordering>);

   static_assert(
      is_same<
         common_comparison_category_t<partial_ordering, strong_ordering>,
         partial_ordering>
   );

   static_assert(
      is_same<
         common_comparison_category_t<strong_ordering, partial_ordering>,
         partial_ordering>
   );

   // Reduces across three or more arguments. The fold weakens
   // pairwise from the left.
   static_assert(is_same<
                 common_comparison_category_t<
                    strong_ordering, strong_ordering, strong_ordering>,
                 strong_ordering>);

   static_assert(is_same<
                 common_comparison_category_t<
                    strong_ordering, weak_ordering, strong_ordering>,
                 weak_ordering>);

   static_assert(is_same<
                 common_comparison_category_t<
                    strong_ordering, partial_ordering, weak_ordering>,
                 partial_ordering>);

   // Empty pack: identity for the weakening operation is the strongest
   // category. Matches `[cmp.common]` `common_comparison_category_t<>`.
   static_assert(is_same<common_comparison_category_t<>, strong_ordering>);

   // Single comparison-category argument is itself.
   static_assert(
      is_same<common_comparison_category_t<strong_ordering>, strong_ordering>
   );
   static_assert(
      is_same<common_comparison_category_t<weak_ordering>, weak_ordering>
   );
   static_assert(
      is_same<common_comparison_category_t<partial_ordering>, partial_ordering>
   );

   // `[cmp.common]`: any non-comparison-category argument collapses the
   // result to `void`.
   static_assert(is_same<common_comparison_category_t<int>, void>);
   static_assert(
      is_same<common_comparison_category_t<strong_ordering, int>, void>
   );
}

namespace {
struct throwing_conversion {
   throwing_conversion(int);  // NOLINT
};

struct nothrow_conversion {
   nothrow_conversion(int) noexcept;  // NOLINT
};

// Every special member may throw.
struct throwing_members {
   throwing_members();
   throwing_members(throwing_members const&);
   throwing_members(throwing_members&&) noexcept(false);
   auto
   operator=(throwing_members const&) -> throwing_members&;
   auto
   operator=(throwing_members&&) noexcept(false) -> throwing_members&;
   ~throwing_members() noexcept(false);
};

// Every implicit special member is `noexcept`.
struct nothrow_members {
   int value;
};
}  // namespace

$test(meta_is_nothrow_constructible_and_convertible) {
   using namespace cat;

   static_assert(is_nothrow_constructible<nothrow_conversion, int>);
   static_assert(!is_nothrow_constructible<throwing_conversion, int>);
   static_assert(!is_nothrow_constructible<nothrow_conversion, char const*>);

   static_assert(is_nothrow_convertible<int, nothrow_conversion>);
   static_assert(!is_nothrow_convertible<int, throwing_conversion>);
   static_assert(!is_nothrow_convertible<char const*, nothrow_conversion>);

   // Invoking a non-`noexcept` callable may throw.
   static_assert(is_nothrow_invocable<void (*)() noexcept>);
   static_assert(!is_nothrow_invocable<void (*)()>);
   static_assert(!is_nothrow_invocable<void (*)() noexcept, int>);

   static_assert(is_nothrow_default_constructible<nothrow_members>);
   static_assert(!is_nothrow_default_constructible<throwing_members>);
   static_assert(is_nothrow_copy_constructible<nothrow_members>);
   static_assert(!is_nothrow_copy_constructible<throwing_members>);
   static_assert(is_nothrow_move_constructible<nothrow_members>);
   static_assert(!is_nothrow_move_constructible<throwing_members>);
   static_assert(is_nothrow_destructible<nothrow_members>);
   static_assert(!is_nothrow_destructible<throwing_members>);
   static_assert(is_nothrow_assignable<nothrow_members&, nothrow_members>);
   static_assert(!is_nothrow_assignable<throwing_members&, throwing_members>);
   static_assert(!is_nothrow_assignable<nothrow_members&, int>);
   static_assert(is_nothrow_copy_assignable<nothrow_members>);
   static_assert(!is_nothrow_copy_assignable<throwing_members>);
   static_assert(is_nothrow_move_assignable<nothrow_members>);
   static_assert(!is_nothrow_move_assignable<throwing_members>);
}

// P0870R7 `is_convertible_without_narrowing<From, To>`. Holds when `From`
// is implicitly convertible to `To` and the conversion is not narrowing.
$test(meta_is_convertible_without_narrowing) {
   using namespace cat;

   // Widening within a category is non-narrowing.
   static_assert(is_convertible_without_narrowing<short, int>);
   static_assert(is_convertible_without_narrowing<int, long>);
   static_assert(is_convertible_without_narrowing<float, double>);

   // Narrowing within a category.
   static_assert(!is_convertible_without_narrowing<long, int>);
   static_assert(!is_convertible_without_narrowing<double, float>);

   // Crossing the integer / floating-point boundary is narrowing unless
   // the source is a constant expression that round-trips.
   static_assert(!is_convertible_without_narrowing<double, int>);
   static_assert(!is_convertible_without_narrowing<int, double>);

   // Unrelated types fail the `is_convertible` precondition.
   static_assert(!is_convertible_without_narrowing<float, char const*>);

   // P3146 motivating case. The conversion through `cat::constant<42>`'s
   // `constexpr operator int()` is a constant expression that round-trips
   // losslessly into `float`, so the trait holds.
   static_assert(is_convertible_without_narrowing<constant<42>, float>);

   // libCat safe-integer widenings within the same signedness.
   static_assert(is_convertible_without_narrowing<int1, int2>);
   static_assert(is_convertible_without_narrowing<int2, int4>);
   static_assert(is_convertible_without_narrowing<int4, int8>);
   static_assert(is_convertible_without_narrowing<uint1, uint2>);
   static_assert(is_convertible_without_narrowing<uint2, uint4>);
   static_assert(is_convertible_without_narrowing<uint4, uint8>);

   // Same-type identity conversions never narrow.
   static_assert(is_convertible_without_narrowing<int4, int4>);
   static_assert(is_convertible_without_narrowing<uint4, uint4>);
   static_assert(is_convertible_without_narrowing<float4, float4>);

   // libCat safe-integer narrowings: rejected either at the
   // `is_convertible` precondition (when the converting constructor is
   // `explicit`) or by the narrowing check itself. Either way the trait
   // is `false`.
   static_assert(!is_convertible_without_narrowing<int8, int4>);
   static_assert(!is_convertible_without_narrowing<int4, int2>);
   static_assert(!is_convertible_without_narrowing<int2, int1>);
   static_assert(!is_convertible_without_narrowing<uint8, uint4>);
   static_assert(!is_convertible_without_narrowing<uint4, uint2>);
   static_assert(!is_convertible_without_narrowing<uint2, uint1>);

   // Signedness mismatch at the same width is narrowing in either
   // direction.
   static_assert(!is_convertible_without_narrowing<int4, uint4>);
   static_assert(!is_convertible_without_narrowing<uint4, int4>);

   // libCat safe-float cross-precision conversions are `explicit` in
   // either direction (`basic_float` never converts a runtime float between
   // widths implicitly), so the `is_convertible` precondition fails and the
   // trait is `false` regardless of the narrowing rule.
   static_assert(!is_convertible_without_narrowing<float4, float8>);
   static_assert(!is_convertible_without_narrowing<float8, float4>);

   // Integer / floating-point boundary in either direction is narrowing
   // without a constant-expression source.
   static_assert(!is_convertible_without_narrowing<int4, float4>);
   static_assert(!is_convertible_without_narrowing<float4, int4>);
   static_assert(!is_convertible_without_narrowing<int8, float8>);
   static_assert(!is_convertible_without_narrowing<float8, int8>);
}

$test(meta_member_pointer) {
   using namespace cat;

   // Test member type traits.
   static_assert(is_member_pointer<decltype(&members::member_function)>);
   static_assert(
      is_member_function_pointer<decltype(&members::member_function)>
   );
   static_assert(!is_member_function_pointer<decltype(&test_is_function)>);

   members members;
   int members::* p_member_variable = &members::member_variable;
   members.*p_member_variable = 1;
   static_assert(is_member_pointer<decltype(p_member_variable)>);
   static_assert(is_member_object_pointer<decltype(p_member_variable)>);
   static_assert(is_member_object_pointer<int members::*>);
}

$test(meta_is_specialization) {
   using namespace cat;

   // Test `is_specialization`.
   static_assert(is_specialization<templated_one<int>, templated_one>);
   static_assert(!is_specialization<templated_one<int>, templated_two>);
}

namespace {
struct non_integral_sign {};

template <typename T>
concept can_copy_sign_from = requires { typename cat::copy_sign_from<T, int>; };

template <typename T>
concept can_copy_sign_onto = requires { typename cat::copy_sign_from<int, T>; };
}  // namespace

$test(meta_sign_type_traits) {
   using namespace cat;

   // Test signed-ness traits.
   static_assert(is_signed<make_signed_type<unsigned>>);
   static_assert(is_signed<make_signed_type<unsigned const>>);
   static_assert(is_signed<make_signed_type<uint4>>);
   static_assert(is_signed<make_signed_type<float>>);
   static_assert(is_signed<make_signed_type<double>>);

   static_assert(!is_signed<make_unsigned_type<int>>);
   static_assert(!is_signed<make_unsigned_type<int4>>);
   static_assert(!is_signed<make_unsigned_type<int4 const>>);

   static_assert(is_integral<_BitInt(63u)>);
   static_assert(is_integral<unsigned _BitInt(63u) const>);
   static_assert(is_signed<_BitInt(63u)>);
   static_assert(!is_signed<unsigned _BitInt(63u)>);
   static_assert(
      is_same<make_signed_type<unsigned _BitInt(63u)>, _BitInt(63u)>
   );
   static_assert(
      is_same<make_unsigned_type<_BitInt(63u)>, unsigned _BitInt(63u)>
   );
   static_assert(limits<_BitInt(63u)>::max() == 0x3fffffff'ffffffffll);
   static_assert(limits<_BitInt(63u)>::min() == -0x40000000'00000000ll);
   static_assert(
      limits<unsigned _BitInt(63u)>::max() == 0x7fffffff'ffffffffull
   );
   static_assert(limits<unsigned _BitInt(63u)>::digits == 63u);
   static_assert(limits<unsigned _BitInt(63u)>::digits10 == 18u);
   static_assert(limits<_BitInt(63u)>::digits == 62u);

   // Signedness comes from the first type. Width, cv, and overflow policy
   // come from the second. `idx` and `ualign` are unsigned sources and are
   // not valid targets.
   static_assert(is_same<copy_sign_from<int, unsigned>, int>);
   static_assert(is_same<copy_sign_from<unsigned, int>, unsigned>);
   static_assert(is_same<copy_sign_from<int, int>, int>);
   static_assert(is_same<copy_sign_from<unsigned, unsigned>, unsigned>);
   static_assert(is_same<copy_sign_from<signed char, unsigned short>, short>);
   static_assert(
      is_same<copy_sign_from<unsigned long long, long>, unsigned long>
   );
   static_assert(is_same<copy_sign_from<int, unsigned __int128>, __int128>);
   static_assert(
      is_same<copy_sign_from<unsigned, __int128>, unsigned __int128>
   );

   static_assert(is_same<copy_sign_from<int4, uint4>, int4>);
   static_assert(is_same<copy_sign_from<uint4, int4>, uint4>);
   static_assert(is_same<copy_sign_from<int4, int8>, int8>);
   static_assert(is_same<copy_sign_from<uint8, uint1>, uint1>);
   static_assert(is_same<copy_sign_from<int1, uint8>, int8>);
   static_assert(is_same<copy_sign_from<uint8, int1>, uint1>);
   static_assert(is_same<copy_sign_from<int16, uint16>, int16>);
   static_assert(is_same<copy_sign_from<uint16, int16>, uint16>);

   static_assert(is_same<copy_sign_from<int, unsigned const>, int const>);
   static_assert(is_same<copy_sign_from<unsigned, int const>, unsigned const>);
   static_assert(
      is_same<copy_sign_from<int const, uint4 volatile>, int4 volatile>
   );
   static_assert(is_same<
                 copy_sign_from<uint4 const, int const volatile>,
                 unsigned const volatile>);
   static_assert(is_same<copy_sign_from<idx const, int4>, uint4>);
   static_assert(is_same<
                 copy_sign_from<basic_idx<overflow_policies::wrap>, long>,
                 unsigned long>);
   static_assert(is_same<copy_sign_from<ualign volatile, int>, unsigned>);

   static_assert(is_same<copy_sign_from<int, wrap_uint4>, wrap_int4>);
   static_assert(is_same<copy_sign_from<unsigned, wrap_int8>, wrap_uint8>);
   static_assert(is_same<copy_sign_from<int1, sat_uint16>, sat_int16>);
   static_assert(is_same<copy_sign_from<uint16, sat_int1>, sat_uint1>);

   static_assert(is_same<copy_sign_from<idx, int>, unsigned>);
   static_assert(is_same<copy_sign_from<ualign, int4>, uint4>);
   static_assert(is_same<copy_sign_from<iword, uint8>, int8>);
   static_assert(is_same<copy_sign_from<uword, int8>, uint8>);
   static_assert(is_same<copy_sign_from<int, uword>, iword>);
   static_assert(is_same<copy_sign_from<unsigned, iword>, uword>);

   static_assert(can_copy_sign_from<int>);
   static_assert(can_copy_sign_from<idx>);
   static_assert(can_copy_sign_from<ualign>);
   static_assert(!can_copy_sign_from<non_integral_sign>);

   static_assert(can_copy_sign_onto<int>);
   static_assert(can_copy_sign_onto<uint4 const>);
   static_assert(!can_copy_sign_onto<idx>);
   static_assert(!can_copy_sign_onto<idx const>);
   static_assert(!can_copy_sign_onto<idx volatile>);
   static_assert(!can_copy_sign_onto<basic_idx<overflow_policies::wrap>>);
   static_assert(!can_copy_sign_onto<basic_idx<overflow_policies::saturate>>);
   static_assert(!can_copy_sign_onto<ualign>);
   static_assert(!can_copy_sign_onto<ualign const>);
   static_assert(!can_copy_sign_onto<ualign volatile>);
}

$test(meta_trivially_copy_construct) {
   using namespace cat;

   struct default_construct {};

   static_assert(is_copy_constructible<default_construct>);
}

namespace {
auto
add_two(int a, int b) -> int {
   return a + b;
}

struct opaque_return {};

auto
return_opaque(int x) -> opaque_return {
   auto _ = x;
   return {};
}

auto
is_positive(int x) -> bool {
   return x > 0;
}

struct member_receiver {
   auto
   positive(int x) const -> bool {
      return x > 0;
   }
};

struct non_convertible_to_bool {
   explicit
   operator bool() = delete;
};

auto
bad_predicate_return(int x) -> non_convertible_to_bool {
   auto _ = x;
   return {};
}
}  // namespace

$test(meta_is_invocable) {
   using namespace cat;
   static_assert(is_invocable<decltype(&add_two), int, int>);
   static_assert(!is_invocable<decltype(&add_two), int>);
   static_assert(!is_invocable<int>);

   static_assert(
      is_invocable<
         bool (member_receiver::*)(int) const, member_receiver const&, int>
   );
}

$test(meta_is_predicate) {
   using namespace cat;
   static_assert(is_predicate<decltype(&is_positive), int>);
   static_assert(
      is_predicate<
         bool (member_receiver::*)(int) const, member_receiver const&, int>
   );

   static_assert(!is_predicate<decltype(&add_two), int, int, int>);
   static_assert(!is_predicate<decltype(&return_opaque), int>);
   static_assert(!is_predicate<decltype(&bad_predicate_return), int>);
}

struct nothrow_element {
   nothrow_element() = default;
   nothrow_element(nothrow_element&&) = default;
   auto
   operator=(nothrow_element&&) -> nothrow_element& = default;
};

struct throwing_move_element {
   throwing_move_element() = default;
   throwing_move_element(throwing_move_element const&) = default;

   throwing_move_element(throwing_move_element&&) noexcept(false) {
   }
};

static_assert(noexcept(cat::move(cat::declval<int4&>())));
static_assert(noexcept(cat::forward<int4&>(cat::declval<int4&>())));
static_assert(cat::is_same<
              decltype(cat::move_if_noexcept(cat::declval<nothrow_element&>())),
              nothrow_element&&>);
static_assert(
   cat::is_same<
      decltype(cat::move_if_noexcept(cat::declval<throwing_move_element&>())),
      throwing_move_element const&>
);
static_assert(cat::is_nothrow_default_constructible<int4>);
static_assert(cat::is_nothrow_constructible<idx, unsigned>);

namespace {
struct has_destructor {
   ~has_destructor() {
   }
};

struct deleted_destructor {
   ~deleted_destructor() = delete;
};
}  // namespace

// A class without `operator~` must still be destructible.
static_assert(cat::is_destructible<has_destructor>);
static_assert(cat::is_destructible<has_destructor const>);
static_assert(cat::is_destructible<int4>);
static_assert(!cat::is_destructible<deleted_destructor>);

// Trivially copyable types are trivially relocatable by default.
static_assert(cat::is_trivially_relocatable<int4>);
static_assert(cat::is_trivially_relocatable<int*>);
static_assert(cat::is_trivially_relocatable<cat::uintptr<void>>);

// Other types are not, unless they opt in.
static_assert(!cat::is_trivially_relocatable<self_referential>);
static_assert(cat::is_trivially_relocatable<relocatable_probe>);
static_assert(cat::is_trivially_relocatable<relocatable_probe const>);
