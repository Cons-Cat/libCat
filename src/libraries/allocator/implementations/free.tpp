// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

#include <cat/allocator>

// Member `free`/`cfree` definitions for `allocator_interface`.

namespace cat {

template <typename Derived>
// Invalidate any memory handle, invoking its data's destructor.
template <typename T>
constexpr void
allocator_interface<Derived>::free(T const& handle) {
   using value_type = T::value_type const;

   // If this is not a small-size optimized handle:
   if (!handle.is_inline()) {
      value_type const* p_memory;
      if constexpr (T::is_multi_handle) {
         // Get the pointer from a span produced by the allocator.
         p_memory = this->get(handle).data();
      } else {
         // Get the pointer from the allocator.
         p_memory = __builtin_addressof(this->get(handle));
      }

      if consteval {
         if constexpr (T::is_multi_handle) {
            delete[] p_memory;
         } else {
            delete p_memory;
         }
         return;
      }

      if constexpr (is_destructible<value_type>) {
         for (idx i = 0u; i < handle.size(); ++i) {
            p_memory[i].~value_type();
         }
      }

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory), handle.raw_size()
      );
   } else if constexpr (!is_trivially_destructible<value_type>) {
      value_type* const p_memory = handle.get_inline_ptr();
      for (idx i = 0u; i < handle.size(); ++i) {
         p_memory[i].~value_type();
      }
   }
   // If this is small-size optimized, storage lives in the handle and is
   // released when the handle is destroyed, so only its objects are destroyed.
}

template <typename Derived>
// TODO: This needs unit tests.
// Invalidate a pointer handle to a `T`, and call its destructor.
template <typename T>
[[clang::ownership_takes(libcat, 2)]]
constexpr void
allocator_interface<Derived>::free(T* _Nonnull p_memory) {
   if constexpr (has_max_allocation_bytes) {
      static_assert(
         sizeof(T) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
   }

   if consteval {
      delete p_memory;
   } else {
      if constexpr (!is_trivially_destructible<T>) {
         p_memory->~T();
      }

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory), sizeof(T)
      );
   }
}

template <typename Derived>
// Invalidate a pointer handle to an array of `T`, and call its destructors.
template <typename T>
constexpr void
allocator_interface<Derived>::free_multi(span<T> handle) noexcept(false) {
   if constexpr (has_max_allocation_bytes) {
      static_assert(
         sizeof(T) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
      assert(
         (handle.size() * sizeof(T)) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
   }

   T* _Nonnull p_memory = handle.data();
   if consteval {
      // if (count > 0) {
      delete[] p_memory;
      // }
   } else {
      if constexpr (!is_trivially_destructible<T>) {
         for (idx i = 0u; i < handle.size(); ++i) {
            p_memory[i].~T();
         }
      }

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory),
         handle.size() * sizeof(T)
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::cfree(T& handle) {
   using value_type = T::value_type const;

   if (!handle.is_inline()) {
      value_type const* p_memory;
      if constexpr (T::is_multi_handle) {
         p_memory = this->get(handle).data();
      } else {
         p_memory = __builtin_addressof(this->get(handle));
      }

      for (idx i = 0u; i < handle.size(); ++i) {
         p_memory[i].~value_type();
      }
      zero_memory_explicit(
         const_cast<void*>(static_cast<void const*>(p_memory)),
         handle.raw_size()
      );

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory), handle.raw_size()
      );
   } else {
      auto* const p_memory = handle.get_inline_ptr();
      if constexpr (!is_trivially_destructible<value_type>) {
         for (idx i = 0u; i < handle.size(); ++i) {
            p_memory[i].~value_type();
         }
      }
      zero_memory_explicit(p_memory, handle.raw_size());
   }
}

template <typename Derived>
template <typename T>
[[clang::ownership_takes(libcat, 2)]]
constexpr void
allocator_interface<Derived>::cfree(T* _Nonnull p_memory) {
   if constexpr (has_max_allocation_bytes) {
      static_assert(
         sizeof(T) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
   }

   if consteval {
      if constexpr (!is_trivially_destructible<T>) {
         p_memory->~T();
      }
      zero_memory_explicit(p_memory, sizeof(T));
      delete p_memory;
   } else {
      if constexpr (!is_trivially_destructible<T>) {
         p_memory->~T();
      }
      zero_memory_explicit(p_memory, sizeof(T));

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory), sizeof(T)
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::cfree_multi(span<T> handle) noexcept(false) {
   if constexpr (has_max_allocation_bytes) {
      static_assert(
         sizeof(T) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
      assert(
         (handle.size() * sizeof(T)) <= Derived::max_allocation_bytes,
         "This allocation is too large for this allocator!"
      );
   }

   T* _Nonnull p_memory = handle.data();
   if consteval {
      if constexpr (!is_trivially_destructible<T>) {
         for (idx i = 0u; i < handle.size(); ++i) {
            p_memory[i].~T();
         }
      }
      zero_memory_explicit(p_memory, handle.size() * sizeof(T));
      delete[] p_memory;
   } else {
      if constexpr (!is_trivially_destructible<T>) {
         for (idx i = 0u; i < handle.size(); ++i) {
            p_memory[i].~T();
         }
      }
      zero_memory_explicit(p_memory, handle.size() * sizeof(T));

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_memory),
         handle.size() * sizeof(T)
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::free_multi_uninit(span<T> storage) {
   if consteval {
      std::allocator<T> allocator;
      allocator.deallocate(storage.data(), storage.size().raw);
   } else {
      // Elements are destroyed separately, so deallocate storage as bytes.
      this->free_multi(
         span<byte>(
            reinterpret_cast<byte*>(storage.data()), storage.size_bytes()
         )
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::cfree_multi_uninit(span<T> storage) {
   if consteval {
      std::allocator<T> allocator;
      allocator.deallocate(storage.data(), storage.size().raw);
   } else {
      // Elements are destroyed separately, so deallocate storage as bytes.
      this->cfree_multi(
         span<byte>(
            reinterpret_cast<byte*>(storage.data()), storage.size_bytes()
         )
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::free_uninit(T* _Nonnull p_storage) {
   if consteval {
      std::allocator<T> allocator;
      allocator.deallocate(p_storage, 1u);
   } else {
      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_storage), sizeof(T)
      );
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::cfree_uninit(T* _Nonnull p_storage) {
   if consteval {
      std::allocator<T> allocator;
      allocator.deallocate(p_storage, 1u);
   } else {
      zero_memory_explicit(p_storage, sizeof(T));

      // Default to ASan poisoning the memory.
      detail::release_allocator_storage(
         this->self(), static_cast<void const*>(p_storage), sizeof(T)
      );
   }
}

template <typename Derived>
template <typename T>
   requires requires { T::inline_size; }
constexpr void
allocator_interface<Derived>::free_uninit(T const& handle) {
   if (!handle.is_inline()) {
      if constexpr (T::is_multi_handle) {
         this->free_multi_uninit(this->get(handle));
      } else {
         this->free_uninit(__builtin_addressof(this->get(handle)));
      }
   }
}

template <typename Derived>
template <typename T>
   requires requires { T::inline_size; }
constexpr void
allocator_interface<Derived>::cfree_uninit(T& handle) {
   if (handle.is_inline()) {
      zero_memory_explicit(handle.get_inline_ptr(), handle.raw_size());
   } else if constexpr (T::is_multi_handle) {
      this->cfree_multi_uninit(this->get(handle));
   } else {
      this->cfree_uninit(__builtin_addressof(this->get(handle)));
   }
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::free(span<T> handle) {
   this->free_multi(handle);
}

template <typename Derived>
template <typename T>
constexpr void
allocator_interface<Derived>::cfree(span<T> handle) {
   this->cfree_multi(handle);
}

// Convenience wrappers for string allocations.

template <typename Derived>
template <typename CharT, str_flags flags>
constexpr void
allocator_interface<Derived>::free(basic_str_span<CharT, flags> handle) {
   this->free_multi(span<CharT>{handle.data(), handle.size()});
}

template <typename Derived>
template <typename CharT, str_flags flags>
constexpr void
allocator_interface<Derived>::cfree(basic_str_span<CharT, flags> handle) {
   this->cfree_multi(span<CharT>{handle.data(), handle.size()});
}

}  // namespace cat
