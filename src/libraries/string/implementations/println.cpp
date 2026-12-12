#ifdef _WIN32
#include <cat/windows>
#else
#include <cat/linux>
#endif
#include <cat/string>

auto
cat::println(str_view string) -> maybe<idx> {
#ifdef _WIN32
   idx length =
      $prop_as(nt::write_file(nt::standard_output(), string), nullopt);
   length += $prop_as(nt::write_file(nt::standard_output(), "\n"), nullopt);
#else
   // There is no reasonable way for a `write` syscall for `nix::stdout` to
   // fail, except by running out of buffer space, which fails gracefully
   // anyways.
   idx length = nix::sys_write(nix::stdout, string).value();
   length += nix::sys_write(nix::stdout, "\n").value();
#endif
   if (length < string.size() + 1) {
      return nullopt;
   }
   return length;
}

auto
cat::println() -> maybe<idx> {
#ifdef _WIN32
   idx length = $prop_as(nt::write_file(nt::standard_output(), "\n"), nullopt);
#else
   idx length = nix::sys_write(nix::stdout, "\n").value();
#endif
   if (length == 0) {
      return nullopt;
   }
   return length;
}
