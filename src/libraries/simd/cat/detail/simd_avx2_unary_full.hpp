#pragma once

#include <cat/simd>

#include "cat/detail/simd_abi_hooks.hpp"

namespace cat::detail::simd_abi {

template <x64::is_avx_abi<float> Abi>
struct unary_full<op_rsqrt, float, Abi> {
   [[nodiscard, gnu::target("avx"), gnu::nodebug]]
   static constexpr auto
   invoke(simd<float, Abi> input) noexcept -> simd<float, Abi> {
#pragma float_control(precise, off)
      using simd_type = simd<float, Abi>;
      using raw_type = simd_type::raw_type;
      // Hardware `rsqrt` is very imprecise. We correct error with
      // Newton-Raphson, which is still faster than a precise 1/`sqrt(x)`
      // method.
      raw_type const rsqrt = __builtin_ia32_rsqrtps256(input.raw);
      raw_type const minus_half_x = -0.5f * input.raw;
      raw_type const three_halves = simd_type(1.5f).raw;
      raw_type const correction =
         __builtin_elementwise_fma(minus_half_x, rsqrt * rsqrt, three_halves);
      return simd_type(rsqrt * correction);
   }
};

}  // namespace cat::detail::simd_abi
