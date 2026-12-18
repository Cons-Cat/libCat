#include <cat/linux>

auto
nix::sys_uname(uts_name& out) noexcept -> nix::scaredy_nix<void> {
   // https://filippo.io/linux-syscall-table/
   return nix::syscall<void>(63, &out);
}
