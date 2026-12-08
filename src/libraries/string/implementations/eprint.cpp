#ifdef _WIN32
#include <cat/windows>
#else
#include <cat/linux>
#endif
#include <cat/string>

auto
cat::eprint(str_view const string) -> maybe<idx> {
#ifdef _WIN32
   idx const output_length =
      nt::write_file(nt::standard_error(), string).value();
#else
   // There is no reasonable way for a `write` syscall for `nix::stderr` to
   // fail, except by running out of buffer space, which fails gracefully
   // anyways.
   idx const output_length = nix::sys_write(nix::stderr, string).value();
#endif
   return output_length;
}
