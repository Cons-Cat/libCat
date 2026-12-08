#include <cat/new>

[[nodiscard, gnu::returns_nonnull]]
auto
operator new(__SIZE_TYPE__ /*unused*/) noexcept(false) -> void* _Nonnull {
   return __builtin_bit_cast(void*, 1uz);
}

[[nodiscard, gnu::returns_nonnull]]
auto
operator new(__SIZE_TYPE__ /*unused*/, void* _Nonnull p_address) noexcept
   -> void* _Nonnull {
   return p_address;
}

[[nodiscard, gnu::returns_nonnull]]
auto
operator new[](__SIZE_TYPE__ /*unused*/, void* _Nonnull p_address) noexcept
   -> void* _Nonnull {
   return p_address;
}

[[nodiscard, gnu::returns_nonnull]]
auto
operator new[](__SIZE_TYPE__ /*unused*/) noexcept(false) -> void* _Nonnull {
   return __builtin_bit_cast(void*, 1uz);
}

[[nodiscard, gnu::returns_nonnull]]
auto
operator new[](__SIZE_TYPE__ /*unused*/, std::align_val_t align) noexcept(false)
   -> void* _Nonnull {
   return __builtin_bit_cast(void*, align);
}

void
operator delete(void* _Nullable /*unused*/) noexcept {
}

void
operator delete(void* _Nullable /*unused*/, __SIZE_TYPE__ /*unused*/) noexcept {
}

void
operator delete[](void* _Nullable /*unused*/) noexcept {
}

void
operator delete
   [](void* _Nullable /*unused*/, __SIZE_TYPE__ /*unused*/) noexcept {
}

void
operator delete
   [](void* _Nullable /*unused*/, __SIZE_TYPE__ /*unused*/,
      std::align_val_t /*unused*/) noexcept {
}
