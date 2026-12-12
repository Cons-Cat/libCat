#include <cat/linux>

auto
nix::tty_get_attributes(file_descriptor tty) noexcept(
   !__has_feature(cxx_exceptions)
) -> cat::scaredy<tty_io_serial, linux_error> {
   // `&configuration` is an output parameter.
   // TODO: Syscalls should be consistent on whether they do or don't have
   // output parameters.
   [[clang::uninitialized]]
   tty_io_serial configuration;
   cat::scaredy result = sys_ioctl(tty, io_requests::tcgets, &configuration);

   if (result.has_value()) {
      // `configuration` is initialized if `result` is a success.
      return configuration;
   }
   return result.error();
}
