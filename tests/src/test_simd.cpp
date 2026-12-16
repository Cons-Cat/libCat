#include <cat/allocator_linear>
#include <cat/allocator_page>
#include <cat/array>
#include <cat/bitset>
#include <cat/iterable>
#include <cat/math>
#include <cat/simd>
#include <cat/simd_iterator>
#include <cat/simd_ops>
#include <cat/simd_switch>
#include <cat/tuple>
#include <cat/vec>

#include "../unit_tests.hpp"

using cat::is_simd_array_like;
namespace simd_abi = cat::simd_abi;

using namespace cat::arithmetic;
using namespace cat::literals;

namespace {
using int_lane = cat::int4::raw_type;
using uint_lane = cat::uint4::raw_type;
using float_lane = cat::float4::raw_type;
using double_lane = cat::float8::raw_type;
using mask_lane = cat::uint1::raw_type;
using int_value = cat::int4;
using float_value = cat::float4;

template <typename Mask>
void
verify_wide_mask_bitset_words() {
   Mask mask{};
   cat::idx expected_count = 0u;
   for (cat::idx i = 0u; i < Mask::size(); ++i) {
      bool const value = i == 0u || i == 31u || i == 32u || i == 63u || i == 64u
                         || i + 1u == Mask::size();
      mask.set_lane(i, value);
      if (value) {
         ++expected_count;
      }
   }

   auto const bits = mask.to_bitset();
   cat::verify(bits.popcount() == expected_count);
   for (cat::idx i = 0u; i < Mask::size(); ++i) {
      cat::verify(bits[i] == mask[i]);
   }
}

template <typename T>
concept has_simd_undef_accessor = requires(T value) { value.undef(); };

template <typename T>
concept has_simd_wrap_accessor = requires(T value) { value.wrap(); };

template <typename T>
concept has_simd_sat_accessor = requires(T value) { value.sat(); };

template <typename T>
concept has_simd_non_temporal_load =
   requires(T value, T::value_type const* p_data) {
      value.load_non_temporal(p_data);
   };

template <typename T>
concept has_simd_non_temporal_store = requires(T value, T::value_type* p_data) {
                                         value.store_non_temporal(p_data);
                                      };

template <typename WideBoolSimd>
void
verify_widened_bool_simd_matches_bool4(
   cat::fixed_size_simd<bool, 4u> const ref, WideBoolSimd const v
) {
   cat::verify(ref.size() == v.size());
   for (cat::idx i = 0u; i < 4u; ++i) {
      cat::verify(v[i] == ref[i]);
   }
}

template <cat::idx lane_count>
void
verify_irregular_fixed_size_simd() {
   using vector = cat::fixed_size_simd<cat::int4, lane_count>;
   using mask = vector::mask_type;

   vector input{};
   mask selector{};
   cat::int4 value = 1;
   for (cat::idx i = 0u; i < lane_count; ++i, ++value) {
      input.set_lane(i, value);
      selector.set_lane(i, i % 2u == 0u);
   }

   vector const doubled = input + input;
   for (cat::idx i = 0u; i < lane_count; ++i) {
      cat::verify(doubled[i] == input[i] * 2);
   }

   cat::verify(selector.count_if_true() == lane_count / 2u + 1u);
   cat::verify(selector.any_of());
   cat::verify(!selector.all_of());
   cat::verify(selector.find_if_true() == 0u);
   cat::verify(selector.find_last_if_true() == lane_count - 1u);
   auto const bits = selector.to_bitset();
   for (cat::idx i = 0u; i < lane_count; ++i) {
      cat::verify(bits[i] == selector[i]);
   }

   cat::int4 source[lane_count.raw + 2u];
   cat::int4 destination[lane_count.raw + 2u];
   source[0u] = -101;
   source[lane_count + 1u] = -102;
   destination[0u] = -201;
   destination[lane_count + 1u] = -202;
   for (cat::idx i = 0u; i < lane_count; ++i) {
      source[i + 1u] = input[i];
      destination[i + 1u] = -1;
   }

   vector const loaded = cat::simd_load[selector](vector{-2}, source + 1u);
   cat::simd_store[selector](input, destination + 1u);
   for (cat::idx i = 0u; i < lane_count; ++i) {
      cat::verify(loaded[i] == (selector[i] ? input[i] : -2_i4));
      cat::verify(destination[i + 1u] == (selector[i] ? input[i] : -1_i4));
   }
   cat::verify(source[0u] == -101 && source[lane_count + 1u] == -102);
   cat::verify(destination[0u] == -201 && destination[lane_count + 1u] == -202);

   vector const packed = cat::simd_compress(input, selector);
   vector const expanded = cat::simd_expand(packed, selector, vector{-3});
   cat::idx packed_index = 0u;
   for (cat::idx i = 0u; i < lane_count; ++i) {
      if (selector[i]) {
         cat::verify(packed[packed_index] == input[i]);
         cat::verify(expanded[i] == input[i]);
         ++packed_index;
      } else {
         cat::verify(expanded[i] == -3);
      }
   }
   for (; packed_index < lane_count; ++packed_index) {
      cat::verify(packed[packed_index] == 0);
   }
}

// `simd` and `simd_mask` must be as cheap to copy and lay out as their raw
// vector, including when `memory_abi` is present.
template <typename Vector>
constexpr bool has_raw_vector_properties =
   cat::is_trivially_copyable<Vector>
   && cat::is_trivially_default_constructible<Vector>
   && cat::is_trivially_copy_constructible<Vector>
   && cat::is_trivially_move_constructible<Vector>
   && cat::is_trivially_copy_assignable<Vector>
   && cat::is_trivially_move_assignable<Vector>
   && cat::is_trivially_destructible<Vector> && __is_standard_layout(Vector)
   && sizeof(Vector) == sizeof(typename Vector::raw_type)
   && alignof(Vector) == alignof(typename Vector::raw_type);

template <typename Simd>
constexpr bool has_simd_type_properties =
   has_raw_vector_properties<Simd>
   && has_raw_vector_properties<typename Simd::mask_type>;

}  // namespace

$test(simd_type_properties) {
   static_assert(has_simd_type_properties<cat::scalar_simd<cat::int4>>);
   static_assert(has_simd_type_properties<cat::fixed_size_simd<cat::int1, 3u>>);
   // 16, 32, and 64 bytes, which are pinned to memory or not depending on the
   // baseline target.
   static_assert(has_simd_type_properties<float4x4>);
   static_assert(has_simd_type_properties<float4x8>);
   static_assert(has_simd_type_properties<cat::fixed_size_simd<float4, 16u>>);
   static_assert(has_simd_type_properties<cat::fixed_size_simd<int8, 8u>>);
   static_assert(
      has_simd_type_properties<cat::fixed_size_simd<cat::int1, 64u>>
   );
   static_assert(has_simd_type_properties<x64::sse_simd<cat::int4>>);
   static_assert(has_simd_type_properties<x64::avx_simd<cat::int4>>);
   static_assert(has_simd_type_properties<x64::avx512_simd<cat::uint8>>);
   static_assert(has_simd_type_properties<x64::avx512_simd<float4>>);
}

$test(simd) {
   static_assert(has_simd_undef_accessor<int4x4>);
   static_assert(has_simd_wrap_accessor<int4x4>);
   static_assert(has_simd_sat_accessor<int4x4>);
   static_assert(!has_simd_undef_accessor<float4x4>);
   static_assert(!has_simd_wrap_accessor<float4x4>);
   static_assert(!has_simd_sat_accessor<float4x4>);

   int4x4 vec1 = {0, 1, 2, 3};
   int4x4 vec2{0, 1, 2, 3};
   vec1 += vec2;
   int4x4 const sum = vec1 + vec2;
   cat::verify(sum == int4x4{0, 3, 6, 9});

   int4x4 const same = {5, 6, 7, 8};
   int4x4 const twin = {5, 6, 7, 8};
   int4x4 const diff_last = {5, 6, 7, 9};
   cat::verify(same == twin);
   cat::verify(!(same == diff_last));
   int4x4 const all_five(5);
   cat::verify(all_five == 5);
   cat::verify(5 == all_five);
   auto const lane_eq = cat::simd_equal_lanes(same, diff_last);
   cat::verify(lane_eq[0] && lane_eq[1] && lane_eq[2] && !lane_eq[3]);
   cat::verify(
      same.equal_lanes(diff_last)[0] && same.equal_lanes(diff_last)[1]
      && same.equal_lanes(diff_last)[2] && !same.equal_lanes(diff_last)[3]
   );
   cat::verify(cat::simd_unequal_lanes(same, diff_last)[3]);
   cat::verify(same.unequal_lanes(twin).none_of());
   cat::verify(same.equal_lanes(twin).all_of());

   int4x4 const iota_vec = {0, 1, 2, 3};
   idx range_i = 0u;
   for (auto lane : iota_vec) {
      cat::verify(lane == range_i);
      ++range_i;
   }
   cat::verify(range_i == iota_vec.size());
   cat::verify(iota_vec.begin() != iota_vec.end());
   {
      auto it = iota_vec.begin();
      for (idx k = 0u; k < iota_vec.size(); ++k) {
         cat::verify(*it == iota_vec[k]);
         ++it;
      }
      cat::verify(it == iota_vec.end());
   }
   {
      int4x4 lane_it{};
      auto p = lane_it.begin();
      auto q = lane_it.begin();
      cat::verify(iword(p - q) == iword(0));
      ++p;
      cat::verify(iword(p - q) == iword(1));
      cat::verify((p <=> q) > 0);
   }

   float4x4 f1 = {0_f4, 1_f4, 2_f4, 3_f4};
   float4x4 f2{0_f4, 1_f4, 2_f4, 3_f4};
   f1 += f2;
   auto fsum = f1 + f2;
   auto _ = fsum;

   float4x4 const broadcast_from_int(1);
   cat::verify(broadcast_from_int == 1_f4);
}

$test(simd_broadcast_traits) {
   using cat::detail::has_simd_broadcast_consteval_value;
   using cat::detail::is_simd_consteval_broadcast_arg;
   using cat::detail::simd_broadcast_really_convertible_to;

   static_assert(simd_broadcast_really_convertible_to<int, int4>());
   static_assert(simd_broadcast_really_convertible_to<unsigned int, uint4>());
   static_assert(simd_broadcast_really_convertible_to<float, float4>());
   static_assert(!simd_broadcast_really_convertible_to<int, float4>());

   static_assert(is_simd_consteval_broadcast_arg<int, float4>);
   static_assert(is_simd_consteval_broadcast_arg<unsigned int, float4>);
   static_assert(!is_simd_consteval_broadcast_arg<int, int4>);
   static_assert(!is_simd_consteval_broadcast_arg<unsigned int, uint4>);
   static_assert(!is_simd_consteval_broadcast_arg<float, float4>);

   cat::verify(has_simd_broadcast_consteval_value<int, float4>(0));
   cat::verify(has_simd_broadcast_consteval_value<int, float4>(42));
   cat::verify(has_simd_broadcast_consteval_value<unsigned int, float4>(7u));

   int4x4 const from_int_lane(123);
   cat::verify(from_int_lane == int4x4{123, 123, 123, 123});

   float4x4 const from_int_constant(9);
   cat::verify(from_int_constant == 9_f4);

   float4x4 const from_uint_constant(4u);
   cat::verify(from_uint_constant == 4_f4);
}

$test(simd_lane_stepanov_iterator) {
   using simd_t = int4x4;
   using lane_iter = simd_t::iterator;
   static_assert(
      cat::is_same<lane_iter::iterator_concept, cat::random_access_iterator_tag>
   );
   static_assert(cat::is_same<lane_iter::reference, lane_iter::value_type>);
   static_assert(
      cat::is_same<
         lane_iter::pointer, cat::proxy_arrow_result<lane_iter::value_type>>
   );

   simd_t v = {10, 20, 30, 40};
   auto b = v.begin();
   cat::verify(b.lane_index() == 0u);
   cat::verify(*b == v[0u]);

   simd_t const& cv = v;
   cat::verify(*cv.begin() == v[0u]);

   auto p_post = b++;
   cat::verify(p_post.lane_index() == 0u);
   cat::verify(b.lane_index() == 1u);
   ++b;
   cat::verify(b.lane_index() == 2u);
   b += iword(-1);
   cat::verify(b.lane_index() == 1u);

   cat::verify(b[iword(1)] == v[2u]);

   auto end_it = v.begin() + iword(simd_t::size());
   cat::verify(b != cat::default_sentinel);
   cat::verify(end_it == cat::default_sentinel);
   cat::verify(cat::default_sentinel == end_it);
   cat::verify(iword(end_it - cat::default_sentinel) == iword(0));
   cat::verify(iword(cat::default_sentinel - end_it) == iword(0));

   auto c = v.begin();
   cat::verify(iword(1) + c == c + iword(1));

   lane_iter it0 = v.begin();
   lane_iter it3 = it0 + iword(3);
   cat::verify(*it3 == v[3u]);
   cat::verify((it3 <=> it0) > 0);
   cat::verify(iword(it3 - it0) == iword(3));

   cat::verify(iword(cat::default_sentinel - v.begin()) == iword(4));

   auto tmp = v.begin();
   cat::verify(--(++tmp) == v.begin());

   auto tmp2 = v.begin() + iword(2);
   auto old = tmp2--;
   cat::verify(old.lane_index() == 2u);
   cat::verify(tmp2.lane_index() == 1u);
}

$test(simd_collection) {
   static_assert(cat::is_random_access_collection<cat::int4x4>);
   static_assert(
      cat::is_random_access_collection<cat::fixed_size_simd_mask<int4, 4u>>
   );

   cat::int4x4 lanes{1_i4, 2_i4, 3_i4, 4_i4};
   cat::verify((lanes | cat::sum()) == 10_i4);
   cat::verify(cat::read_at(lanes, 1u) == 2_i4);
   auto lane_tail = lanes | cat::reverse() | cat::take(2u);
   cat::verify(lane_tail.sum() == 7_i4);
   auto doubled_evens = cat::ref(lanes)
                        | cat::filter(cat::is_even)
                        | cat::transform([](int4 lane) -> int4 {
                             return lane * 2_i4;
                          });
   cat::verify(doubled_evens.sum() == 12_i4);
   auto trebled_odds = cat::ref(lanes)
                       | cat::filter(cat::is_odd)
                       | cat::transform([](int4 lane) -> int4 {
                            return lane * 3_i4;
                         });
   cat::verify(trebled_odds.sum() == 12_i4);

   cat::fixed_size_simd_mask<int4, 4u> mask{true, false, true, false};
   cat::verify((mask | cat::count()) == 4u);
   cat::verify(cat::read_at(mask, 0u));
   cat::verify(!cat::read_at(mask, 1u));
   auto true_lanes = cat::ref(mask) | cat::filter([](bool lane) -> bool {
                        return lane;
                     });
   cat::verify((true_lanes | cat::count()) == 2u);
   auto true_lane_values = cat::ref(mask)
                           | cat::filter([](bool lane) -> bool {
                                return lane;
                             })
                           | cat::transform([](bool lane) -> int {
                                return lane ? 3 : 0;
                             });
   cat::verify(true_lane_values.sum() == 6);
}

$test(simd_size_data_and_mask_size_data) {
   using int_vec = cat::simd<int, cat::simd_abi::fixed_size<int, 4u>>;
   int_vec vi = {10, 20, 30, 40};
   cat::verify(int_vec::size() == 4u);
   cat::verify(vi.size() == 4u);
   vi.set_lane(0u, 99);
   cat::verify(vi[0u] == 99);

   using int_vec_mask = int_vec::mask_type;
   int_vec_mask mi;
   bool const pattern[] = {true, false, true, false};
   mi.load(pattern);
   cat::verify(int_vec_mask::size() == 4u);
   cat::verify(mi.size() == 4u);
}

$test(fixed_size_simd_alignment) {
   using cat::fixed_size_simd;
   using cat::float4;
   using cat::float8;
   using cat::int4;
   auto verify_alignment = []<typename T, idx lane_count> consteval {
      using vector = fixed_size_simd<T, lane_count>;
      using raw = vector::raw_type;
      static_assert(vector::abi_type::size == lane_count * sizeof(T));
      static_assert(alignof(vector) == alignof(raw));
   };

   verify_alignment.template operator()<float4, 1u>();
   verify_alignment.template operator()<float4, 2u>();
   verify_alignment.template operator()<float4, 3u>();
   verify_alignment.template operator()<float4, 4u>();
   verify_alignment.template operator()<float4, 6u>();
   verify_alignment.template operator()<float4, 8u>();
   verify_alignment.template operator()<float4, 16u>();
   verify_alignment.template operator()<float8, 2u>();
   verify_alignment.template operator()<float8, 4u>();
   verify_alignment.template operator()<int4, 4u>();
   verify_alignment.template operator()<int4, 8u>();

   cat::verify(alignof(float4x4) == 16u);
   cat::verify(alignof(float4x8) == 32u);
   cat::verify(alignof(int4x4) == 16u);
   cat::verify(alignof(int4x8) == 32u);
}

$test(simd_is_array_like_v) {
   // P3983R1 mandates array-like layout for `cat::simd_abi::native` satisfies
   // it for every supported lane type today.
   static_assert(is_simd_array_like<int1, simd_abi::native<int1>>);
   static_assert(is_simd_array_like<int2, simd_abi::native<int2>>);
   static_assert(is_simd_array_like<int4, simd_abi::native<int4>>);
   static_assert(is_simd_array_like<int8, simd_abi::native<int8>>);
   static_assert(is_simd_array_like<uint1, simd_abi::native<uint1>>);
   static_assert(is_simd_array_like<uint4, simd_abi::native<uint4>>);
   static_assert(is_simd_array_like<float4, simd_abi::native<float4>>);
   static_assert(is_simd_array_like<float8, simd_abi::native<float8>>);
   static_assert(is_simd_array_like<bool, simd_abi::native<bool>>);
   static_assert(is_simd_array_like<char, simd_abi::native<char>>);

   // `simd_abi::compatible` shares `simd_abi::native` storage today.
   static_assert(is_simd_array_like<int4, simd_abi::compatible<int4>>);
   static_assert(is_simd_array_like<float4, simd_abi::compatible<float4>>);

   // `simd_abi::scalar` is one lane.
   static_assert(cat::simd_abi::scalar<int1>::lanes == 1u);
   static_assert(cat::simd_abi::scalar<int4>::lanes == 1u);
   static_assert(cat::simd_abi::scalar<int8>::lanes == 1u);
   static_assert(cat::simd_abi::scalar<float4>::lanes == 1u);
   static_assert(is_simd_array_like<int1, simd_abi::scalar<int1>>);
   static_assert(is_simd_array_like<int4, simd_abi::scalar<int4>>);
   static_assert(is_simd_array_like<int8, simd_abi::scalar<int8>>);
   static_assert(is_simd_array_like<float4, simd_abi::scalar<float4>>);

   // `simd_abi::fixed_size` where lanes * sizeof(`T`) is itself a power of two
   // has no trailing padding.
   static_assert(is_simd_array_like<float4, simd_abi::fixed_size<float4, 1u>>);
   static_assert(is_simd_array_like<float4, simd_abi::fixed_size<float4, 2u>>);
   static_assert(is_simd_array_like<float4, simd_abi::fixed_size<float4, 4u>>);
   static_assert(is_simd_array_like<float4, simd_abi::fixed_size<float4, 8u>>);
   static_assert(is_simd_array_like<float8, simd_abi::fixed_size<float8, 2u>>);
   static_assert(is_simd_array_like<float8, simd_abi::fixed_size<float8, 4u>>);
   static_assert(is_simd_array_like<int4, simd_abi::fixed_size<int4, 4u>>);
   static_assert(is_simd_array_like<int4, simd_abi::fixed_size<int4, 8u>>);
   static_assert(is_simd_array_like<int8, simd_abi::fixed_size<int8, 2u>>);
   static_assert(is_simd_array_like<int8, simd_abi::fixed_size<int8, 4u>>);
   static_assert(is_simd_array_like<int1, simd_abi::fixed_size<int1, 16u>>);
   static_assert(is_simd_array_like<int1, simd_abi::fixed_size<int1, 32u>>);

   // Irregular ext vectors have trailing padding and are not array-like.
   static_assert(!is_simd_array_like<float4, simd_abi::fixed_size<float4, 3u>>);
   static_assert(!is_simd_array_like<float4, simd_abi::fixed_size<float4, 5u>>);
   static_assert(!is_simd_array_like<float4, simd_abi::fixed_size<float4, 6u>>);
   static_assert(!is_simd_array_like<float4, simd_abi::fixed_size<float4, 7u>>);
   static_assert(!is_simd_array_like<int8, simd_abi::fixed_size<int8, 3u>>);

   // P3983R1 note: when the trait is `true`, `bit_cast` between `simd<T, Abi>`
   // and the corresponding `array<T, N>` is well-defined and preserves lane
   // order.
   using simd_4f = fixed_size_simd<float4, 4u>;
   using array_4f = cat::array<float4, 4u>;
   static_assert(is_simd_array_like<float4, simd_4f::abi_type>);
   static_assert(sizeof(simd_4f) == sizeof(array_4f));
   static_assert(cat::is_trivially_copyable<simd_4f>);
   simd_4f const v{1_f4, 2_f4, 3_f4, 4_f4};
   auto const lanes = __builtin_bit_cast(array_4f, v);
   cat::verify(lanes[0] == 1_f4);
   cat::verify(lanes[1] == 2_f4);
   cat::verify(lanes[2] == 3_f4);
   cat::verify(lanes[3] == 4_f4);
}

$test(simd_arbitrary_fill_and_x3_aliases) {
   static_assert(cat::is_same<cat::int1x3, cat::deduce_simd<cat::int1, 3u>>);
   static_assert(cat::is_same<cat::uint2x3, cat::deduce_simd<cat::uint2, 3u>>);
   static_assert(cat::is_same<cat::int4x3, cat::deduce_simd<cat::int4, 3u>>);
   static_assert(cat::is_same<cat::uint8x3, cat::deduce_simd<cat::uint8, 3u>>);
   static_assert(
      cat::is_same<cat::float4x3, cat::deduce_simd<cat::float4, 3u>>
   );
   cat::fixed_size_simd<int4, 1u> const one(7);
   cat::fixed_size_simd<int4, 3u> const three(7);
   cat::fixed_size_simd<int4, 5u> const five(7);
   cat::fixed_size_simd<int4, 6u> const six(7);
   cat::fixed_size_simd<int4, 7u> const seven(7);
   cat::fixed_size_simd<int4, 65u> const wide(7);
   cat::verify(one[0u] == 7);
   cat::verify(three[2u] == 7);
   cat::verify(five[4u] == 7);
   cat::verify(six[5u] == 7);
   cat::verify(seven[6u] == 7);
   cat::verify(wide[64u] == 7);
}

$test(simd_irregular_five_and_nine_lane_operations) {
   verify_irregular_fixed_size_simd<5u>();
   verify_irregular_fixed_size_simd<9u>();
}

$test(simd_x3_memory_transfers_exact_lanes) {
   using simd_type = cat::float4x3;
   static_assert(!has_simd_non_temporal_load<simd_type>);
   static_assert(!has_simd_non_temporal_store<simd_type>);

   alignas(16) cat::float4 source[] = {
      -11.f, -12.f, 1.f, 2.f, 3.f, 91.f, 92.f,
   };
   cat::float4 const* const p_source = source + 2;

   simd_type aligned{};
   simd_type unaligned{};
   simd_type defaults{};
   aligned.load_aligned(p_source);
   unaligned.load(p_source);
   defaults.load(p_source);
   for (idx i = 0u; i < 3u; ++i) {
      cat::verify(aligned[i] == source[i + 2u]);
      cat::verify(unaligned[i] == aligned[i]);
      cat::verify(defaults[i] == aligned[i]);
   }
   cat::verify(source[1] == -12.f && source[5] == 91.f);

   simd_type const value{4_f4, 5_f4, 6_f4};
   alignas(16) cat::float4 destination[] = {
      -21.f, -22.f, 0.f, 0.f, 0.f, 81.f, 82.f,
   };
   cat::float4* const p_destination = destination + 2;
   value.store_aligned(p_destination);
   cat::verify(destination[1] == -22.f && destination[5] == 81.f);
   value.store(p_destination);
   cat::verify(destination[1] == -22.f && destination[5] == 81.f);
   value.store(p_destination);
   cat::verify(destination[1] == -22.f && destination[5] == 81.f);
   cat::verify(
      destination[2] == 4.f && destination[3] == 5.f && destination[4] == 6.f
   );
}

$test(simd_abi_compatible_alias) {
   static_assert(
      !cat::is_same<cat::simd_abi::compatible<int>, cat::simd_abi::native<int>>
   );
   cat::verify(
      cat::simd<int, cat::simd_abi::compatible<int>>::abi_type::lanes
      == cat::simd<int, cat::simd_abi::native<int>>::abi_type::lanes
   );
}

$test(simd_abi_deduce) {
   using native_float =
      cat::simd_abi::deduce<float, cat::simd_abi::native<float>::lanes>;
   static_assert(cat::is_same<native_float, cat::simd_abi::native<float>>);

   using sse_float = cat::simd_abi::deduce<float, x64::sse_abi<float>::lanes>;
   static_assert(cat::is_same<sse_float, x64::sse_abi<float>>);
   static_assert(cat::is_same<float4x4::abi_type, x64::sse_abi<float4>>);
   static_assert(
      cat::is_same<float4x8::abi_type, cat::simd_abi::native<float4>>
   );

   using scalar_float =
      cat::simd_abi::deduce<float, cat::simd_abi::scalar<float>::lanes>;
   static_assert(cat::is_same<scalar_float, cat::simd_abi::scalar<float>>);

   using fixed_float = cat::simd_abi::deduce<float, 3u>;
   static_assert(
      cat::is_same<fixed_float, cat::simd_abi::fixed_size<float, 3u>>
   );

   using compatible_float = cat::simd_abi::deduce<
      float, cat::simd_abi::compatible<float>::lanes,
      cat::simd_abi::compatible<float>>;
   static_assert(
      cat::is_same<compatible_float, cat::simd_abi::compatible<float>>
   );
}

$test(simdu) {
   using idx_abi = cat::simd_abi::native<cat::idx>;
   using idxv = cat::simd<cat::idx, idx_abi>;
   static_assert(cat::is_simd<idxv>);
   constexpr idx lane_count = idx_abi::lanes;
   static_assert(lane_count.raw * sizeof(cat::idx) == idx_abi::size.raw);

   idxv const ramp = cat::iota<idxv>(0u);
   for (idx i = 0u; i < lane_count; ++i) {
      cat::verify(ramp[i] == i);
   }

   idxv const ten = cat::make_simd_filled<idxv>(10u);
   cat::verify(ten == 10u);

   idxv const sum = ramp + ten;
   for (idx i = 0u; i < lane_count; ++i) {
      cat::verify(sum[i] == i + 10u);
   }

   cat::verify(ramp.equal_lanes(ramp).all_of());
   cat::verify(cat::simd_equal_lanes(ramp, ramp).all_of());

   auto const m = cat::make_simd_mask_from_count<idxv>(2u);
   idxv const ones = cat::make_simd_filled<idxv>(1u);
   idxv const twos = cat::make_simd_filled<idxv>(2u);
   idxv const blended = cat::simd_if_else(m, ones, twos);
   cat::verify(blended[0u] == 1u);
   cat::verify(blended[1u] == 1u);
   if (lane_count > 2u) {
      cat::verify(blended[2u] == 2u);
   }

   idx seen = 0u;
   for (auto lane : ramp) {
      cat::verify(lane == seen);
      ++seen;
   }
   cat::verify(seen == lane_count);
}

$test(simd_uintptr_intptr) {
   using u_ptr = cat::uintptr<void>;
   using u_abi = cat::simd_abi::native<u_ptr>;
   using upv = cat::simd<u_ptr, u_abi>;
   static_assert(cat::is_simd<upv>);
   constexpr idx ulanes = u_abi::lanes;
   static_assert(ulanes.raw * sizeof(u_ptr) == u_abi::size.raw);

   upv const uramp = cat::iota<upv>(u_ptr{});
   for (idx i = 0u; i < ulanes; ++i) {
      cat::verify(uramp[i] == i);
   }

   upv const usplat = cat::make_simd_filled<upv>(42_uz);
   cat::verify(usplat == u_ptr(42_uz));
   for (idx i = 0u; i < ulanes; ++i) {
      cat::verify((uramp + usplat)[i] == i + 42_uz);
   }

   cat::verify(uramp.equal_lanes(uramp).all_of());

   using i_ptr = cat::intptr<void>;
   using i_abi = cat::simd_abi::native<i_ptr>;
   using ipv = cat::simd<i_ptr, i_abi>;
   static_assert(cat::is_simd<ipv>);
   constexpr idx ilanes = i_abi::lanes;

   ipv const iramp = cat::iota<ipv>(i_ptr{});
   for (idx i = 0u; i < ilanes; ++i) {
      cat::verify(iramp[i] == i);
   }

   ipv const isplat = cat::make_simd_filled<ipv>(11);
   cat::verify(isplat == i_ptr(11));
   if (ilanes > 1u) {
      cat::verify((iramp + isplat)[1u] == 12);
   }
}

$test(simd_rebind_and_resize_traits) {
   using floatv = cat::simd<float, cat::simd_abi::native<float>>;
   using doublev = cat::rebind_simd<double, floatv>;
   static_assert(
      cat::is_same<doublev, cat::simd<double, cat::simd_abi::native<double>>>
   );

   using float4 = cat::fixed_size_simd<float, 4u>;
   using float2 = cat::resize_simd<2u, float4>;
   static_assert(cat::is_same<float2, cat::fixed_size_simd<float, 2u>>);

   using maskf = cat::simd_mask<float, cat::simd_abi::native<float>>;
   using maskd = cat::rebind_simd<double, maskf>;
   static_assert(
      cat::is_same<maskd, cat::simd_mask<double, cat::simd_abi::native<double>>>
   );
}

$test(simd_resize_insert_extract) {
   int4x4 const v = {10, 11, 12, 13};

   auto const shr = cat::simd_resize<2u>(v);
   static_assert(decltype(shr)::abi_type::lanes == 2);
   cat::verify(shr[0] == 10);
   cat::verify(shr[1] == 11);

   auto const grow = cat::simd_resize<6u>(v);
   static_assert(decltype(grow)::abi_type::lanes == 6);
   cat::verify(grow[0] == 10);
   cat::verify(grow[1] == 11);
   cat::verify(grow[2] == 12);
   cat::verify(grow[3] == 13);
   cat::verify(grow[4] == 0);
   cat::verify(grow[5] == 0);

   auto const slice = cat::simd_extract<1u, 3u>(v);
   static_assert(decltype(slice)::abi_type::lanes == 2);
   cat::verify(slice[0] == 11);
   cat::verify(slice[1] == 12);

   using int4x2 = cat::fixed_size_simd<int4, 2u>;
   int4x2 const chunk = {40, 41};
   int4x4 const patched = cat::simd_insert<1u>(v, chunk);
   cat::verify(patched[0] == 10);
   cat::verify(patched[1] == 40);
   cat::verify(patched[2] == 41);
   cat::verify(patched[3] == 13);

   using mask_type = int4x4::mask_type;
   mask_type const mk = {true, false, true, false};
   auto const mk2 = cat::simd_resize<2u>(mk);
   cat::verify(mk2[0]);
   cat::verify(!mk2[1]);

   auto const mk_slice = cat::simd_extract<2u, 4u>(mk);
   cat::verify(mk_slice[0]);
   cat::verify(!mk_slice[1]);

   using pair_mask = cat::fixed_size_simd_mask<int4, 2u>;
   pair_mask const pair_true = {true, true};
   mask_type const all_false = {false, false, false, false};
   mask_type const blended = cat::simd_insert<1u>(all_false, pair_true);
   cat::verify(!blended[0] && blended[1] && blended[2] && !blended[3]);
}

$test(simd_if_else_mask_from_count) {
   int4x4 a = {0, 1, 2, 3};
   int4x4 b = {10, 20, 30, 40};
   auto m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 r = cat::simd_if_else(m, a, b);
   cat::verify(r[0] == 0);
   cat::verify(r[1] == 1);
   cat::verify(r[2] == 30);
   cat::verify(r[3] == 40);

   float4x4 fa = {0_f4, 1_f4, 2_f4, 3_f4};
   float4x4 fb = {10_f4, 20_f4, 30_f4, 40_f4};
   auto mf = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 fr = cat::simd_if_else(mf, fa, fb);
   cat::verify(fr[0] == 0_f4);
   cat::verify(fr[1] == 1_f4);
   cat::verify(fr[2] == 30_f4);
   cat::verify(fr[3] == 40_f4);
}

$test(simd_masked_increment) {
   int4x4 v = {1, -2, 3, -4};
   auto m = v >= 0;
   int4x4 inc = {10, 10, 10, 10};
   int4x4 r = cat::simd_if_else(m, v + inc, v);
   cat::verify(r[0] == 11);
   cat::verify(r[1] == -2);
   cat::verify(r[2] == 13);
   cat::verify(r[3] == -4);

   float4x4 fv = {1_f4, -2_f4, 3_f4, -4_f4};
   auto fm = fv >= 0_f4;
   float4x4 finc = {10_f4, 10_f4, 10_f4, 10_f4};
   float4x4 fr = cat::simd_if_else(fm, fv + finc, fv);
   cat::verify(fr[0] == 11_f4);
   cat::verify(fr[1] == -2_f4);
   cat::verify(fr[2] == 13_f4);
   cat::verify(fr[3] == -4_f4);
}

$test(simd_shuffle_shufflevector) {
   int4x4 v = {10, 20, 30, 40};
   int4x4 r = cat::simd_shuffle<3, 2, 1, 0>(v);
   cat::verify(r[0] == 40);
   cat::verify(r[3] == 10);

   float4x4 fv = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 fr = cat::simd_shuffle<3, 2, 1, 0>(fv);
   cat::verify(fr[0] == 40_f4);
   cat::verify(fr[3] == 10_f4);

   cat::float4x3 const left{1_f4, 2_f4, 3_f4};
   cat::float4x3 const right{4_f4, 5_f4, 6_f4};
   auto const narrow = cat::simd_shuffle<2, 0>(left);
   static_assert(
      cat::is_same<
         __typeof_unqual(narrow), cat::fixed_size_simd<cat::float4, 2u>>
   );
   cat::verify(narrow[0u] == 3_f4 && narrow[1u] == 1_f4);

   auto const mixed = cat::simd_shuffle<0, 4, 2>(left, right);
   static_assert(cat::is_same<__typeof_unqual(mixed), cat::float4x3>);
   cat::verify(mixed[0u] == 1_f4);
   cat::verify(mixed[1u] == 5_f4);
   cat::verify(mixed[2u] == 3_f4);

   auto const wide = cat::simd_shuffle<0, 1, 2, 3, 4, 5>(left, right);
   static_assert(
      cat::is_same<__typeof_unqual(wide), cat::fixed_size_simd<cat::float4, 6u>>
   );
   cat::verify(wide[0u] == 1_f4 && wide[5u] == 6_f4);
}

$test(simd_reverse_shufflevector) {
   int4x4 const integers = {10, 20, 30, 40};
   int4x4 const reversed_integers = cat::simd_reverse(integers);
   cat::verify(reversed_integers[0] == 40);
   cat::verify(reversed_integers[1] == 30);
   cat::verify(reversed_integers[2] == 20);
   cat::verify(reversed_integers[3] == 10);

   float4x4 const floats = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 const reversed_floats = cat::simd_reverse(floats);
   cat::verify(reversed_floats[0] == 40_f4);
   cat::verify(reversed_floats[3] == 10_f4);
}

$test(simd_mask_pattern_and_if_else_builder) {
   using mask_type = int4x4::mask_type;
   mask_type m{5u};
   cat::verify(m.to_uword() == 5_uz);
   int4x4 v = {1, 2, 3, 4};
   int4x4 r = cat::simd_if_else(cat::make_simd_mask_if(m).else_(0), v + 100);
   cat::verify(r[0] == 101);
   cat::verify(r[1] == 0);
   cat::verify(r[2] == 103);
   cat::verify(r[3] == 0);

   using float_mask = float4x4::mask_type;
   float_mask mf{5u};
   cat::verify(mf.to_uword() == 5_uz);
   float4x4 fv = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 fr =
      cat::simd_if_else(cat::make_simd_mask_if(mf).else_(0_f4), fv + 100_f4);
   cat::verify(fr[0] == 101_f4);
   cat::verify(fr[1] == 0_f4);
   cat::verify(fr[2] == 103_f4);
   cat::verify(fr[3] == 0_f4);
}

$test(simd_sqrt_all_lanes_non_negative) {
   float4x4 v = {1_f4, 4_f4, 9_f4, 16_f4};
   float4x4 r = cat::simd_sqrt(v);
   cat::verify(r[0] == 1_f4);
   cat::verify(r[1] == 2_f4);
   cat::verify(r[2] == 3_f4);
   cat::verify(r[3] == 4_f4);
}

$test(simd_scalar_math_api_forwarding) {
   float4x4 const zeros{};
   float4x4 const ones{1_f4};
   float4x4 const values{1_f4, 4_f4, 9_f4, 16_f4};
   float4x4 const twos{2_f4};

   cat::verify(cat::abs(-values) == values);
   cat::verify(
      cat::clamp(values, twos, float4x4{9_f4})
      == float4x4{2_f4, 4_f4, 9_f4, 9_f4}
   );
   cat::verify(cat::ceil(values) == values);
   cat::verify(cat::floor(values) == values);
   cat::verify(cat::exp(zeros) == cat::simd_exp(zeros));
   cat::verify(
      cat::fma(values, twos, ones) == cat::simd_fma(values, twos, ones)
   );
   cat::verify(cat::log(ones) == cat::simd_log(ones));
   cat::verify(cat::sqrt(values) == cat::simd_sqrt(values));
   cat::verify(cat::rsqrt(values) == cat::simd_rsqrt(values));
   cat::verify(cat::nroot(values, 2) == cat::simd_nroot(values, 2));
   cat::verify(cat::cbrt(values) == cat::simd_cbrt(values));
   cat::verify(cat::rnroot(values, 2) == cat::simd_rnroot(values, 2));
   cat::verify(cat::rcbrt(values) == cat::simd_rcbrt(values));
   auto const inverse_sine = cat::asin(zeros);
   auto const inverse_cosine = cat::acos(ones);
   auto const inverse_tangent = cat::atan(zeros);
   auto const inverse_tangent2 = cat::atan2(zeros, ones);
   using inverse_sine_type = __typeof_unqual(inverse_sine);
   static_assert(
      cat::is_same<inverse_sine_type::value_type, cat::units::radian_float4>
   );
   cat::verify(inverse_sine[0].raw == 0_f4);
   cat::verify(inverse_cosine[0].raw == 0_f4);
   cat::verify(inverse_tangent[0].raw == 0_f4);
   cat::verify(inverse_tangent2[0].raw == 0_f4);
   cat::verify(cat::sinh(zeros) == cat::simd_sinh(zeros));
   cat::verify(cat::cosh(zeros) == cat::simd_cosh(zeros));
   cat::verify(cat::tanh(zeros) == cat::simd_tanh(zeros));
   cat::verify(cat::min(values, twos) == cat::simd_min(values, twos));
   cat::verify(cat::max(values, twos) == cat::simd_max(values, twos));
   cat::verify(cat::product(values, twos) == values * twos);
   cat::verify(cat::sum(values, twos) == values + twos);

   int4x4 const integers{-5, 5, -7, 7};
   cat::verify(cat::ceil(integers) == integers);
   cat::verify(cat::floor(integers) == integers);
}

$test(simd_dot_and_normalize) {
   cat::float4x3 const left{1_f4, 2_f4, 3_f4};
   cat::float4x3 const right{4_f4, 5_f4, 6_f4};
   static_assert(
      cat::is_same<__typeof_unqual(cat::simd_dot(left, right)), cat::float4>
   );
   cat::verify(cat::simd_dot(left, right) == 32_f4);
   cat::verify(cat::dot(left, right) == cat::simd_dot(left, right));

   using fast_five = cat::fixed_size_simd<cat::float4_fast, 5u>;
   fast_five const five_lanes{1_f4, 2_f4, 3_f4, 4_f4, 5_f4};
   cat::verify(cat::simd_dot(five_lanes, five_lanes) == 55_f4);

   using fast_seventy = cat::fixed_size_simd<cat::float4_fast, 70u>;
   fast_seventy seventy_lanes{};
   for (cat::idx i = 0u; i < seventy_lanes.size(); ++i) {
      seventy_lanes.set_lane(i, 1_f4);
   }
   cat::verify(cat::simd_dot(seventy_lanes, seventy_lanes) == 70_f4);

   cat::float4x3::mask_type const sparse{true, false, true};
   cat::verify(cat::simd_dot[sparse](left, right) == 22_f4);

   cat::float4x3 const vector{3_f4, 4_f4, 0_f4};
   cat::float4x3 const normalized = cat::simd_normalize(vector);
   cat::verify(cat::abs(normalized[0u] - 0.6_f4) < 0.00001_f4);
   cat::verify(cat::abs(normalized[1u] - 0.8_f4) < 0.00001_f4);
   cat::verify(normalized[2u] == 0_f4);

   cat::float4x3 const masked_input{3_f4, 4_f4, 12_f4};
   cat::float4x3::mask_type const first_two{true, true, false};
   cat::float4x3 const masked = cat::simd_normalize[first_two](masked_input);
   cat::verify(cat::abs(masked[0u] - 0.6_f4) < 0.00001_f4);
   cat::verify(cat::abs(masked[1u] - 0.8_f4) < 0.00001_f4);
   cat::verify(masked[2u] == 12_f4);

   cat::float4x3 const ordered{1e20_f4, 1_f4, -1e20_f4};
   cat::float4x3 const ones(1_f4);
   cat::verify(cat::simd_dot(ordered, ones) == 0_f4);
}

$test(simd_rsqrt_rcbrt_rnroot) {
   auto near_one = [](float4 value) {
      return cat::abs(value - 1_f4) < 0.001_f4;
   };

   float4x4 v = {1_f4, 4_f4, 9_f4, 16_f4};
   float4x4 const rr = cat::simd_rsqrt(v);
   float4x4 const prod = rr * cat::simd_sqrt(v);
   cat::verify(near_one(prod[0]));
   cat::verify(near_one(prod[1]));
   cat::verify(near_one(prod[2]));
   cat::verify(near_one(prod[3]));

   float4x4 cubes = {8_f4, 27_f4, 64_f4, 125_f4};
   float4x4 const cr = cat::simd_rcbrt(cubes);
   cat::verify(near_one(cr[0] * cat::simd_cbrt(cubes)[0]));
   cat::verify(near_one(cr[1] * cat::simd_cbrt(cubes)[1]));

   float4x4 fourths = {1_f4, 16_f4, 81_f4, 256_f4};
   float4x4 const nr4 = cat::simd_rnroot(fourths, 4);
   cat::verify(near_one(nr4[0] * cat::simd_nroot(fourths, 4)[0]));
   cat::verify(near_one(nr4[1] * cat::simd_nroot(fourths, 4)[1]));
   cat::verify(near_one(nr4[2] * cat::simd_nroot(fourths, 4)[2]));
   cat::verify(near_one(nr4[3] * cat::simd_nroot(fourths, 4)[3]));
   float4x4 const nr2_prod = cat::simd_rnroot(v, 2) * cat::simd_sqrt(v);
   cat::verify(near_one(nr2_prod[0]));
   cat::verify(near_one(nr2_prod[1]));
   cat::verify(near_one(nr2_prod[2]));
   cat::verify(near_one(nr2_prod[3]));

   float4x4 const inv = cat::simd_rnroot(v, 1);
   cat::verify(inv[0] == 1_f4);
   cat::verify(inv[1] == 0.25_f4);

   float4x4 const id0 = cat::simd_rnroot(v, 0);
   cat::verify(id0 == v);
}

$test(simd_as_vectorized_stepanov_iterator) {
   int_value const data[] = {10, 20, 30, 40};
   auto it = cat::as_vectorized<int4, 4u>(data);
   int4x4 chunk = *it;
   cat::verify(chunk[0] == 10);
   cat::verify(chunk[3] == 40);

   float_value const fdata[] = {1.5f, 2.5f, 3.5f, 4.5f};
   auto fit = cat::as_vectorized<float4, 4u>(fdata);
   float4x4 fchunk = *fit;
   cat::verify(fchunk[0] == 1.5f);
   cat::verify(fchunk[3] == 4.5f);
}

// Pointer + idx length: load, store, `partial_*`. Prefer EVE-style masked
// `cat::simd_load_*[mask](passthrough, p)`/`cat::simd_store_*[mask](v, p)` when
// only some lanes are defined (see tests below).

$test(simd_eve_mask_subscript_load_store_aligned) {
   alignas(int4x4) int_value const src[] = {11, 22, 33, 44};
   int4x4 const pass = {10, 20, 30, 40};
   auto const m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 const r = cat::simd_load_aligned[m](pass, src).verify();
   cat::verify(r[0] == 11 && r[1] == 22 && r[2] == 30 && r[3] == 40);

   int4x4 const z = cat::simd_load_aligned[m](0, src).verify();
   cat::verify(z[0] == 11 && z[1] == 22 && z[2] == 0 && z[3] == 0);

   alignas(int4x4) int_value dst[] = {-1, -1, -1, -1};
   int4x4 const v = {100, 200, 300, 400};
   cat::simd_store_aligned[m](v, dst);
   cat::verify(dst[0] == 100 && dst[1] == 200 && dst[2] == -1 && dst[3] == -1);

   int4x4 const factory = cat::simd_if_else(
      m, cat::make_simd_loaded_aligned<int4x4>(src).verify(), pass
   );
   cat::verify(
      r[0] == factory[0] && r[1] == factory[1] && r[2] == factory[2]
      && r[3] == factory[3]
   );

   alignas(float4x4) float_value const fsrc[] = {1.1f, 2.2f, 3.3f, 4.4f};
   float4x4 const fpass = {10_f4, 20_f4, 30_f4, 40_f4};
   auto const mf = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 const fr = cat::simd_load_aligned[mf](fpass, fsrc).verify();
   cat::verify(
      fr[0] == 1.1f && fr[1] == 2.2f && fr[2] == 30_f4 && fr[3] == 40_f4
   );
   float4x4 const fz = cat::simd_load_aligned[mf](0_f4, fsrc).verify();
   cat::verify(
      fz[0] == 1.1f && fz[1] == 2.2f && fz[2] == 0_f4 && fz[3] == 0_f4
   );
   alignas(float4x4) float_value fdst[] = {-1.f, -1.f, -1.f, -1.f};
   float4x4 const fv = {100_f4, 200_f4, 300_f4, 400_f4};
   cat::simd_store_aligned[mf](fv, fdst);
   cat::verify(
      fdst[0] == 100_f4 && fdst[1] == 200_f4 && fdst[2] == -1.f
      && fdst[3] == -1.f
   );
   float4x4 const ffactory = cat::simd_if_else(
      mf, cat::make_simd_loaded_aligned<float4x4>(fsrc).verify(), fpass
   );
   cat::verify(fr[0] == ffactory[0] && fr[3] == ffactory[3]);
}

$test(simd_eve_mask_subscript_load_store_and_dispatch) {
   int_value const src[] = {5, 6, 7, 8};
   int4x4 const pass = {99, 99, 99, 99};
   auto const m = cat::make_simd_mask_from_count<int4x4>(3u);
   int4x4 const r = cat::simd_load[m](pass, src);
   cat::verify(r[0] == 5 && r[1] == 6 && r[2] == 7 && r[3] == 99);

   int4x4 const s = cat::simd_load[m](pass, src);
   cat::verify(s[0] == 5 && s[1] == 6 && s[2] == 7 && s[3] == 99);

   int_value dst[4] = {0, 0, 0, 0};
   int4x4 const w = {1, 2, 3, 4};
   cat::simd_store[cat::make_simd_mask_from_count<int4x4>(2u)](w, dst);
   cat::verify(dst[0] == 1 && dst[1] == 2 && dst[2] == 0 && dst[3] == 0);

   int_value dst2[4] = {7, 7, 7, 7};
   auto const sm = cat::make_simd_mask_from_count<int4x4>(1u);
   cat::simd_store[sm](w, dst2);
   cat::verify(dst2[0] == 1 && dst2[1] == 7 && dst2[2] == 7 && dst2[3] == 7);

   float_value const fsrc[] = {1.5f, 2.5f, 3.5f, 4.5f};
   float4x4 const fpass = {99_f4, 99_f4, 99_f4, 99_f4};
   auto const mf = cat::make_simd_mask_from_count<float4x4>(3u);
   float4x4 const fr = cat::simd_load[mf](fpass, fsrc);
   cat::verify(
      fr[0] == 1.5f && fr[1] == 2.5f && fr[2] == 3.5f && fr[3] == 99_f4
   );
   float4x4 const fs = cat::simd_load[mf](fpass, fsrc);
   cat::verify(fs[0] == 1.5f && fs[3] == 99_f4);
   float_value fdst[4] = {0.f, 0.f, 0.f, 0.f};
   float4x4 const fw = {1_f4, 2_f4, 3_f4, 4_f4};
   cat::simd_store[cat::make_simd_mask_from_count<float4x4>(2u)](fw, fdst);
   cat::verify(
      fdst[0] == 1_f4 && fdst[1] == 2_f4 && fdst[2] == 0.f && fdst[3] == 0.f
   );
   float_value fdst2[4] = {7.f, 7.f, 7.f, 7.f};
   auto const fsmm = cat::make_simd_mask_from_count<float4x4>(1u);
   cat::simd_store[fsmm](fw, fdst2);
   cat::verify(
      fdst2[0] == 1_f4 && fdst2[1] == 7.f && fdst2[2] == 7.f && fdst2[3] == 7.f
   );
}

$test(simd_load_aligned_and_loaded_aligned) {
   alignas(int4x4) int_value const src[] = {11, 22, 33, 44};
   int4x4 a{};
   a.load_aligned(src);
   cat::verify(a[0] == 11);
   cat::verify(a[3] == 44);
   int4x4 const b = cat::make_simd_loaded_aligned<int4x4>(src).verify();
   cat::verify(b[1] == 22);

   alignas(float4x4) float_value const fsrc[] = {
      1.25f,
      2.25f,
      3.25f,
      4.25f,
   };
   float4x4 fa{};
   fa.load_aligned(fsrc);
   cat::verify(fa[0] == 1.25f);
   float4x4 const fb = cat::make_simd_loaded_aligned<float4x4>(fsrc).verify();
   cat::verify(fb[3] == 4.25f);
}

$test(simd_aligned_load_returns_nullopt_when_misaligned) {
   alignas(int4x4) int_value block[8] = {1, 2, 3, 4, 5, 6, 7, 8};
   int_value const* const p_mis = block + 1;
   cat::verify(!cat::is_aligned(cat::unconst(p_mis), alignof(int4x4)));
   auto const full = cat::make_simd_loaded_aligned<int4x4>(p_mis);
   cat::verify(full.is_empty());

   int4x4 const pass = {10, 20, 30, 40};
   auto const m = cat::make_simd_mask_from_count<int4x4>(2u);
   auto const masked_make =
      cat::make_simd_loaded_aligned<int4x4>[m](pass, p_mis);
   cat::verify(masked_make.is_empty());
   auto const masked_load = cat::simd_load_aligned[m](pass, p_mis);
   cat::verify(masked_load.is_empty());
}

$test(simd_load_and_loaded) {
   int_value const src[] = {5, 6, 7, 8};
   int4x4 a{};
   a.load(src);
   cat::verify(a[2] == 7);
   int4x4 b = cat::make_simd_loaded<int4x4>(src);
   cat::verify(b[0] == 5);

   float_value const fsrc[] = {5.f, 6.f, 7.f, 8.f};
   float4x4 fa{};
   fa.load(fsrc);
   cat::verify(fa[2] == 7.f);
   float4x4 fb = cat::make_simd_loaded<float4x4>(fsrc);
   cat::verify(fb[0] == 5.f);
}

$test(simd_load_and_loaded_dispatch) {
   int_value const src[] = {1, 2, 3, 4};
   int4x4 a{};
   a.load(src);
   cat::verify(a[1] == 2);
   int4x4 b = cat::make_simd_loaded<int4x4>(src);
   cat::verify(b[3] == 4);

   float_value const fsrc[] = {1.f, 2.f, 3.f, 4.f};
   float4x4 fa{};
   fa.load(fsrc);
   cat::verify(fa[1] == 2.f);
   float4x4 fb = cat::make_simd_loaded<float4x4>(fsrc);
   cat::verify(fb[3] == 4.f);
}

$test(simd_non_temporal_load_store) {
   alignas(int4x4) int_value const src[] = {9, 8, 7, 6};
   int4x4 a{};
   a.load_non_temporal(src);
   cat::verify(a[0] == 9);
   cat::verify(a[3] == 6);
   int4x4 const b = cat::make_simd_loaded_non_temporal<int4x4>(src);
   cat::verify(b[1] == 8);
   cat::verify(b[2] == 7);

   alignas(int4x4) int_value dst[4] = {};
   a.store_non_temporal(dst);
   cat::verify(dst[1] == 8);
   cat::verify(dst[2] == 7);
}

// Byte lanes must use unaligned memory through `.load()`/`.store()` because
// arbitrary `char const*` is not guaranteed to match vector register alignment.
$test(simd_byte_lane_load_store_dispatch_misaligned) {
   alignas(128) char backing[128]{};
   char* const p_mis = backing + 7;
   idx const lanes = cat::char1x16::abi_type::lanes;
   for (idx i = 0u; i < lanes; ++i) {
      p_mis[i] = static_cast<char>('A' + (i % 26));
   }

   cat::char1x16 loaded{};
   loaded.load(p_mis);
   idx const last_idx = lanes - 1u;
   cat::verify(loaded[0u] == p_mis[0]);
   cat::verify(loaded[last_idx] == p_mis[last_idx]);

   cat::char1x16 const from_loaded =
      cat::make_simd_loaded<cat::char1x16>(p_mis);
   cat::verify(from_loaded.equal_lanes(loaded).all_of());

   alignas(128) char scratch[128]{};
   char* const p_mis_out = scratch + 11;
   loaded.store(p_mis_out);
   for (idx i = 0u; i < lanes; ++i) {
      cat::verify(p_mis_out[i] == p_mis[i]);
   }
}

$test(simd_store_aligned_and_dispatch) {
   alignas(int4x4) int_value buf_a[4] = {};
   int4x4 v = {100, 200, 300, 400};
   v.store_aligned(buf_a);
   cat::verify(buf_a[0] == 100);
   cat::verify(buf_a[3] == 400);

   int_value buf_u[4] = {};
   v.store(buf_u);
   cat::verify(buf_u[2] == 300);

   int_value buf_d[4] = {};
   v.store(buf_d);
   cat::verify(buf_d[1] == 200);

   alignas(float4x4) float_value fbuf_a[4] = {};
   float4x4 fv = {1.5f, 2.5f, 3.5f, 4.5f};
   fv.store_aligned(fbuf_a);
   cat::verify(fbuf_a[0] == 1.5f);
   float_value fbuf_u[4] = {};
   fv.store(fbuf_u);
   cat::verify(fbuf_u[2] == 3.5f);
   float_value fbuf_d[4] = {};
   fv.store(fbuf_d);
   cat::verify(fbuf_d[3] == 4.5f);
}

$test(simd_partial_load_and_partial_loaded) {
   int_value const short_src[] = {9, 8};
   int4x4 a = cat::make_simd_filled<int4x4>(99);
   a.partial_load(short_src, 2u);
   cat::verify(a[0] == 9);
   cat::verify(a[1] == 8);
   cat::verify(a[2] == 0);
   cat::verify(a[3] == 0);

   int4x4 b = cat::make_simd_partial_loaded<int4x4>(short_src, 2u);
   cat::verify(b[0] == 9 && b[1] == 8 && b[2] == 0 && b[3] == 0);

   int4x4 c = cat::make_simd_partial_loaded<int4x4>(short_src, 0u);
   cat::verify(c[0] == 0 && c[3] == 0);

   int_value const four[] = {1, 2, 3, 4};
   int4x4 d = cat::make_simd_partial_loaded<int4x4>(four, 100u);
   cat::verify(d[0] == 1 && d[3] == 4);

   int4x4 e{};
   cat::simd_partial_load(e, short_src, 1u);
   cat::verify(e[0] == 9 && e[1] == 0);

   float_value const fshort[] = {9.f, 8.f};
   float4x4 fp = cat::make_simd_filled<float4x4>(99.f);
   fp.partial_load(fshort, 2u);
   cat::verify(fp[0] == 9.f && fp[1] == 8.f && fp[2] == 0.f && fp[3] == 0.f);
   float4x4 fq = cat::make_simd_partial_loaded<float4x4>(fshort, 2u);
   cat::verify(fq[0] == 9.f && fq[3] == 0.f);
   float_value const ffour[] = {1.f, 2.f, 3.f, 4.f};
   float4x4 fu = cat::make_simd_partial_loaded<float4x4>(ffour, 100u);
   cat::verify(fu[0] == 1.f && fu[3] == 4.f);

   float4x4 fe{};
   cat::simd_partial_load(fe, fshort, 1u);
   cat::verify(fe[0] == 9.f && fe[1] == 0.f);
}

$test(simd_partial_store) {
   int4x4 v = {3, 4, 5, 6};
   int_value out[4] = {-1, -1, -1, -1};
   v.partial_store(out, 2u);
   cat::verify(out[0] == 3);
   cat::verify(out[1] == 4);
   cat::verify(out[2] == -1);
   cat::verify(out[3] == -1);

   v.partial_store(out, 100u);
   cat::verify(out[0] == 3 && out[1] == 4 && out[2] == 5 && out[3] == 6);

   int_value out2[4] = {};
   cat::simd_partial_store(v, out2, 3u);
   cat::verify(out2[0] == 3 && out2[1] == 4 && out2[2] == 5 && out2[3] == 0);

   float4x4 fv = {3.f, 4.f, 5.f, 6.f};
   float_value fout[4] = {-1.f, -1.f, -1.f, -1.f};
   fv.partial_store(fout, 2u);
   cat::verify(fout[0] == 3.f && fout[1] == 4.f && fout[2] == -1.f);
   float_value fout2[4] = {};
   cat::simd_partial_store(fv, fout2, 3u);
   cat::verify(fout2[0] == 3.f && fout2[3] == 0.f);
}

$test(simd_load_store) {
   int_value const src[] = {-5, -4, -3, -2};
   int4x4 a{};
   a.load(src);
   cat::verify(a[2] == -3);
   int4x4 b = cat::make_simd_loaded<int4x4>(src);
   cat::verify(b[0] == -5);

   int_value buf[4] = {};
   b.store(buf);
   cat::verify(buf[1] == -4);

   int_value buf2[4] = {};
   b.store(buf2);
   cat::verify(buf2[3] == -2);

   float_value const fsrc[] = {-5.f, -4.f, -3.f, -2.f};
   float4x4 fa{};
   fa.load(fsrc);
   cat::verify(fa[2] == -3.f);
   float4x4 fb = cat::make_simd_loaded<float4x4>(fsrc);
   cat::verify(fb[0] == -5.f);
   float_value fbuf[4] = {};
   fb.store(fbuf);
   cat::verify(fbuf[1] == -4.f);
   float_value fbuf2[4] = {};
   fb.store(fbuf2);
   cat::verify(fbuf2[3] == -2.f);
}

$test(simd_float_roundtrip) {
   float_value const src[] = {1.5f, 2.5f, 3.5f, 4.5f};
   float4x4 v = cat::make_simd_loaded<float4x4>(src);
   float_value dst[4] = {};
   v.store(dst);
   cat::verify(dst[0] == 1.5f);
   cat::verify(dst[3] == 4.5f);

   float4x4 p = cat::make_simd_partial_loaded<float4x4>(src, 2u);
   cat::verify(p[0] == 1.5f);
   cat::verify(p[1] == 2.5f);
   cat::verify(p[2] == 0.f);
}

// Lane-wise arithmetic (`cat::simd`):

$test(simd_int_binary_ops) {
   int4x4 a = {10, 20, -5, 7};
   int4x4 b = {3, 4, 2, 2};
   int4x4 s = a + b;
   cat::verify(s[0] == 13);
   cat::verify(s[1] == 24);
   cat::verify(s[2] == -3);
   cat::verify(s[3] == 9);

   int4x4 d = a - b;
   cat::verify(d[0] == 7);
   cat::verify(d[2] == -7);

   int4x4 p = a * b;
   cat::verify(p[0] == 30);
   cat::verify(p[1] == 80);

   int4x4 q = a / b;
   cat::verify(q[0] == 3);
   cat::verify(q[1] == 5);

   float4x4 fa = {12_f4, 20_f4, -6_f4, 8_f4};
   float4x4 fb = {3_f4, 4_f4, 2_f4, 2_f4};
   float4x4 fs = fa + fb;
   cat::verify(fs[0] == 15_f4);
   cat::verify(fs[3] == 10_f4);
   float4x4 fd = fa - fb;
   cat::verify(fd[0] == 9_f4);
   float4x4 fp = fa * fb;
   cat::verify(fp[1] == 80_f4);
   float4x4 fq = fa / fb;
   cat::verify(fq[0] == 4_f4);
   cat::verify(fq[1] == 5_f4);
   cat::verify(fq[2] == -3_f4);
   cat::verify(fq[3] == 4_f4);

   int4x4 m = int4x4{7, 11, -9, 15} % int4x4{3, 5, 4, 8};
   cat::verify(m[0] == 1);
   cat::verify(m[1] == 1);
   cat::verify(m[2] == -1);
   cat::verify(m[3] == 7);
}

$test(simd_scalar_on_left_ops) {
   int4x4 const v = {2, 4, 10, -5};
   int_lane const hundred = 100;

   int4x4 const sum_left = hundred + v;
   cat::verify(sum_left == int4x4{102, 104, 110, 95});
   cat::verify(sum_left == v + hundred);

   int4x4 const diff_left = hundred - v;
   cat::verify(diff_left == int4x4{98, 96, 90, 105});

   int_lane const three = 3;
   int4x4 const prod_left = three * v;
   cat::verify(prod_left == v * three);
   cat::verify(prod_left == int4x4{6, 12, 30, -15});

   int_lane const twenty_four = 24;
   int4x4 const quot_left = twenty_four / v;
   cat::verify(quot_left[0] == 24 / 2);
   cat::verify(quot_left[1] == 24 / 4);
   cat::verify(quot_left[2] == 24 / 10);
   cat::verify(quot_left[3] == 24 / -5);

   float4x4 const fv = {2_f4, 4_f4, 10_f4, 5_f4};
   float_lane const ten_f = 10.f;
   float4x4 const fsum_left = ten_f + fv;
   cat::verify(fsum_left == fv + ten_f);
   cat::verify(fsum_left[0] == 12_f4);

   float4x4 const fdiff_left = ten_f - fv;
   cat::verify(fdiff_left[0] == 8_f4);

   float_lane const three_f = 3.f;
   cat::verify(three_f * fv == fv * three_f);

   float_lane const hundred_f = 100.f;
   float4x4 const fquot_left = hundred_f / fv;
   cat::verify(fquot_left[0] == 50_f4);
}

$test(simd_int_compound_assign) {
   int4x4 v = {1, 2, 3, 4};
   v += int4x4{10, 10, 10, 10};
   cat::verify(v[0] == 11);
   v -= int4x4{1, 1, 1, 1};
   cat::verify(v[1] == 11);
   v *= int4x4{2, 2, 2, 2};
   cat::verify(v[2] == 24);
   v /= int4x4{2, 2, 2, 2};
   cat::verify(v[3] == 13);
   v %= int4x4{3, 3, 3, 3};
   cat::verify(v[0] == 1);

   float4x4 fv = {1_f4, 2_f4, 3_f4, 4_f4};
   fv += float4x4{10_f4, 10_f4, 10_f4, 10_f4};
   cat::verify(fv[0] == 11_f4);
   fv -= float4x4{1_f4, 1_f4, 1_f4, 1_f4};
   cat::verify(fv[1] == 11_f4);
   fv *= float4x4{2_f4, 2_f4, 2_f4, 2_f4};
   cat::verify(fv[2] == 24_f4);
   fv /= float4x4{2_f4, 2_f4, 2_f4, 2_f4};
   cat::verify(fv[3] == 13_f4);
}

$test(simd_float_ops) {
   float4x4 a = {10_f4, 20_f4, 5_f4, 8_f4};
   float4x4 b = {2_f4, 4_f4, 2_f4, 2_f4};
   float4x4 s = a + b;
   cat::verify(s[0] == 12_f4);
   float4x4 d = a - b;
   cat::verify(d[1] == 16_f4);
   float4x4 p = a * b;
   cat::verify(p[2] == 10_f4);
   float4x4 q = a / b;
   cat::verify(q[3] == 4_f4);

   float4x4 v = {1_f4, 2_f4, 3_f4, 4_f4};
   v += float4x4{1_f4, 1_f4, 1_f4, 1_f4};
   cat::verify(v[0] == 2_f4);
   v -= float4x4{1_f4, 1_f4, 1_f4, 1_f4};
   v *= float4x4{2_f4, 2_f4, 2_f4, 2_f4};
   cat::verify(v[3] == 8_f4);
   v /= float4x4{2_f4, 2_f4, 2_f4, 2_f4};
   cat::verify(v[1] == 2_f4);
}

$test(simd_value_type_list_ctor) {
   int4x4 v(cat::value_type_list<int_lane, 5, 6, 7, 8>{});
   cat::verify(v[0] == 5);
   cat::verify(v[3] == 8);

   float4x4 fv(cat::value_type_list<float_lane, 1.25f, 2.25f, 3.25f, 4.25f>{});
   cat::verify(fv[0] == 1.25f);
   cat::verify(fv[3] == 4.25f);
}

// Loads/stores (pointer + idx): tests above:

// `simd_mask` constructors, fill, bitwise:

$test(simd_mask_ctors_fill) {
   using mask_type = int4x4::mask_type;
   mask_type a{};
   mask_type b = cat::make_simd_mask_filled<mask_type>(true);
   cat::verify(b.all_of());
   mask_type c = cat::make_simd_mask_filled<mask_type>(false);
   cat::verify(c.none_of());
   cat::verify((cat::true_mask<int4, int4x4::abi_type>).all_of());
   cat::verify((cat::false_mask<int4, int4x4::abi_type>).none_of());

   mask_type d{true, false, true, false};
   cat::verify(d[0] && !d[1] && d[2] && !d[3]);

   mask_type e(cat::value_type_list<bool, false, true, false, true>{});
   cat::verify(!e[0] && e[1]);

   mask_type f = cat::make_simd_mask_filled<mask_type>(true);
   cat::verify(f.all_of());

   mask_type g{};
   g.fill(false);
   cat::verify(g.none_of());
   g.fill(true);
   cat::verify(g.all_of());

   using float_mask = float4x4::mask_type;
   float_mask af{};
   float_mask bf = cat::make_simd_mask_filled<float_mask>(true);
   cat::verify(bf.all_of());
   cat::verify((cat::true_mask<float4, float4x4::abi_type>).all_of());
   cat::verify((cat::false_mask<float4, float4x4::abi_type>).none_of());
   float_mask df{true, false, true, false};
   cat::verify(df[0] && !df[1] && df[2] && !df[3]);
   float_mask ff = cat::make_simd_mask_filled<float_mask>(true);
   cat::verify(ff.all_of());
   float_mask gf{};
   gf.fill(false);
   cat::verify(gf.none_of());
}

// `simd_mask` broadcast-from-`bool` constructor (P3844R2 semantics). Mirrors
// `cat::simd`'s broadcast and replaces the previous `simd_mask(bool) = delete`
// trap. The complementary trap now lives on `simd_ops` functors as a deleted
// `operator[](bool)` overload (exercised in `test_simd_simd_ops_compile_fail`).
$test(simd_mask_broadcast_from_bool) {
   using mask_int = int4x4::mask_type;
   using mask_float = float4x4::mask_type;

   mask_int const all_true_int(true);
   cat::verify(all_true_int.all_of());
   mask_int const all_false_int(false);
   cat::verify(all_false_int.none_of());

   mask_float const all_true_float(true);
   cat::verify(all_true_float.all_of());
   mask_float const all_false_float(false);
   cat::verify(all_false_float.none_of());

   // Copy-initialization works, i.e. the constructor is non-explicit.
   mask_int const implicit_true = true;
   cat::verify(implicit_true.all_of());
   mask_float const implicit_false = false;
   cat::verify(implicit_false.none_of());

   // Agrees lane-by-lane with `make_simd_mask_filled` and
   // `true_mask` / `false_mask`.
   mask_int const filled_true = cat::make_simd_mask_filled<mask_int>(true);
   mask_int const filled_false = cat::make_simd_mask_filled<mask_int>(false);
   for (cat::idx i = 0u; i < mask_int::abi_type::lanes; ++i) {
      cat::verify(all_true_int[i] == filled_true[i]);
      cat::verify(all_false_int[i] == filled_false[i]);
      cat::verify(all_true_int[i] == cat::true_mask<int4, int4x4::abi_type>[i]);
      cat::verify(
         all_false_int[i] == cat::false_mask<int4, int4x4::abi_type>[i]
      );
   }

   // The 1-lane scalar ABI also broadcasts. The variadic ctor cannot
   // match here because it requires `sizeof...(args) > 1`.
   using scalar_mask = cat::scalar_simd_mask<int4>;
   scalar_mask const scalar_true(true);
   cat::verify(scalar_true);
   scalar_mask const scalar_false(false);
   cat::verify(!scalar_false);
}

// `.for_each` member iteration on `simd` and `simd_mask`. The implementation
// uses `#pragma clang loop vectorize_predicate(enable)` so a callable that
// fails to vectorize surfaces a Clang remark instead of silently scalarizing.
$test(simd_for_each) {
   int4x4 const v{1_i4, 2_i4, 3_i4, 4_i4};

   int4 sum = 0_i4;
   v.for_each([&sum](int4 lane) {
      sum = sum + lane;
   });
   cat::verify(sum == 10_i4);

   // Two-argument callback receives `(lane, idx)`.
   int4 indexed_sum = 0_i4;
   cat::idx seen_lanes = 0u;
   v.for_each([&](int4 lane, cat::idx i) {
      cat::verify(lane == v[i]);
      indexed_sum = indexed_sum + lane;
      ++seen_lanes;
   });
   cat::verify(indexed_sum == 10_i4);
   cat::verify(seen_lanes == int4x4::abi_type::lanes);

   // Visit order matches lane order.
   int4 expected[] = {1_i4, 2_i4, 3_i4, 4_i4};
   cat::idx pos = 0u;
   v.for_each([&](int4 lane) {
      cat::verify(lane == expected[pos]);
      ++pos;
   });
   cat::verify(pos == int4x4::abi_type::lanes);

   float4x4 const fv{1_f4, 2_f4, 3_f4, 4_f4};
   float4 fsum = 0_f4;
   fv.for_each([&fsum](float4 lane) {
      fsum = fsum + lane;
   });
   cat::verify(fsum == 10_f4);
}

$test(simd_mask_for_each) {
   using mask_int = int4x4::mask_type;
   mask_int const m{true, false, true, false};

   cat::idx true_count = 0u;
   m.for_each([&true_count](bool lane) {
      if (lane) {
         ++true_count;
      }
   });
   cat::verify(true_count == 2u);

   // Two-argument callback receives `(lane, idx)`. Verify lanes line up.
   m.for_each([&](bool lane, cat::idx i) {
      cat::verify(lane == m[i]);
   });

   // Visit order matches lane order.
   bool expected[] = {true, false, true, false};
   cat::idx pos = 0u;
   m.for_each([&](bool lane) {
      cat::verify(lane == expected[pos]);
      ++pos;
   });
   cat::verify(pos == mask_int::abi_type::lanes);

   // The 1-lane scalar mask still iterates once.
   using scalar_mask = cat::scalar_simd_mask<int4>;
   scalar_mask const scalar{true};
   cat::idx scalar_visits = 0u;
   scalar.for_each([&](bool lane) {
      cat::verify(lane);
      ++scalar_visits;
   });
   cat::verify(scalar_visits == 1u);
}

$test(simd_mask_bitwise_ops) {
   using mask_type = int4x4::mask_type;
   mask_type a{true, true, false, false};
   mask_type b{true, false, true, false};
   mask_type c = a & b;
   cat::verify(c[0] && !c[1] && !c[2]);
   mask_type o = a | b;
   cat::verify(o[0] && o[1] && o[2]);
   mask_type x = a ^ b;
   cat::verify(!x[0] && x[1] && x[2]);

   mask_type u = a;
   u &= b;
   cat::verify(u[0] && !u[1]);
   u = a;
   u |= b;
   cat::verify(u[2]);
   u = a;
   u ^= b;
   cat::verify(!u[0]);

   using float_mask = float4x4::mask_type;
   float_mask a2{true, true, false, false};
   float_mask b2{true, false, true, false};
   float_mask c2 = a2 & b2;
   cat::verify(c2[0] && !c2[1] && !c2[2]);
   float_mask o2 = a2 | b2;
   cat::verify(o2[0] && o2[1] && o2[2]);
   float_mask x2 = a2 ^ b2;
   cat::verify(!x2[0] && x2[1] && x2[2]);
}

$test(simd_mask_compare_eq_ne) {
   using mask_type = int4x4::mask_type;
   mask_type a{true, false, true, false};
   mask_type b{true, true, false, false};
   mask_type eq = a == b;
   cat::verify(eq[0] && !eq[1] && !eq[2] && eq[3]);
   mask_type ne = a != b;
   cat::verify(!ne[0] && ne[1] && ne[2] && !ne[3]);

   using float_mask = float4x4::mask_type;
   float_mask af{true, false, true, false};
   float_mask bf{true, true, false, false};
   float_mask eqf = af == bf;
   cat::verify(eqf[0] && !eqf[1] && !eqf[2] && eqf[3]);
   float_mask nef = af != bf;
   cat::verify(!nef[0] && nef[1] && nef[2] && !nef[3]);
}

// P3922R1: CTAD `simd` from `simd_mask` matches `decltype(+mask)`. Unary +/-/~
// on masks yield integral `simd` with scalar-sized signed lanes.
$test(simd_mask_ctad_and_integral_unaries) {
   int4x4 const a{1, 2, 3, 4};
   int4x4 const b{4, 2, 3, 1};
   auto const k = a < b;
   auto const unary_plus_k = +k;
   cat::simd const ctad_from_mask = k;
   static_assert(cat::is_same<
                 cat::remove_const<decltype(ctad_from_mask)>,
                 cat::remove_const<decltype(unary_plus_k)>>);
   cat::verify(unary_plus_k == ctad_from_mask);
   cat::verify(
      unary_plus_k[0u] == 1 && unary_plus_k[1u] == 0 && unary_plus_k[2u] == 0
      && unary_plus_k[3u] == 0
   );

   auto const neg_k = -k;
   cat::verify(
      neg_k[0u] == -1 && neg_k[1u] == 0 && neg_k[2u] == 0 && neg_k[3u] == 0
   );

   auto const tilde_k = ~k;
   cat::verify(
      tilde_k[0u] == -2 && tilde_k[1u] == -1 && tilde_k[2u] == -1
      && tilde_k[3u] == -1
   );

   auto const not_k = !k;
   cat::verify(!not_k[0] && not_k[1] && not_k[2] && not_k[3]);

   float4x4 const xf{1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 const yf{4_f4, 2_f4, 3_f4, 1_f4};
   auto const kf = xf < yf;
   auto const pf = +kf;
   cat::simd const ctad_f = kf;
   static_assert(
      cat::is_same<
         cat::remove_const<decltype(ctad_f)>, cat::remove_const<decltype(pf)>>
   );
   cat::verify(pf == ctad_f);
   cat::verify(pf[0u] == 1 && pf[1u] == 0 && pf[2u] == 0 && pf[3u] == 0);
}

// Element-wise logical && / || (draft `basic_mask`).
$test(simd_mask_logical_and_or_lanes) {
   using mask_type = int4x4::mask_type;
   mask_type const a{true, false, true, false};
   mask_type const b{true, true, false, false};
   mask_type const land = a && b;
   cat::verify(land[0] && !land[1] && !land[2] && !land[3]);
   mask_type const lor = a || b;
   cat::verify(lor[0] && lor[1] && lor[2] && !lor[3]);
}

$test(simd_mask_to_bit_pattern) {
   using mask_type = int4x4::mask_type;
   mask_type a{5u};
   cat::verify(a.to_uword() == 5_uz);
   auto const bs = a.to_bitset();
   cat::verify(bs[0u]);
   cat::verify(!bs[1u]);
   cat::verify(bs[2u]);
   cat::verify(!bs[3u]);
   mask_type b{0u};
   cat::verify(b.to_uword() == 0_uz);
   auto const zb = b.to_bitset();
   cat::verify(!zb[0u] && !zb[3u]);

   using float_mask = float4x4::mask_type;
   float_mask fa{5u};
   cat::verify(fa.to_uword() == 5_uz);
   auto const fbs = fa.to_bitset();
   cat::verify(fbs[0u] && !fbs[1u] && fbs[2u]);
}

$test(simd_mask_load_and_loaded_from_bool_buffer) {
   using mask_type = int4x4::mask_type;
   bool const lane_bools[] = {true, false, true, false};
   mask_type b{};
   b.load(lane_bools);
   cat::verify(b[0] && !b[1] && b[2] && !b[3]);
   mask_type const c = cat::make_simd_mask_loaded<mask_type>(lane_bools);
   cat::verify(c[0] && !c[1] && c[2] && !c[3]);

   using float_mask = float4x4::mask_type;
   bool const float_lane_bools[] = {true, false, true, false};
   float_mask fb{};
   fb.load(float_lane_bools);
   cat::verify(fb[0] && !fb[1] && fb[2] && !fb[3]);
   float_mask const fc =
      cat::make_simd_mask_loaded<float_mask>(float_lane_bools);
   cat::verify(fc[0] && !fc[1] && fc[2] && !fc[3]);

   mask_type const pass = cat::make_simd_mask_filled<mask_type>(false);
   bool const reload[] = {true, false, true, true};
   mask_type const lane_control = cat::make_simd_mask_from_count<int4x4>(2u);
   mask_type const blended_load =
      cat::make_simd_mask_loaded<mask_type>[lane_control](pass, reload);
   cat::verify(
      blended_load[0] && !blended_load[1] && !blended_load[2]
      && !blended_load[3]
   );

   mask_type const pass_fill = cat::make_simd_mask_from_count<int4x4>(1u);
   mask_type const blended_fill =
      cat::simd_mask_filled<mask_type>[lane_control](pass_fill, true);
   cat::verify(
      blended_fill[0] && blended_fill[1] && !blended_fill[2] && !blended_fill[3]
   );
}

// `simd_mask` ` lane setter (P3275: no writable subscript):

$test(simd_mask_set_lane) {
   using mask_type = int4x4::mask_type;
   mask_type m{};
   m.set_lane(0u, true);
   m.set_lane(2u, true);
   cat::verify(m[0] && !m[1] && m[2] && !m[3]);

   using float_mask = float4x4::mask_type;
   float_mask mf{};
   mf.set_lane(0u, true);
   mf.set_lane(2u, true);
   cat::verify(mf[0] && !mf[1] && mf[2] && !mf[3]);
}

// Mask queries (`cat::` and members):

$test(simd_all_any_none_of) {
   using mask_type = int4x4::mask_type;
   mask_type t = cat::make_simd_mask_filled<mask_type>(true);
   mask_type f = cat::make_simd_mask_filled<mask_type>(false);
   mask_type m{true, false, false, false};
   cat::verify(t.all_of());
   cat::verify(t.any_of());
   cat::verify(!t.none_of());
   cat::verify(f.none_of());
   cat::verify(!f.any_of());
   cat::verify(m.any_of());
   cat::verify(!m.all_of());

   cat::verify(cat::simd_mask_all_of(t));
   cat::verify(cat::simd_mask_any_of(m));
   cat::verify(cat::simd_mask_none_of(f));

   using float_mask = float4x4::mask_type;
   float_mask tf = cat::make_simd_mask_filled<float_mask>(true);
   float_mask ff = cat::make_simd_mask_filled<float_mask>(false);
   float_mask mf2{true, false, false, false};
   cat::verify(tf.all_of());
   cat::verify(ff.none_of());
   cat::verify(mf2.any_of());
   cat::verify(cat::simd_mask_all_of(tf));
   cat::verify(cat::simd_mask_any_of(mf2));
   cat::verify(cat::simd_mask_none_of(ff));

   cat::verify(t.count_if_true() == 4u);
   cat::verify(f.count_if_true() == 0u);
   cat::verify(m.count_if_true() == 1u);
   cat::verify(m.find_if_true() == 0u);
   cat::verify(m.find_last_if_true() == 0u);
   cat::verify(t.find_if_true() == 0u);
   cat::verify(t.find_last_if_true() == 3u);

   mask_type m_mid{false, false, true, false};
   cat::verify(m_mid.find_if_true() == 2u);
   cat::verify(m_mid.find_last_if_true() == 2u);
   mask_type m_two{true, false, true, false};
   cat::verify(m_two.find_if_true() == 0u);
   cat::verify(m_two.find_last_if_true() == 2u);

   cat::verify(mf2.count_if_true() == 1u);
   cat::verify(mf2.find_if_true() == 0u);
   cat::verify(mf2.find_last_if_true() == 0u);
}

$test(simd_wide_fixed_size_mask_bitsets_cross_storage_words) {
   verify_wide_mask_bitset_words<cat::fixed_size_simd_mask<cat::uint1, 130u>>();
   verify_wide_mask_bitset_words<cat::fixed_size_simd_mask<cat::uint2, 67u>>();
   verify_wide_mask_bitset_words<cat::fixed_size_simd_mask<cat::uint4, 66u>>();
   verify_wide_mask_bitset_words<cat::fixed_size_simd_mask<cat::uint8, 65u>>();
}

$test(make_simd_mask_from_count_edges) {
   auto m0 = cat::make_simd_mask_from_count<int4x4>(0u);
   cat::verify(m0.none_of());
   auto m4 = cat::make_simd_mask_from_count<int4x4>(4u);
   cat::verify(m4.all_of());
   auto m2 = cat::make_simd_mask_from_count<int4x4>(2u);
   cat::verify(m2[0] && m2[1] && !m2[2] && !m2[3]);

   auto mf0 = cat::make_simd_mask_from_count<float4x4>(0u);
   cat::verify(mf0.none_of());
   auto mf4 = cat::make_simd_mask_from_count<float4x4>(4u);
   cat::verify(mf4.all_of());
   auto mf2 = cat::make_simd_mask_from_count<float4x4>(2u);
   cat::verify(mf2[0] && mf2[1] && !mf2[2] && !mf2[3]);
}

// Select, `if_else`, min, max:

$test(simd_select_matches_if_else) {
   int4x4 a = {1, 2, 3, 4};
   int4x4 b = {10, 20, 30, 40};
   auto m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 r1 = cat::simd_if_else(m, a, b);
   int4x4 r2 = cat::simd_select(m, a, b);
   cat::verify(r1[0] == r2[0]);
   cat::verify(r1[3] == r2[3]);

   float4x4 fa = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 fb = {10_f4, 20_f4, 30_f4, 40_f4};
   auto mf = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 fr1 = cat::simd_if_else(mf, fa, fb);
   float4x4 fr2 = cat::simd_select(mf, fa, fb);
   cat::verify(fr1[0] == fr2[0]);
   cat::verify(fr1[3] == fr2[3]);
}

$test(simd_min_max) {
   int4x4 a = {1, 5, 3, 8};
   int4x4 b = {4, 2, 7, 6};
   int4x4 low = cat::simd_min(a, b);
   cat::verify(low[0] == 1);
   cat::verify(low[1] == 2);
   int4x4 high = cat::simd_max(a, b);
   cat::verify(high[0] == 4);
   cat::verify(high[2] == 7);

   float4x4 x = {1_f4, 5_f4, 3_f4, 8_f4};
   float4x4 y = {4_f4, 2_f4, 7_f4, 6_f4};
   float4x4 mf = cat::simd_min(x, y);
   cat::verify(mf[1] == 2_f4);
   float4x4 xf = cat::simd_max(x, y);
   cat::verify(xf[3] == 8_f4);
}

// Permute, compress, expand, `load_from`, `store_to`:

$test(simd_permute_dynamic) {
   int4x4 source_lanes = {10, 20, 30, 40};
   int4x4 permutation_indices{3, 2, 1, 0};
   int4x4 permuted = cat::simd_permute(source_lanes, permutation_indices);
   cat::verify(permuted[0] == 40);
   cat::verify(permuted[3] == 10);

   float4x4 float_source_lanes = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 float_permutation_indices{3_f4, 2_f4, 1_f4, 0_f4};
   float4x4 float_permuted =
      cat::simd_permute(float_source_lanes, float_permutation_indices);
   cat::verify(float_permuted[0] == 40_f4);
   cat::verify(float_permuted[3] == 10_f4);
}

// Compile-time `simd_shuffle` and runtime-index `simd_permute` read the same
// source lanes when the shuffle vector matches the permute index vector (same
// relation sketched for `permute(v, indexes)` versus static shuffles in
// standard P2664).
$test(simd_shuffle_equals_permute_for_matching_lane_indices) {
   int4x4 const src{10, 20, 30, 40};
   cat::verify(
      cat::simd_shuffle<3, 2, 1, 0>(src)
      == cat::simd_permute(src, int4x4{3, 2, 1, 0})
   );
   cat::verify(
      cat::simd_shuffle<1, 2, 3, 0>(src)
      == cat::simd_permute(src, int4x4{1, 2, 3, 0})
   );
   cat::verify(
      cat::simd_shuffle<0, 0, 3, 3>(src)
      == cat::simd_permute(src, int4x4{0, 0, 3, 3})
   );
   cat::verify(
      cat::simd_shuffle<0, 1, 2, 3>(src)
      == cat::simd_permute(src, int4x4{0, 1, 2, 3})
   );

   float4x4 const fv{10_f4, 20_f4, 30_f4, 40_f4};
   cat::verify(
      cat::simd_shuffle<3, 2, 1, 0>(fv)
      == cat::simd_permute(fv, float4x4{3_f4, 2_f4, 1_f4, 0_f4})
   );
}

$test(simd_multi_subscript_permutes_via_simd_permute) {
   int4x4 const src{10, 20, 30, 40};
   cat::verify(src[3, 2, 1, 0] == cat::simd_permute(src, int4x4{3, 2, 1, 0}));
   cat::verify(
      src[int4x4{3, 2, 1, 0}] == cat::simd_permute(src, int4x4{3, 2, 1, 0})
   );

   float4x4 const fv{10_f4, 20_f4, 30_f4, 40_f4};
   cat::verify(
      fv[3, 2, 1, 0] == cat::simd_permute(fv, float4x4{3_f4, 2_f4, 1_f4, 0_f4})
   );

   auto narrow = src[1, 3];
   cat::verify(narrow.size() == 2u);
   cat::verify(narrow[0u] == src[1u]);
   cat::verify(narrow[1u] == src[3u]);
}

$test(simd_split) {
   int4x4 lower_half_lanes = {1, 2, 3, 4};
   int4x4 upper_half_lanes = {5, 6, 7, 8};
   int4x8 concatenated_lanes =
      cat::simd_concat(lower_half_lanes, upper_half_lanes);

   auto split_lanes = cat::simd_split<4u, 4u>(concatenated_lanes);
   static_assert(
      cat::is_same<decltype(split_lanes), cat::tuple<int4x4, int4x4>>
   );
   cat::verify(split_lanes.first() == lower_half_lanes);
   cat::verify(split_lanes.second() == upper_half_lanes);

   auto split_array = cat::simd_split<int4x4>(concatenated_lanes);
   static_assert(cat::is_same<decltype(split_array), cat::array<int4x4, 2u>>);
   cat::verify(split_array[0u] == lower_half_lanes);
   cat::verify(split_array[1u] == upper_half_lanes);

   auto split_by_count = cat::simd_split_by<2u>(concatenated_lanes);
   static_assert(
      cat::is_same<decltype(split_by_count), cat::array<int4x4, 2u>>
   );
   cat::verify(split_by_count[0u] == lower_half_lanes);
   cat::verify(split_by_count[1u] == upper_half_lanes);

   auto split_mask = cat::simd_split<4u, 4u>(
      int4x8::mask_type{true, false, true, false, false, true, false, true}
   );
   cat::verify(split_mask.first()[0u]);
   cat::verify(!split_mask.first()[1u]);
   cat::verify(split_mask.second()[1u]);
   cat::verify(split_mask.second()[3u]);

   auto split_mask_array = cat::simd_split<int4x4::mask_type>(
      int4x8::mask_type{true, false, true, false, false, true, false, true}
   );
   static_assert(
      cat::is_same<
         decltype(split_mask_array), cat::array<int4x4::mask_type, 2u>>
   );
   cat::verify(split_mask_array[0u][2u]);
   cat::verify(!split_mask_array[1u][0u]);

   auto split_mask_by_count = cat::simd_split_by<2u>(
      int4x8::mask_type{true, false, true, false, false, true, false, true}
   );
   static_assert(
      cat::is_same<
         decltype(split_mask_by_count), cat::array<int4x4::mask_type, 2u>>
   );
   cat::verify(split_mask_by_count[0u][0u]);
   cat::verify(split_mask_by_count[1u][3u]);

   // Use `simd_split` to destructure a `cat::simd` into a pack.
   [&concatenated_lanes]<typename SplitTuple>(SplitTuple split) {
      auto [... split_parts] = split;
      static_assert(sizeof...(split_parts) == 2);
      cat::verify(cat::simd_concat(split_parts...) == concatenated_lanes);
   }(cat::simd_split<4u, 4u>(concatenated_lanes));
}

$test(simd_concat_interleave_duplicate_reverse_blocks) {
   int4x4 lower_half_lanes = {1, 2, 3, 4};
   int4x4 upper_half_lanes = {5, 6, 7, 8};
   int4x8 concatenated_lanes =
      cat::simd_concat(lower_half_lanes, upper_half_lanes);
   cat::verify(concatenated_lanes[0] == 1);
   cat::verify(concatenated_lanes[3] == 4);
   cat::verify(concatenated_lanes[4] == 5);
   cat::verify(concatenated_lanes[7] == 8);

   int4x8 interleaved_lanes =
      cat::simd_interleave(lower_half_lanes, upper_half_lanes);
   cat::verify(interleaved_lanes[0] == 1);
   cat::verify(interleaved_lanes[1] == 5);
   cat::verify(interleaved_lanes[6] == 4);
   cat::verify(interleaved_lanes[7] == 8);

   int4x4 duplicate_even_source = {10, 20, 30, 40};
   int4x4 duplicate_even_lanes =
      cat::simd_duplicate_even(duplicate_even_source);
   cat::verify(duplicate_even_lanes[0] == 10);
   cat::verify(duplicate_even_lanes[1] == 10);
   cat::verify(duplicate_even_lanes[2] == 30);
   cat::verify(duplicate_even_lanes[3] == 30);

   int4x4 duplicate_odd_source = {10, 20, 30, 40};
   int4x4 duplicate_odd_lanes = cat::simd_duplicate_odd(duplicate_odd_source);
   cat::verify(duplicate_odd_lanes[0] == 20);
   cat::verify(duplicate_odd_lanes[1] == 20);
   cat::verify(duplicate_odd_lanes[2] == 40);
   cat::verify(duplicate_odd_lanes[3] == 40);

   int4x4 reverse_blocks_source = {1, 2, 3, 4};
   int4x4 reverse_blocks_result =
      cat::simd_reverse_blocks(reverse_blocks_source, 2u);
   cat::verify(reverse_blocks_result[0] == 2);
   cat::verify(reverse_blocks_result[1] == 1);
   cat::verify(reverse_blocks_result[2] == 4);
   cat::verify(reverse_blocks_result[3] == 3);

   float4x4 float_lower_half_lanes = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 float_upper_half_lanes = {5_f4, 6_f4, 7_f4, 8_f4};
   float4x8 float_concatenated_lanes =
      cat::simd_concat(float_lower_half_lanes, float_upper_half_lanes);
   cat::verify(float_concatenated_lanes[0] == 1_f4);
   cat::verify(float_concatenated_lanes[7] == 8_f4);
   float4x8 float_interleaved_lanes =
      cat::simd_interleave(float_lower_half_lanes, float_upper_half_lanes);
   cat::verify(float_interleaved_lanes[0] == 1_f4);
   cat::verify(float_interleaved_lanes[1] == 5_f4);
   float4x4 float_duplicate_even_source = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 float_duplicate_even_lanes =
      cat::simd_duplicate_even(float_duplicate_even_source);
   cat::verify(float_duplicate_even_lanes[2] == 30_f4);
   float4x4 float_duplicate_odd_source = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 float_duplicate_odd_lanes =
      cat::simd_duplicate_odd(float_duplicate_odd_source);
   cat::verify(float_duplicate_odd_lanes[3] == 40_f4);
}

$test(simd_compress_expand) {
   int4x4 source_values = {1, 2, 3, 4};
   auto first_two_lanes_true_mask = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 compressed_lanes =
      cat::simd_compress(source_values, first_two_lanes_true_mask);
   cat::verify(compressed_lanes[0] == 1);
   cat::verify(compressed_lanes[1] == 2);
   cat::verify(compressed_lanes[2] == 0);

   int4x4 expand_background = {9, 9, 9, 9};
   int4x4 expand_packed_input = {100, 200, 0, 0};
   int4x4 expanded_lanes = cat::simd_expand(
      expand_packed_input, first_two_lanes_true_mask, expand_background
   );
   cat::verify(expanded_lanes[0] == 100);
   cat::verify(expanded_lanes[1] == 200);
   cat::verify(expanded_lanes[2] == 9);
   cat::verify(expanded_lanes[3] == 9);

   float4x4 float_source_values = {1_f4, 2_f4, 3_f4, 4_f4};
   auto float_first_two_lanes_true_mask =
      cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 float_compressed_lanes =
      cat::simd_compress(float_source_values, float_first_two_lanes_true_mask);
   cat::verify(float_compressed_lanes[0] == 1_f4);
   cat::verify(float_compressed_lanes[1] == 2_f4);
   float4x4 float_expand_background = {9_f4, 9_f4, 9_f4, 9_f4};
   float4x4 float_expand_packed_input = {100_f4, 200_f4, 0_f4, 0_f4};
   float4x4 float_expanded_lanes = cat::simd_expand(
      float_expand_packed_input, float_first_two_lanes_true_mask,
      float_expand_background
   );
   cat::verify(float_expanded_lanes[0] == 100_f4);
   cat::verify(float_expanded_lanes[1] == 200_f4);
   cat::verify(float_expanded_lanes[2] == 9_f4);
}

// Without AVX-512 VBMI2, this cannot vectorize.
#ifdef __AVX512VBMI2__
$test(simd_wide_compress_expand_cross_native_boundaries) {
   using wide = cat::fixed_size_simd<cat::int4, 18u>;
   wide input{};
   wide::mask_type selector{};
   for (cat::idx i = 0u; i < wide::size(); ++i) {
      input.set_lane(i, static_cast<cat::int4>(i + 1u));
      selector.set_lane(
         i, i == 1u || i == 7u || i == 8u || i == 9u || i == 16u
      );
   }

   wide const packed = cat::simd_compress(input, selector);
   cat::verify(packed[0u] == 2);
   cat::verify(packed[1u] == 8);
   cat::verify(packed[2u] == 9);
   cat::verify(packed[3u] == 10);
   cat::verify(packed[4u] == 17);
   cat::verify(packed[5u] == 0);

   wide background{};
   background.fill(-1);
   wide const expanded = cat::simd_expand(packed, selector, background);
   for (cat::idx i = 0u; i < wide::size(); ++i) {
      cat::verify(expanded[i] == (selector[i] ? input[i] : cat::int4(-1)));
   }
}
#endif

$test(simd_compact_and_partial_masked_load_constant_evaluation) {
   static_assert([] consteval {
      using lanes = cat::fixed_size_simd<cat::int4, 5u>;
      lanes const input{1, 2, 3, 4, 5};
      lanes::mask_type const selector{false, true, true, false, true};
      lanes const packed = cat::simd_compress(input, selector);
      lanes const expanded = cat::simd_expand(packed, selector, lanes{-1});
      cat::int4 const source[2] = {10, 20};
      lanes const loaded =
         cat::make_simd_partial_loaded<lanes>[selector](lanes{-1}, source, 2u);
      return packed[0u] == 2 && packed[1u] == 3 && packed[2u] == 5
             && expanded[1u] == 2 && expanded[2u] == 3 && expanded[4u] == 5
             && loaded[0u] == -1 && loaded[1u] == 20 && loaded[2u] == 0
             && loaded[4u] == 0;
   }());
}

// `simd_compress` is a pure permutation, so it must preserve the overflow
// policy of the lane scalar type as the bit pattern of selected lanes flows
// to the low end of the output. The three-argument fill-value overload
// constructs the broadcast through the scalar type's normal conversion, so
// a saturating cast at the call site still clamps correctly before reaching
// the simd.
$test(simd_compress_saturating_lanes) {
   using sat4 = cat::sat_int4;
   using usat4 = cat::sat_uint4;
   using sat4x4 = cat::fixed_size_simd<sat4, 4u>;
   using usat4x4 = cat::fixed_size_simd<usat4, 4u>;

   sat4 const lane_max = sat4::max();
   sat4 const lane_min = sat4::min();
   sat4x4 source{};
   source.set_lane(0u, lane_max);
   source.set_lane(1u, sat4(10));
   source.set_lane(2u, lane_min);
   source.set_lane(3u, sat4(-7));

   auto const first_three = cat::make_simd_mask_from_count<sat4x4>(3u);
   sat4x4 const packed = cat::simd_compress(source, first_three);
   cat::verify(packed[0u] == lane_max);
   cat::verify(packed[1u] == sat4(10));
   cat::verify(packed[2u] == lane_min);
   cat::verify(packed[3u] == sat4(0));

   // Saturation policy survives the permute: lane 0 is still `sat4::max()`,
   // so a saturating `+1` clamps instead of wrapping.
   sat4x4 const bump = packed + sat4x4(sat4(1));
   cat::verify(bump[0u] == lane_max);
   cat::verify(bump[1u] == sat4(11));
   // Lane 2 holds `sat4::min()`, so a saturating `-1` stays at the floor.
   sat4x4 const drop = packed - sat4x4(sat4(1));
   cat::verify(drop[2u] == lane_min);

   // Three-argument fill: the wider `int8` literal exceeds `sat4`'s range
   // and goes through `sat4`'s saturating-cast constructor at the call site
   // (2^40 -> `sat4::max()`), so the inactive trailing lanes receive the
   // clamped value, not a wrapped bit pattern.
   sat4x4 const filled =
      cat::simd_compress(source, first_three, sat4(cat::int8(1LL << 40)));
   cat::verify(filled[0u] == lane_max);
   cat::verify(filled[1u] == sat4(10));
   cat::verify(filled[2u] == lane_min);
   cat::verify(filled[3u] == lane_max);

   // Negative-saturating fill clamps to `sat4::min()`.
   sat4x4 const filled_neg =
      cat::simd_compress(source, first_three, sat4(cat::int8(-(1LL << 40))));
   cat::verify(filled_neg[3u] == lane_min);

   // Unsigned saturation clamps a too-wide value to `usat4::max()` at the
   // call site. The inactive tail then sees the clamped fill.
   usat4 const u_max = usat4::max();
   usat4x4 usource{};
   usource.set_lane(0u, u_max);
   usource.set_lane(1u, usat4(2u));
   usource.set_lane(2u, usat4(3u));
   usource.set_lane(3u, usat4(4u));

   auto const first_two_u = cat::make_simd_mask_from_count<usat4x4>(2u);
   usat4x4 const u_filled = cat::simd_compress(
      usource, first_two_u,
      // `__UINT64_TYPE__` value `2^33` exceeds `usat4`'s range and is
      // clamped to `usat4::max()` by the constructor.
      usat4(static_cast<__UINT64_TYPE__>(1ull << 33))
   );
   cat::verify(u_filled[0u] == u_max);
   cat::verify(u_filled[1u] == usat4(2u));
   cat::verify(u_filled[2u] == u_max);
   cat::verify(u_filled[3u] == u_max);

   // Narrow 1-byte saturating cast: a `1000` literal saturates to
   // `sat_int1::max()` (127) before broadcasting into the fill slot.
   using sat1 = cat::sat_int1;
   using sat1x4 = cat::fixed_size_simd<sat1, 4u>;
   sat1x4 narrow_source{sat1(1), sat1(2), sat1(3), sat1(4)};
   auto const first_two_narrow = cat::make_simd_mask_from_count<sat1x4>(2u);
   sat1x4 const narrow_filled =
      cat::simd_compress(narrow_source, first_two_narrow, sat1(1'000));
   cat::verify(narrow_filled[0u] == sat1(1));
   cat::verify(narrow_filled[1u] == sat1(2));
   cat::verify(narrow_filled[2u] == sat1::max());
   cat::verify(narrow_filled[3u] == sat1::max());
}

$test(simd_load_from_store_to) {
   cat::int4 contiguous_int_source[8] = {
      100, 101, 102, 103, 104, 105, 106, 107,
   };
   int4x4 gather_index_lanes{0, 2, 4, 1};
   auto gathered_int_lanes = cat::simd_load_from<cat::int4, int4x4::abi_type>(
      contiguous_int_source, gather_index_lanes
   );
   cat::verify(gathered_int_lanes[0] == 100);
   cat::verify(gathered_int_lanes[1] == 102);
   cat::verify(gathered_int_lanes[2] == 104);
   cat::verify(gathered_int_lanes[3] == 101);

   cat::int4 scatter_destination_int[8] = {};
   int4x4 scatter_index_lanes{5, 3, 1, 6};
   int4x4 scatter_value_lanes = {11, 22, 33, 44};
   cat::simd_store_to<cat::int4, int4x4::abi_type>(
      scatter_destination_int, scatter_index_lanes, scatter_value_lanes
   );
   cat::verify(scatter_destination_int[5] == 11);
   cat::verify(scatter_destination_int[3] == 22);
   cat::verify(scatter_destination_int[1] == 33);
   cat::verify(scatter_destination_int[6] == 44);

   cat::float4 contiguous_float_source[8] = {
      100_f4, 101_f4, 102_f4, 103_f4, 104_f4, 105_f4, 106_f4, 107_f4,
   };
   float4x4 float_gather_index_lanes{0_f4, 2_f4, 4_f4, 1_f4};
   auto gathered_float_lanes =
      cat::simd_load_from<cat::float4, float4x4::abi_type>(
         contiguous_float_source, float_gather_index_lanes
      );
   cat::verify(gathered_float_lanes[0] == 100.f);
   cat::verify(gathered_float_lanes[2] == 104.f);
   cat::float4 scatter_destination_float[8] = {};
   float4x4 float_scatter_index_lanes{5_f4, 3_f4, 1_f4, 6_f4};
   cat::simd_store_to<cat::float4, float4x4::abi_type>(
      scatter_destination_float, float_scatter_index_lanes,
      float4x4{11_f4, 22_f4, 33_f4, 44_f4}
   );
   cat::verify(scatter_destination_float[5] == 11_f4);
   cat::verify(scatter_destination_float[3] == 22_f4);

   auto const regathered_int_lanes =
      cat::simd_load_from<cat::int4, int4x4::abi_type>(
         contiguous_int_source, gather_index_lanes
      );
   cat::verify(
      regathered_int_lanes[0] == gathered_int_lanes[0]
      && regathered_int_lanes[3] == gathered_int_lanes[3]
   );

   int4x4 const gather_masked_passthrough = {1, 2, 3, 4};
   auto const gather_active_lane_mask =
      cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 const masked_gather_lanes =
      cat::simd_load_from<cat::int4, int4x4::abi_type>[gather_active_lane_mask](
         gather_masked_passthrough, contiguous_int_source, gather_index_lanes
      );
   cat::verify(
      masked_gather_lanes[0] == 100 && masked_gather_lanes[1] == 102
      && masked_gather_lanes[2] == 3 && masked_gather_lanes[3] == 4
   );

   cat::int4 partial_scatter_destination[8] = {9, 9, 9, 9, 9, 9, 9, 9};
   int4x4 const partial_scatter_values = {11, 22, 33, 44};
   cat::simd_store_to<
      cat::int4, int4x4::abi_type>[cat::make_simd_mask_from_count<int4x4>(2u)](
      partial_scatter_destination, scatter_index_lanes, partial_scatter_values
   );
   cat::verify(
      partial_scatter_destination[5] == 11
      && partial_scatter_destination[3] == 22
      && partial_scatter_destination[1] == 9
      && partial_scatter_destination[6] == 9
   );

   alignas(int4x4) int_value const aligned_int_source[] = {11, 22, 33, 44};
   int4x4 const aligned_loaded_lanes =
      cat::make_simd_loaded_aligned<int4x4>(aligned_int_source).verify();
   cat::verify(aligned_loaded_lanes[0] == 11 && aligned_loaded_lanes[3] == 44);

   int4x4 const masked_load_passthrough = {10, 20, 30, 40};
   int4x4 const masked_make_loaded_aligned =
      cat::make_simd_loaded_aligned<int4x4>[gather_active_lane_mask](
         masked_load_passthrough, aligned_int_source
      )
         .verify();
   int4x4 const masked_simd_load_aligned =
      cat::simd_load_aligned[gather_active_lane_mask](
         masked_load_passthrough, aligned_int_source
      )
         .verify();
   cat::verify(
      masked_make_loaded_aligned[0] == masked_simd_load_aligned[0]
      && masked_make_loaded_aligned[2] == masked_simd_load_aligned[2]
   );

   int4x4 const filled_lanes = cat::make_simd_filled<int4x4>(7);
   cat::verify(filled_lanes[2] == 7);
   int4x4 const filled_masked_passthrough = {1, 2, 3, 4};
   int4x4 const masked_filled_lanes =
      cat::simd_filled<int4x4>[gather_active_lane_mask](
         filled_masked_passthrough, 99
      );
   cat::verify(
      masked_filled_lanes[0] == 99 && masked_filled_lanes[1] == 99
      && masked_filled_lanes[2] == 3 && masked_filled_lanes[3] == 4
   );
}

// `simd_bit_cast_as`, `.raw` round-trip:

$test(simd_bit_cast_as_unsigned) {
   int4x4 signed_source_lanes = {-1, 0, 1, -2};
   auto unsigned_reinterpret_lanes =
      cat::simd_bit_cast_as<uint_lane>(signed_source_lanes);
   cat::verify(unsigned_reinterpret_lanes[0] == uint_lane(-1));
   cat::verify(unsigned_reinterpret_lanes[2] == 1u);

   float4x4 float_source_lanes = {-1.f, 0.f, 1.f, -2.f};
   auto float_bits_as_unsigned_lanes =
      cat::simd_bit_cast_as<uint_lane>(float_source_lanes);
   cat::verify(
      float_bits_as_unsigned_lanes[0] == __builtin_bit_cast(uint_lane, -1.f)
   );
   cat::verify(
      float_bits_as_unsigned_lanes[2] == __builtin_bit_cast(uint_lane, 1.f)
   );
}

$test(simd_raw_roundtrip) {
   int4x4 int_roundtrip_source = {7, 8, 9, 10};
   auto int_vector_raw = int_roundtrip_source.raw;
   int4x4 int_roundtrip_rebuilt(int_vector_raw);
   cat::verify(int_roundtrip_rebuilt[1] == 8);

   float4x4 float_roundtrip_source = {7.f, 8.f, 9.f, 10.f};
   auto float_vector_raw = float_roundtrip_source.raw;
   float4x4 float_roundtrip_rebuilt(float_vector_raw);
   cat::verify(float_roundtrip_rebuilt[1] == 8.f);
}

// Reductions (`__builtin_reduce_*`, P0918R1 context):

$test(simd_reduce_add_mul_and_or_xor) {
   int4x4 const a = {10, 20, 30, 40};
   cat::verify(a.reduce_add()[0u] == 100);
   cat::verify(cat::simd_reduce_add(a)[0u] == 100);
   cat::verify(a.sum() == 100);
   cat::verify(a.sum() == a.reduce_add()[0u]);

   int4x4 const m = {2, 3, -1, 1};
   cat::verify(m.reduce_mul()[0u] == -6);
   cat::verify(cat::simd_reduce_mul(m)[0u] == -6);
   cat::verify(m.multiply() == -6);
   cat::verify(m.multiply() == m.reduce_mul()[0u]);

   uint4x4 const p = {2u, 5u, 1u, 3u};
   cat::verify(p.sum() == 11u);
   cat::verify(p.multiply() == 30u);

   uint4x4 const x = {0xfu, 0xffu, 0u, 0xffffu};
   cat::verify(x.reduce_and()[0u] == 0u);
   cat::verify(cat::simd_reduce_and(x)[0u] == 0u);
   cat::verify(x.reduce_or()[0u] == 0xffffu);
   cat::verify(x.reduce_xor()[0u] == (0xfu ^ 0xffu ^ 0u ^ 0xffffu));
}

$test(simd_reduce_min_max_integral) {
   int4x4 const v = {3, -5, 7, 1};
   cat::verify(v.reduce_max()[0u] == 7);
   cat::verify(v.reduce_min()[0u] == -5);
   cat::verify(cat::simd_reduce_max(v)[0u] == 7);
   cat::verify(cat::simd_reduce_min(v)[0u] == -5);

   uint4x4 const u = {9u, 2u, 11u, 4u};
   cat::verify(u.reduce_max()[0u] == 11u);
   cat::verify(u.reduce_min()[0u] == 2u);
}

$test(simd_reduce_min_max_maximum_minimum_float) {
   float4x4 const f = {1_f4, -2_f4, 5_f4, 3_f4};
   cat::verify(f.reduce_max()[0u] == 5_f4);
   cat::verify(f.reduce_min()[0u] == -2_f4);
   cat::verify(cat::simd_reduce_max(f)[0u] == 5_f4);
   cat::verify(cat::simd_reduce_min(f)[0u] == -2_f4);

   cat::verify(f.reduce_maximum()[0u] == 5_f4);
   cat::verify(f.reduce_minimum()[0u] == -2_f4);
   cat::verify(cat::simd_reduce_maximum(f)[0u] == 5_f4);
   cat::verify(cat::simd_reduce_minimum(f)[0u] == -2_f4);

   float4x4 const nanish = {
      cat::limits<float>::quiet_NaN(),
      2_f4,
      3_f4,
      4_f4,
   };
   cat::verify(nanish.reduce_max()[0u] == 4_f4);
   cat::verify(nanish.reduce_min()[0u] == 2_f4);
   // `reduce_max`/`reduce_min` ignore `NaN` unless every lane is `NaN`. IEEE
   // `reduce_maximum`/`reduce_minimum` follow `maximumNumber`/`minimumNumber`
   // and can propagate `NaN` from a lane.
   cat::verify(cat::is_nan(nanish.reduce_maximum()[0u]));
   cat::verify(cat::is_nan(nanish.reduce_minimum()[0u]));
}

$test(simd_reduce_assoc_and_in_order_fadd) {
   float4x4 const v = {1_f4, 2_f4, 3_f4, 4_f4};
   cat::verify(v.reduce_assoc_fadd()[0u] == 10_f4);
   cat::verify(cat::simd_reduce_assoc_fadd(v)[0u] == 10_f4);
   cat::verify(v.reduce_assoc_fadd(100_f4)[0u] == 110_f4);
   cat::verify(cat::simd_reduce_assoc_fadd(v, 100_f4)[0u] == 110_f4);
   cat::verify(v.reduce_in_order_fadd(0_f4)[0u] == 10_f4);
   cat::verify(cat::simd_reduce_in_order_fadd(v, 0_f4)[0u] == 10_f4);
   cat::verify(v.reduce_in_order_fadd(100_f4)[0u] == 110_f4);
   cat::verify(v.reduce_add()[0u] == v.reduce_in_order_fadd(0_f4)[0u]);
   cat::verify(cat::simd_reduce_add(v)[0u] == v.reduce_in_order_fadd(0_f4)[0u]);
   cat::verify(v.sum() == v.reduce_in_order_fadd(0_f4)[0u]);

   float8x2 const d = {1.5, 2.5};
   cat::verify(d.reduce_assoc_fadd()[0u] == 4.0);
   cat::verify(d.reduce_in_order_fadd(10.0)[0u] == 14.0);

   float4_fastx4 const fast = {1.0f, 2.0f, 3.0f, 4.0f};
   cat::verify(fast.reduce_add()[0u] == fast.reduce_assoc_fadd()[0u]);
   cat::verify(cat::simd_reduce_add(fast)[0u] == fast.reduce_assoc_fadd()[0u]);
   cat::verify(fast.sum() == fast.reduce_assoc_fadd()[0u]);
}

// Scalar operands convert to `simd` and reach the `simd` overload. The integer
// path needs no FMA hardware.
$test(simd_fma_scalar_operands) {
   int4x4 const value = {1_i4, 2_i4, 3_i4, 4_i4};
   int4x4 const product = value.fma(2_i4, 1_i4);
   cat::verify(product[0u] == 3_i4);
   cat::verify(product[3u] == 9_i4);
   int4x4 const mixed = value.fma(int4x4(2_i4), 1_i4);
   cat::verify(mixed[1u] == 5_i4);
}

$test(simd_precision_reference_accessors) {
   float4x4 value = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 const increment(1_f4);

   auto fast_sum = value.fast() + increment;
   static_assert(cat::is_same<decltype(fast_sum), float4_fastx4>);
   cat::verify(fast_sum[0u] == 2_f4);
   cat::verify(fast_sum[3u] == 5_f4);

   value.fast() += increment;
   cat::verify(value[0u] == 2_f4);
   cat::verify(value[3u] == 5_f4);

   auto precise_product = value.precise() * 2_f4;
   static_assert(cat::is_same<decltype(precise_product), float4x4>);
   cat::verify(precise_product[0u] == 4_f4);
   cat::verify(precise_product[3u] == 10_f4);

   float4x4 const stable = value;
   auto precise_quotient = stable.precise() / 2_f4;
   cat::verify(precise_quotient[0u] == 1_f4);
   cat::verify(precise_quotient[3u] == 2.5_f4);

   float4_fastx4 fast_value = {1.0f, 2.0f, 3.0f, 4.0f};
   auto precise_sum = fast_value.precise() + fast_value;
   static_assert(cat::is_same<decltype(precise_sum), float4x4>);
   cat::verify(precise_sum[0u] == 2_f4);
   cat::verify(precise_sum[3u] == 8_f4);

#ifdef __FMA__
   auto precise_fma = value.fma(increment, stable);
   static_assert(cat::is_same<decltype(precise_fma), float4x4>);
   cat::verify(precise_fma[0u] == 4_f4);
   cat::verify(precise_fma[3u] == 10_f4);

   auto fast_fma = fast_value.fma(2_f4, 1_f4);
   static_assert(cat::is_same<decltype(fast_fma), float4_fastx4>);
   cat::verify(fast_fma[0u] == 3_f4);
   cat::verify(fast_fma[3u] == 9_f4);

   auto reference_fma = value.fast().fma(increment, stable);
   static_assert(cat::is_same<decltype(reference_fma), float4_fastx4>);
   cat::verify(reference_fma[0u] == 4_f4);
   cat::verify(reference_fma[3u] == 10_f4);
#endif

   auto direct_precise_sum = value + fast_value;
   static_assert(cat::is_same<decltype(direct_precise_sum), float4x4>);
   cat::verify(direct_precise_sum[0u] == 3_f4);
   cat::verify(direct_precise_sum[3u] == 9_f4);

   auto direct_fast_sum = fast_value + value;
   static_assert(cat::is_same<decltype(direct_fast_sum), float4_fastx4>);
   cat::verify(direct_fast_sum[0u] == 3_f4);
   cat::verify(direct_fast_sum[3u] == 9_f4);

   auto precise_left_sum = value + fast_value.fast();
   static_assert(cat::is_same<decltype(precise_left_sum), float4_fastx4>);
   cat::verify(precise_left_sum[0u] == 3_f4);
   cat::verify(precise_left_sum[3u] == 9_f4);

   auto fast_left_sum = fast_value + value.precise();
   static_assert(cat::is_same<decltype(fast_left_sum), float4x4>);
   cat::verify(fast_left_sum[0u] == 3_f4);
   cat::verify(fast_left_sum[3u] == 9_f4);

   auto precise_comparison = value < fast_value;
   static_assert(
      cat::is_same<decltype(precise_comparison), float4x4::mask_type>
   );
   cat::verify(!precise_comparison[0u]);
   cat::verify(!precise_comparison[3u]);

   auto fast_comparison = fast_value < value;
   static_assert(
      cat::is_same<decltype(fast_comparison), float4_fastx4::mask_type>
   );
   cat::verify(fast_comparison[0u]);
   cat::verify(fast_comparison[3u]);

   auto reference_comparison = value.fast() <= fast_value;
   static_assert(
      cat::is_same<decltype(reference_comparison), float4_fastx4::mask_type>
   );
   cat::verify(!reference_comparison[0u]);
   cat::verify(!reference_comparison[3u]);

   auto reverse_reference_comparison = value <= fast_value.precise();
   static_assert(
      cat::is_same<decltype(reverse_reference_comparison), float4x4::mask_type>
   );
   cat::verify(!reverse_reference_comparison[0u]);
   cat::verify(!reverse_reference_comparison[3u]);

   auto fast_root = cat::simd_sqrt(fast_value);
   static_assert(cat::is_same<decltype(fast_root), float4_fastx4>);
   cat::verify(cat::abs(fast_root[0u] - 1_f4) < 0.001_f4);
}

$test(simd_precision_reference_rebind) {
   float4x4 first = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 second = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 const increment(1_f4);
   auto ref = first.fast();
   ref += increment;
   cat::verify(first[0u] == 2_f4);
   cat::verify(second[0u] == 10_f4);
   ref.rebind(second);
   ref += increment;
   cat::verify(first[0u] == 2_f4);
   cat::verify(second[0u] == 11_f4);
}

// Assigning a reference of the same type writes through it. A policy accessor
// on an r-value returns a copy whose lanes carry that policy.
$test(simd_reference_assignment) {
   int4x4 first = {1_i4, 2_i4, 3_i4, 4_i4};
   int4x4 second = {10_i4, 20_i4, 30_i4, 40_i4};
   first.sat() = second.sat();
   cat::verify(first[0u] == 10_i4 && first[3u] == 40_i4);

   float4x4 single = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 other_single = {5_f4, 6_f4, 7_f4, 8_f4};
   single.fast() = other_single.fast();
   cat::verify(single[0u] == 5_f4 && single[3u] == 8_f4);
   float4x4 const constant_single = other_single;
   static_assert(
      !cat::is_assignable<
         decltype(constant_single.fast())&, decltype(constant_single.fast())>
   );

   static_assert(
      cat::is_same<__typeof_unqual(int4x4{}.sat()[0u]), cat::sat_int4>
   );
   static_assert(
      cat::is_same<__typeof_unqual(int4x4{}.wrap()[0u]), cat::wrap_int4>
   );
   static_assert(
      cat::is_same<__typeof_unqual(float4x4{}.fast()[0u]), float4_fast>
   );
   static_assert(
      cat::is_same<
         __typeof_unqual(cat::move(constant_single).precise()[0u]), float4>
   );
   int4x4 const maximum(cat::limits<int4>::max());
   auto const saturated = int4x4(maximum).sat() + cat::sat_int4(1);
   cat::verify(saturated[0u] == cat::limits<int4>::max());
   auto const wrapped = int4x4(maximum).wrap() + cat::wrap_int4(1);
   cat::verify(wrapped[0u] == cat::limits<int4>::min());

   // A reference converts implicitly into its own value, and negates as it.
   int4x4 most_negative(cat::limits<int4>::min());
   using saturated_vector = __typeof_unqual(int4x4(most_negative).sat());
   static_assert(cat::is_same<saturated_vector::value_type, cat::sat_int4>);
   saturated_vector const saturated_copy = most_negative.sat();
   cat::verify(saturated_copy[0u] == cat::limits<int4>::min());
   static_assert(
      cat::is_same<decltype(-most_negative.sat()), saturated_vector>
   );
   cat::verify((-most_negative.wrap())[0u] == cat::limits<int4>::min());
   float4x4 halves(0.5_f4);
   using fast_vector = __typeof_unqual(float4x4(halves).fast());
   static_assert(cat::is_same<fast_vector::value_type, float4_fast>);
   fast_vector const fast_copy = halves.fast();
   cat::verify(fast_copy[0u] == 0.5_f4);
   cat::verify((-halves.fast())[0u] == -0.5_f4);
}

$test(simd_overflow_reference_rebind) {
   int4x4 first = {1_i4, 2_i4, 3_i4, 4_i4};
   int4x4 second = {10_i4, 20_i4, 30_i4, 40_i4};
   int4x4 const increment(1_i4);
   auto ref = first.wrap();
   cat::verify((ref + increment)[0u] == 2_i4);
   ref.rebind(second);
   cat::verify((ref + increment)[0u] == 11_i4);
   cat::verify(first[0u] == 1_i4);
}

$test(simd_overflow_reference_compound_assignment) {
   using vector = cat::fixed_size_simd<cat::uint4, 4u>;
   auto const expect = [](vector const& actual, cat::uint4 lane) {
      cat::verify(actual.equal_lanes(vector(lane)).all_of());
   };

   // `.wrap()` returns a temporary, which every compound assignment must
   // accept.
   vector value(0xfffffff0_u4);
   value.wrap() += vector(0x20_u4);
   expect(value, 0x10_u4);
   value.wrap() -= vector(0x20_u4);
   expect(value, 0xfffffff0_u4);
   value = vector(0x80000001_u4);
   value.wrap() *= vector(2_u4);
   expect(value, 2_u4);
   value = vector(200_u4);
   value.wrap() /= vector(3_u4);
   expect(value, 66_u4);
   value = vector(200_u4);
   value.wrap() %= vector(7_u4);
   expect(value, 4_u4);
   value = vector(0x0101_u4);
   value.wrap() <<= vector(4_u4);
   expect(value, 0x1010_u4);
   value.wrap() >>= vector(4_u4);
   expect(value, 0x0101_u4);
   value = vector(0xab_u4);
   value.wrap() &= vector(0x0f_u4);
   expect(value, 0x0b_u4);
   value.wrap() |= vector(0xf0_u4);
   expect(value, 0xfb_u4);
   value.wrap() ^= vector(0xff_u4);
   expect(value, 0x04_u4);

   // A named proxy writes through to its referent.
   vector referent(0xffffffff_u4);
   auto proxy = referent.wrap();
   proxy += vector(2_u4);
   proxy *= vector(3_u4);
   expect(referent, 3_u4);
}

$test(simd_mask_reduce_integral) {
   using mask_type = int4x4::mask_type;
   mask_type const a{true, false, true, true};
   cat::verify(a.count_if_true() == 3u);
   cat::verify(a.find_if_true() == 0u);
   cat::verify(a.find_last_if_true() == 3u);
}

// <bit>-style lane ops (integral scalar lanes only: popcount, rotate:
// left, rotate right):

$test(simd_popcount_rotate_left_rotate_right) {
   cat::simd<uint_lane, cat::simd_abi::fixed_size<uint_lane, 4u>> v{
      0u, 3u, 15u, 0xffffffffu
   };
   auto pc = cat::simd_popcount(v);
   cat::verify(v.popcount() == pc);
   cat::verify(pc[0] == 0u);
   cat::verify(pc[1] == 2u);
   cat::verify(pc[2] == 4u);
   cat::verify(pc[3] == 32u);
   pc = cat::popcount(v);
   cat::verify(v.popcount() == pc);
   cat::verify(pc[0] == 0u);
   cat::verify(pc[1] == 2u);
   cat::verify(pc[2] == 4u);
   cat::verify(pc[3] == 32u);

   using mi4 =
      cat::simd_mask<cat::int4, cat::simd_abi::fixed_size<cat::int4, 4u>>;
   mi4 mb{true, false, true, false};
   cat::verify(cat::popcount(mb) == 2);

   uint4x4 rx = {1u, 2u, 4u, 8u};
   uint4x4 rotated_left = cat::simd_rotate_left(rx, 1);
   cat::verify(rotated_left[0] == 2u);
   uint4x4 rotated_right = cat::simd_rotate_right(rx, 1);
   cat::verify(rotated_right[3] == 4u);

   // Funnel shifts take one shift per lane, or one shift for every lane.
   uint4x4 const high = {0x00000001u, 0x80000000u, 0xFFFFFFFFu, 0u};
   uint4x4 const low = {0x80000000u, 0x00000001u, 0u, 0xFFFFFFFFu};
   uint4x4 const shifts = {1u, 31u, 4u, 0u};
   uint4x4 const left = cat::simd_funnel_shift_left(high, low, shifts);
   cat::verify(left[0] == 0x00000003u);
   cat::verify(left[1] == 0x00000000u);
   cat::verify(left[2] == 0xFFFFFFF0u);
   cat::verify(left[3] == 0u);
   uint4x4 const right = cat::simd_funnel_shift_right(high, low, shifts);
   cat::verify(right[0] == 0xC0000000u);
   cat::verify(right[1] == 0x00000000u);
   cat::verify(right[2] == 0xF0000000u);
   cat::verify(right[3] == 0xFFFFFFFFu);
   uint4x4 const uniform = cat::simd_funnel_shift_left(high, low, 1);
   cat::verify(uniform[0] == 0x00000003u);
   cat::verify(uniform[1] == 0x00000000u);
   cat::verify(uniform[2] == 0xFFFFFFFEu);
   cat::verify(uniform[3] == 0x00000001u);
   cat::verify(
      cat::simd_funnel_shift_right(rx, rx, 1) == cat::simd_rotate_right(rx, 1)
   );
}

// EVE-style mask subscript: `fn[mask](args?)` applies `fn` only where the:
// mask is true. Inactive lanes keep the first SIMD argument (`v`, or `a` for
// binary):

$test(simd_eve_mask_subscript_sqrt_cbrt_nroot_float) {
   float4x4 v = {1_f4, 4_f4, 9_f4, 16_f4};
   auto m = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 r = cat::simd_sqrt[m](v);
   cat::verify(r[0] == 1_f4);
   cat::verify(r[1] == 2_f4);
   cat::verify(r[2] == 9_f4);
   cat::verify(r[3] == 16_f4);

   float4x4 const n2 = cat::simd_nroot(v, 2);
   cat::verify(n2 == cat::simd_sqrt(v));

   float4x4 cubes = {1_f4, 8_f4, 27_f4, 64_f4};
   float4x4 cb = cat::simd_cbrt[m](cubes);
   cat::verify(cb[0] == 1_f4);
   cat::verify(cb[1] == 2_f4);
   cat::verify(cb[2] == 27_f4);
   cat::verify(cb[3] == 64_f4);
   float4x4 cb_u = cat::simd_cbrt(cubes);
   cat::verify(cb_u == cat::simd_nroot(cubes, 3));

   float4x4 fourths = {1_f4, 16_f4, 81_f4, 256_f4};
   float4x4 nr = cat::simd_nroot[m](fourths, 4);
   cat::verify(nr[0] == 1_f4);
   cat::verify(nr[1] == 2_f4);
   cat::verify(nr[2] == 81_f4);
   cat::verify(nr[3] == 256_f4);
}

$test(simd_eve_mask_subscript_min_max_popcount_rotate_left_rotate_right) {
   float4x4 fx = {1_f4, 5_f4, 3_f4, 8_f4};
   float4x4 fy = {4_f4, 2_f4, 7_f4, 6_f4};
   auto mf = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 flo = cat::simd_min[mf](fx, fy);
   cat::verify(flo[0] == 1_f4);
   cat::verify(flo[1] == 2_f4);
   cat::verify(flo[2] == 3_f4);
   cat::verify(flo[3] == 8_f4);
   float4x4 fhi = cat::simd_max[mf](fx, fy);
   cat::verify(fhi[0] == 4_f4);
   cat::verify(fhi[1] == 5_f4);
   cat::verify(fhi[2] == 3_f4);
   cat::verify(fhi[3] == 8_f4);

   int4x4 a = {1, 5, 3, 8};
   int4x4 b = {4, 2, 7, 6};
   auto m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 low = cat::simd_min[m](a, b);
   cat::verify(low[0] == 1);
   cat::verify(low[1] == 2);
   cat::verify(low[2] == 3);
   cat::verify(low[3] == 8);
   int4x4 high = cat::simd_max[m](a, b);
   cat::verify(high[0] == 4);
   cat::verify(high[1] == 5);
   cat::verify(high[2] == 3);
   cat::verify(high[3] == 8);

   using u32x4 = cat::simd<uint_lane, cat::simd_abi::fixed_size<uint_lane, 4u>>;
   u32x4 w{0u, 3u, 15u, 0xffffffffu};
   cat::verify(w.popcount() == cat::simd_popcount(w));
   auto mu = cat::make_simd_mask_from_count<u32x4>(2u);
   auto pc = cat::simd_popcount[mu](w);
   cat::verify(pc[0] == 0u);
   cat::verify(pc[1] == 2u);
   cat::verify(pc[2] == 15u);
   cat::verify(pc[3] == 0xffffffffu);

   uint4x4 rx = {1u, 2u, 4u, 8u};
   auto rm = cat::make_simd_mask_from_count<uint4x4>(2u);
   uint4x4 rotated_left = cat::simd_rotate_left[rm](rx, 1);
   cat::verify(rotated_left[0] == 2u);
   cat::verify(rotated_left[1] == 4u);
   cat::verify(rotated_left[2] == 4u);
   cat::verify(rotated_left[3] == 8u);
   uint4x4 ry = {8u, 4u, 2u, 1u};
   uint4x4 rotated_right = cat::simd_rotate_right[rm](ry, 1);
   cat::verify(rotated_right[0] == 4u);
   cat::verify(rotated_right[1] == 2u);
   cat::verify(rotated_right[2] == 2u);
   cat::verify(rotated_right[3] == 1u);
}

// Predicate subscript: `fn[pred](inputs...)` builds the lane mask by applying
// `pred` to the first input lane-wise. Inactive lanes pass through (matches
// the `simd_mask` subscript contract). `cat/math` predicates and the
// curry-able comparators (e.g. `cat::is_less(0_f4)`) are valid argument
// shapes.
$test(simd_eve_predicate_subscript) {
   using u32x4 = cat::simd<uint_lane, cat::simd_abi::fixed_size<uint_lane, 4u>>;

   // Unary: `simd_popcount[is_odd]` only popcount-s lanes whose value is odd.
   u32x4 v{1u, 2u, 3u, 4u};
   u32x4 r = cat::simd_popcount[cat::is_odd](v);
   cat::verify(r[0] == 1u);
   cat::verify(r[1] == 2u);
   cat::verify(r[2] == 2u);
   cat::verify(r[3] == 4u);

   // Binary: `simd_min[is_odd]` only computes min on odd-left lanes.
   int4x4 a = {1, 2, 3, 4};
   int4x4 b = {9, 9, 9, 9};
   int4x4 low = cat::simd_min[cat::is_odd](a, b);
   cat::verify(low[0] == 1);
   cat::verify(low[1] == 2);
   cat::verify(low[2] == 3);
   cat::verify(low[3] == 4);

   // Binary `simd_max` exercises the predicate-vs-mask overload coexistence.
   int4x4 high = cat::simd_max[cat::is_even](a, b);
   cat::verify(high[0] == 1);
   cat::verify(high[1] == 9);
   cat::verify(high[2] == 3);
   cat::verify(high[3] == 9);

   // Ternary: `simd_fma[cat::is_less(0_f4)]` computes `x*y + z` only on
   // positive-x lanes. `cat::is_less(0_f4)` curries to
   // `[](x) { return 0_f4 < x; }`, i.e. "x is positive", via the new
   // comparator currying form.
   float4x4 fx = {2_f4, -3_f4, 4_f4, -5_f4};
   float4x4 fy = {10_f4, 10_f4, 10_f4, 10_f4};
   float4x4 fz = {1_f4, 1_f4, 1_f4, 1_f4};
   float4x4 fma_r = cat::simd_fma[cat::is_less(0_f4)](fx, fy, fz);
   cat::verify(fma_r[0] == 21_f4);
   cat::verify(fma_r[1] == -3_f4);
   cat::verify(fma_r[2] == 41_f4);
   cat::verify(fma_r[3] == -5_f4);

   // The bound argument can be any type that safely compares against the
   // SIMD lane scalar. `is_safe_arithmetic_comparison` allows mixing float
   // with strictly-smaller integers (mantissa-correct), so a `cat::int2 0`
   // works against a `cat::float4` lane via the same currying. A raw
   // `float` is also fine since it shares floating-point-ness.
   float4x4 fma_r_float = cat::simd_fma[cat::is_less(0.f)](fx, fy, fz);
   float4x4 fma_r_int2 = cat::simd_fma[cat::is_less(0_i2)](fx, fy, fz);
   for (cat::idx i = 0u; i < float4x4::abi_type::lanes; ++i) {
      cat::verify(fma_r_float[i] == fma_r[i]);
      cat::verify(fma_r_int2[i] == fma_r[i]);
   }

   // The existing mask path still works (overload partial ordering).
   auto const m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 mlo = cat::simd_min[m](a, b);
   cat::verify(mlo[0] == 1 && mlo[1] == 2 && mlo[2] == 3 && mlo[3] == 4);
}

// `chunked_invoke`, `vectorizable_element`:

$test(simd_chunked_invoke) {
   iword seen = iword(0);
   int4x4 pack = {1, 2, 3, 4};
   cat::simd_chunked_invoke(
      [&](int4x4 x) {
         seen = seen + iword(x[0] + x[3]);
      },
      pack
   );
   cat::verify(seen == iword(5));

   cat::float4 fseen = 0_f4;
   float4x4 fpack = {1_f4, 2_f4, 3_f4, 4_f4};
   cat::simd_chunked_invoke(
      [&](float4x4 x) {
         fseen = fseen + (x[0] + x[3]);
      },
      fpack
   );
   cat::verify(fseen == 5_f4);
}

$test(simd_concepts) {
   static_assert(cat::is_simd<int4x4>);
   static_assert(cat::is_simd<int4x4 const>);
   static_assert(!cat::is_simd<int4x4&>);
   static_assert(!cat::is_simd<int4x4 const&>);
   static_assert(cat::is_simd<float4x4>);
   static_assert(!cat::is_simd<int_lane>);
   static_assert(cat::is_simd_mask<int4x4::mask_type>);
   static_assert(cat::is_simd_or_mask<int4x4>);
   static_assert(cat::is_simd_or_mask<int4x4::mask_type>);
   static_assert(cat::is_simd_integral<int4x4>);
   static_assert(!cat::is_simd_integral<float4x4>);
   static_assert(cat::is_simd_signed_integral<int4x4>);
   static_assert(!cat::is_simd_signed_integral<cat::uint4x4>);
   static_assert(cat::is_simd_unsigned_integral<cat::uint4x4>);
   static_assert(!cat::is_simd_unsigned_integral<int4x4>);
   static_assert(cat::is_simd_floating_point<float4x4>);
   static_assert(cat::is_simd_floating_point<float4x4 const>);
   static_assert(!cat::is_simd_floating_point<int4x4>);
   static_assert(cat::is_simd_arithmetic<int4x4>);
   static_assert(cat::is_simd_arithmetic<float4x4>);
   static_assert(!cat::is_simd_arithmetic<int4x4::mask_type>);
   static_assert(cat::is_simd_of<int4x4, cat::int4>);
   static_assert(!cat::is_simd_of<int4x4, cat::float4>);
   static_assert(cat::vectorizable_element<int_lane>);
   static_assert(cat::vectorizable_element<double_lane>);
}

$test(simd_limits) {
   static_assert(
      cat::is_same<decltype(cat::limits<cat::int4x4>::min()), cat::int4x4>
   );
   static_assert(
      cat::is_same<decltype(cat::limits<cat::float8x2>::max()), cat::float8x2>
   );
   static_assert(
      cat::limits<cat::int4x4>::digits == cat::limits<cat::int4>::digits
   );
   static_assert(
      cat::limits<cat::float8x2>::is_iec559
      == cat::limits<cat::float8>::is_iec559
   );
   static_assert(
      cat::limits<cat::int4x4>::min()[0u] == cat::limits<cat::int4>::min()
   );
   static_assert(
      cat::limits<cat::int4x4 const>::max()[3u] == cat::limits<cat::int4>::max()
   );
   static_assert(
      cat::limits<cat::float4x4>::epsilon()[2u]
      == cat::limits<cat::float4>::epsilon()
   );
   static_assert(
      cat::limits<cat::float8x2>::infinity()[1u]
      == cat::limits<cat::float8>::infinity()
   );
   static_assert(
      cat::limits<cat::float4x4>::denorm_min()[0u]
      == cat::limits<cat::float4>::denorm_min()
   );

   constexpr cat::float4x4 quiet_nan = cat::limits<cat::float4x4>::quiet_NaN();
   constexpr cat::float4x4 signaling_nan =
      cat::limits<cat::float4x4 const>::signaling_NaN();
   static_assert(quiet_nan[0u] != quiet_nan[0u]);
   static_assert(signaling_nan[3u] != signaling_nan[3u]);
}

// `vectorized_stepanov_iterator` (Vc simdize iterator-style coverage):
$test(simd_as_vectorized_stepanov_iterate_twice) {
   int_value const data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
   auto it = cat::as_vectorized<int4, 4u>(data);
   auto it2 = cat::as_vectorized<int4, 4u>(data + 4);
   cat::verify(it != it2);
   int4x4 a = *it;
   cat::verify(a[3] == 4);
   ++it;
   int4x4 b = *it;
   cat::verify(b[0] == 5);
   cat::verify(b[3] == 8);
   cat::verify(it == it2);

   float_value const fdata[8] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
   auto fit = cat::as_vectorized<float4, 4u>(fdata);
   auto fit2 = cat::as_vectorized<float4, 4u>(fdata + 4);
   cat::verify(fit != fit2);
   float4x4 fa = *fit;
   cat::verify(fa[3] == 4.f);
   ++fit;
   float4x4 fb = *fit;
   cat::verify(fb[0] == 5.f);
   cat::verify(fb[3] == 8.f);
   cat::verify(fit == fit2);
}

$test(simd_as_vectorized_random_access_and_mutation) {
   auto const sum4 = [](float4x4 v) -> cat::float4 {
      return v[0] + v[1] + v[2] + v[3];
   };

   static constexpr idx k_extent = 128u;
   float_value buf[128] = {};
   for (idx i = 0u; i < k_extent; ++i) {
      buf[i] = float_lane(128.f - i);
   }

   auto b = cat::as_vectorized<float4, 4u>(buf);
   auto e = cat::as_vectorized<float4, 4u>(buf + k_extent);
   auto const& bconst = b;

   float4x4 const ref0 =
      float4x4(float_lane(128.f)) - cat::iota<float4x4>(0_f4);
   cat::verify(sum4(*b) == sum4(ref0));
   cat::verify(sum4(*bconst) == sum4(ref0));

   float4x4 const ref_last = 4.f - cat::iota<float4x4>(0_f4);
   cat::verify(sum4(*(e - 1)) == sum4(ref_last));
   cat::verify(sum4(*(e - 1)) == sum4(ref_last));

   float4x4 const ref_second_chunk =
      float4x4(float_lane(124.f)) - cat::iota<float4x4>(0_f4);
   cat::verify(sum4(*(b + 1)) == sum4(ref_second_chunk));
   cat::verify(sum4(*(b + 1)) == sum4(ref_second_chunk));

   iword const chunk_count = iword(k_extent / 4uz);
   cat::verify(e - b == chunk_count);
   cat::verify(b - e == -chunk_count);

   cat::verify(b < e);
   cat::verify(!(b > e));
   cat::verify(e > b);
   cat::verify(!(e < b));
   cat::verify(b <= e);
   cat::verify(!(b >= e));
   cat::verify(e >= b);
   cat::verify(!(e <= b));
   cat::verify(b != e);
   cat::verify(!(b == e));

   auto next = b + 1;
   cat::verify(next > b);
   cat::verify(!(b > next));
   cat::verify(!(next < b));
   cat::verify(b < next);
   cat::verify(next >= b);
   cat::verify(!(b >= next));
   cat::verify(!(next <= b));
   cat::verify(b <= next);
   cat::verify(b != next);
   cat::verify(!(b == next));

   next--;
   cat::verify(next == b);
   cat::verify(sum4(*next) == sum4(*b));

   float_lane ref_high = float_lane(128.f);
   for (auto cur = b; cur != e; ++cur, ref_high -= float_lane(4.f)) {
      float4x4 x = *cur;
      float4x4 const ref = float4x4(ref_high) - cat::iota<float4x4>(0_f4);
      cat::verify(sum4(x) == sum4(ref));
      cat::verify(sum4(*cur) == sum4(ref));
      *cur = x + 1_f4;
      cat::verify(sum4(*cur) == sum4(ref + 1_f4));
   }

   ref_high = float_lane(128.f) + 1.f;
   for (auto cur = b; cur != e; ++cur, ref_high -= float_lane(4.f)) {
      float4x4 x = *cur;
      float4x4 const ref = float4x4(ref_high) - cat::iota<float4x4>(0_f4);
      cat::verify(sum4(x) == sum4(ref));
      cat::verify(sum4(*cur) == sum4(ref));
   }

   float_value const* p_cbuf = buf;
   float_lane ref_c = float_lane(128.f) + 1.f;
   for (auto cit = cat::as_vectorized<float4, 4u>(p_cbuf),
             cend = cat::as_vectorized<float4, 4u>(p_cbuf + k_extent);
        cit != cend; ++cit, ref_c -= float_lane(4.f)) {
      float4x4 x = *cit;
      float4x4 const ref = float4x4(ref_c) - cat::iota<float4x4>(0_f4);
      cat::verify(sum4(x) == sum4(ref));
      cat::verify(sum4(*cit) == sum4(ref));
   }

   float4x4 const ref0_after = ref0 + 1_f4;
   float4x4 const ref_second_after = ref_second_chunk + 1_f4;
   cat::verify(sum4(b[0]) == sum4(ref0_after));
   cat::verify(sum4(b[1]) == sum4(ref_second_after));
}

$test(simd_swap_lanes) {
   float4x4 a = {1_f4, 2_f4, 3_f4, 4_f4};
   float4x4 b = {10_f4, 20_f4, 30_f4, 40_f4};
   float4x4 const saved_a = a;
   float4x4 const saved_b = b;
   cat::swap(a, b);
   cat::verify(a[0] == saved_b[0] && a[3] == saved_b[3]);
   cat::verify(b[0] == saved_a[0] && b[3] == saved_a[3]);
   cat::swap(a, a);
   cat::verify(a[0] == saved_b[0]);

   int4x4 i = {1, 2, 3, 4};
   int4x4 j = {100, 200, 300, 400};
   int4x4 const saved_i = i;
   cat::swap(i, j);
   cat::verify(i[0] == 100 && j[0] == saved_i[0]);

   using mask_type = int4x4::mask_type;
   using float_mask = float4x4::mask_type;
   bool const ab[] = {true, false, true, false};
   bool const cd[] = {false, true, false, true};
   mask_type m1 = cat::make_simd_mask_loaded<mask_type>(ab);
   mask_type m2 = cat::make_simd_mask_loaded<mask_type>(cd);
   bool const saved_m1_0 = m1[0];
   bool const saved_m2_0 = m2[0];
   cat::swap(m1, m2);
   cat::verify(m1[0] == saved_m2_0);
   cat::verify(m2[0] == saved_m1_0);

   bool const fab[] = {true, true, false, false};
   bool const fcd[] = {false, false, true, true};
   float_mask mf1 = cat::make_simd_mask_loaded<float_mask>(fab);
   float_mask mf2 = cat::make_simd_mask_loaded<float_mask>(fcd);
   bool const saved_mf1_2 = mf1[2];
   cat::swap(mf1, mf2);
   cat::verify(mf1[2] != saved_mf1_2);
}

$test(simd_vc_style_bool_masks_and_lane_types) {
   static_assert(cat::is_simd_mask<int4x4::mask_type>);
   static_assert(cat::is_simd_mask<float4x4::mask_type>);
   static_assert(cat::is_same<
                 std::tuple_element_t<0u, int4x4::mask_type>,
                 int4x4::mask_type::lane_scalar>);
   static_assert(cat::is_same<
                 std::tuple_element_t<0u, float4x4::mask_type>,
                 float4x4::mask_type::lane_scalar>);

   using int4_mask = int4x4::mask_type;
   using float_mask = float4x4::mask_type;
   bool const lane_bools[] = {true, false, false, true};
   int4_mask m = cat::make_simd_mask_loaded<int4_mask>(lane_bools);
   cat::verify(m[0] && !m[1] && !m[2] && m[3]);
   float_mask mf = cat::make_simd_mask_loaded<float_mask>(lane_bools);
   cat::verify(mf[0] && !mf[1]);
}

$test(simd_as_vectorized_over_vec_float_data) {
   auto const sum4 = [](float4x4 v) -> cat::float4 {
      return v[0] + v[1] + v[2] + v[3];
   };

   static constexpr idx k_extent = 128u;
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(8_uki).or_exit();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = cat::make_allocator_linear(page);
   cat::raii::vec<float_value, cat::allocator_linear> storage =
      cat::raii::make_vec<float_value, cat::allocator_linear>(allocator)
         .verify();
   storage.reserve(k_extent).or_exit();
   for (idx i = 0u; i < k_extent; ++i) {
      storage.push_back(float_lane(128.f - i.raw)).or_exit();
   }
   cat::verify(storage.size() == k_extent);

   auto b = cat::as_vectorized<float4, 4u>(storage.data());
   float4x4 const ref0 =
      float4x4(float_lane(128.f)) - cat::iota<float4x4>(0_f4);
   cat::verify(sum4(*b) == sum4(ref0));
   cat::verify(
      sum4(*(b + 1))
      == sum4(float4x4(float_lane(124.f)) - cat::iota<float4x4>(0_f4))
   );
}

// TODO: Claude is too dumb to write this. Do it yourself.
// NOLINTBEGIN(readability-avoid-unconditional-preprocessor-if)
#if 0
$test(simd_list_stepanov_iterator_vectorization_float) {
   // Mirrors Vc `list_iterator_vectorization` (`float` `std::list` block).
   // `list_iter` models `simdize<list_type::iterator>`. `e` is `++list.end()` because
   // `cat::raii::list` keeps the last node as `end()` and advancing past the tail
   // matches a simdized past-end iterator.
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(32_uki).or_exit();
   $defer {
      g_tests_alloc.free(page);
   };
   auto allocator = cat::make_allocator_linear(page);

   using list_type = float_list;
   list_type list = cat::raii::make_list<float_lane>(allocator).verify();
   for (idx i = 1'024u; i != 0u; i = idx(i.raw - 1u)) {
      list.push_back(float_lane(static_cast<float>(i.raw))).verify();
   }

   using list_iter = float_v_list_iter;
   list_iter b = list.begin();
   list_iter const e = simd_float_v_list_end(list);

   float4x4 reference =
      float4x4(float_lane(static_cast<float>(list.size().raw)))
      - cat::iota<float4x4>(0_f4);
   for (; b != e; ++b, reference = reference - 4_f4) {
      float4x4 const x = *b;
      verify_float4x4_eq(x, reference);
      verify_float4x4_eq(*b, reference);
      *b = x + 1_f4;
      verify_float4x4_eq(*b, reference + 1_f4);
      auto&& ref = *b;
      ref = x + 2_f4;
      verify_float4x4_eq(*b, reference + 2_f4);
      verify_float4x4_eq(static_cast<float4x4>(ref),
                         reference + 2_f4);
      ref = x + 1_f4;
      verify_float4x4_eq(*b, reference + 1_f4);
      verify_float4x4_eq(static_cast<float4x4>(ref),
                         reference + 1_f4);
   }

   reference = float4x4(float_lane(static_cast<float>(list.size().raw)))
               - cat::iota<float4x4>(0_f4) + 1_f4;
   for (b = list.begin(); b != e; ++b, reference = reference - 4_f4) {
      float4x4 const x = *b;
      verify_float4x4_eq(x, reference);
      verify_float4x4_eq(*b, reference);
   }
}
#endif
// NOLINTEND(readability-avoid-unconditional-preprocessor-if)

// EVE-style conditionals:

$test(simd_ignore_first_last_keep_between) {
   auto a = cat::make_simd_mask_ignore_first<int4x4>(1u);
   cat::verify(!a[0] && a[1] && a[3]);
   auto b = cat::make_simd_mask_ignore_last<int4x4>(1u);
   cat::verify(b[0] && b[2] && !b[3]);
   auto c = cat::make_simd_mask_keep_between<int4x4>(1u, 3u);
   cat::verify(!c[0] && c[1] && c[2] && !c[3]);

   auto fa = cat::make_simd_mask_ignore_first<float4x4>(1u);
   cat::verify(!fa[0] && fa[1] && fa[3]);
   auto fb = cat::make_simd_mask_ignore_last<float4x4>(1u);
   cat::verify(fb[0] && fb[2] && !fb[3]);
   auto fc = cat::make_simd_mask_keep_between<float4x4>(1u, 3u);
   cat::verify(!fc[0] && fc[1] && fc[2] && !fc[3]);
}

$test(simd_mask_compose_and_if_else) {
   int4x4 v = {1, 2, 3, 4};
   auto m = cat::make_simd_mask_ignore_first<int4x4>(1u)
            & cat::make_simd_mask_from_count<int4x4>(3u);
   int4x4 r = cat::simd_if_else(m, v * 10, v);
   cat::verify(r[0] == 1);
   cat::verify(r[1] == 20);
   cat::verify(r[2] == 30);
   cat::verify(r[3] == 4);

   float4x4 fv = {1_f4, 2_f4, 3_f4, 4_f4};
   auto fm = cat::make_simd_mask_ignore_first<float4x4>(1u)
             & cat::make_simd_mask_from_count<float4x4>(3u);
   float4x4 fr = cat::simd_if_else(fm, fv * 10_f4, fv);
   cat::verify(fr[0] == 1_f4);
   cat::verify(fr[1] == 20_f4);
   cat::verify(fr[2] == 30_f4);
   cat::verify(fr[3] == 4_f4);
}

$test(simd_if_else_builder_vs_factory) {
   int4x4 v = {1, 2, 3, 4};
   auto m = cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 factory = cat::simd_if_else(m, v + 100, 0);
   int4x4 r = cat::simd_if_else(cat::make_simd_mask_if(m).else_(0), v + 100);
   cat::verify(r[0] == factory[0]);
   cat::verify(r[3] == factory[3]);

   float4x4 fv = {1_f4, 2_f4, 3_f4, 4_f4};
   auto fm = cat::make_simd_mask_from_count<float4x4>(2u);
   float4x4 ffactory = cat::simd_if_else(fm, fv + 100_f4, 0_f4);
   float4x4 fr =
      cat::simd_if_else(cat::make_simd_mask_if(fm).else_(0_f4), fv + 100_f4);
   cat::verify(fr[0] == ffactory[0]);
   cat::verify(fr[3] == ffactory[3]);
}

// This feature is disabled for now.
// $test(simd_tuple_protocol) {
//    static_assert(std::tuple_size_v<int4x4> == 4);
//    static_assert(cat::is_same<std::tuple_element_t<0u, int4x4>, cat::int4>);

//    using mask4 = int4x4::mask_type;
//    static_assert(std::tuple_size_v<mask4> == 4);
//    static_assert(
//       cat::is_same<std::tuple_element_t<0u, mask4>, mask4::lane_scalar>);

//    int4x4 v = {10, 20, 30, 40};
//    cat::verify(cat::get<0u>(v) == 10);
//    v.set_lane(1u, 99);
//    cat::verify(v[1u] == 99);
//    cat::get<1>(v) = 99;

//    auto const [a0, a1, a2, a3] = v;
//    cat::verify(a0 == 10);
//    cat::verify(a3 == 40);

//    mask4 m{};
//    m.fill(true);
//    m.set_lane(2u, false);
//    cat::verify(cat::get<0u>(m) != 0u);
//    cat::verify(!m[2u]);
//    cat::verify(m[0u]);

//    auto const [b0, b1, b2, b3] = m;
//    cat::verify(b0 != 0u && b1 != 0u && b2 == 0u && b3 != 0u);
// }

$test(simd_iota) {
   int4x4 const from_iota_free = cat::iota<int4x4>(10);
   int4x4 const from_simd_iota = cat::simd_iota<int4x4>(10);
   cat::verify(from_iota_free[0] == 10);
   cat::verify(from_iota_free[3] == 13);
   cat::verify(from_simd_iota[1] == 11);
   cat::verify(from_simd_iota[2] == 12);

   float4x4 const float_from_iota = cat::iota<float4x4>(-1_f4);
   float4x4 const float_from_simd_iota = cat::simd_iota<float4x4>(-1_f4);
   cat::verify(float_from_iota[0] == -1_f4);
   cat::verify(float_from_iota[3] == 2_f4);
   cat::verify(float_from_simd_iota[2] == 1_f4);

   int4x4 const iota_passthrough_background = {100, 200, 300, 400};
   auto const iota_first_two_lanes_mask =
      cat::make_simd_mask_from_count<int4x4>(2u);
   int4x4 const int_masked_iota =
      cat::simd_iota<int4x4>[iota_first_two_lanes_mask](
         iota_passthrough_background, 10
      );
   cat::verify(int_masked_iota[0] == 10);
   cat::verify(int_masked_iota[1] == 11);
   cat::verify(int_masked_iota[2] == 300);
   cat::verify(int_masked_iota[3] == 400);

   float4x4 const float_iota_background = {10_f4, 20_f4, 30_f4, 40_f4};
   auto const float_iota_high_two_lanes_mask =
      cat::make_simd_mask_ignore_first<float4x4>(2u);
   float4x4 const float_masked_iota =
      cat::simd_iota<float4x4>[float_iota_high_two_lanes_mask](
         float_iota_background, 0
      );
   cat::verify(float_masked_iota[0] == 10_f4);
   cat::verify(float_masked_iota[1] == 20_f4);
   cat::verify(float_masked_iota[2] == 2_f4);
   cat::verify(float_masked_iota[3] == 3_f4);

   using wide_iota = cat::fixed_size_simd<cat::uint2, 300u>;
   wide_iota const wide = cat::simd_iota<wide_iota>(5u);
   cat::verify(wide[0u] == 5u);
   cat::verify(wide[255u] == 260u);
   cat::verify(wide[299u] == 304u);
}

$test(simd_sub_sat_masked_native_int1) {
   // TODO: Something in here isn't vectorizing, and we get warnings.
   cat::int1x16 a{};
   cat::int1x16 b{};
   constexpr cat::idx n = cat::int1x16::abi_type::lanes;
   for (cat::idx i = 0; i < n; ++i) {
      a.set_lane(i, 10);
      b.set_lane(i, 20);
   }
   a.set_lane(0u, 100);
   b.set_lane(0u, 50);
   a.set_lane(1u, -40);
   b.set_lane(1u, 10);
   a.set_lane(2u, 120);
   b.set_lane(2u, -20);
   auto const m = a >= 0;
   cat::int1x16 const r = cat::simd_sub_sat[m](a, b);
   cat::verify(r[0] == 50);
   cat::verify(r[1] == -40);
   cat::verify(r[2] == 127);
   cat::int1x16 const add_r = cat::simd_add_sat[m](a, b);
   cat::verify(add_r[0] == 127);
   cat::verify(add_r[1] == -40);
   cat::verify(add_r[2] == 100);
}

$test(simd_overflow_accessor_views) {
   using sat4 = cat::sat_int4;
   using sat4x4 = cat::fixed_size_simd<sat4, 4u>;

   sat4 const lane_max = cat::sat_int4::max();
   sat4x4 vmax{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      vmax.set_lane(i, lane_max);
   }

   cat::verify((vmax + 1)[0] == lane_max);
   cat::verify((vmax.sat() + 1)[0] == lane_max);

   sat4 const lane_wrap = sat4(cat::wrap_add(lane_max.raw, sat4::raw_type(1)));
   cat::verify((vmax.undef() + 1)[0] == lane_wrap);
   cat::verify((vmax.wrap() + 1)[0] == lane_wrap);

   cat::int4 const scalar_max = cat::int4::max();
   cat::int4x4 u{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      u.set_lane(i, scalar_max);
   }
   cat::int4x4 const bump_i(cat::int4(1));

   cat::verify((u.sat() + bump_i)[0] == scalar_max);

   cat::int4 const lane_expected =
      cat::int4(cat::wrap_add(scalar_max.raw, cat::int4::raw_type(1)));
   cat::verify((u + bump_i)[0] == lane_expected);
   cat::verify((u.undef() + bump_i)[0] == lane_expected);
   cat::verify((u.wrap() + bump_i)[0] == lane_expected);
}

$test(simd_bool_lanes) {
   using simd_four_bool = cat::fixed_size_simd<bool, 4u>;

   simd_four_bool const f(true, false, true, false);
   simd_four_bool const g(false, false, true, true);

   cat::verify(f[0u] && !f[1u] && f[2u] && !f[3u]);
   cat::verify(!g[0u] && !g[1u] && g[2u] && g[3u]);

   // NOLINTNEXTLINE(misc-redundant-expression) Self-equality is the test.
   cat::verify(f == f);
   cat::verify(!(f == g));

   auto const lane_eq = f.equal_lanes(g);
   cat::verify(!lane_eq[0u] && lane_eq[1u] && lane_eq[2u] && !lane_eq[3u]);

   simd_four_bool const ba = f & g;
   cat::verify(!ba[0u] && !ba[1u] && ba[2u] && !ba[3u]);

   simd_four_bool const bo = f | g;
   cat::verify(bo[0u] && !bo[1u] && bo[2u] && bo[3u]);

   simd_four_bool const bx = f ^ g;
   cat::verify(bx[0u] && !bx[1u] && !bx[2u] && bx[3u]);

   simd_four_bool splat(false);
   cat::verify(!(splat == true));
   splat.fill(true);
   cat::verify(splat == true);

   idx iter_n = 0u;
   for (bool lane : f) {
      cat::verify(lane == f[iter_n]);
      ++iter_n;
   }
   cat::verify(iter_n == f.size());

   cat::uint4x4 const pop_lane(15_u4);
   cat::verify(pop_lane.popcount()[0u] == 4_u4);

   cat::int4x4 const reduce_lane(3_i4);
   cat::verify(reduce_lane.reduce_add()[0u] == 12_i4);

   cat::sat_int4 const lane_max = cat::sat_int4::max();
   cat::fixed_size_simd<cat::sat_int4, 4u> vmax{};
   vmax.set_lane(0u, lane_max);
   cat::fixed_size_simd<cat::sat_int4, 4u> const bump(cat::sat_int4(1));
   cat::verify((vmax.sat() + bump)[0u] == lane_max);
}

$test(simd_bool2_bool4_lanes_match_bool) {
   using simd_four_bool = cat::fixed_size_simd<bool, 4u>;
   using simd_four_bool2 = cat::fixed_size_simd<cat::bool2, 4u>;
   using simd_four_bool4 = cat::fixed_size_simd<cat::bool4, 4u>;

   simd_four_bool const f(true, false, true, false);
   simd_four_bool2 const f2(
      cat::bool2(true), cat::bool2(false), cat::bool2(true), cat::bool2(false)
   );
   simd_four_bool4 const f4(
      cat::bool4(true), cat::bool4(false), cat::bool4(true), cat::bool4(false)
   );

   verify_widened_bool_simd_matches_bool4(f, f2);
   verify_widened_bool_simd_matches_bool4(f, f4);

   simd_four_bool const g(false, false, true, true);
   simd_four_bool2 const g2(
      cat::bool2(false), cat::bool2(false), cat::bool2(true), cat::bool2(true)
   );
   simd_four_bool4 const g4(
      cat::bool4(false), cat::bool4(false), cat::bool4(true), cat::bool4(true)
   );

   verify_widened_bool_simd_matches_bool4(g, g2);
   verify_widened_bool_simd_matches_bool4(g, g4);

   // NOLINTBEGIN(misc-redundant-expression) Self-equality is the test.
   cat::verify(f == f);
   cat::verify(f2 == f2);
   cat::verify(f4 == f4);
   // NOLINTEND(misc-redundant-expression)
   cat::verify(!(f == g));

   simd_four_bool const lane_and = f & g;
   simd_four_bool2 const lane_and2 = f2 & g2;
   simd_four_bool4 const lane_and4 = f4 & g4;
   verify_widened_bool_simd_matches_bool4(lane_and, lane_and2);
   verify_widened_bool_simd_matches_bool4(lane_and, lane_and4);

   simd_four_bool const lane_or = f | g;
   simd_four_bool2 const lane_or2 = f2 | g2;
   simd_four_bool4 const lane_or4 = f4 | g4;
   verify_widened_bool_simd_matches_bool4(lane_or, lane_or2);
   verify_widened_bool_simd_matches_bool4(lane_or, lane_or4);

   simd_four_bool const lane_xor = f ^ g;
   simd_four_bool2 const lane_xor2 = f2 ^ g2;
   simd_four_bool4 const lane_xor4 = f4 ^ g4;
   verify_widened_bool_simd_matches_bool4(lane_xor, lane_xor2);
   verify_widened_bool_simd_matches_bool4(lane_xor, lane_xor4);

   simd_four_bool2 splat2(false);
   simd_four_bool4 splat4(false);
   simd_four_bool splat(false);
   verify_widened_bool_simd_matches_bool4(splat, splat2);
   verify_widened_bool_simd_matches_bool4(splat, splat4);
   cat::verify(!(splat == true));

   splat.fill(false);
   splat2.fill(cat::bool2(false));
   splat4.fill(cat::bool4(false));
   verify_widened_bool_simd_matches_bool4(splat, splat2);
   verify_widened_bool_simd_matches_bool4(splat, splat4);

   splat.fill(true);
   splat2.fill(cat::bool2(true));
   splat4.fill(cat::bool4(true));
   verify_widened_bool_simd_matches_bool4(splat, splat2);
   verify_widened_bool_simd_matches_bool4(splat, splat4);
   cat::verify(splat == true);
   cat::verify(splat4 == true);

   cat::simd_mask<bool, simd_four_bool::abi_type> const eq_ref =
      f.equal_lanes(g);
   cat::simd_mask<cat::bool2, simd_four_bool2::abi_type> const eq_2 =
      f2.equal_lanes(g2);
   cat::simd_mask<cat::bool4, simd_four_bool4::abi_type> const eq_4 =
      f4.equal_lanes(g4);

   for (cat::idx i = 0u; i < 4u; ++i) {
      cat::verify(eq_ref[i] == eq_2[i]);
      cat::verify(eq_ref[i] == eq_4[i]);
   }

   idx iter_b = 0u;
   for (bool lane : f) {
      cat::verify(lane == f[iter_b]);
      ++iter_b;
   }
   cat::verify(iter_b == f.size());

   idx iter_2 = 0u;
   for (cat::bool2 lane : f2) {
      cat::verify(lane == f[iter_2]);
      ++iter_2;
   }
   cat::verify(iter_2 == f2.size());

   idx iter_4 = 0u;
   for (cat::bool4 lane : f4) {
      cat::verify(lane == f[iter_4]);
      ++iter_4;
   }
   cat::verify(iter_4 == f4.size());
}

$test(simd_unary_negate) {
   cat::int4x4 const v = {1, -2, 3, -4};
   cat::int4x4 const neg = -v;
   cat::verify(neg[0] == -1);
   cat::verify(neg[1] == 2);
   cat::verify(neg[2] == -3);
   cat::verify(neg[3] == 4);

   cat::float4x4 const fv = {1_f4, -2_f4, 3_f4, -4_f4};
   cat::float4x4 const fneg = -fv;
   cat::verify(fneg[0] == -1_f4);
   cat::verify(fneg[1] == 2_f4);
   cat::verify(fneg[2] == -3_f4);
   cat::verify(fneg[3] == 4_f4);

   // Negating `int_min` under wrap is `int_min`, matching `basic_int` and
   // `wrap_sub(0, int_min)`.
   using wrap4 = cat::wrap_int4;
   using wrap4x4 = cat::fixed_size_simd<wrap4, 4u>;
   wrap4x4 vmin{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      vmin.set_lane(i, wrap4::min());
   }
   wrap4x4 const wneg = -vmin;
   cat::verify(wneg[0] == wrap4::min());

   // Saturate policy clamps `-int_min` to `int_max`.
   using sat4 = cat::sat_int4;
   using sat4x4 = cat::fixed_size_simd<sat4, 4u>;
   sat4x4 smin{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      smin.set_lane(i, sat4::min());
   }
   sat4x4 const sneg = -smin;
   cat::verify(sneg[0] == sat4::max());
}

$test(simd_unary_bit_complement) {
   cat::uint4x4 const v = {0xfu, 0u, 0xff00u, 0xffffffffu};
   cat::uint4x4 const bn = ~v;
   cat::verify(bn[0] == ~0xfu);
   cat::verify(bn[1] == ~0u);
   cat::verify(bn[2] == ~0xff00u);
   cat::verify(bn[3] == 0u);
}

$test(simd_increment_decrement) {
   cat::int4x4 v = {1, 2, 3, 4};
   ++v;
   cat::verify(v == cat::int4x4{2, 3, 4, 5});
   cat::int4x4 const post = v++;
   cat::verify(post == cat::int4x4{2, 3, 4, 5});
   cat::verify(v == cat::int4x4{3, 4, 5, 6});

   --v;
   cat::verify(v == cat::int4x4{2, 3, 4, 5});
   cat::int4x4 const post_dec = v--;
   cat::verify(post_dec == cat::int4x4{2, 3, 4, 5});
   cat::verify(v == cat::int4x4{1, 2, 3, 4});

   cat::float4x4 fv = {1_f4, 2_f4, 3_f4, 4_f4};
   ++fv;
   cat::verify(fv[0] == 2_f4);
   cat::verify(fv[3] == 5_f4);
   --fv;
   cat::verify(fv[0] == 1_f4);
}

$test(simd_int_divide_overflow_policies) {
   // Plain division of `int_min / -1` would be UB. The default `int4` lane
   // type carries no policy, so this matches `basic_int`'s `undefined` path.
   // `sat()` and `wrap()` accessors expose the well-defined alternatives.
   using i4 = cat::int4;
   using i4x4 = cat::int4x4;
   i4x4 mins{};
   i4x4 minus_ones{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      mins.set_lane(i, i4::min());
      minus_ones.set_lane(i, i4(-1));
   }

   i4x4 const sat_q = mins.sat() / minus_ones;
   cat::verify(sat_q[0] == i4::max());

   i4x4 const wrap_q = mins.wrap() / minus_ones;
   cat::verify(wrap_q[0] == i4::min());

   // Lane-typed wrap and sat policies route through the value-syntax `/`.
   using sat4 = cat::sat_int4;
   using sat4x4 = cat::fixed_size_simd<sat4, 4u>;
   sat4x4 smins{};
   sat4x4 sm1s{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      smins.set_lane(i, sat4::min());
      sm1s.set_lane(i, sat4(-1));
   }
   sat4x4 const sat_lane_q = smins / sm1s;
   cat::verify(sat_lane_q[0] == sat4::max());

   using wrap4 = cat::wrap_int4;
   using wrap4x4 = cat::fixed_size_simd<wrap4, 4u>;
   wrap4x4 wmins{};
   wrap4x4 wm1s{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      wmins.set_lane(i, wrap4::min());
      wm1s.set_lane(i, wrap4(-1));
   }
   wrap4x4 const wrap_lane_q = wmins / wm1s;
   cat::verify(wrap_lane_q[0] == wrap4::min());

   // Ordinary divisions give the same answer under any policy.
   i4x4 a = {10, 20, -30, 40};
   i4x4 const b = {3, 4, 5, 8};
   cat::verify((a / b) == (a.undef() / b));
   cat::verify((a / b) == (a.wrap() / b));
   cat::verify((a / b) == (a.sat() / b));
}

$test(simd_int_modulo_overflow_policies) {
   using i4 = cat::int4;
   using i4x4 = cat::int4x4;
   i4x4 mins{};
   i4x4 minus_ones{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      mins.set_lane(i, i4::min());
      minus_ones.set_lane(i, i4(-1));
   }

   // `min() % -1` is mathematically zero, both `wrap` and `sat` report it.
   i4x4 const sat_r = mins.sat() % minus_ones;
   cat::verify(sat_r[0] == 0);
   i4x4 const wrap_r = mins.wrap() % minus_ones;
   cat::verify(wrap_r[0] == 0);

   // Ordinary modulo agrees across policies.
   i4x4 a = {7, 11, -9, 15};
   i4x4 const b = {3, 5, 4, 8};
   cat::verify((a % b) == (a.wrap() % b));
   cat::verify((a % b) == (a.sat() % b));
   cat::verify((a % b) == (a.undef() % b));
}

$test(simd_overflow_reference_div_mod_methods) {
   cat::int4x4 a = {12, 20, -8, 30};
   cat::int4x4 const b = {3, 4, 2, 5};
   cat::int4x4 const expected_q = {4, 5, -4, 6};
   cat::int4x4 const expected_r = {0, 0, 0, 0};

   cat::verify((a.undef().divide_by(b)) == expected_q);
   cat::verify((a.wrap().divide_by(b)) == expected_q);
   cat::verify((a.sat().divide_by(b)) == expected_q);

   cat::verify((a.undef().modulo_by(b)) == expected_r);
   cat::verify((a.wrap().modulo_by(b)) == expected_r);
   cat::verify((a.sat().modulo_by(b)) == expected_r);

   // `divide_into` divides the wrapped LHS into the argument: arg / wrapped.
   cat::int4x4 const c = {24, 100, -16, 60};
   cat::int4x4 const expected_into = {2, 5, 2, 2};
   cat::verify((a.undef().divide_into(c)) == expected_into);
   cat::verify((a.wrap().divide_into(c)) == expected_into);
   cat::verify((a.sat().divide_into(c)) == expected_into);
}

$test(simd_overflow_reference_bitwise_methods) {
   cat::uint4x4 a = {0xff00u, 0x0ff0u, 0x00ffu, 0xffffu};
   cat::uint4x4 const b = {0x0f0fu, 0xf0f0u, 0xf0f0u, 0x0f0fu};

   cat::uint4x4 const and_expected = {0x0f00u, 0x00f0u, 0x00f0u, 0x0f0fu};
   cat::verify((a.undef().bit_and(b)) == and_expected);
   cat::verify((a.wrap().bit_and(b)) == and_expected);
   cat::verify((a.sat().bit_and(b)) == and_expected);

   cat::uint4x4 const or_expected = {0xff0fu, 0xfff0u, 0xf0ffu, 0xffffu};
   cat::verify((a.undef().bit_or(b)) == or_expected);

   cat::uint4x4 const xor_expected = {0xf00fu, 0xff00u, 0xf00fu, 0xf0f0u};
   cat::verify((a.undef().bit_xor(b)) == xor_expected);

   cat::uint4x4 const not_expected = {~0xff00u, ~0x0ff0u, ~0x00ffu, ~0xffffu};
   cat::verify((a.undef().bit_complement()) == not_expected);
}

$test(simd_overflow_reference_fma) {
   cat::int4x4 a = {2, 3, 4, 5};
   cat::int4x4 const b = {10, 10, 10, 10};
   cat::int4x4 const c = {1, 1, 1, 1};
   cat::int4x4 const expected = {21, 31, 41, 51};
   cat::verify((a.undef().fma(b, c)) == expected);
   cat::verify((a.wrap().fma(b, c)) == expected);
   cat::verify((a.sat().fma(b, c)) == expected);
}

$test(simd_signed_wrap_add_sub_mul_well_defined) {
   // Defined wrap of `int_max + 1` is `int_min`. Same path as
   // `basic_int::wrap_add`. No signed-overflow UB even on signed lanes.
   using i4 = cat::int4;
   using i4x4 = cat::int4x4;
   i4x4 maxes{};
   i4x4 ones{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      maxes.set_lane(i, i4::max());
      ones.set_lane(i, i4(1));
   }
   i4x4 const wadd = maxes.wrap() + ones;
   cat::verify(wadd[0] == i4::min());

   // `int_min - 1` wraps to `int_max`.
   i4x4 mins{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      mins.set_lane(i, i4::min());
   }
   i4x4 const wsub = mins.wrap() - ones;
   cat::verify(wsub[0] == i4::max());

   // `int_max * 2` wraps to `-2`.
   i4x4 twos{};
   for (cat::idx i = 0u; i < 4u; ++i) {
      twos.set_lane(i, i4(2));
   }
   i4x4 const wmul = maxes.wrap() * twos;
   cat::verify(wmul[0] == i4(-2));
}

$test(simd_dispatch_default_only) {
   // Dispatch with no `$abi` entries always falls through to the
   // `default:` clause.
   int const result = $simd_switch(default : return -1;);
   cat::verify(result == -1);
}

$test(simd_dispatch_returns_non_int) {
   // The dispatched return type follows the body, not just `int`.
   // Every entry (including `default:`) must agree on the result type.
   float const result =
      $simd_switch($abi(avx2, return 2.5f;), default : return 1.5f;);
   bool const has_avx2 = __builtin_cpu_supports("avx2");
   cat::verify(result == (has_avx2 ? 2.5f : 1.5f));
}

$test(simd_dispatch_avx2_arithmetic) {
   // `simd` functions called from a `[[gnu::target("avx2")]]` body must agree
   // with it on the by-value calling convention, or results are garbage.
   int const result =
      $simd_switch($abi(
                      avx2,
                      {
                         int4x_ const left = cat::simd_iota<int4x_>(0);
                         int4x_ const right(3);
                         int4x_ const product = (left + right) * right;
                         if ((left < right).count_if_true() != 3u) {
                            return -2;
                         }
                         return product.sum().raw;
                      }
                   ),
                   default : return -1;);
   // (0 + 1 + ... + 7 + 8 * 3) * 3 = 156.
   cat::verify(result == (__builtin_cpu_supports("avx2") ? 156 : -1));
}

$test(simd_dispatch_statement_form_default_only) {
   // Default-only fallback also works in statement form.
   int sink = 0;
   $simd_switch(default : sink = 99;);
   cat::verify(sink == 99);
}

$test(simd_dispatch_aliases_native_per_arch) {
   // Inside `$abi(arch, ...)`, the arch-namespace `using namespace`
   // injection makes `native_simd<T>` and `native_simd_mask<T>` resolve
   // to that arch's vector. Compile-time `is_same` only -- no math.
   $simd_switch(
      $abi(
         avx2,
         {
            static_assert(cat::is_same<
                          native_simd<cat::int4>,
                          cat::simd<cat::int4, x64::avx_abi<cat::int4>>>);
            static_assert(cat::is_same<
                          native_simd_mask<cat::int4>,
                          cat::simd_mask<cat::int4, x64::avx_abi<cat::int4>>>);
         }
      ),
      $abi(
         sse2,
         {
            static_assert(cat::is_same<
                          native_simd<cat::int4>,
                          cat::simd<cat::int4, x64::sse_abi<cat::int4>>>);
            static_assert(cat::is_same<
                          native_simd_mask<cat::int4>,
                          cat::simd_mask<cat::int4, x64::sse_abi<cat::int4>>>);
         }
      ),
      default : {
         // Default lane: `cat::simd_abi::native<T>`.
         static_assert(cat::is_same<
                       native_simd<cat::int4>,
                       cat::simd<cat::int4, cat::simd_abi::native<cat::int4>>>);
         cat::verify(
            false
         );  // This is redundant with sse2 so it is unreachable.
      }
   );
}

$test(simd_dispatch_aliases_deduce_per_arch) {
   // `deduce_simd<T, lanes>` passes the arch ABI to `simd_abi::deduce`
   // as a candidate. The deducer also walks `simd_abi::native`, `sse_abi`,
   // and `simd_abi::scalar` after the explicit candidate, so a lane count
   // the arch can't represent falls through to whichever candidate
   // does match -- not necessarily `simd_abi::fixed_size`.
   $simd_switch(
      $abi(
         avx2,
         // AVX2 vector for `int4` is 8 lanes; arch candidate wins.
         static_assert(cat::is_same<
                       deduce_simd<cat::int4, 8u>,
                       cat::simd<cat::int4, x64::avx_abi<cat::int4>>>);
      ),
      $abi(
         sse2,
         // SSE2 vector for `int4` is 4 lanes. Arch candidate wins.
         static_assert(cat::is_same<
                       deduce_simd<cat::int4, 4u>,
                       cat::simd<cat::int4, x64::sse_abi<cat::int4>>>);
      )
   );
}

$test(simd_dispatch_aliases_scalar_unchanged) {
   // `scalar_simd<T>` and `fixed_size_simd<T, lanes>` are independent
   // of the arch ABI parameter; the macro substitutes only the
   // "native" tag, so these resolve identically inside every `$abi`.
   $simd_switch(
      $abi(
         avx2,
         static_assert(cat::is_same<
                       scalar_simd<cat::int4>,
                       cat::simd<cat::int4, cat::simd_abi::scalar<cat::int4>>>);
         static_assert(
            cat::is_same<
               fixed_size_simd<cat::int4, 4u>,
               cat::simd<cat::int4, cat::simd_abi::fixed_size<cat::int4, 4u>>>
         );
      ),
      default : __builtin_unreachable();
   );
}

$test(simd_dispatch_native_aliases) {
   $simd_switch(
      $abi(
         avx2,
         {
            // AVX2 vectors are 32 bytes, so the masks should divide
            // into that.
            using mask = native_simd<cat::int4>::mask_type;
            auto const bits = mask{}.to_bitset();
            static_assert(bits.size() == 8);

            auto const bits2 = int2x_::mask_type{}.to_bitset();
            static_assert(bits2.size() == 16);

            auto const bits3 = int1x_::mask_type{}.to_bitset();
            static_assert(bits3.size() == 32);
         }
      ),
      $abi(sse2, {
         // SSE2 vectors are 16 bytes, so the masks should divide into
         // that.
         using mask = native_simd<cat::int4>::mask_type;
         auto const bits = mask{}.to_bitset();
         static_assert(bits.size() == 4);

         auto const bits2 = int2x_::mask_type{}.to_bitset();
         static_assert(bits2.size() == 8);

         auto const bits3 = int1x_::mask_type{}.to_bitset();
         static_assert(bits3.size() == 16);
      })
   );
}
