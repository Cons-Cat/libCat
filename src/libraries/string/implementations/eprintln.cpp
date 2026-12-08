#ifdef _WIN32
#include <cat/windows>
#else
#include <cat/linux>
#endif
#include <cat/string>

auto
cat::eprintln(str_view const string) -> maybe<idx> {
#ifdef _WIN32
   idx output_length = nt::write_file(nt::standard_error(), string).value();
   output_length += nt::write_file(nt::standard_error(), "\n").value();
#else
   // There is no reasonable way for a `write` syscall for `nix::stderr` to
   // fail, except by running out of buffer space, which fails gracefully
   // anyways.
   idx output_length = nix::sys_write(nix::stderr, string).value();
   output_length += nix::sys_write(nix::stderr, "\n").value();
#endif
   return output_length;
}

auto
cat::eprintln() -> maybe<idx> {
#ifdef _WIN32
   return nt::write_file(nt::standard_error(), "\n").value();
#else
   return nix::sys_write(nix::stderr, "\n").value();
#endif
}
