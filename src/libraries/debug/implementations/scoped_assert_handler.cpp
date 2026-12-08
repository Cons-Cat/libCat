#include <cat/debug>

namespace {

constinit cat::assert_handler process_assert_handler =
   cat::default_assert_handler;

// TODO: Windows targets do not support `thread_local` yet, so these are
// process-wide there.
#ifndef _WIN32
thread_local
#endif
   constinit void (*_Nullable thread_assert_handler)(
      cat::source_location const&
   ) = nullptr;

#ifndef _WIN32
thread_local
#endif
   constinit cat::detail::
      assert_handler_frame* _Nullable p_assert_handler_frames = nullptr;

}  // namespace

auto
cat::current_assert_handler() noexcept -> assert_handler {
   if (p_assert_handler_frames != nullptr) {
      return p_assert_handler_frames->handler;
   }
   if (thread_assert_handler != nullptr) {
      return thread_assert_handler;
   }
   return __atomic_load_n(&process_assert_handler, __ATOMIC_ACQUIRE);
}

void
cat::set_global_assert_handler(assert_handler p_handler) noexcept {
   __atomic_store_n(&process_assert_handler, p_handler, __ATOMIC_RELEASE);
}

void
cat::set_thread_local_assert_handler(assert_handler p_handler) noexcept {
   thread_assert_handler = p_handler;
}

void
cat::reset_thread_local_assert_handler() noexcept {
   thread_assert_handler = nullptr;
}

void
cat::detail::reset_local_assert_handlers() noexcept {
   p_assert_handler_frames = nullptr;
   thread_assert_handler = nullptr;
}

void
cat::detail::push_assert_handler_frame(assert_handler_frame& frame) noexcept {
   frame.p_previous = p_assert_handler_frames;
   p_assert_handler_frames = &frame;
}

void
cat::detail::pop_assert_handler_frame(
   assert_handler_frame const& frame
) noexcept {
   p_assert_handler_frames = frame.p_previous;
}
