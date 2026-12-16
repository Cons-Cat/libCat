// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

#include <cat/arithmetic>
#include <cat/simd>

namespace cat {

// `hash_interface` provides a default overload for `cat::simd` support.
template <typename Derived>
class hash_interface {
 public:
   template <is_simd Simd>
   [[nodiscard]]
   static constexpr auto
   operator()(Simd const& value, uint8 seed = 0u) {
      using result_abi = simd_abi::deduce<
         uint8, Simd::abi_type::lanes, typename Simd::abi_type>;
      simd<uint8, result_abi> result{};

#pragma clang loop vectorize_predicate(enable)
      for (idx lane = 0u; lane < Simd::abi_type::lanes; ++lane) {
         result.set_lane(lane, Derived::operator()(value[lane], seed));
      }

      return result;
   }

 private:
   constexpr hash_interface() = default;
   friend Derived;
};

}  // namespace cat
