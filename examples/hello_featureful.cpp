#include <cat/allocator_inplace>
#include <cat/format>

auto
main() -> int {
   auto alloc = cat::allocator_inplace<32u>();
   cat::print_fmt<cat::allocator_inplace<32u>>(alloc, "Meow, world!\n")
      .verify();
}
