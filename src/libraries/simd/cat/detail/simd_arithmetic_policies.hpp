// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

#include <cat/detail/simd_precision_policy.hpp>

#include <cat/arithmetic>

namespace cat::detail {

// `simd_float_divide()` for `simd` operands, which are taken by reference so
// that no vector crosses this call by value.
template <precision_policies precision, typename T, typename Abi>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_float_divide(
   cat::simd<T, Abi> const& lhs, cat::simd<T, Abi> const& rhs
) noexcept -> cat::simd<T, Abi> {
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (precision == precision_policies::precise) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(lhs.raw / rhs.raw);
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(lhs.raw / rhs.raw);
   }
   // NOLINTEND(bugprone-branch-clone)
}

template <typename T, typename Abi>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_mul_sat_lanes(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) noexcept -> cat::simd<T, Abi> {
   cat::simd<T, Abi> out{};
   for (idx i = 0u; i < left.size(); ++i) {
      out.set_lane(i, sat_mul(left[i], right[i]));
   }
   return out;
}

template <typename T, typename Abi, typename F>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_shift_lanes(
   F&& shift_fn, cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) noexcept -> cat::simd<T, Abi> {
   cat::simd<T, Abi> out{};
   for (idx i = 0u; i < left.size(); ++i) {
      out.set_lane(i, shift_fn(left[i], right[i]));
   }
   return out;
}

template <typename T, typename Abi, typename F>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_lanewise_op(
   F&& op, cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) noexcept -> cat::simd<T, Abi> {
   cat::simd<T, Abi> out{};
   for (idx i = 0u; i < left.size(); ++i) {
      out.set_lane(i, op(left[i], right[i]));
   }
   return out;
}

// Reinterpret the raw vector as its unsigned-lane twin. The bit layout is
// identical, so this is a pure bitcast wrapping arithmetic on the unsigned
// twin avoids the signed-overflow UB the C++ standard would assign to a
// signed `+`, `-`, `*`, or `<<`. The vector is returned in `simd_storage` so
// that it crosses this call the same way as a `simd` does.
template <typename T, typename Abi>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_to_unsigned_raw(cat::simd<T, Abi> const& value) noexcept {
   using raw_scalar = raw_arithmetic_type<T>;
   using unsigned_scalar = make_unsigned_type<raw_scalar>;
   using unsigned_raw [[clang::ext_vector_type(Abi::lanes.raw)]] =
      unsigned_scalar;
   return simd_storage<unsigned_raw>(
      __builtin_bit_cast(unsigned_raw, value.raw)
   );
}

template <typename T, typename Abi, typename UnsignedRaw>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_from_unsigned_raw(UnsignedRaw const& value) noexcept -> cat::simd<T, Abi> {
   using raw_type = cat::simd<T, Abi>::raw_type;
   return cat::simd<T, Abi>(__builtin_bit_cast(raw_type, value));
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_add_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (policy == overflow_policies::saturate) {
      return cat::simd<T, Abi>(
         __builtin_elementwise_add_sat(left.raw, right.raw)
      );
   } else if constexpr (
      policy == overflow_policies::wrap && is_signed<raw_arithmetic_type<T>>
   ) {
      return simd_from_unsigned_raw<T, Abi>(
         simd_to_unsigned_raw(left).raw + simd_to_unsigned_raw(right).raw
      );
   } else {
      return cat::simd<T, Abi>(left.raw + right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_sub_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (policy == overflow_policies::saturate) {
      return cat::simd<T, Abi>(
         __builtin_elementwise_sub_sat(left.raw, right.raw)
      );
   } else if constexpr (
      policy == overflow_policies::wrap && is_signed<raw_arithmetic_type<T>>
   ) {
      return simd_from_unsigned_raw<T, Abi>(
         simd_to_unsigned_raw(left).raw - simd_to_unsigned_raw(right).raw
      );
   } else {
      return cat::simd<T, Abi>(left.raw - right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_mul_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (policy == overflow_policies::saturate) {
      return simd_integral_mul_sat_lanes(left, right);
   } else if constexpr (
      policy == overflow_policies::wrap && is_signed<raw_arithmetic_type<T>>
   ) {
      return simd_from_unsigned_raw<T, Abi>(
         simd_to_unsigned_raw(left).raw * simd_to_unsigned_raw(right).raw
      );
   } else {
      return cat::simd<T, Abi>(left.raw * right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_div_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (
      policy == overflow_policies::saturate && is_signed<raw_arithmetic_type<T>>
   ) {
      return simd_integral_lanewise_op<T, Abi>(
         [](T l, T r) {
            return sat_div(l, r);
         },
         left, right
      );
   } else if constexpr (
      policy == overflow_policies::wrap && is_signed<raw_arithmetic_type<T>>
   ) {
      return simd_integral_lanewise_op<T, Abi>(
         [](T l, T r) {
            return wrap_div(l, r);
         },
         left, right
      );
   } else {
      return cat::simd<T, Abi>(left.raw / right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_mod_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (
      (policy == overflow_policies::saturate
       || policy == overflow_policies::wrap)
      && is_signed<raw_arithmetic_type<T>>
   ) {
      using raw_scalar = raw_arithmetic_type<T>;
      return simd_integral_lanewise_op<T, Abi>(
         [](T l, T r) {
            auto const lr = make_raw_arithmetic(l);
            auto const rr = make_raw_arithmetic(r);
            if (rr == -1 && lr == limits<raw_scalar>::min()) {
               return T(0);
            }
            return T(lr % rr);
         },
         left, right
      );
   } else {
      return cat::simd<T, Abi>(left.raw % right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_shl_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (
      policy == overflow_policies::saturate || policy == overflow_policies::wrap
   ) {
      return simd_integral_shift_lanes<T, Abi>(
         [](T l, T r) {
            return l << r;
         },
         left, right
      );
   } else {
      return cat::simd<T, Abi>(left.raw << right.raw);
   }
}

template <typename T, typename Abi, overflow_policies policy>
   requires(is_integral<T> && !is_bool<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_integral_shr_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   if constexpr (
      policy == overflow_policies::saturate || policy == overflow_policies::wrap
   ) {
      return simd_integral_shift_lanes<T, Abi>(
         [](T l, T r) {
            return l >> r;
         },
         left, right
      );
   } else {
      return cat::simd<T, Abi>(left.raw >> right.raw);
   }
}

template <typename T, typename Abi>
   requires(is_floating_point<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_floating_add_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (
      simd_float_precision_policy<T> == precision_policies::precise
   ) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(left.raw + right.raw);
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(left.raw + right.raw);
   }
   // NOLINTEND(bugprone-branch-clone)
}

template <typename T, typename Abi>
   requires(is_floating_point<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_floating_sub_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (
      simd_float_precision_policy<T> == precision_policies::precise
   ) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(left.raw - right.raw);
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(left.raw - right.raw);
   }
   // NOLINTEND(bugprone-branch-clone)
}

template <typename T, typename Abi>
   requires(is_floating_point<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_floating_mul_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (
      simd_float_precision_policy<T> == precision_policies::precise
   ) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(left.raw * right.raw);
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(left.raw * right.raw);
   }
   // NOLINTEND(bugprone-branch-clone)
}

template <typename T, typename Abi>
   requires(is_floating_point<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_floating_div_policy(
   cat::simd<T, Abi> const& left, cat::simd<T, Abi> const& right
) -> cat::simd<T, Abi> {
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (
      simd_float_precision_policy<T> == precision_policies::precise
   ) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(left.raw / right.raw);
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(left.raw / right.raw);
   }
   // NOLINTEND(bugprone-branch-clone)
}

template <typename T, typename Abi>
   requires(is_floating_point<T>)
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
simd_floating_fma_policy(
   cat::simd<T, Abi> const& multiplicand, cat::simd<T, Abi> const& multiplier,
   cat::simd<T, Abi> const& addend
) -> cat::simd<T, Abi> {
   // Hardware FMA is a single-rounding op on both x86-64 (vfmadd...ps) and
   // NEON (vfmaq), so the surrounding precision policy does not change the
   // result.
   // NOLINTBEGIN(bugprone-branch-clone)
   if constexpr (
      simd_float_precision_policy<T> == precision_policies::precise
   ) {
#pragma float_control(precise, on)
      return cat::simd<T, Abi>(
         __builtin_elementwise_fma(multiplicand.raw, multiplier.raw, addend.raw)
      );
   } else {
#pragma float_control(precise, off)
      return cat::simd<T, Abi>(
         __builtin_elementwise_fma(multiplicand.raw, multiplier.raw, addend.raw)
      );
   }
   // NOLINTEND(bugprone-branch-clone)
}

}  // namespace cat::detail
