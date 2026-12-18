// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// `cat::basic_str_vec` is a dynamically-sized owning string container backed by
// a `cat::basic_vec` of characters. It is inspired by `std::basic_string`.
//
// As this is a `manual` namespace container, its destructor does not deallocate
// storage. To deallocate storage, call `.free(allocator)` or
// `.cfree(allocator)`.
//
// The `cat::raii::basic_str_vec` deallocates its own memory automatically.
//
// It is parameterized by a character type and `cat::str_vec_flags`, which
// combines `cat::str_flags` with the `cat::vec_flags` of its backing `vec`.
// Those flags may toggle the following features:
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
//     Every `str_vec` alias enables this flag by default.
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
//  `cat::str_vec`, a `basic_str_vec` with 22 inline `char`s.
//  `cat::str_vec_fixed`, a `basic_str_vec` with `fixed_size` flag.
//  `cat::str_vec_small<n>`, a `basic_str_vec` with `n` inline characters.
//  `cat::str_vec_small_fixed<n>`, with `n` inline characters and `fixed_size`.
//  `cat::str_vec_big`, a `basic_str_vec` without inline storage.
//  `cat::str_vec_big_fixed`, a `basic_str_vec` without inline storage and with
//     `fixed_size` flag.
//
// Every alias has a null-terminated variant prefixed `z`, such as
// `cat::zstr_vec`, and variants for other character types, such as
// `cat::u8str_vec`, `cat::u16str_vec`, `cat::u32str_vec`, `cat::wstr_vec`, and
// `cat::wzstr_vec`.
//
// TODO: We should provide a clever-er default value than libc++'s 22. Look at
// `folly::fbstring`.
//
// By default, non small-size optimized `str_vec`s grow from 0 to a capacity of
// 4 characters in their initial allocation. Reallocations grow to double their
// current size from there.

#include <cat/iterable>
#include <cat/vec>

#include "./str_span.hpp"
#include "./str_vec_flags.hpp"

namespace cat {

namespace raii {
template <typename CharT, str_vec_flags flags, is_allocator Allocator>
class basic_str_vec;
}  // namespace raii

inline namespace manual {

template <typename CharT, str_vec_flags flags = vec_flags::pointer_size_layout>
class basic_str_vec;

using str_vec = basic_str_vec<
   char, container_flags::inline_storage(22u) | vec_flags::pointer_size_layout>;
using zstr_vec = basic_str_vec<
   char, str_flags::null_terminated
            | container_flags::inline_storage(22u)
            | vec_flags::pointer_size_layout>;
using u8str_vec = basic_str_vec<
   char8_t,
   container_flags::inline_storage(22u) | vec_flags::pointer_size_layout>;
using zu8str_vec = basic_str_vec<
   char8_t, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | vec_flags::pointer_size_layout>;
using u16str_vec = basic_str_vec<
   char16_t,
   container_flags::inline_storage(22u) | vec_flags::pointer_size_layout>;
using zu16str_vec = basic_str_vec<
   char16_t, str_flags::null_terminated
                | container_flags::inline_storage(22u)
                | vec_flags::pointer_size_layout>;
using u32str_vec = basic_str_vec<
   char32_t,
   container_flags::inline_storage(22u) | vec_flags::pointer_size_layout>;
using zu32str_vec = basic_str_vec<
   char32_t, str_flags::null_terminated
                | container_flags::inline_storage(22u)
                | vec_flags::pointer_size_layout>;
using wstr_vec = basic_str_vec<
   wchar_t,
   container_flags::inline_storage(22u) | vec_flags::pointer_size_layout>;
using wzstr_vec = basic_str_vec<
   wchar_t, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | vec_flags::pointer_size_layout>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_fixed = basic_str_vec<
   char, container_flags::inline_storage(22u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_fixed = basic_str_vec<
   char, str_flags::null_terminated
            | container_flags::inline_storage(22u)
            | vec_flags::fixed_size
            | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_fixed = basic_str_vec<
   char8_t,
   container_flags::inline_storage(22u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_fixed = basic_str_vec<
   char8_t, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | vec_flags::fixed_size
               | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_fixed = basic_str_vec<
   char16_t,
   container_flags::inline_storage(22u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_fixed = basic_str_vec<
   char16_t, str_flags::null_terminated
                | container_flags::inline_storage(22u)
                | vec_flags::fixed_size
                | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_fixed = basic_str_vec<
   char32_t,
   container_flags::inline_storage(22u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_fixed = basic_str_vec<
   char32_t, str_flags::null_terminated
                | container_flags::inline_storage(22u)
                | vec_flags::fixed_size
                | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_fixed = basic_str_vec<
   wchar_t,
   container_flags::inline_storage(22u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_fixed = basic_str_vec<
   wchar_t, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | vec_flags::fixed_size
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_small =
   basic_str_vec<char, container_flags::inline_storage(inline_count) | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_small = basic_str_vec<
   char, str_flags::null_terminated
            | container_flags::inline_storage(inline_count)
            | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_small = basic_str_vec<
   char8_t, container_flags::inline_storage(inline_count) | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_small = basic_str_vec<
   char8_t, str_flags::null_terminated
               | container_flags::inline_storage(inline_count)
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_small = basic_str_vec<
   char16_t, container_flags::inline_storage(inline_count) | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_small = basic_str_vec<
   char16_t, str_flags::null_terminated
                | container_flags::inline_storage(inline_count)
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_small = basic_str_vec<
   char32_t, container_flags::inline_storage(inline_count) | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_small = basic_str_vec<
   char32_t, str_flags::null_terminated
                | container_flags::inline_storage(inline_count)
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_small = basic_str_vec<
   wchar_t, container_flags::inline_storage(inline_count) | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_small = basic_str_vec<
   wchar_t, str_flags::null_terminated
               | container_flags::inline_storage(inline_count)
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_small_fixed = basic_str_vec<
   char, container_flags::inline_storage(inline_count)
            | vec_flags::fixed_size
            | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_small_fixed = basic_str_vec<
   char, str_flags::null_terminated
            | container_flags::inline_storage(inline_count)
            | container_flags::inline_storage(inline_count)
            | vec_flags::fixed_size
            | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_small_fixed = basic_str_vec<
   char8_t, container_flags::inline_storage(inline_count)
               | vec_flags::fixed_size
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_small_fixed = basic_str_vec<
   char8_t, str_flags::null_terminated
               | container_flags::inline_storage(inline_count)
               | container_flags::inline_storage(inline_count)
               | vec_flags::fixed_size
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_small_fixed = basic_str_vec<
   char16_t, container_flags::inline_storage(inline_count)
                | vec_flags::fixed_size
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_small_fixed = basic_str_vec<
   char16_t, str_flags::null_terminated
                | container_flags::inline_storage(inline_count)
                | container_flags::inline_storage(inline_count)
                | vec_flags::fixed_size
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_small_fixed = basic_str_vec<
   char32_t, container_flags::inline_storage(inline_count)
                | vec_flags::fixed_size
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_small_fixed = basic_str_vec<
   char32_t, str_flags::null_terminated
                | container_flags::inline_storage(inline_count)
                | container_flags::inline_storage(inline_count)
                | vec_flags::fixed_size
                | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_small_fixed = basic_str_vec<
   wchar_t, container_flags::inline_storage(inline_count)
               | vec_flags::fixed_size
               | flags>;

template <
   idx inline_count, str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_small_fixed = basic_str_vec<
   wchar_t, str_flags::null_terminated
               | container_flags::inline_storage(inline_count)
               | container_flags::inline_storage(inline_count)
               | vec_flags::fixed_size
               | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_big = basic_str_vec<char, vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_big = basic_str_vec<
   char, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_big =
   basic_str_vec<char8_t, vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_big = basic_str_vec<
   char8_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_big =
   basic_str_vec<char16_t, vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_big = basic_str_vec<
   char16_t,
   str_flags::null_terminated | vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_big =
   basic_str_vec<char32_t, vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_big = basic_str_vec<
   char32_t,
   str_flags::null_terminated | vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_big =
   basic_str_vec<wchar_t, vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_big = basic_str_vec<
   wchar_t, str_flags::null_terminated | vec_flags::initial_growth(4u) | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using str_vec_big_fixed = basic_str_vec<
   char, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zstr_vec_big_fixed = basic_str_vec<
   char, str_flags::null_terminated
            | vec_flags::initial_growth(4u)
            | vec_flags::initial_growth(4u)
            | vec_flags::fixed_size
            | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u8str_vec_big_fixed = basic_str_vec<
   char8_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu8str_vec_big_fixed = basic_str_vec<
   char8_t, str_flags::null_terminated
               | vec_flags::initial_growth(4u)
               | vec_flags::initial_growth(4u)
               | vec_flags::fixed_size
               | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u16str_vec_big_fixed = basic_str_vec<
   char16_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu16str_vec_big_fixed = basic_str_vec<
   char16_t, str_flags::null_terminated
                | vec_flags::initial_growth(4u)
                | vec_flags::initial_growth(4u)
                | vec_flags::fixed_size
                | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using u32str_vec_big_fixed = basic_str_vec<
   char32_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using zu32str_vec_big_fixed = basic_str_vec<
   char32_t, str_flags::null_terminated
                | vec_flags::initial_growth(4u)
                | vec_flags::initial_growth(4u)
                | vec_flags::fixed_size
                | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wstr_vec_big_fixed = basic_str_vec<
   wchar_t, vec_flags::initial_growth(4u) | vec_flags::fixed_size | flags>;

template <str_vec_flags flags = vec_flags::pointer_size_layout>
using wzstr_vec_big_fixed = basic_str_vec<
   wchar_t, str_flags::null_terminated
               | vec_flags::initial_growth(4u)
               | vec_flags::initial_growth(4u)
               | vec_flags::fixed_size
               | flags>;

}  // namespace manual

namespace detail {
template <typename CharT, str_vec_flags flags>
constexpr auto
maybe_str_vec_has_value(basic_str_vec<CharT, flags> const& value) noexcept(
   false
) -> bool;

template <typename CharT, str_vec_flags flags>
constexpr auto
maybe_str_vec_nullopt() noexcept(false) -> basic_str_vec<CharT, flags>;
}  // namespace detail

inline namespace manual {

template <typename CharT, str_vec_flags configuration>
class
   [[clang::preferred_name(str_vec), clang::preferred_name(zstr_vec),
     clang::preferred_name(u8str_vec), clang::preferred_name(zu8str_vec),
     clang::preferred_name(u16str_vec), clang::preferred_name(zu16str_vec),
     clang::preferred_name(u32str_vec), clang::preferred_name(zu32str_vec),
     clang::preferred_name(wstr_vec), clang::preferred_name(wzstr_vec),
     gsl::Owner]]
   basic_str_vec
    : public container_interface<basic_str_vec<CharT, configuration>, CharT>,
      public random_access_stepanov_iterable_interface<CharT> {
 public:
   static constexpr str_vec_flags flags = configuration;

 private:
   static_assert(
      is_same<remove_cvref<CharT>, CharT>,
      "`CharT` must not be cvref-qualified!"
   );

   template <
      typename OtherChar, str_vec_flags other_flags, is_allocator Allocator>
   friend class raii::basic_str_vec;

 public:
   constexpr basic_str_vec() = default;
   constexpr basic_str_vec(basic_str_vec&&) = default;

   constexpr basic_str_vec(basic_str_vec const&) =
      delete ("Implicit copying of `cat::basic_str_vec` is forbidden. Call "
              "`.clone()` or move instead!");

   auto
   operator=(basic_str_vec const&) noexcept -> basic_str_vec& =
      delete ("Implicit copying of `cat::basic_str_vec` is forbidden. Call "
              "`.clone()` or move instead!");

   constexpr auto
   operator=(basic_str_vec&&) -> basic_str_vec& = default;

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
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.size();
      } else {
         return m_core.size() == 0u ? 0u : idx(m_core.size() - 1u);
      }
   }

   [[nodiscard]]
   constexpr auto
   is_null_terminated() const noexcept(!__has_feature(cxx_exceptions)) -> bool {
      if constexpr (flags.str.is_null_terminated) {
         return true;
      } else {
         return size() != 0u && m_core[idx(size() - 1u)] == CharT{'\0'};
      }
   }

   [[nodiscard]]
   constexpr auto
   capacity() const noexcept -> idx {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.capacity();
      } else {
         return m_core.capacity() == 0u ? 0u : idx(m_core.capacity() - 1u);
      }
   }

   [[nodiscard]]
   constexpr auto
   span() noexcept [[clang::lifetimebound]]
   -> basic_str_span<CharT, flags.str> {
      if (m_core.data() == nullptr) {
         return {};
      }
      return {
         m_core.data(),
         size() + static_cast<unsigned>(flags.str.is_null_terminated),
      };
   }

   [[nodiscard]]
   constexpr auto
   span() const noexcept [[clang::lifetimebound]]
   -> basic_str_span<CharT const, flags.str> {
      if (m_core.data() == nullptr) {
         return {};
      }
      return {
         m_core.data(),
         size() + static_cast<unsigned>(flags.str.is_null_terminated),
      };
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

   template <is_allocator Allocator>
   [[clang::reinitializes]]
   constexpr void
   free(allocator_ref<Allocator> allocator) noexcept {
      m_core.free(allocator);
   }

   [[clang::reinitializes, gnu::always_inline, gnu::nodebug]]
   constexpr void
   free(allocator_dyn allocator) noexcept {
      return free<allocator_dyn>(allocator);
   }

   template <is_allocator Allocator>
   [[clang::reinitializes]]
   constexpr void
   cfree(allocator_ref<Allocator> allocator) noexcept {
      m_core.cfree(allocator);
   }

   [[clang::reinitializes, gnu::always_inline, gnu::nodebug]]
   constexpr void
   cfree(allocator_dyn allocator) noexcept {
      return cfree<allocator_dyn>(allocator);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   reserve(allocator_ref<Allocator> allocator, idx minimum_capacity) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> scaredy_alloc<void>
      requires(!flags.vec.is_fixed_size)
   {
      return m_core.reserve(
         allocator,
         minimum_capacity + static_cast<unsigned>(flags.str.is_null_terminated)
      );
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   reserve(allocator_dyn allocator, idx minimum_capacity) noexcept
      -> scaredy_alloc<void>
      requires(!flags.vec.is_fixed_size)
   {
      return reserve<allocator_dyn>(allocator, minimum_capacity);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   resize(allocator_ref<Allocator> allocator, idx new_size) noexcept
      -> scaredy_alloc<void> {
      return resize(allocator, new_size, CharT{'\0'});
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   resize(allocator_dyn allocator, idx new_size) noexcept
      -> scaredy_alloc<void> {
      return resize<allocator_dyn>(allocator, new_size);
   }

   // `.resize()` without initializing new elements.
   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   resize_uninit(allocator_ref<Allocator> allocator, idx new_size) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> scaredy_alloc<void> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.resize_uninit(allocator, new_size);
      } else {
         $prop(m_core.resize_uninit(allocator, new_size + 1u));
         m_core[new_size] = CharT{'\0'};
         return monostate;
      }
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   resize_uninit(allocator_dyn allocator, idx new_size) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> scaredy_alloc<void> {
      return resize_uninit<allocator_dyn>(allocator, new_size);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   resize(
      allocator_ref<Allocator> allocator, idx new_size, CharT value
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_alloc<void> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.resize(allocator, new_size, value);
      } else {
         idx const old_content_size = content_size();
         $prop(m_core.resize(allocator, new_size + 1u, value));
         for (idx i = old_content_size; i < new_size; ++i) {
            m_core[i] = value;
         }
         m_core[new_size] = CharT{'\0'};
         return monostate;
      }
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   resize(allocator_dyn allocator, idx new_size, CharT value) noexcept
      -> scaredy_alloc<void> {
      return resize<allocator_dyn>(allocator, new_size, value);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   shrink_to_fit(allocator_ref<Allocator> allocator) noexcept
      -> scaredy_alloc<void> {
      return m_core.shrink_to_fit(allocator);
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   shrink_to_fit(allocator_dyn allocator) noexcept -> scaredy_alloc<void> {
      return shrink_to_fit<allocator_dyn>(allocator);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   push_back(allocator_ref<Allocator> allocator, CharT value) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> scaredy_alloc<void> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.push_back(allocator, value);
      } else {
         if (m_core.size() == 0u) {
            $prop(m_core.reserve(allocator, 2u));
            $prop(m_core.push_back(allocator, value));
            $prop(m_core.push_back(allocator, CharT{'\0'}));
         } else {
            $prop(m_core.reserve(allocator, m_core.size() + 1u));
            m_core[idx(m_core.size() - 1u)] = value;
            $prop(m_core.push_back(allocator, CharT{'\0'}));
         }
         return monostate;
      }
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   push_back(allocator_dyn allocator, CharT value) noexcept
      -> scaredy_alloc<void> {
      return push_back<allocator_dyn>(allocator, value);
   }

   template <
      is_allocator Allocator, typename First, typename Second,
      typename... Remaining>
   constexpr auto
   push_back(
      allocator_ref<Allocator>, First&&, Second&&, Remaining&&...
   ) noexcept -> scaredy_alloc<void> =
      delete ("`push_back()` is not variadic! Consider either `emplace_back()` "
              "to construct an element or `append_range()` to "
              "append a range.");

   template <typename First, typename Second, typename... Remaining>
   constexpr auto
   push_back(allocator_dyn, First&&, Second&&, Remaining&&...) noexcept
      -> scaredy_alloc<void> = delete (
         "`push_back()` is not variadic! Consider either `emplace_back()` "
         "to construct an element or `append_range()` to "
         "append a range."
      );

   [[nodiscard]]
   constexpr auto
   pop_back() noexcept(!__has_feature(cxx_exceptions)) -> maybe<CharT> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.pop_back();
      } else {
         idx const current_content_size = content_size();
         if (current_content_size == 0u) {
            return nullopt;
         }
         CharT const result = m_core[idx(current_content_size - 1u)];
         this->erase_raw(idx(current_content_size - 1u), current_content_size);
         return result;
      }
   }

   [[clang::reinitializes]]
   constexpr void
   clear() noexcept {
      if constexpr (!flags.str.is_null_terminated) {
         m_core.clear();
      } else {
         if (m_core.size() == 0u) {
            return;
         }

         this->erase_raw(0u, content_size());
      }
   }

   constexpr void
   erase(idx index) noexcept(!__has_feature(cxx_exceptions)) {
      if constexpr (flags.str.is_null_terminated) {
         cat::assert(index < content_size());
      }
      this->erase_raw(index, index + 1u);
   }

   constexpr void
   erase(idx start, idx end) noexcept(!__has_feature(cxx_exceptions)) {
      if constexpr (flags.str.is_null_terminated) {
         cat::assert(end <= content_size());
      }
      this->erase_raw(start, end);
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   append(
      allocator_ref<Allocator> allocator, basic_str_span<CharT const> string
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_alloc<void> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.append_range(allocator, string);
      } else {
         if (string.size() == 0u && m_core.size() != 0u) {
            return monostate;
         }
         idx const old_content_size = content_size();
         $prop(
            m_core.reserve(allocator, old_content_size + string.size() + 1u)
         );
         if (m_core.size() != 0u) {
            auto _ = m_core.pop_back();
         }
         for (CharT value : string) {
            $prop(m_core.push_back(allocator, value));
         }
         $prop(m_core.push_back(allocator, CharT{'\0'}));
         return monostate;
      }
   }

   template <is_allocator Allocator>
   [[nodiscard]]
   constexpr auto
   append(
      allocator_ref<Allocator> allocator,
      basic_str_span<CharT const, str_flags::null_terminated> string
   ) noexcept -> scaredy_alloc<void> {
      return append(allocator, basic_str_span<CharT const>(string));
   }

   template <is_allocator Allocator, typename OtherChar, idx extent>
      requires(encoding_compatible_char<CharT, OtherChar>)
   [[nodiscard]]
   constexpr auto
   append(
      allocator_ref<Allocator> allocator, OtherChar const (&string)[extent]
   ) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_alloc<void> {
      basic_str_inplace<CharT, idx(extent - 1u)> converted;
      // `converted` holds exactly `string`, so this cannot fail.
      auto _ = converted.append(string);
      return append(allocator, basic_str_span<CharT const>(converted));
   }

   template <is_allocator Allocator, typename OtherChar, idx extent>
      requires(is_string_char<OtherChar>
               && !encoding_compatible_char<CharT, OtherChar>)
   constexpr auto
   append(allocator_ref<Allocator>, OtherChar const (&)[extent]) noexcept
      -> scaredy_alloc<void> =
         delete ("Cannot copy between different character "
                 "encodings! Transcode the string first.");

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   append(allocator_dyn allocator, basic_str_span<CharT const> string) noexcept
      -> scaredy_alloc<void> {
      return append<allocator_dyn>(allocator, string);
   }

   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   append(
      allocator_dyn allocator,
      basic_str_span<CharT const, str_flags::null_terminated> string
   ) noexcept -> scaredy_alloc<void> {
      return append<allocator_dyn>(allocator, string);
   }

   template <typename OtherChar, idx extent>
      requires(encoding_compatible_char<CharT, OtherChar>)
   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   append(allocator_dyn allocator, OtherChar const (&string)[extent]) noexcept
      -> scaredy_alloc<void> {
      return append<allocator_dyn>(allocator, string);
   }

   template <typename OtherChar, idx extent>
      requires(is_string_char<OtherChar>
               && !encoding_compatible_char<CharT, OtherChar>)
   constexpr auto
   append(allocator_dyn, OtherChar const (&)[extent]) -> scaredy_alloc<void> =
      delete ("Cannot copy between different character "
              "encodings! Transcode the string first.");

   // Append every element of `range`.
   template <is_allocator Allocator, is_iterable Iterable>
   [[nodiscard]]
   constexpr auto
   append_range(allocator_ref<Allocator> allocator, Iterable&& range)
      -> scaredy_alloc<void> {
      if constexpr (!flags.str.is_null_terminated) {
         return m_core.append_range(allocator, $fwd(range));
      } else {
         if (m_core.size() == 0u) {
            $prop(m_core.push_back(allocator, CharT{'\0'}));
         }

         return m_core.insert_range(allocator, content_size(), $fwd(range));
      }
   }

   // Append every element of `range`.
   template <is_iterable Iterable>
   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   append_range(allocator_dyn allocator, Iterable&& range)
      -> scaredy_alloc<void> {
      return append_range<allocator_dyn>(allocator, $fwd(range));
   }

   // Insert every element of `range` before `position`.
   template <is_allocator Allocator, is_iterable Iterable>
   [[nodiscard]]
   constexpr auto
   insert_range(
      allocator_ref<Allocator> allocator, idx position, Iterable&& range
   ) noexcept(false) -> scaredy_alloc<void> {
      if constexpr (flags.str.is_null_terminated) {
         cat::assert(position <= content_size());
      }

      if constexpr (flags.str.is_null_terminated) {
         if (m_core.size() == 0u) {
            $prop(m_core.push_back(allocator, CharT{'\0'}));
         }
      }

      return m_core.insert_range(allocator, position, $fwd(range));
   }

   // Insert every element of `range` before `position`.
   template <is_iterable Iterable>
   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   insert_range(allocator_dyn allocator, idx position, Iterable&& range)
      -> scaredy_alloc<void> {
      return insert_range<allocator_dyn>(allocator, position, $fwd(range));
   }

   // Replace `[first, last)` with every element of `range`.
   template <is_allocator Allocator, is_iterable Iterable>
   [[nodiscard]]
   constexpr auto
   replace_with_range(
      allocator_ref<Allocator> allocator, idx first, idx last, Iterable&& range
   ) noexcept(false) -> scaredy_alloc<void> {
      if constexpr (flags.str.is_null_terminated) {
         cat::assert(first <= last);
         cat::assert(last <= content_size());
         if (m_core.size() == 0u) {
            $prop(m_core.push_back(allocator, CharT{'\0'}));
         }
      }

      return m_core.replace_with_range(allocator, first, last, $fwd(range));
   }

   // Replace `[first, last)` with every element of `range`.
   template <is_iterable Iterable>
   [[nodiscard, gnu::always_inline, gnu::nodebug]]
   constexpr auto
   replace_with_range(
      allocator_dyn allocator, idx first, idx last, Iterable&& range
   ) -> scaredy_alloc<void> {
      return replace_with_range<allocator_dyn>(
         allocator, first, last, $fwd(range)
      );
   }

   template <is_allocator NewAllocator>
   [[nodiscard]]
   constexpr auto
   clone(
      allocator_ref<NewAllocator> allocator [[clang::lifetimebound]]
   ) const& noexcept(!__has_feature(cxx_exceptions))
      -> scaredy_alloc<basic_str_vec> {
      scaredy_alloc<basic_str_vec> maybe_new_string(in_place);
      basic_str_vec& new_string = maybe_new_string.value();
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
   clone(allocator_dyn allocator [[clang::lifetimebound]]) const& noexcept
      -> scaredy_alloc<basic_str_vec> {
      return clone<allocator_dyn>(allocator);
   }

   [[nodiscard]]
   static constexpr auto
   max_size() noexcept -> idx {
      return cat::basic_vec<CharT, flags.vec>::max_size()
             - static_cast<unsigned>(flags.str.is_null_terminated);
   }

 private:
   [[nodiscard]]
   constexpr auto
   content_size() const noexcept -> idx {
      return size();
   }

   constexpr void
   erase_raw(idx start, idx end) noexcept(!__has_feature(cxx_exceptions)) {
      cat::assert(start <= end);
      cat::assert(end <= m_core.size());
      auto const count = end - start;
      if (count == 0u) {
         return;
      }

      for (idx i = end; i < m_core.size(); ++i) {
         m_core[idx(i - count)] = m_core[i];
      }
      for (idx i = 0u; i < count; ++i) {
         auto _ = m_core.pop_back();
      }
   }

   template <typename OtherCharT, str_vec_flags other_flags>
   friend constexpr auto
   detail::maybe_str_vec_has_value(
      basic_str_vec<OtherCharT, other_flags> const&
   ) -> bool;

   template <typename OtherCharT, str_vec_flags other_flags>
   friend constexpr auto
   detail::maybe_str_vec_nullopt() -> basic_str_vec<OtherCharT, other_flags>;

   cat::basic_vec<CharT, flags.vec> m_core;
};

}  // namespace manual

template <typename T, typename CharT>
struct formatter;

// Implementing this here is a circular dependency. The implementation can be
// found in <cat/string/implementations/format_str_vec.tpp>.
template <typename CharT, str_vec_flags flags>
   requires(is_char_utf8_interconvertible<CharT>)
struct formatter<basic_str_vec<CharT, flags>, char>;

namespace detail {
template <typename CharT, str_vec_flags flags>
constexpr auto
maybe_str_vec_has_value(basic_str_vec<CharT, flags> const& value) -> bool {
   return maybe_vec_has_value(value.m_core);
}

template <typename CharT, str_vec_flags flags>
constexpr auto
maybe_str_vec_nullopt() -> basic_str_vec<CharT, flags> {
   basic_str_vec<CharT, flags> value;
   value.m_core = maybe_vec_nullopt<CharT, flags.vec>();
   return value;
}

template <
   typename CharT, str_vec_flags flags, is_allocator Allocator, typename First,
   typename... Rest>
constexpr auto
append_str_vec_parts(
   basic_str_vec<CharT, flags>& string, allocator_ref<Allocator> allocator,
   First const& first, Rest const&... rest
) noexcept(!__has_feature(cxx_exceptions)) -> scaredy_alloc<void> {
   basic_str_span<CharT const> const view = basic_str_span(first);
   $prop(string.append(allocator, view));
   if constexpr (sizeof...(Rest) == 0u) {
      return monostate;
   } else {
      return append_str_vec_parts(string, allocator, rest...);
   }
}

template <
   typename CharT, str_vec_flags flags, is_allocator Allocator,
   typename... Strings>
[[nodiscard]]
constexpr auto
make_basic_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   Strings const&... strings
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<basic_str_vec<CharT, flags>> {
   scaredy_alloc<basic_str_vec<CharT, flags>> maybe_new_string(in_place);
   basic_str_vec<CharT, flags>& new_string = maybe_new_string.value();
   idx content_size = 0u;
   ((content_size +=
     basic_str_span<CharT const>(basic_str_span(strings)).size()),
    ...);
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      allocator, max(content_size, new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended =
      append_str_vec_parts(new_string, allocator, strings...);

   if (maybe_appended.is_empty()) {
      maybe_new_string = propagate_error(maybe_appended);
      return maybe_new_string;
   }

   return maybe_new_string;
}

}  // namespace detail

template <typename CharT, str_vec_flags flags>
struct default_compact_trait<basic_str_vec<CharT, flags>>
    : identity_trait<compact<
         basic_str_vec<CharT, flags>,
         detail::maybe_str_vec_has_value<CharT, flags>,
         detail::maybe_str_vec_nullopt<CharT, flags>>> {};

inline namespace manual {

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], str_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>>
      maybe_new_string(in_place);
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>&
      new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      allocator, max(string.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended = new_string.append(allocator, string);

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
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return make_str_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], str_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(string.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append(allocator, string));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], str_view string
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return make_zstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], wstr_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(string.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append(allocator, string));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], wstr_view string
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return make_wstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], wstr_view string
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(string.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append(allocator, string));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]], wstr_view string
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return make_wzstr_vec<allocator_dyn, flags>(allocator, string);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return detail::make_basic_str_vec<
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
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return detail::make_basic_str_vec<
      char, container_flags::inline_storage(22u) | flags, allocator_dyn>(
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
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return detail::make_basic_str_vec<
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
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return detail::make_basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
      allocator_dyn>(allocator, first, second, strings...);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout,
   typename First, typename Second, typename... Strings>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   First const& first, Second const& second, Strings const&... strings
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return detail::make_basic_str_vec<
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
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return detail::make_basic_str_vec<
      wchar_t, container_flags::inline_storage(22u) | flags, allocator_dyn>(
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
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return detail::make_basic_str_vec<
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
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return detail::make_basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags,
      allocator_dyn>(allocator, first, second, strings...);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>>
      maybe_new_string(in_place);
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>&
      new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      allocator, max(values.size(), new_string.flags.vec.initial_growth_count)
   );

   if (maybe_reserved.is_empty()) {
      maybe_new_string = propagate_error(maybe_reserved);
      return maybe_new_string;
   }

   scaredy_alloc<void> maybe_appended =
      new_string.append_range(allocator, values);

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
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return make_str_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(values.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append_range(allocator, values));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<char> values
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return make_zstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(values.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append_range(allocator, values));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return make_wstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(values.size(), new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.append_range(allocator, values));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec(
   allocator_dyn allocator [[clang::lifetimebound]],
   initializer_list<wchar_t> values
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return make_wzstr_vec<allocator_dyn, flags>(allocator, values);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>>
      maybe_new_string(in_place);
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>&
      new_string = maybe_new_string.value();
   scaredy_alloc<void> maybe_reserved = new_string.reserve(
      allocator, max(capacity, new_string.flags.vec.initial_growth_count)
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
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return make_str_vec_reserved<allocator_dyn, flags>(allocator, capacity);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(capacity, new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.resize(allocator, 0u));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return make_zstr_vec_reserved<allocator_dyn, flags>(allocator, capacity);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(capacity, new_string.flags.vec.initial_growth_count)
   ));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return make_wstr_vec_reserved<allocator_dyn, flags>(allocator, capacity);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec_reserved(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx capacity
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string;
   $prop(new_string.reserve(
      allocator, max(capacity, new_string.flags.vec.initial_growth_count)
   ));
   $prop(new_string.resize(allocator, 0u));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_reserved(
   allocator_dyn allocator [[clang::lifetimebound]], idx capacity
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return make_wzstr_vec_reserved<allocator_dyn, flags>(allocator, capacity);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_str_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   char value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_str_vec_reserved<Allocator, flags>(allocator, count)));
   for (idx i = 0u; i < count; ++i) {
      $prop(new_string.push_back(allocator, value));
   }
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_str_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, char value
) noexcept
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   return make_str_vec_filled<allocator_dyn, flags>(allocator, count, value);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_zstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   char value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize(allocator, count, value));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_zstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, char value
) noexcept
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   return make_zstr_vec_filled<allocator_dyn, flags>(allocator, count, value);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   wchar_t value
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   for (idx i = 0u; i < count; ++i) {
      $prop(new_string.push_back(allocator, value));
   }
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, wchar_t value
) noexcept
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   return make_wstr_vec_filled<allocator_dyn, flags>(allocator, count, value);
}

template <
   is_allocator Allocator, str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard]]
constexpr auto
make_wzstr_vec_filled(
   allocator_ref<Allocator> allocator [[clang::lifetimebound]], idx count,
   wchar_t value
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wzstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize(allocator, count, value));
   return new_string;
}

template <str_vec_flags flags = vec_flags::pointer_size_layout>
[[nodiscard, gnu::always_inline, gnu::nodebug]]
constexpr auto
make_wzstr_vec_filled(
   allocator_dyn allocator [[clang::lifetimebound]], idx count, wchar_t value
) noexcept
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   return make_wzstr_vec_filled<allocator_dyn, flags>(allocator, count, value);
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
)
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_str_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   return make_str_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   basic_str_vec<char, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_str_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<
      basic_str_vec<char, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return make_str_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   return make_zstr_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   basic_str_vec<
      char,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_zstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<basic_str_vec<
      char, str_flags::null_terminated
               | container_flags::inline_storage(22u)
               | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return make_zstr_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   return make_wstr_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<
      basic_str_vec<wchar_t, container_flags::inline_storage(22u) | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return make_wstr_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wzstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   return make_wzstr_vec_filled_random<allocator_dyn, flags>(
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
)
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   basic_str_vec<
      wchar_t,
      str_flags::null_terminated | container_flags::inline_storage(22u) | flags>
      new_string =
         $prop((make_wzstr_vec_reserved<Allocator, flags>(allocator, count)));
   $prop(new_string.resize_uninit(allocator, count));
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
)
   -> scaredy_alloc<basic_str_vec<
      wchar_t, str_flags::null_terminated
                  | container_flags::inline_storage(22u)
                  | flags>> {
   static_assert(!flags.vec.is_fixed_size);
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   return make_wzstr_vec_filled_random<allocator_dyn, flags>(
      allocator, count, $fwd(generator), $fwd(distribution)
   );
}

}  // namespace manual

}  // namespace cat
