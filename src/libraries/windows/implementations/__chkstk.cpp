// Windows commits stack memory one page at a time, when the guard page below
// the committed stack is touched. Clang-cl calls `__chkstk()` before allocating
// a stack frame larger than a page.
extern "C" [[gnu::naked]]
void
__chkstk() {  // NOLINT(bugprone-reserved-identifier)
   asm(R"(.att_syntax prefix ;
          # Only `%r10`, `%r11`, and flags may be clobbered. Every other
          # register, including `%rax`, belongs to the caller.
          lea 8(%rsp), %r10  # `%r10` is the next address to probe, starting
                             # above the return address.
          mov %rax, %r11     # `%r11` is how many bytes remain to probe.
       1:
          cmp $0x1000, %r11
          jb 2f
          sub $0x1000, %r10
          test %r10, (%r10)  # Touch the next page down.
          sub $0x1000, %r11
          jmp 1b
       2:
          sub %r11, %r10
          test %r10, (%r10)  # Touch the frame's lowest page.
          ret
       )");
}
