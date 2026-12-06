#pragma once

#include <cat/allocator>
#include <cat/maybe>
#include <cat/span>
#include <cat/string>
#include <cat/vec>

namespace cat::detail {

struct source_location {
   str_view file;
   uint8 line = 0u;
};

struct dwarf_line_sequence {
   uint8 begin = 0u;
   uint8 end = 0u;
   idx unit = 0u;
   idx program = 0u;
};

struct dwarf_line_context {
   span<byte const> line;
   span<byte const> line_strings;
   span<byte const> strings;
   span<byte const> info;
   span<byte const> abbreviations;
   span<byte const> string_offsets;
   span<byte const> addresses;
   span<byte const> range_lists;
   span<byte const> ranges;
   vec_big<dwarf_line_sequence> sequences;
   bool has_sequence_index = false;
};

[[nodiscard]]
auto
make_dwarf_line_context(
   span<byte const> elf, allocator_dyn allocator [[clang::lifetimebound]]
) -> dwarf_line_context;

[[nodiscard]]
auto
resolve_dwarf_line(dwarf_line_context const& context, uint8 address)
   -> source_location;

// A call that the compiler inlined: the function it called, and where its
// caller called it. `name` is the function's plain name, for when its
// `linkage_name` cannot be demangled.
struct dwarf_inlined_call {
   str_view linkage_name;
   str_view name;
   source_location call;
};

// Calls inlined into each other deeper than this are not resolved.
inline constexpr idx max_dwarf_inlined_calls = 16u;

// Store the calls that were inlined at an address, innermost first, and return
// how many there are.
[[nodiscard]]
auto
resolve_dwarf_inlined_calls(
   allocator_dyn allocator, dwarf_line_context const& context, uint8 address,
   span<dwarf_inlined_call> calls
) -> idx;

[[nodiscard]]
auto
decode_dwarf_form_size(
   span<byte const> bytes, uint8 form, idx offset_size = 4u,
   idx address_size = 8u
) -> maybe<idx>;

}  // namespace cat::detail
