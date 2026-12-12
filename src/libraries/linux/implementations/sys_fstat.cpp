#include <cat/linux>

auto
nix::sys_fstat(file_descriptor file_descriptor) noexcept(
   !__has_feature(cxx_exceptions)
) -> cat::scaredy<file_status, linux_error> {
   [[clang::uninitialized]]
   file_status status;
   // https://filippo.io/linux-syscall-table/
   scaredy_nix<void> result = syscall<void>(5, file_descriptor, &status);
   if (result.has_value()) {
      return status;
   }
   return result.error<linux_error>();
}
