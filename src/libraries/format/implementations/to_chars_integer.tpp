// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

#include <cat/detail/itoa_jeaiii.hpp>

#include <cat/arithmetic>
#include <cat/format>
#include <cat/maybe>
#include <cat/meta>
#include <cat/string>

namespace cat {
template <is_integral T>
   requires(!is_bool<T>)
constexpr auto
detail::integer_to_chars(T value, char* _Nonnull p_begin) -> char* _Nonnull {
   auto const raw = make_raw_arithmetic(value);
   using raw_type = __typeof_unqual(raw);

   if constexpr (sizeof(T) <= 4u && is_signed<raw_type>) {
      return detail::i32toa_jeaiii(raw, p_begin);
   } else if constexpr (sizeof(T) <= 4u) {
      return detail::u32toa_jeaiii(raw, p_begin);
   } else if constexpr (sizeof(T) == 8u && is_signed<raw_type>) {
      return detail::i64toa_jeaiii(raw, p_begin);
   } else {
      static_assert(sizeof(T) == 8u);
      return detail::u64toa_jeaiii(raw, p_begin);
   }
}

template <is_integral T>
   requires(!is_bool<T>)
constexpr auto
to_chars(T value) -> str_inplace<detail::to_chars_integer_capacity<T>> {
   str_inplace<detail::to_chars_integer_capacity<T>> string;
   auto _ = string.resize_uninit(string.capacity());
   char* const p_begin = string.data();
   char* const p_end = detail::integer_to_chars(value, p_begin);

   // Shrink to fit the data that was written in.
   auto _ = string.resize(idx(p_end - p_begin));
   return string;
}

}  // namespace cat
