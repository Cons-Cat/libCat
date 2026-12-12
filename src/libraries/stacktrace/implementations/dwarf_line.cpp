#include "dwarf_line.hpp"

#include <cat/array>
#include <cat/bit>
#include <cat/defer>
#include <cat/span>
#include <cat/string>

// TODO: It may be theoretically possible for a recursive assert to be triggered
// here from `default_assert_handler()`. We should look into that.

namespace cat {
namespace {

struct elf_header {
   cat::array<cat::uint1, 16u> identification;
   cat::uint2 type;
   cat::uint2 machine;
   cat::uint4 version;
   cat::uint8 entry;
   cat::uint8 program_header_offset;
   cat::uint8 section_header_offset;
   cat::uint4 flags;
   cat::uint2 header_size;
   cat::uint2 program_header_size;
   cat::uint2 program_header_count;
   cat::uint2 section_header_size;
   cat::uint2 section_header_count;
   cat::uint2 section_name_index;
};

struct elf_section_header {
   cat::uint4 name;
   cat::uint4 type;
   cat::uint8 flags;
   cat::uint8 address;
   cat::uint8 offset;
   cat::uint8 size;
   cat::uint4 link;
   cat::uint4 info;
   cat::uint8 alignment;
   cat::uint8 entry_size;
};

static_assert(sizeof(elf_header) == 64);
static_assert(sizeof(elf_section_header) == 64);

using dwarf_sections = cat::detail::dwarf_line_context;

struct line_header {
   cat::uint2 version = 0u;
   cat::uint1 address_size = 8u;
   cat::uint1 minimum_instruction_length = 0u;
   cat::uint1 maximum_operations = 1u;
   cat::int1 line_base = 0;
   cat::uint1 line_range = 0u;
   cat::uint1 opcode_base = 0u;
   cat::idx standard_lengths = 0u;
   cat::idx program = 0u;
   cat::idx unit_end = 0u;
   cat::idx files = 0u;
   cat::idx file_count = 0u;
   cat::idx file_formats = 0u;
   cat::idx file_formats_end = 0u;
   cat::idx file_format_count = 0u;
   cat::idx offset_size = 4u;
   cat::idx old_files = 0u;
};

struct line_row {
   cat::uint8 address = 0u;
   cat::uint8 line = 1u;
   cat::uint8 file = 1u;
   cat::uint8 operation = 0u;
};

struct sequence_recorder {
   cat::vec_big<cat::detail::dwarf_line_sequence>& sequences;
   cat::allocator_dyn allocator;
   cat::idx unit;
   bool failed = false;
};

struct reader {
   cat::span<cat::byte const> bytes;
   cat::idx position = 0u;
   cat::idx limit = 0u;

   explicit reader(cat::span<cat::byte const> const& input)
       : bytes(input), limit(input.size()) {
   }

   reader(cat::span<cat::byte const> const& input, cat::idx begin, cat::idx end)
       : bytes(input), position(begin), limit(end) {
   }

   [[nodiscard]]
   auto
   read_unsigned(cat::idx size, cat::uint8& value) -> bool {
      if (size > limit - position) {
         return false;
      }

      value = 0u;

      for (cat::idx index = 0u; index < size; ++index) {
         value |= cat::uint8(bytes[position + index].value) << (index * 8u);
      }

      position += size;
      return true;
   }

   // Read a `T` that is `sizeof(T)` bytes in little-endian order.
   template <is_unsigned_integral T>
   [[nodiscard]]
   auto
   read(T& value) -> bool {
      cat::uint8 wide = 0u;

      if (!read_unsigned(sizeof(T), wide)) {
         return false;
      }

      value = T(wide);
      return true;
   }

   [[nodiscard]]
   auto
   read_uleb(cat::uint8& value) -> bool {
      value = 0u;
      cat::uint1 shift = 0u;

      while (position < limit && shift < 64u) {
         cat::uint1 const part = bytes[position].value;
         ++position;

         // The 10th byte can only hold bit 63, so any other bit of its value
         // would be dropped.
         cat::assert(shift != 63u || (part & 0x7eu) == 0u);
         value |= cat::uint8(part & 0x7fu) << shift;

         if ((part & 0x80u) == 0u) {
            return true;
         }

         shift += 7u;
      }

      return false;
   }

   [[nodiscard]]
   auto
   read_sleb(cat::int8& value) -> bool {
      cat::uint8 result = 0u;
      cat::uint1 shift = 0u;
      cat::uint1 part = 0u;

      do {
         if (position >= limit || shift >= 64u) {
            return false;
         }

         part = bytes[position].value;
         ++position;
         result |= cat::uint8(part & 0x7fu) << shift;
         shift += 7u;
      } while ((part & 0x80u) != 0u);

      if (shift < 64u && (part & 0x40u) != 0u) {
         result |= cat::uint8::max() << shift;
      }

      value = __builtin_bit_cast(cat::int8, result);
      return true;
   }

   [[nodiscard]]
   auto
   skip(cat::idx size) -> bool {
      if (size > limit - position) {
         return false;
      }

      position += size;
      return true;
   }

   [[nodiscard]]
   auto
   read_string(cat::str_view& value) -> bool {
      cat::idx const begin = position;

      while (position < limit && bytes[position] != 0u) {
         ++position;
      }

      if (position == limit) {
         return false;
      }

      cat::maybe<cat::idx> const maybe_length =
         cat::narrow_cast<cat::idx>(position - begin);

      if (maybe_length.is_empty()) {
         return false;
      }

      value = cat::str_view(
         __builtin_bit_cast(char const*, bytes.data() + begin),
         maybe_length.value()
      );

      ++position;
      return true;
   }
};

[[nodiscard]]
auto
contains(cat::span<cat::byte const> bytes, cat::uint8 offset, cat::uint8 size)
   -> bool {
   cat::maybe<cat::idx> const maybe_offset = cat::narrow_cast<cat::idx>(offset);
   cat::maybe<cat::idx> const maybe_size = cat::narrow_cast<cat::idx>(size);

   if (maybe_offset.is_empty() || maybe_size.is_empty()) {
      return false;
   }

   return maybe_offset.value() <= bytes.size()
          && maybe_size.value() <= bytes.size() - maybe_offset.value();
}

[[nodiscard]]
auto
bounded_string(cat::span<cat::byte const> bytes, cat::uint8 offset)
   -> cat::str_view {
   cat::maybe<cat::idx> const maybe_offset = cat::narrow_cast<cat::idx>(offset);

   if (maybe_offset.is_empty() || maybe_offset.value() >= bytes.size()) {
      return {};
   }

   reader input(bytes, maybe_offset.value(), bytes.size());
   cat::str_view result;

   if (!input.read_string(result)) {
      return {};
   }

   return result;
}

[[nodiscard]]
auto
section_name(
   cat::span<cat::byte const> elf, elf_section_header const& strings,
   cat::uint4 offset
) -> cat::str_view {
   if (offset >= strings.size || !contains(elf, strings.offset, strings.size)) {
      return {};
   }

   return bounded_string(elf, strings.offset + offset);
}

[[nodiscard]]
auto
find_sections(cat::span<cat::byte const> elf) noexcept(
   !__has_feature(cxx_exceptions)
) -> dwarf_sections {
   if (elf.size() < sizeof(elf_header)) {
      return {};
   }

   auto const* const p_header =
      __builtin_bit_cast(elf_header const*, elf.data());
   cat::uint8 const sections_size =
      cat::uint8(p_header->section_header_count) * sizeof(elf_section_header);

   if (
      p_header->section_header_size != sizeof(elf_section_header)
      || p_header->section_name_index >= p_header->section_header_count
      || !contains(elf, p_header->section_header_offset, sections_size)
   ) {
      return {};
   }

   auto const* const p_sections = __builtin_bit_cast(
      elf_section_header const*,
      elf.data()
         + cat::narrow_cast<cat::idx>(p_header->section_header_offset).assert()
   );

   elf_section_header const& names =
      p_sections[cat::idx(p_header->section_name_index)];
   dwarf_sections result;

   for (cat::idx index = 0u; index < p_header->section_header_count; ++index) {
      elf_section_header const& section = p_sections[index];

      if (!contains(elf, section.offset, section.size)) {
         continue;
      }

      cat::str_view const name = section_name(elf, names, section.name);
      cat::span<cat::byte const> const bytes(
         elf.data() + cat::narrow_cast<cat::idx>(section.offset).assert(),
         cat::narrow_cast<cat::idx>(section.size).assert()
      );

      if (name == ".debug_line") {
         result.line = bytes;
      } else if (name == ".debug_line_str") {
         result.line_strings = bytes;
      } else if (name == ".debug_str") {
         result.strings = bytes;
      } else if (name == ".debug_info") {
         result.info = bytes;
      } else if (name == ".debug_abbrev") {
         result.abbreviations = bytes;
      } else if (name == ".debug_str_offsets") {
         result.string_offsets = bytes;
      } else if (name == ".debug_addr") {
         result.addresses = bytes;
      } else if (name == ".debug_rnglists") {
         result.range_lists = bytes;
      } else if (name == ".debug_ranges") {
         result.ranges = bytes;
      }
   }

   return result;
}

[[nodiscard]]
auto
read_offset(reader& input, cat::idx size, cat::uint8& value) -> bool {
   return input.read_unsigned(size, value);
}

[[nodiscard]]
auto
skip_block(reader& input, cat::idx length_size) -> bool {
   cat::uint8 length = 0u;

   if (!input.read_unsigned(length_size, length)) {
      return false;
   }

   cat::maybe<cat::idx> const maybe_count = cat::narrow_cast<cat::idx>(length);
   return maybe_count.has_value() && input.skip(maybe_count.value());
}

[[nodiscard]]
auto
skip_uleb_block(reader& input) -> bool {
   cat::uint8 length = 0u;

   if (!input.read_uleb(length)) {
      return false;
   }

   cat::maybe<cat::idx> const maybe_count = cat::narrow_cast<cat::idx>(length);
   return maybe_count.has_value() && input.skip(maybe_count.value());
}

[[nodiscard]]
auto
skip_form(
   reader& input, cat::uint8 form, cat::idx offset_size, cat::idx address_size
) -> bool {
   cat::uint8 value = 0u;

   switch (form.raw) {
      case 0x01u:
         return input.skip(address_size);
      case 0x03u:
         return skip_block(input, 2u);
      case 0x04u:
         return skip_block(input, 4u);
      case 0x05u:
         return input.skip(2u);
      case 0x06u:
         return input.skip(4u);
      case 0x07u:
         return input.skip(8u);
      case 0x08u:
         {
            cat::str_view ignored;
            return input.read_string(ignored);
         }
      case 0x09u:
         [[fallthrough]];
      case 0x18u:
         return skip_uleb_block(input);
      case 0x0au:
         return skip_block(input, 1u);
      case 0x0bu:
         [[fallthrough]];
      case 0x0cu:
         [[fallthrough]];
      case 0x11u:
         return input.skip(1u);
      case 0x12u:
         return input.skip(2u);
      case 0x13u:
         return input.skip(4u);
      case 0x14u:
         return input.skip(8u);
      case 0x0du:
         {
            cat::int8 signed_value = 0;
            return input.read_sleb(signed_value);
         }
      case 0x0eu:
         [[fallthrough]];
      case 0x10u:
         [[fallthrough]];
      case 0x17u:
         [[fallthrough]];
      case 0x1du:
         [[fallthrough]];
      case 0x1fu:
         return input.skip(offset_size);
      case 0x0fu:
         [[fallthrough]];
      case 0x15u:
         [[fallthrough]];
      case 0x1au:
         [[fallthrough]];
      case 0x1bu:
         [[fallthrough]];
      case 0x22u:
         [[fallthrough]];
      case 0x23u:
         return input.read_uleb(value);
      case 0x1eu:
         return input.skip(16u);
      case 0x19u:
         [[fallthrough]];
      case 0x21u:
         return true;
      case 0x20u:
         return input.skip(8u);
      case 0x25u:
         [[fallthrough]];
      case 0x29u:
         return input.skip(1u);
      case 0x26u:
         [[fallthrough]];
      case 0x2au:
         return input.skip(2u);
      case 0x27u:
         [[fallthrough]];
      case 0x2bu:
         return input.skip(3u);
      case 0x28u:
         [[fallthrough]];
      case 0x2cu:
         return input.skip(4u);
      default:
         return false;
   }
}

[[nodiscard]]
auto
read_format(reader& input, cat::uint8& content, cat::uint8& form) -> bool {
   if (!input.read_uleb(content) || !input.read_uleb(form)) {
      return false;
   }

   if (form == 0x21u) {
      cat::int8 implicit_value = 0;
      return input.read_sleb(implicit_value);
   }

   return true;
}

[[nodiscard]]
auto
read_form_string(
   reader& input, cat::uint8 form, cat::idx offset_size,
   dwarf_sections const& sections, cat::str_view& value
) -> bool {
   if (form == 0x08u) {
      return input.read_string(value);
   }

   cat::uint8 offset = 0u;

   if (
      (form != 0x0eu && form != 0x1fu)
      || !read_offset(input, offset_size, offset)
   ) {
      return false;
   }

   value = bounded_string(
      form == 0x1fu ? sections.line_strings : sections.strings, offset
   );

   return !value.is_empty();
}

[[nodiscard]]
auto
parse_v5_table(
   reader& input, cat::idx offset_size, cat::idx address_size,
   line_header& header
) -> bool {
   cat::uint1 directory_format_count = 0u;

   if (!input.read(directory_format_count)) {
      return false;
   }

   cat::idx const directory_formats = input.position;

   for (cat::idx index = 0u; index < directory_format_count; ++index) {
      cat::uint8 content = 0u;
      cat::uint8 form = 0u;

      if (!read_format(input, content, form)) {
         return false;
      }
   }

   cat::idx const directory_entries = input.position;
   cat::uint8 directory_count = 0u;

   if (!input.read_uleb(directory_count)) {
      return false;
   }

   for (cat::uint8 entry = 0u; entry < directory_count; ++entry) {
      reader formats(input.bytes, directory_formats, directory_entries);

      for (cat::idx index = 0u; index < directory_format_count; ++index) {
         cat::uint8 content = 0u;
         cat::uint8 form = 0u;

         if (
            !read_format(formats, content, form)
            || !skip_form(input, form, offset_size, address_size)
         ) {
            return false;
         }
      }
   }

   cat::uint1 file_format_count = 0u;

   if (!input.read(file_format_count)) {
      return false;
   }

   header.file_formats = input.position;
   header.file_format_count = file_format_count;

   for (cat::idx index = 0u; index < file_format_count; ++index) {
      cat::uint8 content = 0u;
      cat::uint8 form = 0u;

      if (!read_format(input, content, form)) {
         return false;
      }
   }

   cat::idx const formats_end = input.position;
   header.file_formats_end = formats_end;
   cat::uint8 file_count = 0u;

   if (!input.read_uleb(file_count)) {
      return false;
   }

   header.files = input.position;
   cat::maybe<cat::idx> const maybe_count =
      cat::narrow_cast<cat::idx>(file_count);

   if (maybe_count.is_empty()) {
      return false;
   }

   header.file_count = maybe_count.value();

   for (cat::uint8 entry = 0u; entry < file_count; ++entry) {
      reader formats(input.bytes, header.file_formats, formats_end);

      for (cat::idx index = 0u; index < file_format_count; ++index) {
         cat::uint8 content = 0u;
         cat::uint8 form = 0u;

         if (
            !read_format(formats, content, form)
            || !skip_form(input, form, offset_size, address_size)
         ) {
            return false;
         }
      }
   }

   return true;
}

[[nodiscard]]
auto
parse_old_table(reader& input, line_header& header) -> bool {
   cat::str_view entry;

   do {
      if (!input.read_string(entry)) {
         return false;
      }
   } while (!entry.is_empty());

   header.old_files = input.position;

   while (true) {
      if (!input.read_string(entry)) {
         return false;
      }

      if (entry.is_empty()) {
         return true;
      }

      cat::uint8 ignored = 0u;

      if (
         !input.read_uleb(ignored) || !input.read_uleb(ignored)
         || !input.read_uleb(ignored)
      ) {
         return false;
      }

      ++header.file_count;
   }
}

[[nodiscard]]
auto
parse_header(
   dwarf_sections const& sections, cat::idx unit_start, line_header& header,
   cat::idx& next_unit
) -> bool {
   reader input(sections.line, unit_start, sections.line.size());
   cat::uint4 initial_length = 0u;

   if (!input.read(initial_length)) {
      return false;
   }

   cat::idx offset_size = 4u;
   cat::uint8 unit_length = initial_length;

   if (initial_length == cat::uint4::max()) {
      offset_size = 8u;

      if (!input.read_unsigned(8u, unit_length)) {
         return false;
      }
   } else if (initial_length >= 0xfffffff0u) {
      return false;
   }

   header.offset_size = offset_size;
   cat::maybe<cat::idx> const maybe_unit_bytes =
      cat::narrow_cast<cat::idx>(unit_length);

   if (
      maybe_unit_bytes.is_empty()
      || maybe_unit_bytes.value() > input.limit - input.position
   ) {
      return false;
   }

   header.unit_end = input.position + maybe_unit_bytes.value();
   next_unit = header.unit_end;
   input.limit = header.unit_end;

   if (
      !input.read(header.version) || header.version < 2u || header.version > 5u
   ) {
      return false;
   }

   if (header.version == 5u) {
      cat::uint1 segment_size = 0u;

      if (
         !input.read(header.address_size) || !input.read(segment_size)
         || segment_size != 0u
      ) {
         return false;
      }
   }

   cat::uint8 header_length = 0u;

   if (!read_offset(input, offset_size, header_length)) {
      return false;
   }

   cat::maybe<cat::idx> const maybe_header_bytes =
      cat::narrow_cast<cat::idx>(header_length);

   if (maybe_header_bytes.is_empty()) {
      return false;
   }

   cat::idx const header_end = input.position + maybe_header_bytes.value();

   if (header_end > input.limit) {
      return false;
   }

   cat::uint1 default_statement = 0u;
   cat::uint1 raw_line_base = 0u;

   if (!input.read(header.minimum_instruction_length)) {
      return false;
   }

   if (header.version >= 4u && !input.read(header.maximum_operations)) {
      return false;
   }

   if (
      header.maximum_operations == 0u || !input.read(default_statement)
      || !input.read(raw_line_base) || !input.read(header.line_range)
      || !input.read(header.opcode_base) || header.line_range == 0u
      || header.opcode_base == 0u
   ) {
      return false;
   }

   header.line_base = __builtin_bit_cast(cat::int1, raw_line_base);
   header.standard_lengths = input.position;

   if (!input.skip(header.opcode_base - 1u)) {
      return false;
   }

   bool const valid_table =
      header.version == 5u
         ? parse_v5_table(input, offset_size, header.address_size, header)
         : parse_old_table(input, header);

   if (!valid_table || input.position != header_end) {
      return false;
   }

   header.program = header_end;
   return true;
}

[[nodiscard]]
auto
v5_file(
   dwarf_sections const& sections, line_header const& header,
   cat::uint8 file_index
) -> cat::str_view {
   if (file_index >= header.file_count) {
      return {};
   }

   reader input(sections.line, header.files, header.program);

   for (cat::uint8 entry = 0u; entry <= file_index; ++entry) {
      reader formats(
         sections.line, header.file_formats, header.file_formats_end
      );

      cat::str_view result;

      for (cat::idx index = 0u; index < header.file_format_count; ++index) {
         cat::uint8 content = 0u;
         cat::uint8 form = 0u;

         if (!read_format(formats, content, form)) {
            return {};
         }

         if (content == 1u) {
            cat::str_view path;

            if (!read_form_string(
                   input, form, header.offset_size, sections, path
                )) {
               return {};
            }

            if (entry == file_index) {
               result = path;
            }
         } else if (!skip_form(
                       input, form, header.offset_size, header.address_size
                    )) {
            return {};
         }
      }

      if (entry == file_index) {
         return result;
      }
   }

   return {};
}

[[nodiscard]]
auto
old_file(
   dwarf_sections const& sections, line_header const& header,
   cat::uint8 file_index
) -> cat::str_view {
   if (file_index == 0u || file_index > header.file_count) {
      return {};
   }

   reader input(sections.line, header.old_files, header.program);

   for (cat::uint8 entry = 1u; entry <= file_index; ++entry) {
      cat::str_view path;
      cat::uint8 ignored = 0u;

      if (
         !input.read_string(path) || path.is_empty()
         || !input.read_uleb(ignored) || !input.read_uleb(ignored)
         || !input.read_uleb(ignored)
      ) {
         return {};
      }

      if (entry == file_index) {
         return path;
      }
   }

   return {};
}

[[nodiscard]]
auto
file_name(
   dwarf_sections const& sections, line_header const& header,
   cat::uint8 file_index
) -> cat::str_view {
   return header.version == 5u ? v5_file(sections, header, file_index)
                               : old_file(sections, header, file_index);
}

void
advance_address(
   line_row& row, line_header const& header, cat::uint8 operations
) {
   cat::uint8 const combined = row.operation + operations;
   row.address += cat::uint8(header.minimum_instruction_length)
                  * (combined / header.maximum_operations);
   row.operation = combined % header.maximum_operations;
}

[[nodiscard]]
auto
add_line(cat::uint8& line, cat::int8 delta) -> bool {
   cat::maybe<cat::int8> const maybe_signed = cat::narrow_cast<cat::int8>(line);

   if (maybe_signed.is_empty()) {
      return false;
   }

   cat::maybe<cat::uint8> const maybe_updated =
      cat::narrow_cast<cat::uint8>(maybe_signed.value() + delta);

   if (maybe_updated.is_empty()) {
      return false;
   }

   line = maybe_updated.value();
   return true;
}

[[nodiscard]]
auto
matches_row(
   dwarf_sections const& sections, line_header const& header,
   line_row const& previous, line_row const& current, cat::uint8 address,
   bool previous_valid
) -> cat::detail::source_location {
   if (
      previous_valid && address >= previous.address && address < current.address
   ) {
      return {
         .file = file_name(sections, header, previous.file),
         .line = previous.line,
      };
   }

   return {};
}

[[nodiscard]]
auto
run_program(
   dwarf_sections const& sections, line_header const& header,
   cat::uint8 address, cat::idx program,
   sequence_recorder* _Nullable p_recorder = nullptr
) -> cat::detail::source_location {
   reader input(sections.line, program, header.unit_end);
   line_row row;
   line_row previous;
   bool previous_valid = false;
   cat::idx sequence_program = program;
   cat::uint8 sequence_begin = 0u;
   bool has_sequence_begin = false;

   while (input.position < input.limit) {
      cat::uint1 opcode = 0u;

      if (!input.read(opcode)) {
         return {};
      }

      bool emit = false;
      bool end_sequence = false;

      if (opcode == 0u) {
         cat::uint8 length = 0u;

         if (!input.read_uleb(length) || length == 0u) {
            return {};
         }

         cat::maybe<cat::idx> const maybe_count =
            cat::narrow_cast<cat::idx>(length);

         if (
            maybe_count.is_empty()
            || maybe_count.value() > input.limit - input.position
         ) {
            return {};
         }

         cat::idx const extended_end = input.position + maybe_count.value();
         cat::uint1 extended = 0u;

         if (!input.read(extended)) {
            return {};
         }

         if (extended == 1u) {
            emit = true;
            end_sequence = true;
         } else if (extended == 2u) {
            cat::uint8 new_address = 0u;
            cat::maybe<cat::idx> const maybe_remaining =
               cat::narrow_cast<cat::idx>(extended_end - input.position);

            if (
               maybe_remaining.is_empty()
               || !input.read_unsigned(maybe_remaining.value(), new_address)
            ) {
               return {};
            }

            row.address = new_address;
            row.operation = 0u;
         }

         input.position = extended_end;
      } else if (opcode < header.opcode_base) {
         cat::uint8 operand = 0u;
         cat::int8 signed_operand = 0;

         switch (opcode.raw) {
            case 1u:
               emit = true;
               break;
            case 2u:
               if (!input.read_uleb(operand)) {
                  return {};
               }

               advance_address(row, header, operand);
               break;
            case 3u:
               if (
                  !input.read_sleb(signed_operand)
                  || !add_line(row.line, signed_operand)
               ) {
                  return {};
               }

               break;
            case 4u:
               if (!input.read_uleb(row.file)) {
                  return {};
               }

               break;
            case 5u:
               [[fallthrough]];
            case 12u:
               if (!input.read_uleb(operand)) {
                  return {};
               }

               break;
            case 8u:
               advance_address(
                  row, header, (255u - header.opcode_base) / header.line_range
               );

               break;
            case 9u:
               {
                  cat::uint2 fixed = 0u;

                  if (!input.read(fixed)) {
                     return {};
                  }

                  row.address += fixed;
                  row.operation = 0u;
                  break;
               }
            default:
               {
                  reader lengths(
                     sections.line, header.standard_lengths, header.program
                  );

                  lengths.position += opcode - 1u;
                  cat::uint1 operand_count = 0u;

                  if (!lengths.read(operand_count)) {
                     return {};
                  }

                  for (cat::idx index = 0u; index < operand_count; ++index) {
                     if (!input.read_uleb(operand)) {
                        return {};
                     }
                  }

                  break;
               }
         }
      } else {
         cat::uint8 const adjusted = opcode - header.opcode_base;
         advance_address(row, header, adjusted / header.line_range);
         cat::maybe<cat::int8> const maybe_remainder =
            cat::narrow_cast<cat::int8>(adjusted % header.line_range);

         if (
            maybe_remainder.is_empty()
            || !add_line(
               row.line, cat::int8(header.line_base) + maybe_remainder.value()
            )
         ) {
            return {};
         }

         emit = true;
      }

      if (emit) {
         if (p_recorder == nullptr) {
            cat::detail::source_location const found = matches_row(
               sections, header, previous, row, address, previous_valid
            );

            if (found.line != 0u) {
               return found;
            }
         } else if (!has_sequence_begin && !end_sequence) {
            sequence_begin = row.address;
            has_sequence_begin = true;
         }

         if (end_sequence) {
            if (
               p_recorder != nullptr && has_sequence_begin
               && row.address > sequence_begin
               && p_recorder->sequences
                     .push_back(
                        p_recorder->allocator,
                        {
                           .begin = sequence_begin,
                           .end = row.address,
                           .unit = p_recorder->unit,
                           .program = sequence_program,
                        }
                     )
                     .is_empty()
            ) {
               p_recorder->failed = true;
               return {};
            }

            row = {};
            row.line = 1u;
            row.file = 1u;
            previous_valid = false;
            sequence_program = input.position;
            has_sequence_begin = false;
         } else {
            previous = row;
            previous_valid = true;
         }
      }
   }

   return {};
}

[[nodiscard]]
auto
resolve_unit(
   dwarf_sections const& sections, cat::idx offset, cat::uint8 address,
   cat::idx program, cat::idx& next
) -> cat::detail::source_location {
   line_header header;

   if (!parse_header(sections, offset, header, next)) {
      return {};
   }

   return run_program(sections, header, address, program);
}

void
sift_sequence_heap(
   cat::vec_big<cat::detail::dwarf_line_sequence>& sequences, cat::idx root,
   cat::idx end
) {
   while (root * 2u + 1u < end) {
      cat::idx child = root * 2u + 1u;

      if (
         child + 1u < end
         && sequences[child].begin < sequences[child + 1u].begin
      ) {
         ++child;
      }

      if (sequences[child].begin <= sequences[root].begin) {
         return;
      }

      cat::swap(sequences[root], sequences[child]);
      root = child;
   }
}

void
sort_sequences(cat::vec_big<cat::detail::dwarf_line_sequence>& sequences) {
   for (cat::idx parent = sequences.size() / 2u; parent > 0u;) {
      parent = cat::idx(parent - 1u);
      sift_sequence_heap(sequences, parent, sequences.size());
   }

   for (cat::idx end = sequences.size(); end > 1u;) {
      end = cat::idx(end - 1u);
      cat::swap(sequences[0u], sequences[end]);
      sift_sequence_heap(sequences, 0u, end);
   }
}

auto
build_sequence_index(
   dwarf_sections& sections,
   cat::allocator_dyn allocator [[clang::lifetimebound]]
) -> bool {
   for (cat::idx offset = 0u; offset < sections.line.size();) {
      cat::idx next = sections.line.size();
      line_header header;

      if (!parse_header(sections, offset, header, next)) {
         if (next <= offset) {
            break;
         }

         offset = next;
         continue;
      }

      sequence_recorder recorder{
         .sequences = sections.sequences,
         .allocator = allocator,
         .unit = offset,
      };

      auto _ = run_program(
         sections, header, cat::uint8::max(), header.program, &recorder
      );

      if (recorder.failed) {
         sections.sequences.free(allocator);
         return false;
      }

      offset = next;
   }

   sort_sequences(sections.sequences);
   return true;
}

// One unit in `.debug_info`, with the bases its root entry declares.
struct info_unit {
   cat::idx begin = 0u;
   cat::idx end = 0u;
   cat::idx offset_size = 4u;
   cat::idx address_size = 8u;
   cat::idx abbreviations = 0u;
   cat::uint2 version = 0u;
   bool has_code = false;
   cat::uint8 base_address = 0u;
   cat::uint8 string_offsets_base = 0u;
   cat::uint8 addresses_base = 0u;
   cat::uint8 range_lists_base = 0u;
   // Where each abbreviation's declaration follows its code. Without this,
   // the table is scanned for every entry.
   cat::span<cat::idx const> abbreviation_index;
};

// A `form` of 0 marks an attribute that the entry does not have.
struct attribute {
   cat::uint8 form = 0u;
   cat::uint8 value = 0u;
};

// The attributes of an entry in `.debug_info` that locate inlined calls. A
// `tag` of 0 marks the end of a list of siblings.
struct info_entry {
   cat::uint8 tag = 0u;
   bool has_children = false;
   attribute name;
   attribute linkage_name;
   attribute origin;
   attribute low_pc;
   attribute high_pc;
   attribute ranges;
   attribute call_file;
   attribute call_line;
   attribute line_program;
   attribute string_offsets_base;
   attribute addresses_base;
   attribute range_lists_base;
};

// Inlined calls are resolved only while a stack trace is formatted, so this
// code is optimized for size rather than speed.
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)

// Read an attribute value that fits in 8 bytes. Strings in `.debug_info` read
// as their offset, and other values that do not fit are skipped.
[[nodiscard]]
auto
read_attribute(
   reader& input, cat::uint8 form, info_unit const& unit, cat::uint8& value
) -> bool {
   cat::idx const begin = input.position;

   if (!skip_form(input, form, unit.offset_size, unit.address_size)) {
      return false;
   }

   reader encoded(input.bytes, begin, input.position);
   value = 0u;

   switch (form.raw) {
      case 0x08u:
         value = begin;
         return true;
      case 0x0fu:
         [[fallthrough]];
      case 0x15u:
         [[fallthrough]];
      case 0x1au:
         [[fallthrough]];
      case 0x1bu:
         [[fallthrough]];
      case 0x22u:
         [[fallthrough]];
      case 0x23u:
         return encoded.read_uleb(value);
      default:
         {
            cat::idx const size = cat::idx(input.position - begin);

            if (size > 8u) {
               return true;
            }

            return encoded.read_unsigned(size, value);
         }
   }
}

// Skip the tag, children flag, and attribute specifications of an abbreviation.
[[nodiscard]]
auto
skip_abbreviation(reader& input) -> bool {
   cat::uint8 tag = 0u;
   cat::uint1 children = 0u;

   if (!input.read_uleb(tag) || !input.read(children)) {
      return false;
   }

   cat::uint8 name = 0u;
   cat::uint8 form = 0u;

   do {
      if (!read_format(input, name, form)) {
         return false;
      }
   } while (name != 0u || form != 0u);

   return true;
}

[[nodiscard]]
auto
index_abbreviations(
   cat::allocator_dyn allocator, dwarf_sections const& sections,
   info_unit const& unit, cat::vec_big<cat::idx>& index
) -> bool {
   reader input(
      sections.abbreviations, unit.abbreviations, sections.abbreviations.size()
   );

   while (true) {
      cat::uint8 code = 0u;

      if (!input.read_uleb(code)) {
         return false;
      }

      if (code == 0u) {
         return true;
      }

      // Codes are numbered from 1, so a much larger one is not worth a slot
      // for every code below it.
      if (code > 0xffffu) {
         return false;
      }

      cat::idx const slot = cat::idx(code);

      if (
         slot >= index.size()
         && index.resize(allocator, slot + 1u, 0u).is_empty()
      ) {
         return false;
      }

      index[slot] = input.position;

      if (!skip_abbreviation(input)) {
         return false;
      }
   }
}

[[nodiscard]]
auto
find_abbreviation(
   dwarf_sections const& sections, info_unit const& unit, cat::uint8 code,
   reader& input, info_entry& entry
) -> bool {
   input = reader(
      sections.abbreviations, unit.abbreviations, sections.abbreviations.size()
   );

   if (
      code < unit.abbreviation_index.size()
      && unit.abbreviation_index[cat::idx(code)] != 0u
   ) {
      input.position = unit.abbreviation_index[cat::idx(code)];
   } else {
      while (true) {
         cat::uint8 current = 0u;

         if (!input.read_uleb(current) || current == 0u) {
            return false;
         }

         if (current == code) {
            break;
         }

         if (!skip_abbreviation(input)) {
            return false;
         }
      }
   }

   cat::uint1 children = 0u;

   if (!input.read_uleb(entry.tag) || !input.read(children)) {
      return false;
   }

   entry.has_children = children != 0u;
   return true;
}

[[nodiscard]]
auto
entry_attribute(info_entry& entry [[clang::lifetimebound]], cat::uint8 name)
   -> attribute* _Nullable {
   switch (name.raw) {
      case 0x03u:
         return &entry.name;
      case 0x10u:
         return &entry.line_program;
      case 0x11u:
         return &entry.low_pc;
      case 0x12u:
         return &entry.high_pc;
      case 0x31u:
         [[fallthrough]];
      case 0x47u:
         return &entry.origin;
      case 0x55u:
         return &entry.ranges;
      case 0x58u:
         return &entry.call_file;
      case 0x59u:
         return &entry.call_line;
      case 0x6eu:
         [[fallthrough]];
      case 0x2007u:
         return &entry.linkage_name;
      case 0x72u:
         return &entry.string_offsets_base;
      case 0x73u:
         return &entry.addresses_base;
      case 0x74u:
         return &entry.range_lists_base;
      default:
         return nullptr;
   }
}

[[nodiscard]]
auto
read_entry(
   dwarf_sections const& sections, info_unit const& unit, reader& input,
   info_entry& entry
) -> bool {
   entry = {};
   cat::uint8 code = 0u;

   if (!input.read_uleb(code)) {
      return false;
   }

   if (code == 0u) {
      return true;
   }

   reader specifications(sections.abbreviations);

   if (!find_abbreviation(sections, unit, code, specifications, entry)) {
      return false;
   }

   while (true) {
      cat::uint8 name = 0u;
      attribute value;

      if (
         !specifications.read_uleb(name)
         || !specifications.read_uleb(value.form)
      ) {
         return false;
      }

      if (name == 0u && value.form == 0u) {
         return true;
      }

      if (value.form == 0x21u) {
         cat::int8 implicit_value = 0;

         if (!specifications.read_sleb(implicit_value)) {
            return false;
         }

         value.value = __builtin_bit_cast(cat::uint8, implicit_value);
      } else if (!read_attribute(input, value.form, unit, value.value)) {
         return false;
      }

      attribute* const p_attribute = entry_attribute(entry, name);

      if (p_attribute != nullptr) {
         *p_attribute = value;
      }
   }
}

// Read an element of an indexed table, such as `.debug_addr` or
// `.debug_str_offsets`.
[[nodiscard]]
auto
read_indexed(
   cat::span<cat::byte const> section, cat::uint8 base, cat::uint8 index,
   cat::idx size, cat::uint8& value
) -> bool {
   cat::uint8 const offset = base + index * size;

   if (!contains(section, offset, size)) {
      return false;
   }

   reader input(section, cat::idx(offset), section.size());
   return input.read_unsigned(size, value);
}

[[nodiscard]]
auto
entry_string(
   dwarf_sections const& sections, info_unit const& unit, attribute value
) -> cat::str_view {
   switch (value.form.raw) {
      case 0x08u:
         return bounded_string(sections.info, value.value);
      case 0x0eu:
         return bounded_string(sections.strings, value.value);
      case 0x1fu:
         return bounded_string(sections.line_strings, value.value);
      case 0x1au:
         [[fallthrough]];
      case 0x25u:
         [[fallthrough]];
      case 0x26u:
         [[fallthrough]];
      case 0x27u:
         [[fallthrough]];
      case 0x28u:
         {
            cat::uint8 offset = 0u;

            if (!read_indexed(
                   sections.string_offsets, unit.string_offsets_base,
                   value.value, unit.offset_size, offset
                )) {
               return {};
            }

            return bounded_string(sections.strings, offset);
         }
      default:
         return {};
   }
}

[[nodiscard]]
auto
entry_address(
   dwarf_sections const& sections, info_unit const& unit, attribute value,
   cat::uint8& address
) -> bool {
   switch (value.form.raw) {
      case 0x01u:
         address = value.value;
         return true;
      case 0x1bu:
         [[fallthrough]];
      case 0x29u:
         [[fallthrough]];
      case 0x2au:
         [[fallthrough]];
      case 0x2bu:
         [[fallthrough]];
      case 0x2cu:
         return read_indexed(
            sections.addresses, unit.addresses_base, value.value,
            unit.address_size, address
         );
      default:
         return false;
   }
}

// Whether a range list covers an address. DWARF 5 lists are in
// `.debug_rnglists`, and older ones are in `.debug_ranges`.
[[nodiscard]]
auto
range_list_contains(
   dwarf_sections const& sections, info_unit const& unit, cat::uint8 offset,
   cat::uint8 address
) -> bool {
   bool const is_old = unit.version < 5u;
   cat::span<cat::byte const> const section =
      is_old ? sections.ranges : sections.range_lists;

   if (!contains(section, offset, 0u)) {
      return false;
   }

   reader input(section, cat::idx(offset), section.size());
   cat::uint8 const base_selection =
      cat::uint8::max() >> (64u - unit.address_size * 8u);
   cat::uint8 base = unit.base_address;

   while (true) {
      // An older entry is a pair of addresses, like `DW_RLE_start_end`.
      cat::uint1 kind = 6u;

      if ((!is_old && !input.read(kind)) || kind == 0u || kind > 7u) {
         return false;
      }

      // `DW_RLE_base_addressx` and `DW_RLE_base_address` have one operand.
      bool const is_base = kind == 1u || kind == 5u;
      bool const has_length = kind == 3u || kind == 7u;
      cat::array<cat::uint8, 2u> bounds = {0u, 0u};

      for (cat::idx index = 0u; index < (is_base ? 1u : 2u); ++index) {
         bool const is_length = has_length && index == 1u;

         // Operands are addresses from kind 5, indices into `.debug_addr` up
         // to kind 3, and otherwise ULEB128.
         bool const is_address = kind >= 5u && !is_length;
         bool const is_index = kind <= 3u && !is_length;

         if (
            is_address ? !input.read_unsigned(unit.address_size, bounds[index])
                       : !input.read_uleb(bounds[index])
         ) {
            return false;
         }

         if (
            is_index
            && !entry_address(
               sections, unit, {0x1bu, bounds[index]}, bounds[index]
            )
         ) {
            return false;
         }
      }

      if (is_old && bounds[0u] == 0u && bounds[1u] == 0u) {
         return false;
      }

      if (is_old && bounds[0u] == base_selection) {
         base = bounds[1u];
         continue;
      }

      if (is_base) {
         base = bounds[0u];
         continue;
      }

      if (is_old || kind == 4u) {
         bounds[0u] += base;
         bounds[1u] += base;
      } else if (has_length) {
         bounds[1u] += bounds[0u];
      }

      if (address >= bounds[0u] && address < bounds[1u]) {
         return true;
      }
   }
}

[[nodiscard]]
auto
entry_contains(
   dwarf_sections const& sections, info_unit const& unit,
   info_entry const& entry, cat::uint8 address
) -> bool {
   cat::uint8 low = 0u;

   if (
      entry.high_pc.form != 0u
      && entry_address(sections, unit, entry.low_pc, low)
   ) {
      cat::uint8 high = low + entry.high_pc.value;

      if (entry_address(sections, unit, entry.high_pc, high) && high < low) {
         return false;
      }

      return address >= low && address < high;
   }

   if (entry.ranges.form == 0u) {
      return false;
   }

   cat::uint8 offset = entry.ranges.value;

   if (entry.ranges.form == 0x23u) {
      if (!read_indexed(
             sections.range_lists, unit.range_lists_base, offset,
             unit.offset_size, offset
          )) {
         return false;
      }

      offset += unit.range_lists_base;
   }

   return range_list_contains(sections, unit, offset, address);
}

// Read a unit's header and root entry, leaving the reader at the root's
// children.
[[nodiscard]]
auto
parse_unit(
   dwarf_sections const& sections, cat::idx offset, info_unit& unit,
   info_entry& root, reader& input
) -> bool {
   unit = {};
   unit.begin = offset;
   input = reader(sections.info, offset, sections.info.size());
   cat::uint4 initial_length = 0u;

   if (!input.read(initial_length)) {
      return false;
   }

   cat::uint8 unit_length = initial_length;

   if (initial_length == cat::uint4::max()) {
      unit.offset_size = 8u;

      if (!input.read_unsigned(8u, unit_length)) {
         return false;
      }
   } else if (initial_length >= 0xfffffff0u) {
      return false;
   }

   if (!contains(sections.info, input.position, unit_length)) {
      return false;
   }

   unit.end = input.position + cat::idx(unit_length);
   input.limit = unit.end;

   cat::uint1 unit_type = 1u;
   cat::uint1 address_size = 0u;
   cat::uint8 abbreviations = 0u;

   if (!input.read(unit.version) || unit.version < 2u || unit.version > 5u) {
      return false;
   }

   if (unit.version == 5u) {
      if (
         !input.read(unit_type) || !input.read(address_size)
         || !read_offset(input, unit.offset_size, abbreviations)
      ) {
         return false;
      }
   } else if (
      !read_offset(input, unit.offset_size, abbreviations)
      || !input.read(address_size)
   ) {
      return false;
   }

   cat::maybe<cat::idx> const maybe_abbreviations =
      cat::narrow_cast<cat::idx>(abbreviations);

   // Type units and split units describe no code here.
   if (
      (unit_type != 1u && unit_type != 3u)
      || (address_size != 4u && address_size != 8u)
      || maybe_abbreviations.is_empty()
   ) {
      return true;
   }

   unit.address_size = address_size;
   unit.abbreviations = maybe_abbreviations.value();

   if (!read_entry(sections, unit, input, root)) {
      return false;
   }

   unit.has_code = true;
   unit.string_offsets_base = root.string_offsets_base.value;
   unit.addresses_base = root.addresses_base.value;
   unit.range_lists_base = root.range_lists_base.value;

   if (!entry_address(sections, unit, root.low_pc, unit.base_address)) {
      unit.base_address = 0u;
   }

   return true;
}

// Find the unit that holds an entry in `.debug_info`.
[[nodiscard]]
auto
find_unit(dwarf_sections const& sections, cat::uint8 offset, info_unit& unit)
   -> bool {
   info_entry root;
   reader input(sections.info);

   for (cat::idx begin = 0u; begin < sections.info.size(); begin = unit.end) {
      if (!parse_unit(sections, begin, unit, root, input)) {
         return false;
      }

      if (offset < unit.end) {
         return unit.has_code && offset > begin;
      }
   }

   return false;
}

// Read the names of the function that an entry describes.
void
entry_names(
   dwarf_sections const& sections, info_unit unit, info_entry entry,
   cat::detail::dwarf_inlined_call& call
) {
   // Inlined calls reach their name through `DW_AT_abstract_origin`, and member
   // functions through a further `DW_AT_specification`.
   for (cat::idx hop = 0u; hop < 4u; ++hop) {
      if (entry.linkage_name.form != 0u || entry.origin.form == 0u) {
         call.linkage_name = entry_string(sections, unit, entry.linkage_name);
         call.name = entry_string(sections, unit, entry.name);
         return;
      }

      cat::uint8 offset = entry.origin.value;

      // `DW_FORM_ref_addr` can refer to another unit.
      if (entry.origin.form == 0x10u) {
         if (!find_unit(sections, offset, unit)) {
            return;
         }
      } else {
         offset += unit.begin;
      }

      if (offset >= unit.end) {
         return;
      }

      reader input(sections.info, cat::idx(offset), unit.end);

      if (!read_entry(sections, unit, input, entry)) {
         return;
      }
   }
}

[[nodiscard]]
auto
resolve_inlined_calls(
   cat::allocator_dyn allocator, dwarf_sections const& sections, info_unit unit,
   info_entry const& root, reader& input, cat::uint8 address,
   cat::span<cat::detail::dwarf_inlined_call> calls
) -> cat::idx {
   cat::vec_big<cat::idx> abbreviation_index;
   $defer {
      abbreviation_index.free(allocator);
   };

   if (index_abbreviations(allocator, sections, unit, abbreviation_index)) {
      unit.abbreviation_index = abbreviation_index;
   }

   [[clang::uninitialized]]
   cat::array<info_entry, cat::detail::max_dwarf_inlined_calls> entries;
   cat::idx count = 0u;
   cat::idx depth = 1u;
   cat::idx outermost_depth = 0u;

   while (depth > 0u && input.position < input.limit) {
      info_entry entry;

      if (!read_entry(sections, unit, input, entry)) {
         return 0u;
      }

      if (entry.tag == 0u) {
         depth = cat::idx(depth - 1u);

         // Every call inlined at this address is nested in the outermost one.
         if (count > 0u && depth < outermost_depth) {
            break;
         }

         continue;
      }

      if (
         entry.tag == 0x1du && entry_contains(sections, unit, entry, address)
      ) {
         if (count == entries.size()) {
            return 0u;
         }

         if (count == 0u) {
            outermost_depth = depth;
         }

         entries[count] = entry;
         ++count;
      }

      if (entry.has_children) {
         ++depth;
      }
   }

   line_header header;
   cat::idx next = 0u;
   bool const has_files =
      root.line_program.form != 0u
      && contains(sections.line, root.line_program.value, 0u)
      && parse_header(
         sections, cat::idx(root.line_program.value), header, next
      );
   count = cat::min(count, calls.size());

   // Entries are found outermost first, but calls are stored innermost first.
   for (cat::idx index = 0u; index < count; ++index) {
      info_entry const& entry = entries[cat::idx(count - index - 1u)];
      calls[index] = {
         .linkage_name = {},
         .name = {},
         .call = {
                          .file = has_files
                       ? file_name(sections, header, entry.call_file.value)
                       : cat::str_view(),
                          .line = entry.call_line.value,
                          },
      };
      entry_names(sections, unit, entry, calls[index]);
   }

   return count;
}

#pragma clang attribute pop

}  // namespace

auto
cat::detail::decode_dwarf_form_size(
   span<byte const> bytes, uint8 form, idx offset_size, idx address_size
) -> maybe<idx> {
   reader input(bytes);

   if (!skip_form(input, form, offset_size, address_size)) {
      return {};
   }

   return input.position;
}

auto
cat::detail::make_dwarf_line_context(
   span<byte const> elf, allocator_dyn allocator [[clang::lifetimebound]]
) -> dwarf_line_context {
   dwarf_line_context result = find_sections(elf);
   result.has_sequence_index = build_sequence_index(result, allocator);
   return result;
}

auto
cat::detail::resolve_dwarf_line(
   dwarf_line_context const& context, uint8 address
) -> source_location {
   if (context.line.is_empty()) {
      return {};
   }

   if (context.has_sequence_index) {
      idx lower = 0u;
      idx upper = context.sequences.size();

      while (lower < upper) {
         idx const middle = lower + idx((upper - lower) / 2u);

         if (context.sequences[middle].begin <= address) {
            lower = middle + 1u;
         } else {
            upper = middle;
         }
      }

      if (lower == 0u) {
         return {};
      }

      dwarf_line_sequence const& sequence = context.sequences[idx(lower - 1u)];

      if (address >= sequence.end) {
         return {};
      }

      idx next = context.line.size();
      return resolve_unit(
         context, sequence.unit, address, sequence.program, next
      );
   }

   for (idx offset = 0u; offset < context.line.size();) {
      idx next = context.line.size();
      line_header header;

      if (!parse_header(context, offset, header, next)) {
         if (next <= offset) {
            return {};
         }

         offset = next;
         continue;
      }

      source_location const result =
         run_program(context, header, address, header.program);

      if (result.line != 0u) {
         return result;
      }

      offset = next;
   }

   return {};
}

[[gnu::noinline, clang::minsize]]
auto
cat::detail::resolve_dwarf_inlined_calls(
   allocator_dyn allocator, dwarf_line_context const& context, uint8 address,
   span<dwarf_inlined_call> calls
) -> idx {
   info_unit unit;
   info_entry root;
   reader input(context.info);

   for (idx offset = 0u; offset < context.info.size(); offset = unit.end) {
      if (!parse_unit(context, offset, unit, root, input)) {
         return 0u;
      }

      if (
         unit.has_code && root.has_children
         && entry_contains(context, unit, root, address)
      ) {
         return resolve_inlined_calls(
            allocator, context, unit, root, input, address, calls
         );
      }
   }

   return 0u;
}

}  // namespace cat
