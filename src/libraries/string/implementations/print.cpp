#ifdef _WIN32
#include <cat/windows>
#else
#include <cat/linux>
#endif
#include <cat/string>

auto
cat::print(str_view const string) -> maybe<idx> {
#ifdef _WIN32
   idx length =
      $prop_as(nt::write_file(nt::standard_output(), string), nullopt);
#else
   // The only way this function can fail is either `sys_write()` returns
   // `nix::linux_error::nospc`, or it prints fewer characters than intended.
   idx length = $prop_as(nix::sys_write(nix::stdout, string), nullopt);
#endif
   // TODO: We need better length reporting, for incrementally retrying.
   if (length < string.size()) {
      return nullopt;
   }
   return length;
}
