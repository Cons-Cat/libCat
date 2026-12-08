#include <cat/windows>

auto
nt::write_file(handle file, cat::str_view string) -> scaredy_nt<cat::idx> {
   // Like Linux `write()`, an oversized string is written partially.
   cat::uint4 const length = cat::sat_cast<cat::uint4::raw_type>(
      cat::make_raw_arithmetic(string.size())
   );

   io_status_block status_block;
   nt_error const status = nt_write_file(
      file, {}, nullptr, nullptr, &status_block, string.data(), length, nullptr,
      nullptr
   );
   // TODO: A handle opened for asynchronous I/O, such as an inherited pipe,
   // returns `STATUS_PENDING` before `status_block` is written. Wait on `file`
   // then read `status_block.status`, like `WriteFile()` does.
   if (cat::to_underlying(status) < 0) {
      return status;
   }
   return cat::idx(status_block.information);
}
