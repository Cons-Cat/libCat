#include <cat/allocator_linear>
#include <cat/allocator_page>
#include <cat/array>
#include <cat/math>
#include <cat/utility>

#include "../unit_tests.hpp"

// TEMPORARY IR probes for exploring allocator_linear fast-path codegen.
namespace cat {
[[gnu::used, gnu::noinline]]
auto
probe_alloc_int4(allocator_linear& a) -> int4* {
   scaredy m = a.alloc<int4>();
   return m.has_value() ? m.value() : nullptr;
}

[[gnu::used, gnu::noinline]]
auto
probe_alloc_byte(allocator_linear& a) -> byte* {
   scaredy m = a.alloc<byte>();
   return m.has_value() ? m.value() : nullptr;
}

[[gnu::used, gnu::noinline]]
auto
probe_alloc_multi_int4(allocator_linear& a, idx n) -> int4* {
   scaredy m = a.alloc_multi<int4>(n);
   return m.has_value() ? m.value().data() : nullptr;
}
}  // namespace cat

$test(allocator_linear) {
   // Initialize an allocator.
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(24u).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   cat::is_allocator auto allocator = cat::make_allocator_linear(page);

   // It should not be possible to allocate 7 times here, because 24 bytes can
   // only hold 6 `int4`s.
   for (int i = 0; i < 7; ++i) {
      cat::scaredy handle = allocator.alloc<int4>();
      if (handle.is_empty()) {
         cat::verify(i == 6);
         break;
      }

      cat::verify(i < 6);
   }

   // Invalidate all memory handles, and allocate again.
   allocator.reset();
   for (int4 i = 0; i < 4; ++i) {
      cat::scaredy handle = allocator.alloc<cat::byte>();
      cat::verify(handle.has_value());
   }
   // This allocated 16 bytes, which is 8-byte-aligned. Another `int` allocation
   // would make it 4-byte-aligned. However, 8 bytes should be allocated here to
   // keep it 8-byte-aligned.
   auto* p_handle = allocator.align_alloc<int4>(8u).value();
   cat::verify(cat::is_aligned(p_handle, 8u));

   // Allocate another `int`.
   auto* p_handle_2 = allocator.alloc<int4>().value();
   cat::verify(cat::is_aligned(p_handle_2, 4u));
   // This is now 4-byte-aligned.
   cat::verify(!cat::is_aligned(p_handle_2, 8u));

   // Small size allocations shouldn't bump the allocator.
   for (int4 i = 0; i < 20; ++i) {
      auto memory = allocator.inline_alloc<int4>();
      cat::verify(memory.has_value());
   }
   cat::scaredy handle_3 = allocator.alloc<int4>();
   cat::verify(handle_3.has_value());

   // Test that allocations are reusable.
   allocator.reset();
   decltype(allocator.alloc<int1>()) handles[4];
   for (signed char i = 0; i < 4; ++i) {
      handles[i] = allocator.alloc<int1>();
      cat::verify(handles[i].has_value());
      *(handles[i].value()) = i;
   }
   for (signed char i = 0; i < 4; ++i) {
      cat::verify(allocator.get(handles[i].value()) == i);
   }

   // Test that allocations have pointer stability.
   allocator.reset();
   int4* p_handles[4];
   for (int i = 0; i < 4; ++i) {
      int4* p_handle = allocator.alloc<int4>().or_exit();
      *p_handle = i;
      p_handles[i] = p_handle;
   }
   for (int i = 0; i < 4; ++i) {
      cat::verify(*(p_handles[i]) == i);
      allocator.free(p_handles[i]);
   }

   allocator.reset();
   // Test allocation constructors.
   int4* p_initialized = allocator.alloc<int4>(100).or_exit();
   cat::verify(*p_initialized == 100);

   // Test sized allocations.
   allocator.reset();
   auto _ = allocator.alloc<int2>().or_exit();
   // Because the allocator is now 2-byte aligned, an extra 2 bytes have to be
   // reserved to allocate a 4-byte aligned value:
   cat::verify(allocator.nalloc<int4>().or_exit() == 6u);

   // TODO: Test multi allocations.
   // TODO: Test inline multi allocations.
}

$test(allocator_linear_align_floor) {
   cat::span page = g_tests_alloc.alloc_multi<cat::byte>(64u).verify();
   $defer {
      g_tests_alloc.free(page);
   };
   cat::is_allocator auto allocator = cat::make_allocator_linear(page);

   // Misalign the bump pointer, then request less than `alignof(int8)`.
   auto _ = allocator.alloc<cat::byte>().verify();
   cat::span<int8> values = allocator.align_alloc_multi<int8>(1u, 2u).verify();
   cat::verify(cat::is_aligned(values.data(), alignof(int8)));
   int8* p_value = allocator.align_alloc<int8>(1u).verify();
   cat::verify(cat::is_aligned(p_value, alignof(int8)));
   int8* p_uninit = allocator.align_salloc_uninit<int8>(1u).verify().get_ptr();
   cat::verify(cat::is_aligned(p_uninit, alignof(int8)));
}
