// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// This file declares the NT system calls exported by `ntdll.dll`.
//
// The MSVC ABI returns a class with constructors through memory, so these
// return `nt_error` rather than a libCat arithmetic type.

#include <cat/windows>

namespace nt {
extern "C" {

auto
sys_write_file(
   handle file, handle event, void* _Nullable p_apc_routine,
   void* _Nullable p_apc_context, io_status_block* _Nonnull p_io_status,
   void const* _Nonnull p_buffer, cat::uint4 length,
   cat::int8 const* _Nullable p_byte_offset, cat::uint4 const* _Nullable p_key
) noexcept -> nt_error asm("NtWriteFile");

auto
sys_terminate_process(handle process, cat::int4 exit_status) noexcept
   -> nt_error asm("NtTerminateProcess");

}  // extern "C"
}  // namespace nt
