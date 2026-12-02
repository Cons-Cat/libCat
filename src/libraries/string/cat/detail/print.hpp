// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// Split out so `<cat/scaredy>` does not need `<cat/allocator>`.

#include "str_span.hpp"

namespace cat {

auto
print(str_view string) -> maybe<idx>;

auto
println(str_view string) -> maybe<idx>;

auto
println() -> maybe<idx>;

auto
eprint(str_view string) -> maybe<idx>;

auto
eprintln(str_view string) -> maybe<idx>;

auto
eprintln() -> maybe<idx>;

}  // namespace cat
