// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

#include <cat/debug>
#include <cat/meta>

namespace cat::detail {

// Invoke a callback if an exception unwinds this before `.commit()` is called.
// This is used primarily by my containers. It is constructed at the point from
// which a thrown exception may follow afterwards, until `.commit()`.
//
// Without exceptions, this is a no-op that never stores its callback, so it
// costs nothing. I borrowed this idea from libc++.
template <typename Callback>
class [[nodiscard]] exception_defer {
 private:
#ifdef __cpp_exceptions
   Callback m_rollback;
   bool m_is_committed = false;
#endif

 public:
#ifdef __cpp_exceptions
   constexpr explicit exception_defer(
      Callback&& rollback
   ) noexcept(is_nothrow_move_constructible<Callback>)
       : m_rollback(forward<Callback>(rollback)) {
   }
#else
   constexpr explicit exception_defer(Callback&& /*rollback*/) noexcept {
   }
#endif

   exception_defer(exception_defer const&) = delete;
   exception_defer(exception_defer&&) = delete;
   auto
   operator=(exception_defer const&) -> exception_defer& = delete;
   auto
   operator=(exception_defer&&) -> exception_defer& = delete;

   constexpr ~exception_defer() noexcept {
#ifdef __cpp_exceptions
      if (!m_is_committed) {
         scoped_assert_handler _ =
            detail::get_current_or_nothrow_assert_handler();
         m_rollback();
      }
#endif
   }

   // Flag that an exception has potentially thrown between the construction of
   // this `exception_defer` and this `commit()` call.
   constexpr void
   commit() noexcept {
#ifdef __cpp_exceptions
      m_is_committed = true;
#endif
   }
};

}  // namespace cat::detail
