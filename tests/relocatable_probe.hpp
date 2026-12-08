// -*- mode: c++ -*-
// vim: set ft=cpp:
#pragma once

// Element types for testing `cat::is_trivially_relocatable`.

#include <cat/arithmetic>
#include <cat/debug>
#include <cat/meta>

// Moving and destroying it only adjusts `live`, so relocating it by copying
// its bytes is equivalent. `moves` counts the moves that relocation avoids.
struct relocatable_probe {
   static inline cat::iword live = 0;
   static inline cat::iword moves = 0;

   cat::int4 value;

   relocatable_probe() : value(0) {
      ++live;
   }

   explicit relocatable_probe(cat::int4 input) : value(input) {
      ++live;
   }

   relocatable_probe(relocatable_probe&& other) : value(other.value) {
      ++live;
      ++moves;
   }

   auto
   operator=(relocatable_probe&& other) -> relocatable_probe& {
      value = other.value;
      ++moves;
      return *this;
   }

   ~relocatable_probe() {
      cat::verify(live > 0);
      --live;
   }

   static void
   reset() {
      live = 0;
      moves = 0;
   }
};

struct self_referential {
   self_referential* p_self = this;

   self_referential() = default;

   self_referential(self_referential&& /*unused*/) : p_self(this) {
   }
};

template <>
inline constexpr bool cat::is_trivially_relocatable<relocatable_probe> = true;
