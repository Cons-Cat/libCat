#include <cat/runtime>
#include <cat/span>
#ifdef _WIN32
#include <cat/array>
#include <cat/windows>
#endif

#ifdef _WIN32
namespace nt::detail {

// `unicode_string::length` is a 16-bit count of bytes.
constexpr cat::idx max_command_line_length =
   cat::limits<typeof(unicode_string::length)>::max() / sizeof(char16_t);

// Every argument after the first consumes at least one character and one
// separator.
constexpr cat::idx max_arguments_count = max_command_line_length / 2u + 1u;

// A UTF-16 code unit becomes at most three bytes of UTF-8, so store the
// upper-bound and add one byte for the null terminator.
constinit cat::array<char, max_command_line_length * 3u + 1u> argument_bytes{};
constinit cat::array<char const*, max_arguments_count + 1u> argument_pointers{};

// TODO: libCat needs a general-purpose UTF-16 support library.

constexpr auto
is_separator(char16_t character) -> bool {
   return character == u' ' || character == u'\t';
}

constexpr auto
is_high_surrogate(char16_t character) -> bool {
   return character >= u'\xd800' && character < u'\xdc00';
}

constexpr auto
is_low_surrogate(char16_t character) -> bool {
   return character >= u'\xdc00' && character < u'\xe000';
}

class [[gsl::Pointer(char16_t)]] command_line_parser {
 public:
   explicit command_line_parser(cat::u16str_view input [[clang::lifetimebound]])
       : m_input(input) {
   }

   [[nodiscard]]
   auto
   is_done() const -> bool {
      // `GetCommandLineW()` is null-terminated, so the C runtime stops at an
      // embedded null character.
      return m_index == m_input.size() || m_input[m_index] == u'\0';
   }

   [[nodiscard]]
   auto
   peek() const -> char16_t {
      return m_input[m_index];
   }

   void
   skip() {
      ++m_index;
   }

   void
   emit_ascii(char character) {
      *m_p_output++ = character;
      m_high_surrogate = u'\0';
   }

   // Copy the next code unit. Unpaired surrogates cannot be encoded, so they
   // become `U+FFFD`. Surrogate pairs merge even when quotes separate its
   // halves.
   // TODO: Rust and Zig prefer WTF-8 format for this. Cosmopolitan libC
   // doesn't. Windows doesn't require well-formed unicode file paths, so
   // consider this deeper.
   void
   emit_next() {
      char16_t const code_unit = peek();
      skip();
      cat::uint4 code_point = code_unit;

      if (is_low_surrogate(code_unit) && m_high_surrogate != u'\0') {
         // Overwrite the 3-byte U+FFFD from the high surrogate.
         m_p_output -= 3;
         code_point = 0x10000u
                      + ((cat::uint4(m_high_surrogate) - 0xd800u) << 10u)
                      + (code_point - 0xdc00u);
      } else if (is_high_surrogate(code_unit) || is_low_surrogate(code_unit)) {
         code_point = 0xfffdu;
      }

      m_high_surrogate = is_high_surrogate(code_unit) ? code_unit : u'\0';

      if (code_point < 0x80u) {
         *m_p_output++ = static_cast<char>(code_point.raw);
      } else if (code_point < 0x800u) {
         *m_p_output++ = static_cast<char>((0xc0u | (code_point >> 6u)).raw);
         *m_p_output++ = static_cast<char>((0x80u | (code_point & 0x3fu)).raw);
      } else if (code_point < 0x10000u) {
         *m_p_output++ = static_cast<char>((0xe0u | (code_point >> 12u)).raw);
         *m_p_output++ =
            static_cast<char>((0x80u | ((code_point >> 6u) & 0x3fu)).raw);
         *m_p_output++ = static_cast<char>((0x80u | (code_point & 0x3fu)).raw);
      } else {
         *m_p_output++ = static_cast<char>((0xf0u | (code_point >> 18u)).raw);
         *m_p_output++ =
            static_cast<char>((0x80u | ((code_point >> 12u) & 0x3fu)).raw);
         *m_p_output++ =
            static_cast<char>((0x80u | ((code_point >> 6u) & 0x3fu)).raw);
         *m_p_output++ = static_cast<char>((0x80u | (code_point & 0x3fu)).raw);
      }
   }

   void
   begin_argument() {
      argument_pointers[m_arguments_count] = m_p_output;
      ++m_arguments_count;
   }

   void
   end_argument() {
      emit_ascii('\0');
   }

   [[nodiscard]]
   auto
   arguments_count() const -> cat::idx {
      return m_arguments_count;
   }

 private:
   cat::u16str_view m_input;
   cat::idx m_index = 0u;
   char* _Nonnull m_p_output = argument_bytes.data();
   cat::idx m_arguments_count = 0u;
   char16_t m_high_surrogate = u'\0';
};

void
parse_program_name(command_line_parser& parser) {
   parser.begin_argument();
   bool is_quoted = false;

   // The program name has no escapes. Every quote toggles quoting, and it ends
   // at the first separator outside of quotes.
   while (!parser.is_done()) {
      char16_t const character = parser.peek();
      if (!is_quoted && is_separator(character)) {
         break;
      }

      if (character == u'"') {
         parser.skip();
         is_quoted = !is_quoted;
         continue;
      }

      parser.emit_next();
   }

   parser.end_argument();
}

// Implement (almost) 2008+ MSVC C runtime's rules:
// - `2n` backslashes and a quote become `n` backslashes, and the quote toggles
//   quoting.
// - `2n + 1` backslashes and a quote become `n` backslashes and a literal
//   quote.
// - Backslashes that do not precede a quote are literal.
// - Two quotes inside quoting become a literal quote, and quoting continues.
void
parse_argument(command_line_parser& parser) {
   parser.begin_argument();
   bool is_quoted = false;

   while (!parser.is_done()) {
      char16_t const character = parser.peek();
      if (!is_quoted && is_separator(character)) {
         break;
      }

      if (character == u'\\') {
         cat::idx backslashes_count = 0u;

         while (!parser.is_done() && parser.peek() == u'\\') {
            parser.skip();
            ++backslashes_count;
         }

         bool const precedes_quote = !parser.is_done() && parser.peek() == u'"';
         cat::idx const emitted_count =
            precedes_quote ? backslashes_count / 2u : backslashes_count;

         for (cat::idx i = 0u; i < emitted_count; ++i) {
            parser.emit_ascii('\\');
         }

         if (precedes_quote && (backslashes_count % 2u) == 1u) {
            parser.skip();
            parser.emit_ascii('"');
         }

         continue;
      }

      if (character == u'"') {
         parser.skip();

         if (is_quoted && !parser.is_done() && parser.peek() == u'"') {
            parser.skip();
            parser.emit_ascii('"');
         } else {
            is_quoted = !is_quoted;
         }

         continue;
      }

      parser.emit_next();
   }

   parser.end_argument();
}

// Split the process's command line into UTF-8 arguments.
void
parse_command_line() {
   nt::unicode_string const command_line =
      nt::detail::get_process_environment_block()
         ->p_process_parameters->command_line;
   command_line_parser parser(
      command_line.p_buffer == nullptr
         ? cat::u16str_view()
         : cat::u16str_view(
              command_line.p_buffer, cat::idx(command_line.length / 2u)
           )
   );

   // An empty command line gives an empty `argv[0]`, like Linux 5.18+ for an
   // empty `argv`.
   parse_program_name(parser);

   while (true) {
      while (!parser.is_done() && is_separator(parser.peek())) {
         parser.skip();
      }

      if (parser.is_done()) {
         break;
      }

      parse_argument(parser);
   }

   argument_pointers[parser.arguments_count()] = nullptr;
   cat::detail::command_arguments_count = parser.arguments_count();
   cat::detail::pp_command_arguments = argument_pointers.data();
}

}  // namespace nt::detail
#endif

auto
cat::detail::get_command_arguments() noexcept
   -> span<char const* _Nonnull const> {
#ifdef _WIN32
   if (pp_command_arguments == nullptr) {
      nt::detail::parse_command_line();
   }
#endif

   char const* _Nonnull const* _Nullable const pp_arguments =
      pp_command_arguments;
   if (pp_arguments == nullptr) {
      return nullptr;
   }
   return {pp_arguments, command_arguments_count};
}
