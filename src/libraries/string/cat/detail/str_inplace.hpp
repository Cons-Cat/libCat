// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// `cat::basic_str_inplace` is a fixed-capacity owning string container that
// stores its characters inline. It is a string analogue to `cat::vec_inplace`
// and closely mirrors the API of both `cat::vec_inplace` and `cat::strvec`.
// Upon construction, the `str_inplace` is empty.
//
// It is parameterized by a character type, its inline capacity, and
// `cat::str_vec_flags`. The `fixed_size` flag makes the string a fixed size
// upon construction with no separate capacity.
//
// Convenience type aliases are provided for these configurations:
//
//  `cat::str_inplace<n>`, a `basic_str_inplace` of up to `n` `char`s.
//
//  `cat::zstr_inplace<n>`, a null-terminated `basic_str_inplace` of up to `n`
//  `char`s.
//
//  `cat::u8str_inplace<n>` / `zu8str_inplace<n>`, likewise for `char8_t`.
//  `cat::u16str_inplace<n>` / `zu16str_inplace<n>`, likewise for `char16_t`.
//  `cat::u32str_inplace<n>` / `zu32str_inplace<n>`, likewise for `char32_t`.
//
//  `cat::wstr_inplace<n>`, a `basic_str_inplace` of up to `n` `wchar_t`s.
//
//  `cat::wzstr_inplace<n>`, a null-terminated `basic_str_inplace` of up to `n`
//  `wchar_t`s .
//
//  `cat::str_inplace_fixed<n>`, a `str_inplace` of exactly `n` `char`s.
//
//  `cat::zstr_inplace_fixed<n>`, a `zstr_inplace` of exactly `n` `char`s.
//
//  Fixed variants exist for `u8` / `u16` / `u32` / `w` as well.
//
// This class is non-structural, so it cannot be used as a non-type template
// parameter unlike `cat::str_literal`.

#include <cat/detail/str_vec_flags.hpp>

#include <cat/math>
#include <cat/maybe>
#include <cat/memory>
#include <cat/span>
#include <cat/utility>

namespace cat {

namespace detail {
template <bool tracks_size>
struct str_inplace_size;

template <>
struct str_inplace_size<true> {
   idx m_size = 0u;
};

template <>
struct str_inplace_size<false> {};
}  // namespace detail

template <typename CharT, idx inline_capacity, str_vec_flags flags = {}>
class basic_str_inplace;

template <idx inline_capacity, str_vec_flags flags = {}>
using str_inplace = basic_str_inplace<char, inline_capacity, flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zstr_inplace =
   basic_str_inplace<char, inline_capacity, str_flags::null_terminated | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u8str_inplace = basic_str_inplace<char8_t, inline_capacity, flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu8str_inplace = basic_str_inplace<
   char8_t, inline_capacity, str_flags::null_terminated | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u16str_inplace = basic_str_inplace<char16_t, inline_capacity, flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu16str_inplace = basic_str_inplace<
   char16_t, inline_capacity, str_flags::null_terminated | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u32str_inplace = basic_str_inplace<char32_t, inline_capacity, flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu32str_inplace = basic_str_inplace<
   char32_t, inline_capacity, str_flags::null_terminated | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using wstr_inplace = basic_str_inplace<wchar_t, inline_capacity, flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using wzstr_inplace = basic_str_inplace<
   wchar_t, inline_capacity, str_flags::null_terminated | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using str_inplace_fixed =
   basic_str_inplace<char, inline_capacity, vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zstr_inplace_fixed = basic_str_inplace<
   char, inline_capacity,
   str_flags::null_terminated | vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u8str_inplace_fixed =
   basic_str_inplace<char8_t, inline_capacity, vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu8str_inplace_fixed = basic_str_inplace<
   char8_t, inline_capacity,
   str_flags::null_terminated | vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u16str_inplace_fixed =
   basic_str_inplace<char16_t, inline_capacity, vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu16str_inplace_fixed = basic_str_inplace<
   char16_t, inline_capacity,
   str_flags::null_terminated | vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using u32str_inplace_fixed =
   basic_str_inplace<char32_t, inline_capacity, vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using zu32str_inplace_fixed = basic_str_inplace<
   char32_t, inline_capacity,
   str_flags::null_terminated | vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using wstr_inplace_fixed =
   basic_str_inplace<wchar_t, inline_capacity, vec_flags::fixed_size | flags>;

template <idx inline_capacity, str_vec_flags flags = {}>
using wzstr_inplace_fixed = basic_str_inplace<
   wchar_t, inline_capacity,
   str_flags::null_terminated | vec_flags::fixed_size | flags>;

template <typename CharT, idx inline_capacity, str_vec_flags flags>
class
   [[clang::trivial_abi,
     clang::preferred_name(str_inplace<inline_capacity, flags>),
     clang::preferred_name(zstr_inplace<inline_capacity, flags>),
     clang::preferred_name(u8str_inplace<inline_capacity, flags>),
     clang::preferred_name(zu8str_inplace<inline_capacity, flags>),
     clang::preferred_name(u16str_inplace<inline_capacity, flags>),
     clang::preferred_name(zu16str_inplace<inline_capacity, flags>),
     clang::preferred_name(u32str_inplace<inline_capacity, flags>),
     clang::preferred_name(zu32str_inplace<inline_capacity, flags>),
     clang::preferred_name(wstr_inplace<inline_capacity, flags>),
     clang::preferred_name(wzstr_inplace<inline_capacity, flags>), gsl::Owner]]
   basic_str_inplace
    : public container_interface<
         basic_str_inplace<CharT, inline_capacity, flags>, CharT>,
      public random_access_stepanov_iterable_interface<CharT>,
      private detail::str_inplace_size<!flags.vec.is_fixed_size> {
   static_assert(
      is_same<remove_cvref<CharT>, CharT>,
      "`CharT` must not be cvref-qualified!"
   );
   static constexpr str_vec_flags concatenation_flags =
      flags.str.is_null_terminated
         ? str_vec_flags(str_flags::null_terminated) | vec_flags{}
         : str_flags{};

 public:
   constexpr basic_str_inplace() noexcept {
      write_terminator();
   }

   constexpr basic_str_inplace(basic_str_inplace const& string) = default;

   template <idx other_capacity, str_vec_flags other_flags>
      requires(!flags.vec.is_fixed_size && other_capacity <= inline_capacity)
   constexpr auto
   operator=(
      basic_str_inplace<CharT, other_capacity, other_flags> const& other
   ) noexcept -> basic_str_inplace& {
      this->m_size = other.size();
      for (idx index; index < other.size(); ++index) {
         m_data[index] = other[index];
      }
      write_terminator();
      return *this;
   }

   // Construct from a string literal.
   template <idx extent>
      requires(
         flags.vec.is_fixed_size ? extent == inline_capacity + 1u
                                 : extent <= inline_capacity + 1u
      )
   consteval basic_str_inplace(CharT const (&string)[extent]) noexcept {
      [[assume(string[extent.raw - 1u] == CharT{'\0'})]];
      idx const content_size = idx(extent - 1u);
      if constexpr (!flags.vec.is_fixed_size) {
         this->m_size = content_size;
      }
      for (idx index; index < content_size; ++index) {
         m_data[index] = string[index];
      }
      write_terminator();
   }

   template <typename OtherChar, idx extent>
      requires(
         !is_same<CharT, OtherChar>
         && encoding_compatible_char<CharT, OtherChar>
         && (flags.vec.is_fixed_size ? extent == inline_capacity + 1u : extent <= inline_capacity + 1u)
      )
   consteval basic_str_inplace(OtherChar const (&string)[extent]) noexcept {
      [[assume(string[extent.raw - 1u] == OtherChar{'\0'})]];
      idx const content_size = idx(extent - 1u);

      if constexpr (!flags.vec.is_fixed_size) {
         this->m_size = content_size;
      }

      for (idx index; index < content_size; ++index) {
         m_data[index] = string[index];
      }

      write_terminator();
   }

   // TODO: We probably can SIMD copy and transcode these here.
   template <typename OtherChar, idx extent>
      requires(is_string_char<OtherChar>
               && !encoding_compatible_char<CharT, OtherChar>)
   consteval basic_str_inplace(OtherChar const (&)[extent]) =
      delete ("Cannot copy between different character encodings! Transcode "
              "the string first.");

   template <idx other_capacity, str_vec_flags other_flags>
   [[nodiscard]]
   constexpr auto
   operator<=>(
      basic_str_inplace<CharT, other_capacity, other_flags> const& other
   ) const noexcept {
      return span<CharT const>(data(), size())
             <=> span<CharT const>(other.data(), other.size());
   }

   [[nodiscard]]
   constexpr auto
   operator==(basic_str_span<CharT const, str_flags{}> other) const noexcept
      -> bool {
      return compare_strings(
         basic_str_span<CharT const, str_flags{}>(*this), other
      );
   }

   [[nodiscard]]
   constexpr auto
   operator!=(basic_str_span<CharT const, str_flags{}> other) const noexcept
      -> bool {
      return !(*this == other);
   }

   template <idx extent>
   [[nodiscard]]
   constexpr auto
   operator==(CharT const (&other)[extent]) const noexcept -> bool {
      return *this
             == basic_str_span<CharT const, str_flags{}>(other, extent - 1u);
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
   operator==(
      CharT const (&left)[extent], basic_str_inplace const& right
   ) noexcept -> bool {
      return right == left;
   }

   template <idx extent>
   [[nodiscard]]
   friend constexpr auto
   operator!=(
      CharT const (&left)[extent], basic_str_inplace const& right
   ) noexcept -> bool {
      return !(right == left);
   }

   constexpr auto
   operator==(CharT const other) const noexcept -> bool
      requires(inline_capacity == 1u)
   {
      return size() == 1u && m_data[0] == other;
   }

   constexpr void
   swap(basic_str_inplace& other) noexcept {
      for (idx index; index < inline_capacity + flags.str.is_null_terminated;
           ++index) {
         cat::swap(m_data[index], other.m_data[index]);
      }
      if constexpr (!flags.vec.is_fixed_size) {
         cat::swap(this->m_size, other.m_size);
      }
   }

   [[gnu::returns_nonnull]]
   constexpr auto
   data() noexcept [[clang::lifetimebound]] -> CharT* _Nonnull {
      return m_data;
   }

   [[nodiscard, gnu::returns_nonnull]]
   constexpr auto
   data() const noexcept [[clang::lifetimebound]] -> CharT const* _Nonnull {
      return m_data;
   }

   [[nodiscard]]
   constexpr auto
   size() const noexcept -> idx {
      if constexpr (flags.vec.is_fixed_size) {
         return inline_capacity;
      } else {
         return this->m_size;
      }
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
      basic_str_span<CharT const, str_flags{}> needle, idx from_position = 0u
   ) const noexcept(!__has_feature(cxx_exceptions)) -> maybe<idx> {
      return basic_str_span(*this).find(needle, from_position);
   }

   [[nodiscard]]
   static constexpr auto
   capacity() noexcept -> idx {
      return inline_capacity;
   }

   [[nodiscard]]
   static constexpr auto
   max_size() noexcept -> idx {
      return inline_capacity;
   }

   [[nodiscard]]
   constexpr auto
   is_null_terminated() const noexcept -> bool {
      if constexpr (flags.str.is_null_terminated) {
         return true;
      } else if (size() == 0u) {
         return false;
      } else {
         return m_data[size() - 1u] == CharT{'\0'};
      }
   }

   [[nodiscard]]
   constexpr auto
   c_str() const noexcept [[clang::lifetimebound]]
   -> CharT const* _Nonnull requires(flags.str.is_null_terminated) {
                               return m_data;
                            }

   [[nodiscard]] constexpr auto reserve(idx minimum_capacity) const
      -> maybe<void> {
      if (minimum_capacity > inline_capacity) {
         return nullopt;
      }
      return monostate;
   }

   [[nodiscard]]
   constexpr auto
   resize(idx new_size, CharT value = CharT{'\0'}) noexcept -> maybe<void>
      requires(!flags.vec.is_fixed_size)
   {
      if (new_size > inline_capacity) {
         return nullopt;
      }

      for (idx index = size(); index < new_size; ++index) {
         m_data[index] = value;
      }

      this->m_size = new_size;
      write_terminator();
      return monostate;
   }

   // `.resize()` without initializing new elements.
   [[nodiscard]]
   constexpr auto
   resize_uninit(idx new_size) noexcept -> maybe<void>
      requires(!flags.vec.is_fixed_size)
   {
      if (new_size > inline_capacity) {
         return nullopt;
      }

      this->m_size = new_size;
      write_terminator();
      return monostate;
   }

   [[nodiscard]]
   constexpr auto
   push_back(CharT value) noexcept(!__has_feature(cxx_exceptions))
      [[clang::lifetimebound]] -> maybe<CharT&>
      requires(!flags.vec.is_fixed_size)
   {
      if (size() == inline_capacity) {
         return nullopt;
      }
      return unchecked_push_back(value);
   }

   constexpr auto
   unchecked_push_back(CharT value) noexcept(!__has_feature(cxx_exceptions))
      [[clang::lifetimebound]] -> CharT&
      requires(!flags.vec.is_fixed_size)
   {
      cat::assert(size() < inline_capacity);
      CharT& result = m_data[this->m_size];
      result = value;
      ++this->m_size;
      write_terminator();
      return result;
   }

   template <idx extent>
   [[nodiscard]]
   constexpr auto
   append(CharT const (&string)[extent]) noexcept -> maybe<void>
      requires(!flags.vec.is_fixed_size)
   {
      idx const count = idx(extent - 1u);
      if (count > inline_capacity - size()) {
         return nullopt;
      }
      for (idx index; index < count; ++index) {
         m_data[this->m_size + index] = string[index];
      }
      this->m_size += count;
      write_terminator();
      return monostate;
   }

   template <typename OtherChar, idx extent>
      requires(
         !flags.vec.is_fixed_size && !is_same<CharT, OtherChar>
         && encoding_compatible_char<CharT, OtherChar>
      )
   [[nodiscard]]
   constexpr auto
   append(OtherChar const (&string)[extent]) noexcept -> maybe<void> {
      idx const count = idx(extent - 1u);
      if (count > inline_capacity - size()) {
         return nullopt;
      }
      for (idx index; index < count; ++index) {
         m_data[this->m_size + index] = string[index];
      }
      this->m_size += count;
      write_terminator();
      return monostate;
   }

   // TODO: We probably can SIMD copy and transcode these here.
   template <typename OtherChar, idx extent>
      requires(is_string_char<OtherChar>
               && !encoding_compatible_char<CharT, OtherChar>)
   constexpr auto
   append(OtherChar const (&)[extent])
      -> maybe<void> = delete ("Cannot copy between different character "
                               "encodings! Transcode the string first.");

   template <typename Range>
      requires(has_size<Range> && !flags.vec.is_fixed_size)
   [[nodiscard]]
   constexpr auto
   append_range(Range&& range) -> maybe<void> {
      idx const count = range.size();
      if (count > inline_capacity - size()) {
         return nullopt;
      }
      for (auto&& value : range) {
         unchecked_push_back($fwd(value));
      }
      return monostate;
   }

   [[nodiscard]]
   constexpr auto
   pop_back() noexcept -> maybe<CharT>
      requires(!flags.vec.is_fixed_size)
   {
      if (this->is_empty()) {
         return nullopt;
      }
      this->m_size = idx(this->m_size - 1u);
      CharT const result = m_data[this->m_size];
      write_terminator();
      return result;
   }

   constexpr void
   clear() noexcept
      requires(!flags.vec.is_fixed_size)
   {
      this->m_size = 0u;
      write_terminator();
   }

   constexpr void
   erase(idx index) noexcept(!__has_feature(cxx_exceptions))
      requires(!flags.vec.is_fixed_size)
   {
      cat::assert(index < size());
      for (idx source = index + 1u; source < size(); ++source) {
         m_data[idx(source - 1u)] = m_data[source];
      }
      this->m_size = idx(this->m_size - 1u);
      write_terminator();
   }

   constexpr void
   erase(idx first, idx last) noexcept(!__has_feature(cxx_exceptions))
      requires(!flags.vec.is_fixed_size)
   {
      cat::assert(first <= last);
      cat::assert(last <= size());
      idx const count = idx(last - first);
      for (idx source = last; source < size(); ++source) {
         m_data[idx(source - count)] = m_data[source];
      }
      this->m_size = idx(this->m_size - count);
      write_terminator();
   }

   template <idx other_capacity, str_vec_flags other_flags>
      requires(
         other_flags.str.is_null_terminated == flags.str.is_null_terminated
      )
   friend constexpr auto
   operator+(
      basic_str_inplace const& self,
      basic_str_inplace<CharT, other_capacity, other_flags> const& other_string
   ) noexcept(!__has_feature(cxx_exceptions))
      -> basic_str_inplace<
         CharT, inline_capacity + other_capacity, concatenation_flags> {
      basic_str_inplace<
         CharT, inline_capacity + other_capacity, concatenation_flags>
         new_string;
      for (idx i; i < self.size(); ++i) {
         new_string.unchecked_push_back(self.m_data[i]);
      }
      for (idx i; i < other_string.size(); ++i) {
         new_string.unchecked_push_back(other_string[i]);
      }
      return new_string;
   }

   template <idx other_length>
   friend constexpr auto
   operator+(
      basic_str_inplace const& self, CharT const (&other_string)[other_length]
   ) noexcept {
      [[assume(other_string[other_length.raw - 1u] == '\0')]];
      return self
             + basic_str_inplace<
                CharT, idx(other_length - 1u), concatenation_flags>{
                other_string,
             };
   }

   template <idx other_length>
   friend constexpr auto
   operator+(
      CharT const (&other_string)[other_length], basic_str_inplace const& self
   ) noexcept {
      [[assume(other_string[other_length.raw - 1u] == '\0')]];
      return basic_str_inplace<
                CharT, idx(other_length - 1u), concatenation_flags>{
                other_string,
             }
             + self;
   }

   friend constexpr auto
   operator+(basic_str_inplace const& self, CharT value)
      -> basic_str_inplace<CharT, inline_capacity + 1u, concatenation_flags> {
      basic_str_inplace<CharT, inline_capacity + 1u, concatenation_flags>
         result;
      for (idx index; index < self.size(); ++index) {
         result.unchecked_push_back(self[index]);
      }
      result.unchecked_push_back(value);
      return result;
   }

   friend constexpr auto
   operator+(CharT value, basic_str_inplace const& self)
      -> basic_str_inplace<CharT, inline_capacity + 1u, concatenation_flags> {
      basic_str_inplace<CharT, inline_capacity + 1u, concatenation_flags>
         result;
      result.unchecked_push_back(value);
      for (idx index; index < self.size(); ++index) {
         result.unchecked_push_back(self[index]);
      }
      return result;
   }

 private:
   constexpr void
   write_terminator() noexcept {
      if constexpr (flags.str.is_null_terminated) {
         m_data[size()] = CharT{'\0'};
      }
   }

   static constexpr __SIZE_TYPE__ storage_size =
      inline_capacity + flags.str.is_null_terminated == 0u
         ? 1u
         : inline_capacity + flags.str.is_null_terminated;

   CharT m_data[storage_size]{};
};

template <typename T, typename CharT>
struct formatter;

// Implementing this here is a circular dependency. The implementation can be
// found in <cat/string/implementations/format_str_inplace.tpp>.
template <typename CharT, idx inline_capacity, str_vec_flags flags>
   requires(is_char_utf8_interconvertible<CharT>)
struct formatter<basic_str_inplace<CharT, inline_capacity, flags>, char>;

// Deduce the length of string literals without a null-terminator.
template <idx len>
basic_str_inplace(char const (&str)[len]) noexcept
   -> basic_str_inplace<char, idx(len - 1u)>;

template <idx len>
basic_str_inplace(char8_t const (&str)[len]) noexcept
   -> basic_str_inplace<char8_t, idx(len - 1u)>;

template <idx len>
basic_str_inplace(char16_t const (&str)[len]) noexcept
   -> basic_str_inplace<char16_t, idx(len - 1u)>;

template <idx len>
basic_str_inplace(char32_t const (&str)[len]) noexcept
   -> basic_str_inplace<char32_t, idx(len - 1u)>;

template <idx len>
basic_str_inplace(wchar_t const (&str)[len]) noexcept
   -> basic_str_inplace<wchar_t, idx(len - 1u)>;

template <idx padded_length, idx deduced_length>
   requires((deduced_length - 1u) <= padded_length)
consteval auto
make_str_inplace(char const (&string)[deduced_length]) noexcept
   -> str_inplace<padded_length> {
   [[assume(string[deduced_length.raw - 1u] == '\0')]];
   str_inplace<padded_length> new_string;
   auto _ = new_string.append(string);
   return new_string;
}

template <idx padded_length, idx deduced_length>
   requires((deduced_length - 1u) <= padded_length)
consteval auto
make_wstr_inplace(wchar_t const (&string)[deduced_length]) noexcept
   -> wstr_inplace<padded_length> {
   [[assume(string[deduced_length.raw - 1u] == L'\0')]];
   wstr_inplace<padded_length> new_string;
   auto _ = new_string.append(string);
   return new_string;
}

template <idx padded_length, idx deduced_length>
   requires((deduced_length - 1u) <= padded_length)
consteval auto
make_zstr_inplace(char const (&string)[deduced_length]) noexcept
   -> zstr_inplace<padded_length> {
   [[assume(string[deduced_length.raw - 1u] == '\0')]];
   zstr_inplace<padded_length> new_string;
   auto _ = new_string.append(string);
   return new_string;
}

template <idx padded_length, idx deduced_length>
   requires((deduced_length - 1u) <= padded_length)
consteval auto
make_wzstr_inplace(wchar_t const (&string)[deduced_length]) noexcept
   -> wzstr_inplace<padded_length> {
   [[assume(string[deduced_length.raw - 1u] == L'\0')]];
   wzstr_inplace<padded_length> new_string;
   auto _ = new_string.append(string);
   return new_string;
}

template <idx inline_capacity>
[[nodiscard]]
constexpr auto
make_str_inplace_filled(idx count, char value) noexcept(
   !__has_feature(cxx_exceptions)
) -> maybe<str_inplace<inline_capacity>> {
   str_inplace<inline_capacity> result;
   $prop(result.resize(count, value));
   return result;
}

template <idx inline_capacity>
[[nodiscard]]
constexpr auto
make_zstr_inplace_filled(idx count, char value) noexcept(
   !__has_feature(cxx_exceptions)
) -> maybe<zstr_inplace<inline_capacity>> {
   zstr_inplace<inline_capacity> result;
   $prop(result.resize(count, value));
   return result;
}

template <idx inline_capacity>
[[nodiscard]]
constexpr auto
make_wstr_inplace_filled(idx count, wchar_t value) noexcept(
   !__has_feature(cxx_exceptions)
) -> maybe<wstr_inplace<inline_capacity>> {
   wstr_inplace<inline_capacity> result;
   $prop(result.resize(count, value));
   return result;
}

template <idx inline_capacity>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_filled(idx count, wchar_t value) noexcept(
   !__has_feature(cxx_exceptions)
) -> maybe<wzstr_inplace<inline_capacity>> {
   wzstr_inplace<inline_capacity> result;
   $prop(result.resize(count, value));
   return result;
}

template <idx fixed_size>
[[nodiscard]]
constexpr auto
make_str_inplace_fixed_filled(char value) noexcept
   -> str_inplace_fixed<fixed_size> {
   str_inplace_fixed<fixed_size> result;
   result.fill(value);
   return result;
}

template <idx fixed_size>
[[nodiscard]]
constexpr auto
make_zstr_inplace_fixed_filled(char value) noexcept
   -> zstr_inplace_fixed<fixed_size> {
   zstr_inplace_fixed<fixed_size> result;
   result.fill(value);
   return result;
}

template <idx fixed_size>
[[nodiscard]]
constexpr auto
make_wstr_inplace_fixed_filled(wchar_t value) noexcept
   -> wstr_inplace_fixed<fixed_size> {
   wstr_inplace_fixed<fixed_size> result;
   result.fill(value);
   return result;
}

template <idx fixed_size>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_fixed_filled(wchar_t value) noexcept
   -> wzstr_inplace_fixed<fixed_size> {
   wzstr_inplace_fixed<fixed_size> result;
   result.fill(value);
   return result;
}

template <idx inline_capacity, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_str_inplace_filled_random(idx count, Generator&& generator)
   -> maybe<str_inplace<inline_capacity>> {
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   str_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator));
   return result;
}

template <
   idx inline_capacity, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_str_inplace_filled_random(
   idx count, Generator&& generator, Distribution&& distribution
) -> maybe<str_inplace<inline_capacity>> {
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   str_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx inline_capacity, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_zstr_inplace_filled_random(idx count, Generator&& generator)
   -> maybe<zstr_inplace<inline_capacity>> {
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   zstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator));
   return result;
}

template <
   idx inline_capacity, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_zstr_inplace_filled_random(
   idx count, Generator&& generator, Distribution&& distribution
) -> maybe<zstr_inplace<inline_capacity>> {
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   zstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx inline_capacity, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wstr_inplace_filled_random(idx count, Generator&& generator)
   -> maybe<wstr_inplace<inline_capacity>> {
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   wstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator));
   return result;
}

template <
   idx inline_capacity, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wstr_inplace_filled_random(
   idx count, Generator&& generator, Distribution&& distribution
) -> maybe<wstr_inplace<inline_capacity>> {
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   wstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx inline_capacity, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_filled_random(idx count, Generator&& generator)
   -> maybe<wzstr_inplace<inline_capacity>> {
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   wzstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator));
   return result;
}

template <
   idx inline_capacity, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_filled_random(
   idx count, Generator&& generator, Distribution&& distribution
) -> maybe<wzstr_inplace<inline_capacity>> {
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   wzstr_inplace<inline_capacity> result;
   $prop(result.resize_uninit(count));
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx fixed_size, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_str_inplace_fixed_filled_random(Generator&& generator)
   -> str_inplace_fixed<fixed_size> {
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   str_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator));
   return result;
}

template <idx fixed_size, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_str_inplace_fixed_filled_random(
   Generator&& generator, Distribution&& distribution
) -> str_inplace_fixed<fixed_size> {
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   str_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx fixed_size, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_zstr_inplace_fixed_filled_random(Generator&& generator)
   -> zstr_inplace_fixed<fixed_size> {
   static_assert(is_assignable<char&, decltype(declval<Generator&>()())>);
   zstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator));
   return result;
}

template <idx fixed_size, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_zstr_inplace_fixed_filled_random(
   Generator&& generator, Distribution&& distribution
) -> zstr_inplace_fixed<fixed_size> {
   static_assert(
      is_assignable<
         char&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   zstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx fixed_size, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wstr_inplace_fixed_filled_random(Generator&& generator)
   -> wstr_inplace_fixed<fixed_size> {
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   wstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator));
   return result;
}

template <idx fixed_size, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wstr_inplace_fixed_filled_random(
   Generator&& generator, Distribution&& distribution
) -> wstr_inplace_fixed<fixed_size> {
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   wstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

template <idx fixed_size, is_random_generator Generator>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_fixed_filled_random(Generator&& generator)
   -> wzstr_inplace_fixed<fixed_size> {
   static_assert(is_assignable<wchar_t&, decltype(declval<Generator&>()())>);
   wzstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator));
   return result;
}

template <idx fixed_size, is_random_generator Generator, typename Distribution>
[[nodiscard]]
constexpr auto
make_wzstr_inplace_fixed_filled_random(
   Generator&& generator, Distribution&& distribution
) -> wzstr_inplace_fixed<fixed_size> {
   static_assert(
      is_assignable<
         wchar_t&, decltype(declval<Distribution&>()(declval<Generator&>()))>
   );
   wzstr_inplace_fixed<fixed_size> result;
   result.fill_random($fwd(generator), $fwd(distribution));
   return result;
}

}  // namespace cat
