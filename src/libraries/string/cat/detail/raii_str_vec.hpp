// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// `cat::raii::basic_str_vec` is a dynamically-sized owning string container
// backed by a `cat::basic_vec` of characters. It wraps a
// `cat::manual::basic_str_vec` and binds an allocator for the lifetime of the
// container. Upon construction, the `str_vec` is empty.
//
// As this is an `raii` namespace container, its destructor deallocates storage
// automatically through the bound allocator.
//
// The `cat::manual::basic_str_vec` does not deallocate its own memory.
//
// It is parameterized by a character type, `cat::str_vec_flags`, and an
// allocator. Those flags combine `cat::str_flags` with the `cat::vec_flags` of
// the backing `vec`, and may toggle the following features:
//
//  `null_terminated`
//     The string reserves one character of its storage for a null terminator.
//
//  `pointer_size_layout`
//     By default, the backing `vec` stores a head and tail pointer to its owned
//     characters, like libc++ and libstdc++. This has the benefit of making
//     `.push_back()` very cheap, at the cost of making `.size()` cost an
//     additional subtraction. Instead, this flag stores a pointer and size,
//     making `.size()` free and `.push_back()` cost an additional addition.
//     Every `raii::str_vec` alias enables this flag by default.
//
//  `inline_storage(count)`
//     Store up to `count` characters inside the string, only allocating when
//     its inline capacity is exceeded.
//
//  `initial_growth(count)`
//     Grow to at least `count` characters on the first heap allocation instead
//     of the default 4 characters.
//
//  `fixed_size`
//     The string has a fixed size upon allocation and no separate capacity.
//
// Convenience type aliases are provided for these configurations:
//
//  `cat::raii::str_vec<Allocator>`, with 22 inline `char`s.
//  `cat::raii::str_vec_fixed<Allocator>`, a `raii::basic_str_vec` with
//     `fixed_size` flag.
//  `cat::raii::str_vec_small<Allocator, n>`, with `n` inline characters.
//  `cat::raii::str_vec_small_fixed<Allocator, n>`, with `n` inline characters
//     and `fixed_size`.
//  `cat::raii::str_vec_big<Allocator>`, without inline storage.
//  `cat::raii::str_vec_big_fixed<Allocator>`, without inline storage and with
//     `fixed_size` flag.
//
// Every alias has a null-terminated variant, such as `cat::raii::zstr_vec`,
// and variants for other character types, such as `cat::raii::u8str_vec`,
// `cat::raii::u16str_vec`, `cat::raii::u32str_vec`, `cat::raii::wstr_vec`, and
// `cat::raii::wzstr_vec`.
//
// By default, non small-size optimized `str_vec`s grow from 0 to a capacity of
// 4 characters in their initial allocation. Reallocations grow to double their
// current size from there.

#include <cat/allocator_null>

#include "str_vec.hpp"

namespace cat::raii {

template <
   typename CharT, str_vec_flags flags, is_allocator Allocator = allocator_dyn>
class basic_str_vec;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec =
   basic_str_vec<char, container_flags::inline_storage(22u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec = basic_str_vec<
   char,
   str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec = basic_str_vec<
   char8_t, container_flags::inline_storage(22u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec = basic_str_vec<
   char8_t,
   str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec = basic_str_vec<
   char16_t, container_flags::inline_storage(22u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec = basic_str_vec<
   char16_t,
   str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec = basic_str_vec<
   char32_t, container_flags::inline_storage(22u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec = basic_str_vec<
   char32_t,
   str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec = basic_str_vec<
   wchar_t, container_flags::inline_storage(22u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec = basic_str_vec<
   wchar_t,
   str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_fixed = basic_str_vec<
   char, vec_flags::fixed_size | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_fixed = basic_str_vec<
   char,
   str_flags::null_terminated
      | vec_flags::fixed_size
      | container_flags::inline_storage(22u)
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_fixed = basic_str_vec<
   char8_t,
   vec_flags::fixed_size | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_fixed = basic_str_vec<
   char8_t,
   str_flags::null_terminated
      | vec_flags::fixed_size
      | container_flags::inline_storage(22u)
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_fixed = basic_str_vec<
   char16_t,
   vec_flags::fixed_size | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_fixed = basic_str_vec<
   char16_t,
   str_flags::null_terminated
      | vec_flags::fixed_size
      | container_flags::inline_storage(22u)
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_fixed = basic_str_vec<
   char32_t,
   vec_flags::fixed_size | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_fixed = basic_str_vec<
   char32_t,
   str_flags::null_terminated
      | vec_flags::fixed_size
      | container_flags::inline_storage(22u)
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_fixed = basic_str_vec<
   wchar_t,
   vec_flags::fixed_size | container_flags::inline_storage(22u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_fixed = basic_str_vec<
   wchar_t,
   str_flags::null_terminated
      | vec_flags::fixed_size
      | container_flags::inline_storage(22u)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_small = basic_str_vec<
   char, container_flags::inline_storage(inline_count) | flags, Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_small = basic_str_vec<
   char,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_small = basic_str_vec<
   char8_t, container_flags::inline_storage(inline_count) | flags, Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_small = basic_str_vec<
   char8_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_small = basic_str_vec<
   char16_t, container_flags::inline_storage(inline_count) | flags, Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_small = basic_str_vec<
   char16_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_small = basic_str_vec<
   char32_t, container_flags::inline_storage(inline_count) | flags, Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_small = basic_str_vec<
   char32_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_small = basic_str_vec<
   wchar_t, container_flags::inline_storage(inline_count) | flags, Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_small = basic_str_vec<
   wchar_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_small_fixed = basic_str_vec<
   char,
   container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_small_fixed = basic_str_vec<
   char,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_small_fixed = basic_str_vec<
   char8_t,
   container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_small_fixed = basic_str_vec<
   char8_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_small_fixed = basic_str_vec<
   char16_t,
   container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_small_fixed = basic_str_vec<
   char16_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_small_fixed = basic_str_vec<
   char32_t,
   container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_small_fixed = basic_str_vec<
   char32_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_small_fixed = basic_str_vec<
   wchar_t,
   container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator, idx inline_count,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_small_fixed = basic_str_vec<
   wchar_t,
   str_flags::null_terminated
      | container_flags::inline_storage(inline_count)
      | container_flags::inline_storage(inline_count)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_big =
   basic_str_vec<char, vec_flags::initial_growth(4u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_big = basic_str_vec<
   char, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_big =
   basic_str_vec<char8_t, vec_flags::initial_growth(4u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_big = basic_str_vec<
   char8_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_big =
   basic_str_vec<char16_t, vec_flags::initial_growth(4u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_big = basic_str_vec<
   char16_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_big =
   basic_str_vec<char32_t, vec_flags::initial_growth(4u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_big = basic_str_vec<
   char32_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_big =
   basic_str_vec<wchar_t, vec_flags::initial_growth(4u) | flags, Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_big = basic_str_vec<
   wchar_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_big_fixed = basic_str_vec<
   char, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_big_fixed = basic_str_vec<
   char,
   str_flags::null_terminated
      | vec_flags::initial_growth(4u)
      | vec_flags::initial_growth(4u)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_big_fixed = basic_str_vec<
   char8_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_big_fixed = basic_str_vec<
   char8_t,
   str_flags::null_terminated
      | vec_flags::initial_growth(4u)
      | vec_flags::initial_growth(4u)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_big_fixed = basic_str_vec<
   char16_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_big_fixed = basic_str_vec<
   char16_t,
   str_flags::null_terminated
      | vec_flags::initial_growth(4u)
      | vec_flags::initial_growth(4u)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_big_fixed = basic_str_vec<
   char32_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_big_fixed = basic_str_vec<
   char32_t,
   str_flags::null_terminated
      | vec_flags::initial_growth(4u)
      | vec_flags::initial_growth(4u)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_big_fixed = basic_str_vec<
   wchar_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags,
   Allocator>;

template <
   is_allocator Allocator = allocator_dyn,
   str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_big_fixed = basic_str_vec<
   wchar_t,
   str_flags::null_terminated
      | vec_flags::initial_growth(4u)
      | vec_flags::initial_growth(4u)
      | vec_flags::fixed_size
      | flags,
   Allocator>;

}  // namespace cat::raii

namespace cat {

template <typename CharT, str_vec_flags flags, is_allocator Allocator>
basic_str_span(raii::basic_str_vec<CharT, flags, Allocator>&) noexcept
   -> basic_str_span<CharT, flags.str>;

template <typename CharT, str_vec_flags flags, is_allocator Allocator>
basic_str_span(raii::basic_str_vec<CharT, flags, Allocator> const&) noexcept
   -> basic_str_span<CharT const, flags.str>;

}  // namespace cat

namespace cat::detail {
template <typename CharT, str_vec_flags flags>
constexpr auto
raii_str_vec_has_value(
   raii::basic_str_vec<CharT, flags, allocator_dyn> const& value
) noexcept(false) -> bool;

template <typename CharT, str_vec_flags flags>
constexpr auto
raii_str_vec_nullopt() noexcept(false)
   -> raii::basic_str_vec<CharT, flags, allocator_dyn>;
}  // namespace cat::detail

namespace cat::raii {

template <typename CharT, str_vec_flags configuration, is_allocator Allocator>
class
   [[clang::preferred_name(str_vec<Allocator>),
     clang::preferred_name(zstr_vec<Allocator>),
     clang::preferred_name(u8str_vec<Allocator>),
     clang::preferred_name(zu8str_vec<Allocator>),
     clang::preferred_name(u16str_vec<Allocator>),
     clang::preferred_name(zu16str_vec<Allocator>),
     clang::preferred_name(u32str_vec<Allocator>),
     clang::preferred_name(zu32str_vec<Allocator>),
     clang::preferred_name(wstr_vec<Allocator>),
     clang::preferred_name(wzstr_vec<Allocator>), gsl::Owner]]
   basic_str_vec : public container_interface<
                      basic_str_vec<CharT, configuration, Allocator>, CharT>,
                   public random_access_stepanov_iterable_interface<CharT> {
 public:
   static constexpr str_vec_flags flags = configuration;

 private:
   static_assert(
      is_same<remove_cvref<CharT>, CharT>,
      "`CharT` must not be cv-qualified or a reference."
   );

   template <
      typename OtherChar, str_vec_flags other_flags,
      is_allocator OtherAllocator>
   friend class basic_str_vec;

 public:
   constexpr basic_str_vec() =
      delete ("`cat::raii::basic_str_vec` cannot be created without an "
              "allocator.");

   constexpr basic_str_vec(
      allocator_ref<Allocator> allocator [[clang::lifetimebound]]
   ) noexcept
       : m_core(), m_allocator(allocator) {
   }

   constexpr basic_str_vec(basic_str_vec&&) = default;

   constexpr basic_str_vec(basic_str_vec const&) =
      delete ("Implicit copying of `cat::raii::basic_str_vec` is forbidden. "
              "Call `.clone()` or move instead!");

   auto
   operator=(basic_str_vec const&) noexcept(false) -> basic_str_vec& =
      delete ("Implicit copying of `cat::raii::basic_str_vec` is forbidden. "
              "Call `.clone()` or move instead!");

   [[clang::reinitializes]]
   constexpr auto
   operator=(basic_str_vec&& other) noexcept(false) -> basic_str_vec& {
      if (this == __builtin_addressof(other)) {
         return *this;
      }

      m_core.free(m_allocator);
      if (m_allocator == other.m_allocator) {
         m_core = move(other.m_core);
      } else {
         cat::assert(
            false, "raii::basic_str_vec move-assign across non-equal "
                   "allocators is not yet implemented."
         );
      }
      return *this;
   }

   constexpr ~basic_str_vec() noexcept {
      free();
   }

   [[nodiscard]]
   constexpr auto
   operator==(basic_str_span<CharT const> other) const noexcept -> bool {
      return compare_strings(basic_str_span<CharT const>(*this), other);
   }

   [[nodiscard]]
   constexpr auto
   operator!=(basic_str_span<CharT const> other) const noexcept -> bool {
      return !(*this == other);
   }

   template <idx extent>
   [[nodiscard]]
   constexpr auto
   operator==(CharT const (&other)[extent]) const noexcept -> bool {
      return *this == basic_str_span<CharT const>(other, extent - 1u);
   }

   template <idx extent>
   [[nodiscard]]
   constexpr auto
   operator!=(CharT const (&other)[extent]) const noexcept -> bool {
      return !(*this == other);
   }

   template <idx extent>
   [[nodiscard]]
   friend constexpr auto
   operator==(CharT const (&left)[extent], basic_str_vec const& right) noexcept
      -> bool {
      return right == left;
   }

   template <idx extent>
   [[nodiscard]]
   friend constexpr auto
   operator!=(CharT const (&left)[extent], basic_str_vec const& right) noexcept
      -> bool {
      return !(right == left);
   }

   constexpr void
   swap(basic_str_vec& other) noexcept {
      cat::assert(m_allocator == other.m_allocator);
      m_core.swap(other.m_core);
   }

   [[nodiscard]]
   constexpr auto
   data() noexcept [[clang::lifetimebound]] -> CharT* _Nullable {
      return m_core.data();
   }

   [[nodiscard]]
   constexpr auto
   data() const noexcept [[clang::lifetimebound]] -> CharT const* _Nullable {
      return m_core.data();
   }

   [[nodiscard]]
   constexpr auto
   size() const noexcept -> idx {
      return m_core.size();
   }

   [[nodiscard]]
   constexpr auto
   is_null_terminated() const noexcept -> bool {
      return m_core.is_null_terminated();
   }

   [[nodiscard]]
   constexpr auto
   capacity() const noexcept -> idx {
      return m_core.capacity();
   }

   [[nodiscard]]
   constexpr auto
   span() noexcept [[clang::lifetimebound]]
   -> basic_str_span<CharT, flags.str> {
      return m_core.span();
   }

   [[nodiscard]]
   constexpr auto
   span() const noexcept [[clang::lifetimebound]]
   -> basic_str_span<CharT const, flags.str> {
      return m_core.span();
   }

   [[nodiscard]]
   constexpr
   operator basic_str_span<CharT, flags.str>() [[clang::lifetimebound]] {
      return this->span();
   }

   [[nodiscard]]
   constexpr
   operator basic_str_span<CharT const, flags.str>() const
      [[clang::lifetimebound]] {
      return this->span();
   }

   // Find the first `character` at or after `from_position`.
   [[nodiscard]]
   constexpr auto
   find(CharT character, idx from_position = 0u) const noexcept(
      !__has_feature(cxx_exceptions)
   ) -> maybe<idx> {
      return basic_str_span(*this).find(character, from_position);
   }

   // Find the first `needle` at or after `from_position`.
   [[nodiscard]]
   constexpr auto
   find(
      basic_str_span<CharT const> needle, idx from_position = 0u
   ) const noexcept(!__has_feature(cxx_exceptions)) -> maybe<idx> {
      return basic_str_span(*this).find(needle, from_position);
   }

   [[clang::reinitializes]]
   constexpr void
   free() noexcept {
      m_core.free(m_allocator);
   }

   [[clang::reinitializes]]
   constexpr void
   cfree() noexcept {
      m_core.cfree(m_allocator);
   }

   [[nodiscard]]
   constexpr auto
   reserve(idx minimum_capacity) noexcept -> scaredy_alloc<void>
      requires(!flags.vec.is_fixed_size)
   {
      return m_core.reserve(m_allocator, minimum_capacity);
   }

   [[nodiscard]]
   constexpr auto
   resize(idx new_size) noexcept -> scaredy_alloc<void> {
      return m_core.resize(m_allocator, new_size);
   }

   // `.resize()` without initializing new elements.
   [[nodiscard]]
   constexpr auto
   resize_uninit(idx new_size) noexcept -> scaredy_alloc<void> {
      return m_core.resize_uninit(m_allocator, new_size);
   }

   [[nodiscard]]
   constexpr auto
   resize(idx new_size, CharT value) noexcept -> scaredy_alloc<void> {
      return m_core.resize(m_allocator, new_size, value);
   }

   [[nodiscard]]
   constexpr auto
   shrink_to_fit() noexcept -> scaredy_alloc<void> {
      return m_core.shrink_to_fit(m_allocator);
   }

   [[nodiscard]]
   constexpr auto
   push_back(CharT value) noexcept -> scaredy_alloc<void> {
      return m_core.push_back(m_allocator, value);
   }

   template <typename First, typename Second, typename... Remaining>
   constexpr auto
   push_back(First&&, Second&&, Remaining&&...) noexcept
      -> scaredy_alloc<void> = delete (
         "`push_back()` is not variadic! Consider either `emplace_back()` "
         "to construct an element or `append_range()` to "
         "append a range."
      );

   [[nodiscard]]
   constexpr auto
   pop_back() noexcept -> maybe<CharT> {
      return m_core.pop_back();
   }

   [[clang::reinitializes]]
   constexpr void
   clear() noexcept {
      m_core.clear();
   }

   constexpr void
   erase(idx index) noexcept {
      m_core.erase(index);
   }

   constexpr void
   erase(idx start, idx end) noexcept {
      m_core.erase(start, end);
   }

   [[nodiscard]]
   constexpr auto
   append(basic_str_span<CharT const> string) noexcept -> scaredy_alloc<void> {
      return m_core.append(m_allocator, string);
   }

   [[nodiscard]]
   constexpr auto
   append(
      basic_str_span<CharT const, str_flags::null_terminated> string
   ) noexcept -> scaredy_alloc<void> {
      return m_core.append(m_allocator, string);
   }

   template <typename OtherChar, idx extent>
      requires(encoding_compatible_char<CharT, OtherChar>)
   [[nodiscard]]
   constexpr auto
   append(OtherChar const (&string)[extent]) noexcept -> scaredy_alloc<void> {
      return m_core.append(m_allocator, string);
   }

   template <typename OtherChar, idx extent>
      requires(is_string_char<OtherChar>
               && !encoding_compatible_char<CharT, OtherChar>)
   constexpr auto
   append(OtherChar const (&)[extent]) -> scaredy_alloc<void> =
      delete ("Cannot copy between different character "
              "encodings! Transcode the string first.");

   // Append every element of `range`.
   template <is_iterable Range>
   [[nodiscard]]
   constexpr auto
   append_range(Range&& range) -> scaredy_alloc<void> {
      return m_core.append_range(m_allocator, $fwd(range));
   }

   // Insert every element of `range` before `position`.
   template <is_iterable Range>
   [[nodiscard]]
   constexpr auto
   insert_range(idx position, Range&& range) -> scaredy_alloc<void> {
      return m_core.insert_range(m_allocator, position, $fwd(range));
   }

   // Replace `[first, last)` with every element of `range`.
   template <is_iterable Range>
   [[nodiscard]]
   constexpr auto
   replace_with_range(idx first, idx last, Range&& range)
      -> scaredy_alloc<void> {
      return m_core.replace_with_range(m_allocator, first, last, $fwd(range));
   }

   [[nodiscard]]
   static constexpr auto
   max_size() noexcept -> idx {
      return cat::basic_str_vec<CharT, flags>::max_size();
   }

   [[nodiscard]]
   constexpr auto
   clone() const& noexcept -> scaredy_alloc<basic_str_vec> {
      return clone(m_allocator);
   }

   template <is_allocator NewAllocator>
   [[nodiscard]]
   constexpr auto
   clone(
      allocator_ref<NewAllocator> allocator [[clang::lifetimebound]]
   ) const& noexcept
      -> scaredy_alloc<basic_str_vec<CharT, flags, NewAllocator>> {
      scaredy_alloc<basic_str_vec<CharT, flags, NewAllocator>> maybe_new_string(
         in_place, allocator
      );
      basic_str_vec<CharT, flags, NewAllocator>& new_string =
         maybe_new_string.value();
      scaredy_alloc<__typeof_unqual(m_core)> maybe_core =
         m_core.clone(allocator);

      if (maybe_core.is_empty()) {
         maybe_new_string = propagate_error(maybe_core);
         return maybe_new_string;
      }

      new_string.m_core = move(maybe_core).value();
      return maybe_new_string;
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   clone(allocator_dyn allocator [[clang::lifetimebound]]) const& noexcept(
      !__has_feature(cxx_exceptions)
   ) -> scaredy_alloc<basic_str_vec<CharT, flags, allocator_dyn>> {
      scaredy_alloc<basic_str_vec<CharT, flags, allocator_dyn>>
         maybe_new_string(in_place, allocator);
      basic_str_vec<CharT, flags, allocator_dyn>& new_string =
         maybe_new_string.value();
      scaredy_alloc<__typeof_unqual(m_core)> maybe_core =
         m_core.clone(allocator);

      if (maybe_core.is_empty()) {
         maybe_new_string = propagate_error(maybe_core);
         return maybe_new_string;
      }

      new_string.m_core = move(maybe_core).value();
      return maybe_new_string;
   }

   // Get the allocator backing this `cat::raii::basic_str_vec`.
   [[nodiscard]]
   constexpr auto
   get_allocator(this auto&& self) noexcept -> allocator_ref<Allocator> {
      return self.m_allocator;
   }

   [[nodiscard, clang::reinitializes]]
   constexpr auto
   release() -> manual::basic_str_vec<CharT, flags> {
      return move(m_core);
   }

 private:
   template <typename OtherCharT, str_vec_flags other_flags>
   friend constexpr auto
   detail::raii_str_vec_has_value(
      basic_str_vec<OtherCharT, other_flags, allocator_dyn> const&
   ) -> bool;

   template <typename OtherCharT, str_vec_flags other_flags>
   friend constexpr auto
   detail::raii_str_vec_nullopt()
      -> basic_str_vec<OtherCharT, other_flags, allocator_dyn>;

   manual::basic_str_vec<CharT, flags> m_core;
#ifdef _MSC_VER
   [[msvc::no_unique_address]]
#else
   [[no_unique_address]]
#endif
   allocator_ref<Allocator> m_allocator;
};

}  // namespace cat::raii

namespace cat {

template <typename T, typename CharT>
struct formatter;

// Implementing this here is a circular dependency. The implementation can be
// found in <cat/string/implementations/format_raii_str_vec.tpp>.
template <typename CharT, str_vec_flags flags, is_allocator Allocator>
   requires(is_char_utf8_interconvertible<CharT>)
struct formatter<raii::basic_str_vec<CharT, flags, Allocator>, char>;

}  // namespace cat

namespace cat::detail {

template <typename String, typename CharT, typename First, typename... Rest>
constexpr auto
append_raii_str_vec_parts(
   String& string, First const& first, Rest const&... rest
) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_alloc<void> {
   basic_str_span<CharT const> const view = basic_str_span(first);
   $prop(string.append(view));
   if constexpr (sizeof...(Rest) == 0u) {
      return monostate;
   } else {
      return append_raii_str_vec_parts<String, CharT>(string, rest...);
   }
}

template <
   typename CharT, str_vec_flags flags, is_allocator Allocator,
   typename... Strings>
[[nodiscard]]
constexpr auto
make_raii_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   Strings const&... strings
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::basic_str_vec<CharT, flags, Allocator>> {
   scaredy_alloc<raii::basic_str_vec<CharT, flags, Allocator>> maybe_new_string(
      in_place, allocator
   );
   raii::basic_str_vec<CharT, flags, Allocator>& new_string =
      maybe_new_string.value();
   idx content_size = 0u;
   ((content_size +=
     basic_str_span<CharT const>(basic_str_span(strings)).size()),
    ...);
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(content_size, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   auto appended = append_raii_str_vec_parts<
      raii::basic_str_vec<CharT, flags, Allocator>, CharT>(
      new_string, strings...
   );
   if (appended.is_empty()) {
      maybe_new_string = propagate_error(appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <typename CharT, str_vec_flags flags>
constexpr auto
raii_str_vec_has_value(
   raii::basic_str_vec<CharT, flags, allocator_dyn> const& value
) -> bool {
   return maybe_str_vec_has_value(value.m_core);
}

inline constexpr allocator_null raii_str_vec_niche_allocator_null{};

template <typename CharT, str_vec_flags flags>
constexpr auto
raii_str_vec_nullopt() -> raii::basic_str_vec<CharT, flags, allocator_dyn> {
   raii::basic_str_vec<CharT, flags, allocator_dyn> value(
      allocator_ref<allocator_dyn>(allocator_dyn(
         const_cast<allocator_null&>(raii_str_vec_niche_allocator_null)
      ))
   );
   value.m_core = maybe_str_vec_nullopt<CharT, flags>();
   return value;
}

}  // namespace cat::detail

namespace cat {

template <typename CharT, str_vec_flags flags>
struct default_compact_trait<raii::basic_str_vec<CharT, flags, allocator_dyn>>
    : identity_trait<compact<
         raii::basic_str_vec<CharT, flags, allocator_dyn>,
         detail::raii_str_vec_has_value<CharT, flags>,
         detail::raii_str_vec_nullopt<CharT, flags>>> {};

}  // namespace cat

namespace cat::raii {

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]]
) noexcept -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   return scaredy_alloc<raii::str_vec<Allocator, flags>>(in_place, allocator);
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec(allocator_dyn allocator [[clang::lifetimebound]]) noexcept
   -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec<allocator_dyn, flags>(allocator);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]]
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::zstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::zstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_resized = new_string.resize(0u);

   if (maybe_resized.is_empty()) {
      maybe_new_string = propagate_error(maybe_resized);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(allocator_dyn allocator [[clang::lifetimebound]]) noexcept
   -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec<allocator_dyn, flags>(allocator);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]]
) noexcept -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   return scaredy_alloc<raii::wstr_vec<Allocator, flags>>(in_place, allocator);
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(allocator_dyn allocator [[clang::lifetimebound]]) noexcept
   -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec<allocator_dyn, flags>(allocator);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]]
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wzstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wzstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_resized = new_string.resize(0u);

   if (maybe_resized.is_empty()) {
      maybe_new_string = propagate_error(maybe_resized);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(allocator_dyn allocator [[clang::lifetimebound]]) noexcept
   -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec<allocator_dyn, flags>(allocator);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], str_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   scaredy_alloc<raii::str_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::str_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(string.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append(string);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec(
   allocator_dyn allocator [[clang::lifetimebound]], str_view string
) noexcept -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], str_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::zstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::zstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(string.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append(string);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], str_view string
) noexcept -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], wstr_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(string.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append(string);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], wstr_view string
) noexcept -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], wstr_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wzstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wzstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(string.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append(string);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], wstr_view string
) noexcept -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   return detail::make_raii_str_vec<
      char, container_flags::inline_storage(22u) | flags, Allocator>(
      allocator, first, second, strings...
   );
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout, typename First,
   typename Second, typename... Strings>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec(
   allocator_dyn allocator [[clang::lifetimebound]], First const& first,
   Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec<allocator_dyn, flags>(
      allocator, first, second, strings...
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   return detail::make_raii_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
      Allocator>(allocator, first, second, strings...);
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout, typename First,
   typename Second, typename... Strings>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], First const& first,
   Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec<allocator_dyn, flags>(
      allocator, first, second, strings...
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   return detail::make_raii_str_vec<
      wchar_t, container_flags::inline_storage(22u) | flags, Allocator>(
      allocator, first, second, strings...
   );
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout, typename First,
   typename Second, typename... Strings>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], First const& first,
   Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec<allocator_dyn, flags>(
      allocator, first, second, strings...
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   return detail::make_raii_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
      Allocator>(allocator, first, second, strings...);
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout, typename First,
   typename Second, typename... Strings>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], First const& first,
   Second const& second, Strings const&... strings
) noexcept -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec<allocator_dyn, flags>(
      allocator, first, second, strings...
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   scaredy_alloc<raii::str_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::str_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(values.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append_range(values);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::zstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::zstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(values.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append_range(values);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(values.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append_range(values);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wzstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wzstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(values.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append_range(values);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   scaredy_alloc<raii::str_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::str_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(capacity, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec_reserved<allocator_dyn, flags>(
      allocator, capacity
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::zstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::zstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(capacity, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_resized = new_string.resize(0u);

   if (maybe_resized.is_empty()) {
      maybe_new_string = propagate_error(maybe_resized);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec_reserved<allocator_dyn, flags>(
      allocator, capacity
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(capacity, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec_reserved<allocator_dyn, flags>(
      allocator, capacity
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   scaredy_alloc<raii::wzstr_vec<Allocator, flags>> maybe_new_string(
      in_place, allocator
   );
   raii::wzstr_vec<Allocator, flags>& new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      max(capacity, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_resized = new_string.resize(0u);

   if (maybe_resized.is_empty()) {
      maybe_new_string = propagate_error(maybe_resized);
      return maybe_new_string;
   }

   return maybe_new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec_reserved<allocator_dyn, flags>(
      allocator, capacity
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   char value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   raii::str_vec<Allocator, flags> new_string =
      $prop((raii::make_str_vec_reserved<Allocator, flags>(allocator, count)));
   for (idx i = 0u; i < count; ++i) {
      $prop(new_string.push_back(value));
   }
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, char value
) noexcept -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   return raii::make_str_vec_filled<allocator_dyn, flags>(
      allocator, count, value
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   char value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   raii::zstr_vec<Allocator, flags> new_string =
      $prop((raii::make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize(count, value));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, char value
) noexcept -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   return raii::make_zstr_vec_filled<allocator_dyn, flags>(
      allocator, count, value
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   wchar_t value
) noexcept -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   raii::wstr_vec<Allocator, flags> new_string =
      $prop((raii::make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   for (idx i = 0u; i < count; ++i) {
      $prop(new_string.push_back(value));
   }
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, wchar_t value
) noexcept -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   return raii::make_wstr_vec_filled<allocator_dyn, flags>(
      allocator, count, value
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   wchar_t value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   raii::wzstr_vec<Allocator, flags> new_string = $prop(
      (raii::make_wzstr_vec_reserved<Allocator, flags>(allocator, count))
   );
   $prop(new_string.resize(count, value));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, wchar_t value
) noexcept -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   return raii::make_wzstr_vec_filled<allocator_dyn, flags>(
      allocator, count, value
   );
}

// TODO: Improve char-type support in random engines.
template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_str_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   raii::str_vec<Allocator, flags> new_string =
      $prop((raii::make_str_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   return raii::make_str_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_str_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::str_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   raii::str_vec<Allocator, flags> new_string =
      $prop((raii::make_str_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator), $fwd(distribution));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::str_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return raii::make_str_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator), $fwd(distribution)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_zstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   raii::zstr_vec<Allocator, flags> new_string =
      $prop((raii::make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   return raii::make_zstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_zstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::zstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   raii::zstr_vec<Allocator, flags> new_string =
      $prop((raii::make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator), $fwd(distribution));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::zstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return raii::make_zstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator), $fwd(distribution)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   raii::wstr_vec<Allocator, flags> new_string =
      $prop((raii::make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   return raii::make_wstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::wstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   raii::wstr_vec<Allocator, flags> new_string =
      $prop((raii::make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator), $fwd(distribution));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::wstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return raii::make_wstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator), $fwd(distribution)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wzstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   raii::wzstr_vec<Allocator, flags> new_string = $prop(
      (raii::make_wzstr_vec_reserved<Allocator, flags>(allocator, count))
   );
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator
) -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   return raii::make_wzstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator)
   );
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wzstr_vec_filled_random(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::wzstr_vec<Allocator, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   raii::wzstr_vec<Allocator, flags> new_string = $prop(
      (raii::make_wzstr_vec_reserved<Allocator, flags>(allocator, count))
   );
   $prop(new_string.resize_uninit(count));
   new_string.fill_random($fwd(generator), $fwd(distribution));
   return new_string;
}

template <
   str_vec_flags flags = vec_flags::pointer_size_layout,
   is_random_generator Generator, typename Distribution>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_filled_random(
   allocator_dyn allocator [[clang::lifetimebound]], idx count,
   Generator&& generator, Distribution&& distribution
) -> scaredy_alloc<raii::wzstr_vec<allocator_dyn, flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return raii::make_wzstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator), $fwd(distribution)
   );
}

}  // namespace cat::raii
