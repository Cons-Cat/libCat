// Clang `-verify` checks of the `[[gsl::Pointer]]` and
// `[[clang::lifetimebound]]` annotations in `<cat/allocator>` and the
// allocators. Any `expected-error` checks must come last, because Clang stops
// its `-Wlifetime-safety` pass after the first error in a translation unit. Run
// with `just test safety`.

#include <cat/allocator>
#include <cat/allocator_huge_page>
#include <cat/allocator_linear>
#include <cat/allocator_musl>
#include <cat/allocator_named>
#include <cat/allocator_null>
#include <cat/allocator_page>
#include <cat/allocator_pool>
#include <cat/allocator_resizeable>
#include <cat/array>
#include <cat/span>

using namespace cat::literals;
using namespace cat::arithmetic;

// Positive cases: heap allocations outlive their allocator, and handles may
// borrow an allocator that outlives them.

auto
valid_page_allocation() -> int4* {
   cat::allocator_page page = cat::make_allocator_page();
   return page.alloc<int4>(1).verify();
}

auto
valid_huge_page_allocation() -> int4* {
   auto huge_page = cat::make_allocator_huge_page();
   return huge_page.alloc<int4>(1).verify();
}

auto
valid_musl_allocation() -> int4* {
   auto musl = cat::make_allocator_musl();
   return musl.alloc<int4>(1).verify();
}

auto
valid_null_allocation() -> cat::scaredy_alloc<int4*> {
   auto null = cat::make_allocator_null();
   return null.alloc<int4>(1);
}

auto
valid_dyn_allocation(cat::allocator_dyn dyn) -> int4* {
   return dyn.alloc<int4>(1).verify();
}

auto
valid_dyn_borrow(cat::allocator_linear& linear [[clang::lifetimebound]])
   -> cat::allocator_dyn {
   return cat::allocator_dyn(linear);
}

auto
valid_ref_borrow(cat::allocator_linear& linear [[clang::lifetimebound]])
   -> cat::allocator_ref<cat::allocator_linear> {
   return cat::allocator_ref<cat::allocator_linear>(linear);
}

auto
valid_page_sized_allocation() -> int4* {
   cat::allocator_page page = cat::make_allocator_page();
   return page.salloc<int4>(1).verify().get_ptr();
}

auto
valid_page_multi_allocation() -> cat::span<int4> {
   cat::allocator_page page = cat::make_allocator_page();
   return page.salloc_multi<int4>(2u).verify().elements();
}

// Negative cases: an arena allocator outlives its arena.

auto
dangling_linear_arena() -> cat::allocator_linear {
   cat::array<cat::byte, 64u> buffer;
   cat::span<cat::byte> arena = buffer;
   // expected-warning@+1 2 {{local variable 'arena'}}
   return cat::make_allocator_linear(arena);
}

auto
dangling_pool_arena() -> cat::allocator_pool<16u> {
   cat::array<cat::byte, 256u> buffer;
   cat::span<cat::byte> arena = buffer;
   // expected-warning@+1 2 {{local variable 'arena'}}
   return cat::make_allocator_pool<16u>(arena);
}

auto
dangling_resizeable_backing() {
   cat::allocator_page page = cat::make_allocator_page();
   // expected-warning@+2 2 {{local variable 'page'}}
   return cat::make_allocator_resizeable<cat::allocator_pool<16u>, 16u, 4_uki>(
      page
   );
}

// Negative cases: a handle outlives its allocator.

auto
dangling_ref(cat::span<cat::byte> arena)
   -> cat::allocator_ref<cat::allocator_linear> {
   cat::allocator_linear linear = cat::make_allocator_linear(arena);
   // expected-warning@+1 2 {{local variable 'linear'}}
   return cat::allocator_ref<cat::allocator_linear>(linear);
}

auto
dangling_dyn(cat::span<cat::byte> arena) -> cat::allocator_dyn {
   cat::allocator_linear linear = cat::make_allocator_linear(arena);
   // expected-warning@+1 2 {{local variable 'linear'}}
   return cat::allocator_dyn(linear);
}

auto
dangling_named(cat::span<cat::byte> arena) {
   cat::allocator_linear linear = cat::make_allocator_linear(arena);
   // expected-warning@+1 2 {{local variable 'linear'}}
   return cat::allocator_named<cat::allocator_linear>(linear, "named");
}

// Negative cases: `scaredy_alloc`.

auto
dangling_sized_allocation() -> cat::sized_allocation<int4*> {
   int4 local = 1;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::sized_allocation<int4*> allocation{&local, sizeof(int4)};
   return allocation;
}

auto
dangling_multi_allocation() -> cat::multi_allocation<int4> {
   cat::array<int4, 2u> local;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::multi_allocation<int4> allocation{local, sizeof(local)};
   return allocation;
}

auto
dangling_scaredy_alloc_direct() -> cat::scaredy_alloc<int4*> {
   int4 local = 1;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::scaredy_alloc<int4*> allocation = &local;
   return allocation;
}

auto
dangling_scaredy_alloc_value() -> int4* {
   int4 local = 1;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::scaredy_alloc<int4*> allocation = &local;
   return allocation.value();
}

auto
dangling_scaredy_alloc_verify() -> int4* {
   int4 local = 1;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::scaredy_alloc<int4*> allocation = &local;
   return allocation.verify();
}

auto
dangling_scaredy_alloc_get_ptr() -> int4* {
   int4 local = 1;
   // expected-warning@+1 2 {{local variable 'local'}}
   return cat::scaredy_alloc<int4*>(&local).get_ptr();
}

auto
dangling_scaredy_alloc_assert() -> int4* {
   int4 local = 1;
   // expected-warning@+1 {{local variable 'local' is returned}}
   cat::scaredy_alloc<int4*> allocation = &local;
   return allocation.assert();
}

auto
dangling_scaredy_alloc_temporary_verify() -> int4* {
   int4 local = 1;
   // expected-warning@+1 2 {{local variable 'local'}}
   return cat::scaredy_alloc<int4*>(&local).verify();
}

void
use_after_scope_scaredy_alloc() {
   int4* p_escaped = nullptr;
   {
      int4 local = 1;
      // expected-warning@+1 {{local variable 'local' does not live long}}
      cat::scaredy_alloc<int4*> allocation = &local;
      p_escaped = allocation.get_ptr();
   }
   *p_escaped = 2;
}

// Negative cases: inline buffers and handles accessed through `const` live
// inside their handle.

using inline_handle =
   cat::detail::inline_memory_handle<cat::mem_handle<int4>, 16u>;
using multi_inline_handle = cat::detail::multi_memory_handle<inline_handle>;

auto
dangling_mem_handle_get() -> cat::mem_handle<int4> const& {
   cat::mem_handle<int4> const handle{nullptr};
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get();
}

auto
dangling_inline_handle_get() -> cat::mem_handle<int4> const& {
   inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get();
}

auto
dangling_inline_handle_get_inline() -> int4 const& {
   inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get_inline();
}

auto
dangling_inline_handle_get_inline_ptr() -> int4 const* {
   inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get_inline_ptr();
}

auto
dangling_multi_inline_handle_get() -> cat::mem_handle<int4> const& {
   multi_inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get();
}

auto
dangling_multi_inline_handle_get_inline() -> int4& {
   multi_inline_handle handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get_inline();
}

auto
dangling_multi_inline_handle_get_inline_const() -> int4 const& {
   multi_inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get_inline();
}

auto
dangling_multi_inline_handle_get_inline_ptr() -> int4 const* {
   multi_inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return handle.get_inline_ptr();
}

auto
dangling_allocator_get_const_pointer(cat::allocator_page& page) -> int4 const& {
   int4 const local = 1;
   // expected-warning@+1 2 {{local variable 'local'}}
   return page.get(&local);
}

auto
dangling_allocator_get_ptr_const(cat::allocator_page& page) -> int4 const* {
   inline_handle const handle;
   // expected-warning@+1 2 {{local variable 'handle'}}
   return page.get_ptr(handle);
}
