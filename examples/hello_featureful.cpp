#include <cat/allocator_page>
#include <cat/format>

auto
main() -> int {
   auto pager = cat::allocator_page();
   cat::print_fmt<cat::allocator_page>(pager, "Meow, world!\n").verify();
}
