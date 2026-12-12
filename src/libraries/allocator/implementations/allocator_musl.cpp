// -*- mode: c++ -*-
// vim: set ft=cpp:

// Adapted from musl mallocng. The original is MIT licensed code. This algorithm
// should be essentally equivalent to the original, but it is a unique
// implementation, not ported code.

#include <cat/allocator_musl>
#include <cat/array>
#include <cat/atomic>
#include <cat/bit>
#include <cat/bitset>
#include <cat/bitset_shared>
#include <cat/limits>
#include <cat/linux>
#include <cat/memory>
#include <cat/mutex_native>

namespace cat::detail {

namespace {

inline constexpr uword musl_quanta = 16uz;
inline constexpr uword musl_in_band = 4uz;
inline constexpr uword musl_page_bytes = 4uz * 1'024uz;
inline constexpr uword musl_mmap_threshold = 131'052uz;
inline constexpr uword musl_maximum_alignment = 1uz << 35u;

template <bool is_shared>
using musl_mask_storage =
   conditional<is_shared, bitset_shared<32u>, bitset<32u>>;

template <bool is_shared>
[[gnu::always_inline]]
auto
musl_load_mask(musl_mask_storage<is_shared> const& mask) noexcept(
   !is_shared || !__has_feature(cxx_exceptions)
) -> uint4 {
   if constexpr (is_shared) {
      return mask.load(0u, memory_order::acquire);
   } else {
      return bit_cast<uint4>(mask);
   }
}

template <bool is_shared>
[[gnu::always_inline]]
void
musl_store_mask(musl_mask_storage<is_shared>& mask, uint4 desired) noexcept(
   !is_shared || !__has_feature(cxx_exceptions)
) {
   if constexpr (is_shared) {
      mask.store(0u, desired, memory_order::release);
   } else {
      mask = bit_cast<bitset<32u>>(desired);
   }
}

template <bool is_shared>
using musl_counter_storage = conditional<is_shared, atomic<uword>, uword>;

template <bool is_shared>
void
musl_add_counter(
   musl_counter_storage<is_shared>& counter, uword amount
) noexcept {
   if constexpr (is_shared) {
      counter.order_relaxed() += amount;
   } else {
      counter += amount;
   }
}

template <bool is_shared>
void
musl_subtract_counter(
   musl_counter_storage<is_shared>& counter, uword amount
) noexcept {
   if constexpr (is_shared) {
      counter.order_relaxed() -= amount;
   } else {
      counter -= amount;
   }
}

template <bool is_shared>
struct meta;

template <bool is_shared>
struct [[gnu::gcc_struct]]
group {
   meta<is_shared>* _Nullable p_meta;
   unsigned active_idx : 5;
   array<byte, musl_quanta.raw - sizeof(meta<is_shared>*) - 1u> padding;
   byte storage[];  // NOLINT This is a VLA.
};

template <bool is_shared>
struct [[gnu::gcc_struct]]
meta {
   meta* _Nullable p_previous;
   meta* _Nullable p_next;
   group<is_shared>* _Nullable p_memory;
   musl_mask_storage<is_shared> available_mask;
   musl_mask_storage<is_shared> freed_mask;
   unsigned last_idx             : 5;
   unsigned freeable             : 1;
   unsigned size_class           : 6;
   unsigned long long map_length : (8u * sizeof(unsigned long long)) - 12u;
};

static_assert(sizeof(group<false>) == musl_quanta);
static_assert(sizeof(group<true>) == musl_quanta);

// Three pointers, two masks, and every bitfield packed into one `uword`.
static_assert(
   sizeof(meta<false>)
   == (3u * sizeof(void*)) + (2u * sizeof(uint4)) + sizeof(uword)
);
static_assert(
   sizeof(meta<true>)
   == (3u * sizeof(void*)) + (2u * sizeof(uint4)) + sizeof(uword)
);

template <bool is_shared>
struct meta_area {
   uint8 check;
   meta_area* _Nullable p_next;
   meta_area* _Nullable p_mapping_next;
   byte* _Nullable p_mapping_base;
   uword mapping_bytes;
   uint4 nslots;
   meta<is_shared> slots[];
};

inline constexpr array<uint2, 48u> size_classes = {
   1,     2,     3,     4,     5,     6,     7,     8,     9,     10,
   12,    15,    18,    20,    25,    31,    36,    42,    50,    63,
   72,    84,    102,   127,   146,   170,   204,   255,   292,   340,
   409,   511,   584,   682,   818,   1'023, 1'169, 1'364, 1'637, 2'047,
   2'340, 2'730, 3'276, 4'095, 4'680, 5'460, 6'552, 8'191,
};

inline constexpr array<array<unsigned char, 3u>, 9u> small_count_table = {
   array<unsigned char, 3u>{30, 30, 30},
     array<unsigned char, 3u>{31, 15, 15},
   array<unsigned char, 3u>{20, 10, 10},
     array<unsigned char, 3u>{31, 15, 7 },
   array<unsigned char, 3u>{25, 12, 6 },
     array<unsigned char, 3u>{21, 10, 5 },
   array<unsigned char, 3u>{18, 8,  4 },
     array<unsigned char, 3u>{31, 15, 7 },
   array<unsigned char, 3u>{28, 14, 6 },
};

inline constexpr array<unsigned char, 4u> medium_count_table = {28, 24, 20, 32};

template <bool is_shared>
struct musl_map_info {
   byte* _Nullable p_base = nullptr;
   uword bytes = 0u;
};

}  // namespace

template <bool is_shared>
struct musl_context {
#ifdef _MSC_VER
   [[msvc::no_unique_address]]
#else
   [[no_unique_address]]
#endif
   conditional<is_shared, mutex_native, monostate_type> m_mutex;
   uint8 m_secret;
   uint4 m_mmap_counter;

   meta<is_shared>* _Nullable m_p_free_meta_head;
   meta<is_shared>* _Nullable m_p_available_meta;

   uword m_available_meta_count;
   uword m_available_meta_area_count;
   uword m_meta_alloc_shift;

   meta_area<is_shared>* _Nullable m_p_meta_area_head;
   meta_area<is_shared>* _Nullable m_p_meta_area_tail;
   meta_area<is_shared>* _Nullable m_p_meta_mapping_head;

   byte* _Nullable m_p_available_meta_areas;
   byte* _Nullable m_p_current_meta_mapping;

   uword m_current_meta_mapping_bytes;

   array<meta<is_shared>* _Nullable, 48u> m_active;
   array<uword, 48u> m_usage_by_class;
   array<uint1, 32u> m_unmap_sequence;
   array<uint1, 32u> m_bounces;

   unsigned char m_sequence;

   musl_counter_storage<is_shared> m_live_bytes;
   musl_counter_storage<is_shared> m_mapped_bytes;

   void
   free_meta(meta<is_shared>* _Nonnull p_metadata) noexcept(
      !__has_feature(cxx_exceptions)
   );

   void
   deallocate_pages(byte const* _Nonnull p_memory, uword bytes) noexcept;

   auto
   allocate_meta() noexcept(!__has_feature(cxx_exceptions))
      -> meta<is_shared>* _Nullable;

   auto
   get_meta(byte const* _Nonnull p_allocation) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> meta<is_shared>* _Nonnull;

   void
   step_sequence() noexcept(!__has_feature(cxx_exceptions));

   void
   record_sequence(uint4 size_class) noexcept(!__has_feature(cxx_exceptions));

   void
   account_bounce(uint4 size_class) noexcept(!__has_feature(cxx_exceptions));

   void
   decay_bounces(uint4 size_class) noexcept(!__has_feature(cxx_exceptions));

   auto
   is_bouncing(uint4 size_class) const noexcept(!__has_feature(cxx_exceptions))
      -> bool;

   auto
   try_available(meta<is_shared>* _Nullable* _Nonnull p_metadata) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> uint4;

   auto
   allocate_slot(uint4 size_class, uword request) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> maybe_non_negative<int4>;

   auto
   allocate_group(uint4 size_class, uword request) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> meta<is_shared>* _Nullable;

   auto
   allocate_memory_unaccounted(
      uword bytes, uword* _Nullable p_feedback_bytes = nullptr
   ) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable;

   [[gnu::always_inline]]
   auto
   allocate_memory(
      uword bytes, uword* _Nullable p_feedback_bytes = nullptr
   ) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable;

   auto
   okay_to_free(meta<is_shared>* _Nonnull p_metadata) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> bool;

   auto
   nontrivial_free(meta<is_shared>* _Nonnull p_metadata, uint4 index) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> musl_map_info<is_shared>;

   auto
   free_group(meta<is_shared>* _Nonnull p_metadata) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> musl_map_info<is_shared>;

   void
   finish_unmap(musl_map_info<is_shared> mapping) noexcept;

   auto
   deallocate_locked(
      byte* _Nonnull p_allocation, meta<is_shared>* _Nonnull p_metadata,
      uint4 index, uword old_bytes
   ) noexcept(!__has_feature(cxx_exceptions)) -> musl_map_info<is_shared>;

   auto
   deallocate_fast(
      byte* _Nonnull p_allocation, meta<is_shared>* _Nonnull p_metadata,
      uint4 index, uword old_bytes
   ) noexcept(!__has_feature(cxx_exceptions)) -> bool;

   auto
   prepare_free(byte* _Nonnull p_allocation) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> tuple<meta<is_shared>*, uint4, uword>;

   auto
   is_all_zero(byte* _Nonnull p_allocation) noexcept(
      !__has_feature(cxx_exceptions)
   ) -> bool;

   auto
   aligned_allocate(
      uword alignment, uword bytes, uword* _Nullable p_feedback_bytes = nullptr
   ) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable;

   auto
   resize_in_place(
      byte* _Nonnull& p_allocation, uword old_allocation_bytes, uword new_bytes,
      bool may_move, uword* _Nullable p_feedback_bytes = nullptr
   ) noexcept(!__has_feature(cxx_exceptions)) -> bool;

   void
   release_mappings() noexcept;
};

// The `m_mutex` member should compile away when `is_shared` is false.
static_assert(__builtin_offsetof(musl_context<false>, m_secret) == 0u);

template <bool is_shared>
constinit musl_context<is_shared> musl_empty_context{};

template musl_context<false> musl_empty_context<false>;
template musl_context<true> musl_empty_context<true>;

namespace {

auto
map_pages(uword bytes, nix::memory_protection_flags protections) noexcept(
   !__has_feature(cxx_exceptions)
) -> byte* _Nullable {
   auto const mapped = nix::sys_mmap(
      nullptr, bytes, protections,
      nix::memory_flags::privately | nix::memory_flags::anonymous,
      nix::invalid_file_descriptor, 0u
   );

   if (mapped.is_empty()) {
      return nullptr;
   }

   return mapped.value();
}

auto
encoded_bytes(byte* _Nonnull p_memory) noexcept -> unsigned char* _Nonnull {
   return bit_cast<unsigned char*>(p_memory);
}

auto
encoded_bytes(byte const* _Nonnull p_memory) noexcept
   -> unsigned char const* _Nonnull {
   return bit_cast<unsigned char const*>(p_memory);
}

template <bool is_shared>
auto
make_context(uint8 secret = 0u) noexcept(!__has_feature(cxx_exceptions))
   -> musl_context<is_shared>* _Nullable {
   byte* const p_mapping =
      map_pages(musl_page_bytes, nix::memory_protection_flags::read_write);
   if (p_mapping == nullptr) {
      return nullptr;
   }

   auto* const p_context = new (p_mapping) musl_context<is_shared>{};
   p_context->m_secret = secret;
   while (p_context->m_secret == 0u) {
      auto* const p_secret =
         __builtin_bit_cast(uint1* _Nonnull, &p_context->m_secret);
      uword filled = 0u;

      while (filled != sizeof(p_context->m_secret)) {
         auto const result = nix::sys_getrandom(
            p_secret + filled.raw, sizeof(p_context->m_secret) - filled
         );

         if (result.is_empty() || result.value() == 0u) {
            p_context->deallocate_pages(p_mapping, musl_page_bytes);
            return nullptr;
         }

         filled += result.value();
      }
   }

   musl_add_counter<is_shared>(p_context->m_mapped_bytes, musl_page_bytes);
   return p_context;
}

template <bool is_shared>
void
queue(
   meta<is_shared>* _Nullable* _Nonnull p_head,
   meta<is_shared>* _Nonnull p_metadata
) noexcept(!__has_feature(cxx_exceptions)) {
   verify(p_metadata->p_next == nullptr);
   verify(p_metadata->p_previous == nullptr);

   if (*p_head != nullptr) {
      meta<is_shared>* const p_first = *p_head;
      p_metadata->p_next = p_first;
      p_metadata->p_previous = p_first->p_previous;
      p_metadata->p_next->p_previous = p_metadata;
      p_metadata->p_previous->p_next = p_metadata;
   } else {
      p_metadata->p_previous = p_metadata;
      p_metadata->p_next = p_metadata;
      *p_head = p_metadata;
   }
}

template <bool is_shared>
void
dequeue(
   meta<is_shared>* _Nullable* _Nonnull p_head,
   meta<is_shared>* _Nonnull p_metadata
) noexcept {
   if (p_metadata->p_next != p_metadata) {
      p_metadata->p_previous->p_next = p_metadata->p_next;
      p_metadata->p_next->p_previous = p_metadata->p_previous;
      if (*p_head == p_metadata) {
         *p_head = p_metadata->p_next;
      }
   } else {
      *p_head = nullptr;
   }

   p_metadata->p_previous = nullptr;
   p_metadata->p_next = nullptr;
}

template <bool is_shared>
auto
dequeue_head(meta<is_shared>* _Nullable* _Nonnull p_head) noexcept
   -> meta<is_shared>* _Nullable {
   meta<is_shared>* const p_metadata = *p_head;
   if (p_metadata != nullptr) {
      dequeue(p_head, p_metadata);
   }
   return p_metadata;
}

template <bool is_shared>
void
clear_meta(meta<is_shared>* _Nonnull p_metadata) noexcept(
   !is_shared || !__has_feature(cxx_exceptions)
) {
   p_metadata->p_previous = nullptr;
   p_metadata->p_next = nullptr;
   p_metadata->p_memory = nullptr;
   musl_store_mask<is_shared>(p_metadata->available_mask, 0u);
   musl_store_mask<is_shared>(p_metadata->freed_mask, 0u);
   p_metadata->last_idx = 0u;
   p_metadata->freeable = 0u;
   p_metadata->size_class = 0u;
   p_metadata->map_length = 0u;
}

}  // namespace

template <bool is_shared>
void
musl_context<is_shared>::deallocate_pages(
   byte const* _Nonnull p_memory, uword bytes
) noexcept {
   auto _ = nix::sys_munmap(p_memory, bytes);
}

template <bool is_shared>
void
musl_context<is_shared>::free_meta(
   meta<is_shared>* _Nonnull p_metadata
) noexcept(!__has_feature(cxx_exceptions)) {
   clear_meta(p_metadata);
   queue(&m_p_free_meta_head, p_metadata);
}

template <bool is_shared>
auto
musl_context<is_shared>::allocate_meta() noexcept(
   !__has_feature(cxx_exceptions)
) -> meta<is_shared>* _Nullable {
   if (
      meta<is_shared>* const p_reused = dequeue_head(&this->m_p_free_meta_head)
   ) {
      return p_reused;
   }

   if (this->m_available_meta_count == 0u) {
      if (this->m_available_meta_area_count == 0u) {
         uword const mapping_pages = uword{2u} << this->m_meta_alloc_shift;
         uword const mapping_bytes = mapping_pages * musl_page_bytes;
         byte* const p_mapping =
            map_pages(mapping_bytes, nix::memory_protection_flags::none);

         if (p_mapping == nullptr) {
            return nullptr;
         }

         byte* const p_first_area = p_mapping + musl_page_bytes;
         auto const unprotected = nix::sys_mprotect(
            p_first_area, musl_page_bytes,
            nix::memory_protection_flags::read_write
         );

         if (unprotected.is_empty()) {
            this->deallocate_pages(p_mapping, mapping_bytes);
            return nullptr;
         }

         musl_add_counter<is_shared>(this->m_mapped_bytes, mapping_bytes);
         this->m_p_available_meta_areas = p_first_area;
         this->m_available_meta_area_count = mapping_pages - 1u;
         this->m_p_current_meta_mapping = p_mapping;
         this->m_current_meta_mapping_bytes = mapping_bytes;
         ++this->m_meta_alloc_shift;
      }

      byte* _Nonnull const p_area_memory = this->m_p_available_meta_areas;
      auto* const p_area = bit_cast<meta_area<is_shared>*>(p_area_memory);

      auto const unprotected = nix::sys_mprotect(
         p_area_memory, musl_page_bytes,
         nix::memory_protection_flags::read_write
      );

      if (unprotected.is_empty()) {
         return nullptr;
      }

      if (p_area_memory == this->m_p_current_meta_mapping + musl_page_bytes) {
         p_area->p_mapping_base = this->m_p_current_meta_mapping;
         p_area->mapping_bytes = this->m_current_meta_mapping_bytes;
         p_area->p_mapping_next = this->m_p_meta_mapping_head;
         this->m_p_meta_mapping_head = p_area;
      }

      --this->m_available_meta_area_count;
      this->m_p_available_meta_areas += musl_page_bytes;

      if (this->m_p_meta_area_tail != nullptr) {
         this->m_p_meta_area_tail->p_next = p_area;
      } else {
         this->m_p_meta_area_head = p_area;
      }

      this->m_p_meta_area_tail = p_area;
      p_area->check = this->m_secret;
      p_area->nslots = static_cast<uint4>(
         (musl_page_bytes - sizeof(meta_area<is_shared>))
         / sizeof(meta<is_shared>)
      );

      this->m_available_meta_count = p_area->nslots;
      this->m_p_available_meta = p_area->slots;
   }

   --this->m_available_meta_count;
   meta<is_shared>* const p_result = this->m_p_available_meta++;
   new (p_result) meta<is_shared>{};
   return p_result;
}

namespace {

template <bool is_shared>
auto
all_slots_mask(meta<is_shared> const& metadata) noexcept -> uint4 {
   return (uint4{2u} << metadata.last_idx) - 1u;
}

template <bool is_shared>
auto
activate_group(meta<is_shared>* _Nonnull p_metadata) noexcept(
   !__has_feature(cxx_exceptions)
) -> uint4 {
   verify(musl_load_mask<is_shared>(p_metadata->available_mask) == 0u);

   uint4 const active =
      (uint4{2u} << uint4{p_metadata->p_memory->active_idx}) - 1u;
   uint4 mask = musl_load_mask<is_shared>(p_metadata->freed_mask);

   for (;;) {
      uint4 expected = mask;
      bool exchanged;

      if constexpr (is_shared) {
         exchanged = p_metadata->freed_mask.compare_exchange_weak(
            0u, expected, mask & ~active, memory_order::acq_rel,
            memory_order::acquire
         );
      } else if (
         musl_load_mask<is_shared>(p_metadata->freed_mask) == expected
      ) {
         musl_store_mask<is_shared>(p_metadata->freed_mask, mask & ~active);
         exchanged = true;
      } else {
         expected = musl_load_mask<is_shared>(p_metadata->freed_mask);
         exchanged = false;
      }

      if (exchanged) {
         break;
      }

      mask = expected;
   }

   mask &= active;
   musl_store_mask<is_shared>(p_metadata->available_mask, mask);
   return mask;
}

inline auto
slot_index(byte const* _Nonnull p_allocation) noexcept -> uint4 {
   return encoded_bytes(p_allocation)[-3] & 31u;
}

}  // namespace

template <bool is_shared>
auto
musl_context<is_shared>::get_meta(byte const* _Nonnull p_allocation) noexcept(
   !__has_feature(cxx_exceptions)
) -> meta<is_shared>* _Nonnull {
   auto const* const p_encoded = encoded_bytes(p_allocation);
   verify((bit_cast<uword::raw_type>(p_allocation) & (musl_quanta - 1u)) == 0u);

   uint2::raw_type raw_offset;

   // Misaligned load.
   __builtin_memcpy_inline(&raw_offset, p_encoded - 2u, sizeof(raw_offset));

   uword offset = raw_offset;
   uint4 const index = slot_index(p_allocation);

   if (p_encoded[-4] != 0u) {
      verify(offset == 0u);
      uint4::raw_type extended_offset;

      // Misaligned load.
      __builtin_memcpy_inline(
         &extended_offset, p_encoded - 8u, sizeof(extended_offset)
      );

      offset = extended_offset;
      verify(offset > 0xffffu);
   }

   auto const* const p_base = bit_cast<group<is_shared> const*>(
      p_allocation - (musl_quanta * offset + musl_quanta)
   );
   meta<is_shared> const* _Nullable const p_metadata = p_base->p_meta;
   verify(p_metadata->p_memory == p_base);
   verify(index <= p_metadata->last_idx);

   uint4 const bit = uint4{1u} << index;
   verify((musl_load_mask<is_shared>(p_metadata->available_mask) & bit) == 0u);
   verify((musl_load_mask<is_shared>(p_metadata->freed_mask) & bit) == 0u);

   auto const* const p_area = bit_cast<meta_area<is_shared> const*>(
      bit_cast<uword::raw_type>(p_metadata) & -musl_page_bytes.raw
   );
   verify(p_area->check == this->m_secret);

   if (p_metadata->size_class < 48u) {
      verify(offset >= uword{size_classes[p_metadata->size_class]} * index);
      verify(
         offset < uword{size_classes[p_metadata->size_class]} * (index + 1u)
      );
   } else {
      verify(p_metadata->size_class == 63u);
   }

   if (p_metadata->map_length != 0u) {
      verify(
         offset <= p_metadata->map_length * musl_page_bytes / musl_quanta - 1u
      );
   }

   return const_cast<meta<is_shared>*>(p_metadata);
}

namespace {

template <bool is_shared>
auto
stride(meta<is_shared> const* _Nonnull p_metadata) noexcept(
   !__has_feature(cxx_exceptions)
) -> uword {
   if (p_metadata->last_idx == 0u && p_metadata->map_length != 0u) {
      return p_metadata->map_length * musl_page_bytes - musl_quanta;
   }
   return musl_quanta * size_classes[p_metadata->size_class];
}

auto
nominal_size(
   byte const* _Nonnull p_allocation, byte const* _Nonnull p_end
) noexcept(!__has_feature(cxx_exceptions)) -> uword {
   auto const* const p_encoded_allocation = encoded_bytes(p_allocation);
   auto const* const p_encoded_end = encoded_bytes(p_end);
   uword reserved = uint1{p_encoded_allocation[-3]} >> 5u;

   if (reserved >= 5u) {
      verify(reserved == 5u);
      uint4::raw_type extended_reserved;

      // Misaligned load.
      __builtin_memcpy_inline(
         &extended_reserved, p_encoded_end - 4u, sizeof(extended_reserved)
      );

      reserved = extended_reserved;

      verify(reserved >= 5u);
      verify(p_encoded_end[-5] == 0u);
   }

   verify(reserved <= uword(p_end - p_allocation));
   verify(*(p_encoded_end - reserved.raw) == 0u);
   verify(*p_encoded_end == 0u);

   return uword(p_end - reserved.raw - p_allocation);
}

void
set_size(
   byte* _Nonnull p_allocation, byte* _Nonnull p_end, uword bytes
) noexcept {
   auto* const p_encoded_allocation = encoded_bytes(p_allocation);
   auto* const p_encoded_end = encoded_bytes(p_end);
   uword reserved = uword(p_end - p_allocation) - bytes;

   if (reserved != 0u) {
      *(p_encoded_end - reserved.raw) = 0u;
   }

   if (reserved >= 5u) {
      uint4::raw_type const extended_reserved =
         static_cast<uint4::raw_type>(reserved);

      // Misaligned store.
      __builtin_memcpy_inline(
         p_encoded_end - 4u, &extended_reserved, sizeof(extended_reserved)
      );

      p_encoded_end[-5] = 0u;
      reserved = 5u;
   }

   p_encoded_allocation[-3] = static_cast<unsigned char>(
      (p_encoded_allocation[-3] & 31u) | (reserved << 5u)
   );
}

auto
feedback_size(
   byte const* _Nonnull p_allocation, byte const* _Nonnull p_end,
   uword requested_bytes
) noexcept -> uword {
   uword const available_bytes = uword(p_end - p_allocation);
   return available_bytes - requested_bytes >= 5u ? available_bytes - 5u
                                                  : available_bytes;
}

template <bool is_shared>
auto
enframe(
   meta<is_shared>* _Nonnull p_metadata, uint4 index, uword bytes,
   uint4 counter, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nonnull {
   uword const slot_stride = stride(p_metadata);
   uword const slack = (slot_stride - musl_in_band - bytes) / musl_quanta;
   byte* p_allocation = p_metadata->p_memory->storage + slot_stride * index;
   byte* const p_end = p_allocation + (slot_stride - musl_in_band);
   unsigned char* p_encoded = encoded_bytes(p_allocation);
   uint4 offset = counter;

   if (p_encoded[-3] != 0u) {
      uint2::raw_type previous_offset;

      // Misaligned load.
      __builtin_memcpy_inline(
         &previous_offset, p_encoded - 2u, sizeof(previous_offset)
      );

      offset = previous_offset + 1u;
   }

   offset &= 255u;
   verify(p_encoded[-4] == 0u);

   if (offset > slack) {
      uword mask = slack;
      mask |= mask >> 1u;
      mask |= mask >> 2u;
      mask |= mask >> 4u;
      offset &= static_cast<uint4>(mask);

      if (offset > slack) {
         offset -= static_cast<uint4>(slack + 1u);
      }

      verify(offset <= slack);
   }

   if (offset != 0u) {
      uint2::raw_type const raw_offset = static_cast<uint2::raw_type>(offset);

      // Misaligned store.
      __builtin_memcpy_inline(p_encoded - 2u, &raw_offset, sizeof(raw_offset));
      p_encoded[-3] = 7u << 5u;
      p_allocation += musl_quanta * offset;
      p_encoded = encoded_bytes(p_allocation);

      unpoison_memory_region(p_allocation - 4u, 4u);
      p_encoded[-4] = 0u;
   }

   uword const group_offset =
      uword(p_allocation - p_metadata->p_memory->storage) / musl_quanta;

   uint2::raw_type const raw_group_offset =
      static_cast<uint2::raw_type>(group_offset);

   // Misaligned store.
   __builtin_memcpy_inline(
      p_encoded - 2u, &raw_group_offset, sizeof(raw_group_offset)
   );

   p_encoded[-3] = static_cast<unsigned char>(index);

   if (p_feedback_bytes != nullptr) {
      bytes = feedback_size(p_allocation, p_end, bytes);
      *p_feedback_bytes = bytes;
   }

   unpoison_memory_region(p_allocation + bytes, 1u);
   unpoison_memory_region(p_end - 5u, 6u);
   set_size(p_allocation, p_end, bytes);
   unpoison_memory_region(p_allocation, bytes);

   return p_allocation;
}

auto
size_to_class(uword bytes) noexcept(!__has_feature(cxx_exceptions)) -> uint4 {
   uword units = (bytes + musl_in_band - 1u) >> 4u;
   if (units < 10u) {
      return static_cast<uint4>(units);
   }
   ++units;
   uint4 const value = static_cast<uint4>(units);
   uint4 result = ((28u - __builtin_clz(value)) * 4u) + 8u;
   if (units > size_classes[result + 1u]) {
      result += 2u;
   }
   if (units > size_classes[result]) {
      ++result;
   }
   return result;
}

}  // namespace

template <bool is_shared>
void
musl_context<is_shared>::step_sequence() noexcept(
   !__has_feature(cxx_exceptions)
) {
   if (m_sequence == 255u) {
      for (uint4 index = 0u; index < 32u; ++index) {
         m_unmap_sequence[index] = 0u;
      }
      m_sequence = 1u;
   } else {
      ++m_sequence;
   }
}

template <bool is_shared>
void
musl_context<is_shared>::record_sequence(uint4 size_class) noexcept(
   !__has_feature(cxx_exceptions)
) {
   if (size_class - 7u < 32u) {
      m_unmap_sequence[size_class - 7u] = m_sequence;
   }
}

template <bool is_shared>
void
musl_context<is_shared>::account_bounce(uint4 size_class) noexcept(
   !__has_feature(cxx_exceptions)
) {
   if (size_class - 7u < 32u) {
      uint4 const previous_sequence = m_unmap_sequence[size_class - 7u];
      if (previous_sequence != 0u && (m_sequence - previous_sequence) < 10u) {
         uint1& bounce = m_bounces[size_class - 7u];
         if (bounce + 1u < 100u) {
            ++bounce;
         } else {
            bounce = 150u;
         }
      }
   }
}

template <bool is_shared>
void
musl_context<is_shared>::decay_bounces(uint4 size_class) noexcept(
   !__has_feature(cxx_exceptions)
) {
   if (size_class - 7u < 32u && m_bounces[size_class - 7u] != 0u) {
      --m_bounces[size_class - 7u];
   }
}

template <bool is_shared>
auto
musl_context<is_shared>::is_bouncing(uint4 size_class) const noexcept(
   !__has_feature(cxx_exceptions)
) -> bool {
   return size_class - 7u < 32u && m_bounces[size_class - 7u] >= 100u;
}

template <bool is_shared>
auto
musl_context<is_shared>::try_available(
   meta<is_shared>* _Nullable* _Nonnull p_metadata
) noexcept(!__has_feature(cxx_exceptions)) -> uint4 {
   meta<is_shared>* p_current = *p_metadata;
   if (p_current == nullptr) {
      return 0u;
   }

   uint4 mask = musl_load_mask<is_shared>(p_current->available_mask);
   if (mask == 0u) {
      if (musl_load_mask<is_shared>(p_current->freed_mask) == 0u) {
         dequeue(p_metadata, p_current);
         p_current = *p_metadata;
         if (p_current == nullptr) {
            return 0u;
         }
      } else {
         p_current = p_current->p_next;
         *p_metadata = p_current;
      }

      mask = musl_load_mask<is_shared>(p_current->freed_mask);
      if (mask == all_slots_mask(*p_current) && p_current->freeable != 0u) {
         p_current = p_current->p_next;
         *p_metadata = p_current;
         mask = musl_load_mask<is_shared>(p_current->freed_mask);
      }

      uint4 const active =
         (uint4{2u} << uint4{p_current->p_memory->active_idx}) - 1u;
      if ((mask & active) == 0u) {
         if (p_current->p_next != p_current) {
            p_current = p_current->p_next;
            *p_metadata = p_current;
         } else {
            uint4 count = p_current->p_memory->active_idx + 2u;
            uword const slot_bytes =
               musl_quanta * size_classes[p_current->size_class];
            uword span_bytes = musl_quanta + slot_bytes * count;

            while ((span_bytes ^ (span_bytes + slot_bytes - 1u))
                   < musl_page_bytes) {
               ++count;
               span_bytes += slot_bytes;
            }

            if (count > p_current->last_idx + 1u) {
               count = p_current->last_idx + 1u;
            }

            p_current->p_memory->active_idx =
               static_cast<unsigned char>(count - 1u);
         }
      }

      mask = activate_group(p_current);
      verify(mask != 0u);
      decay_bounces(static_cast<uint4>(p_current->size_class));
   }

   uint4 const first = mask & -mask.raw;
   musl_store_mask<is_shared>(p_current->available_mask, mask - first);
   return first;
}

template <bool is_shared>
auto
musl_context<is_shared>::allocate_group(
   uint4 size_class, uword request
) noexcept(!__has_feature(cxx_exceptions)) -> meta<is_shared>* _Nullable {
   uword const slot_bytes = musl_quanta * size_classes[size_class];
   uint4 table_index = 0u;
   uint4 count;
   meta<is_shared>* const p_metadata = allocate_meta();

   if (p_metadata == nullptr) {
      return nullptr;
   }

   uword usage = this->m_usage_by_class[size_class];
   uint4 active_idx;
   byte* p_memory;

   if (size_class < 9u) {
      while (table_index < 2u
             && 4u * small_count_table[size_class][table_index] > usage) {
         ++table_index;
      }
      count = small_count_table[size_class][table_index];
   } else {
      count = medium_count_table[size_class & 3u];
      while ((count & 1u) == 0u && 4u * count > usage) {
         count >>= 1u;
      }
      while (slot_bytes * count >= 65'536u * musl_quanta) {
         count >>= 1u;
      }
   }

   if (
      count == 1u && slot_bytes * count + musl_quanta <= musl_page_bytes / 2u
   ) {
      count = 2u;
   }

   if (slot_bytes * count + musl_quanta > musl_page_bytes / 2u) {
      bool const no_small = is_bouncing(size_class);
      account_bounce(size_class);
      step_sequence();

      if ((size_class & 1u) == 0u && size_class < 32u) {
         usage += this->m_usage_by_class[size_class + 1u];
      }

      if (4u * count > usage && !no_small) {
         if (
            (size_class & 3u) == 1u && slot_bytes * count > 8u * musl_page_bytes
         ) {
            count = 2u;
         } else if (
            (size_class & 3u) == 2u && slot_bytes * count > 4u * musl_page_bytes
         ) {
            count = 3u;
         } else if (
            (size_class & 3u) == 0u && slot_bytes * count > 8u * musl_page_bytes
         ) {
            count = 3u;
         } else if (
            (size_class & 3u) == 0u && slot_bytes * count > 2u * musl_page_bytes
         ) {
            count = 5u;
         }
      }

      uword needed = slot_bytes * count + musl_quanta;
      needed = (needed + musl_page_bytes - 1u) & -musl_page_bytes.raw;

      if (!no_small && count <= 7u) {
         uword request_map = request + musl_in_band + musl_quanta;
         request_map =
            (request_map + musl_page_bytes - 1u) & -musl_page_bytes.raw;

         if (
            request_map < slot_bytes + musl_quanta
            || (request_map >= 4u * musl_page_bytes && 2u * count > usage)
         ) {
            count = 1u;
            needed = request_map;
         }
      }

      p_memory = map_pages(needed, nix::memory_protection_flags::read_write);
      if (p_memory == nullptr) {
         free_meta(p_metadata);
         return nullptr;
      }

      musl_add_counter<is_shared>(this->m_mapped_bytes, needed);
      p_metadata->map_length = needed.raw / musl_page_bytes.raw;
      ++this->m_mmap_counter;

      int4 calculated =
         static_cast<int4>((musl_page_bytes - musl_quanta) / slot_bytes) - 1;

      if (calculated > static_cast<int4>(count - 1u)) {
         calculated = static_cast<int4>(count - 1u);
      }

      if (calculated < 0) {
         calculated = 0;
      }

      active_idx = static_cast<uint4>(calculated);
   } else {
      uint4 const parent_class =
         size_to_class(musl_quanta + count * slot_bytes - musl_in_band);

      auto const parent_index = allocate_slot(
         parent_class, musl_quanta + count * slot_bytes - musl_in_band
      );

      if (parent_index.is_empty()) {
         free_meta(p_metadata);
         return nullptr;
      }

      meta<is_shared>* const p_parent = this->m_active[parent_class];
      p_memory = enframe(
         p_parent, static_cast<uint4>(parent_index.value()),
         musl_quanta * size_classes[parent_class] - musl_in_band,
         this->m_mmap_counter, nullptr
      );

      p_metadata->map_length = 0u;
      unsigned char* const p_encoded = encoded_bytes(p_memory);

      p_encoded[-3] =
         static_cast<unsigned char>((p_encoded[-3] & 31u) | (6u << 5u));

      for (uint4 index = 0u; index <= count; ++index) {
         p_encoded[(musl_quanta + index * slot_bytes - 4u).raw] = 0u;
      }

      active_idx = count - 1u;
   }

   this->m_usage_by_class[size_class] += count;
   musl_store_mask<is_shared>(
      p_metadata->available_mask, (uint4{2u} << active_idx) - 1u
   );

   musl_store_mask<is_shared>(
      p_metadata->freed_mask,
      (uint4{2u} << (count - 1u)) - 1u
         - musl_load_mask<is_shared>(p_metadata->available_mask)
   );

   p_metadata->p_memory = bit_cast<group<is_shared>*>(p_memory);
   p_metadata->p_memory->p_meta = p_metadata;
   p_metadata->p_memory->active_idx = static_cast<unsigned char>(active_idx);
   p_metadata->last_idx = (count - 1u).raw;
   p_metadata->freeable = 1u;
   p_metadata->size_class = size_class.raw;
   return p_metadata;
}

template <bool is_shared>
auto
musl_context<is_shared>::allocate_slot(
   uint4 size_class, uword request
) noexcept(!__has_feature(cxx_exceptions)) -> maybe_non_negative<int4> {
   uint4 const first = try_available(&m_active[size_class]);
   if (first != 0u) {
      return __builtin_ctz(first);
   }

   meta<is_shared>* const p_group = allocate_group(size_class, request);
   if (p_group == nullptr) {
      return nullopt;
   }

   musl_store_mask<is_shared>(
      p_group->available_mask,
      musl_load_mask<is_shared>(p_group->available_mask) - 1u
   );

   queue(&m_active[size_class], p_group);
   return 0;
}

template <bool is_shared>
auto
musl_context<is_shared>::allocate_memory_unaccounted(
   uword bytes, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable {
   if (bytes == 0u) {
      bytes = 1u;
   }

   if (bytes >= limits<uword>::max() / 2u - musl_page_bytes) {
      return nullptr;
   }

   meta<is_shared>* p_metadata;
   uint4 index;
   uint4 counter;

   if (bytes >= musl_mmap_threshold) {
      uword const needed =
         (bytes + musl_in_band + musl_quanta + musl_page_bytes - 1u)
         & -musl_page_bytes.raw;

      byte* const p_mapping =
         map_pages(needed, nix::memory_protection_flags::read_write);

      if (p_mapping == nullptr) {
         return nullptr;
      }

      if constexpr (is_shared) {
         this->m_mutex.lock();
      }

      step_sequence();
      p_metadata = allocate_meta();

      if (p_metadata == nullptr) {
         if constexpr (is_shared) {
            this->m_mutex.unlock();
         }
         this->deallocate_pages(p_mapping, needed);
         return nullptr;
      }

      musl_add_counter<is_shared>(this->m_mapped_bytes, needed);
      p_metadata->p_memory = bit_cast<group<is_shared>*>(p_mapping);
      p_metadata->p_memory->p_meta = p_metadata;
      p_metadata->last_idx = 0u;
      p_metadata->freeable = 1u;
      p_metadata->size_class = 63u;
      p_metadata->map_length = needed.raw / musl_page_bytes.raw;

      musl_store_mask<is_shared>(p_metadata->available_mask, 0u);
      musl_store_mask<is_shared>(p_metadata->freed_mask, 0u);

      ++this->m_mmap_counter;
      counter = this->m_mmap_counter;
      index = 0u;

      if constexpr (is_shared) {
         this->m_mutex.unlock();
      }
   } else {
      if constexpr (is_shared) {
         this->m_mutex.lock();
      }

      uint4 size_class = size_to_class(bytes);
      p_metadata = this->m_active[size_class];

      if (
         p_metadata == nullptr && size_class >= 4u && size_class < 32u
         && size_class != 6u && (size_class & 1u) == 0u
         && this->m_usage_by_class[size_class] == 0u
      ) {
         uword usage = this->m_usage_by_class[size_class | 1u];
         meta<is_shared>* const p_coarse = this->m_active[size_class | 1u];

         if (
            p_coarse == nullptr
            || (
               musl_load_mask<is_shared>(p_coarse->available_mask) == 0u
               && musl_load_mask<is_shared>(p_coarse->freed_mask) == 0u
            )
         ) {
            usage += 3u;
         }

         if (usage <= 12u) {
            size_class |= 1u;
         }
      }

      auto const slot = allocate_slot(size_class, bytes);

      if (slot.is_empty()) {
         if constexpr (is_shared) {
            this->m_mutex.unlock();
         }
         return nullptr;
      }

      p_metadata = this->m_active[size_class];
      index = static_cast<uint4>(slot.value());
      counter = this->m_mmap_counter;

      if constexpr (is_shared) {
         this->m_mutex.unlock();
      }
   }

   byte* const p_result =
      enframe(p_metadata, index, bytes, counter, p_feedback_bytes);

   return p_result;
}

template <bool is_shared>
[[gnu::always_inline]]
auto
musl_context<is_shared>::allocate_memory(
   uword bytes, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable {
   byte* const p_result = allocate_memory_unaccounted(bytes, p_feedback_bytes);
   if (p_result != nullptr) {
      uword allocation_bytes = bytes == 0u ? 1u : bytes;
      if (p_feedback_bytes != nullptr) {
         allocation_bytes = *p_feedback_bytes;
      }
      musl_add_counter<is_shared>(m_live_bytes, allocation_bytes);
   }
   return p_result;
}

namespace {

template <bool is_shared>
auto
slot_bounds(meta<is_shared>* _Nonnull p_metadata, uint4 index) noexcept(
   !__has_feature(cxx_exceptions)
) -> tuple<byte*, byte*> {
   uword const slot_stride = stride(p_metadata);
   byte* const p_start = p_metadata->p_memory->storage + slot_stride * index;
   return {p_start, p_start + (slot_stride - musl_in_band)};
}

}  // namespace

template <bool is_shared>
auto
musl_context<is_shared>::okay_to_free(
   meta<is_shared>* _Nonnull p_metadata
) noexcept(!__has_feature(cxx_exceptions)) -> bool {
   uint4 const size_class = static_cast<uint4>(p_metadata->size_class);

   if (p_metadata->freeable == 0u) {
      return false;
   }

   if (
      size_class >= 48u
      || stride(p_metadata) < musl_quanta * size_classes[size_class]
   ) {
      return true;
   }

   if (p_metadata->map_length == 0u) {
      return true;
   }

   if (p_metadata->p_next != p_metadata) {
      return true;
   }

   if (!is_bouncing(size_class)) {
      return true;
   }

   uword const count = p_metadata->last_idx + 1u;
   uword const usage = m_usage_by_class[size_class];
   return 9u * count <= usage && count < 20u;
}

template <bool is_shared>
auto
musl_context<is_shared>::free_group(
   meta<is_shared>* _Nonnull p_metadata
) noexcept(!__has_feature(cxx_exceptions)) -> musl_map_info<is_shared> {
   musl_map_info<is_shared> result;
   uint4 const size_class = static_cast<uint4>(p_metadata->size_class);

   if (size_class < 48u) {
      this->m_usage_by_class[size_class] -= p_metadata->last_idx + 1u;
   }

   if (p_metadata->map_length != 0u) {
      step_sequence();
      record_sequence(size_class);
      result.p_base = bit_cast<byte*>(p_metadata->p_memory);
      result.bytes = uword{p_metadata->map_length} * musl_page_bytes;
   } else {
      byte* const p_memory = bit_cast<byte*>(p_metadata->p_memory);
      meta<is_shared>* const p_parent = get_meta(p_memory);
      uint4 const parent_index = slot_index(p_memory);
      p_metadata->p_memory->p_meta = nullptr;
      result = nontrivial_free(p_parent, parent_index);
   }

   free_meta(p_metadata);
   return result;
}

template <bool is_shared>
auto
musl_context<is_shared>::nontrivial_free(
   meta<is_shared>* _Nonnull p_metadata, uint4 index
) noexcept(!__has_feature(cxx_exceptions)) -> musl_map_info<is_shared> {
   uint4 const self = uint4{1u} << index;
   uint4 const size_class = static_cast<uint4>(p_metadata->size_class);
   uint4 const mask = musl_load_mask<is_shared>(p_metadata->freed_mask)
                      | musl_load_mask<is_shared>(p_metadata->available_mask);

   if (mask + self == all_slots_mask(*p_metadata) && okay_to_free(p_metadata)) {
      if (p_metadata->p_next != nullptr) {
         verify(size_class < 48u);
         bool const activate_new = this->m_active[size_class] == p_metadata;
         dequeue(&this->m_active[size_class], p_metadata);

         if (activate_new && this->m_active[size_class] != nullptr) {
            activate_group(this->m_active[size_class]);
         }
      }

      return free_group(p_metadata);
   }

   if (mask == 0u) {
      verify(size_class < 48u);
      if (this->m_active[size_class] != p_metadata) {
         queue(&this->m_active[size_class], p_metadata);
      }
   }

   if constexpr (is_shared) {
      p_metadata->freed_mask.fetch_or(0u, self, memory_order::release);
   } else {
      musl_store_mask<is_shared>(
         p_metadata->freed_mask,
         musl_load_mask<is_shared>(p_metadata->freed_mask) | self
      );
   }

   return {};
}

template <bool is_shared>
void
musl_context<is_shared>::finish_unmap(
   musl_map_info<is_shared> mapping
) noexcept {
   if (mapping.bytes != 0u) {
      musl_subtract_counter<is_shared>(m_mapped_bytes, mapping.bytes);
      deallocate_pages(mapping.p_base, mapping.bytes);
   }
}

template <bool is_shared>
auto
musl_context<is_shared>::deallocate_locked(
   byte* _Nonnull p_allocation, meta<is_shared>* _Nonnull p_metadata,
   uint4 index, uword old_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> musl_map_info<is_shared> {
   musl_map_info<is_shared> const mapping = nontrivial_free(p_metadata, index);
   musl_subtract_counter<is_shared>(m_live_bytes, old_bytes);
   poison_memory_region(p_allocation, old_bytes);
   return mapping;
}

template <bool is_shared>
auto
musl_context<is_shared>::deallocate_fast(
   byte* _Nonnull p_allocation, meta<is_shared>* _Nonnull p_metadata,
   uint4 index, uword old_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> bool {
   uint4 const self = uint4{1u} << index;
   uint4 const all = all_slots_mask(*p_metadata);
   poison_memory_region(p_allocation, old_bytes);

   for (;;) {
      uint4 freed = musl_load_mask<is_shared>(p_metadata->freed_mask);
      uint4 const available =
         musl_load_mask<is_shared>(p_metadata->available_mask);
      uint4 const mask = freed | available;

      verify((mask & self) == 0u);

      if (freed == 0u || mask + self == all) {
         return false;
      }

      if constexpr (is_shared) {
         uint4 expected = freed;

         if (!p_metadata->freed_mask.compare_exchange_weak(
                0u, expected, freed | self, memory_order::acq_rel,
                memory_order::acquire
             )) {
            continue;
         }
      } else {
         musl_store_mask<is_shared>(p_metadata->freed_mask, freed | self);
      }

      musl_subtract_counter<is_shared>(m_live_bytes, old_bytes);
      return true;
   }
}

template <bool is_shared>
auto
musl_context<is_shared>::prepare_free(byte* _Nonnull p_allocation) noexcept(
   !__has_feature(cxx_exceptions)
) -> tuple<meta<is_shared>*, uint4, uword> {
   meta<is_shared>* const p_metadata = get_meta(p_allocation);
   uint4 const index = slot_index(p_allocation);
   auto const bounds = slot_bounds(p_metadata, index);
   uword const old_bytes = nominal_size(p_allocation, bounds.second());
   unsigned char* const p_encoded = encoded_bytes(p_allocation);
   p_encoded[-3] = 255u;
   uint2::raw_type const cleared_offset = 0u;

   // Misaligned store.
   __builtin_memcpy_inline(
      p_encoded - 2u, &cleared_offset, sizeof(cleared_offset)
   );

   return {p_metadata, index, old_bytes};
}

template <bool is_shared>
auto
musl_context<is_shared>::is_all_zero(byte* _Nonnull p_allocation) noexcept(
   !__has_feature(cxx_exceptions)
) -> bool {
   meta<is_shared>* const p_metadata = get_meta(p_allocation);
   return p_metadata->size_class >= 48u
          || stride(p_metadata)
                < musl_quanta * size_classes[p_metadata->size_class];
}

namespace {

auto
fast_zero_bytes(byte* _Nonnull p_allocation, idx bytes) noexcept -> idx {
   if (bytes < musl_page_bytes) {
      return bytes;
   }

   byte* p_walk = p_allocation + bytes;
   uword clear_bytes = bit_cast<uword>(p_walk) & (musl_page_bytes - 1u);

   for (;;) {
      p_walk -= clear_bytes.raw;
      zero_memory(p_walk, idx(clear_bytes));

      if (idx(p_walk - p_allocation) < idx(musl_page_bytes)) {
         return idx(p_walk - p_allocation);
      }

      for (clear_bytes = musl_page_bytes; clear_bytes != 0u;
           clear_bytes -= (2u * sizeof(uint8)),
          p_walk -= (2u * sizeof(uint8))) {
         uint8::raw_type high;
         uint8::raw_type low;

         __builtin_memcpy_inline(&high, p_walk - sizeof(uint8), sizeof(uint8));
         __builtin_memcpy_inline(
            &low, p_walk - (2u * sizeof(uint8)), sizeof(uint8)
         );

         if ((high | low) != 0u) {
            break;
         }
      }
   }
}

}  // namespace

template <bool is_shared>
auto
musl_context<is_shared>::aligned_allocate(
   uword alignment, uword bytes, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> byte* _Nullable {
   if (bytes == 0u) {
      bytes = 1u;
   }
   if (
      alignment == 0u || (alignment & -alignment.raw) != alignment
      || alignment >= musl_maximum_alignment
      || bytes > limits<uword>::max() - alignment
   ) {
      return nullptr;
   }
   if (alignment <= musl_quanta) {
      return allocate_memory(bytes, p_feedback_bytes);
   }

   // `bytes + alignment` fits in a `uword`, checked above, but can exceed the
   // signed range of the undefined overflow policy.
   uword const expanded = bytes.wrap() + alignment - musl_quanta;
   byte* p_allocation = allocate_memory_unaccounted(expanded);
   if (p_allocation == nullptr) {
      return nullptr;
   }

   meta<is_shared>* const p_metadata = get_meta(p_allocation);
   uint4 const index = slot_index(p_allocation);
   uword const slot_stride = stride(p_metadata);
   byte* const p_start = p_metadata->p_memory->storage + slot_stride * index;
   byte* const p_end = p_metadata->p_memory->storage
                       + (slot_stride * (index + 1u) - musl_in_band);
   uword const adjustment =
      -bit_cast<uword::raw_type>(p_allocation) & (alignment - 1u);

   if (adjustment != 0u) {
      p_allocation += adjustment;
      unsigned char* const p_encoded_allocation = encoded_bytes(p_allocation);
      uword const offset =
         uword(p_allocation - p_metadata->p_memory->storage) / musl_quanta;
      if (offset <= 0xffffu) {
         uint2::raw_type const raw_offset =
            static_cast<uint2::raw_type>(offset);
         // Misaligned store.
         __builtin_memcpy_inline(
            p_encoded_allocation - 2u, &raw_offset, sizeof(raw_offset)
         );
         p_encoded_allocation[-4] = 0u;
      } else {
         uint2::raw_type const cleared_offset = 0u;
         // Misaligned store.
         __builtin_memcpy_inline(
            p_encoded_allocation - 2u, &cleared_offset, sizeof(cleared_offset)
         );
         uint4::raw_type const extended_offset =
            static_cast<uint4::raw_type>(offset);
         // Misaligned store.
         __builtin_memcpy_inline(
            p_encoded_allocation - 8u, &extended_offset, sizeof(extended_offset)
         );
         p_encoded_allocation[-4] = 1u;
      }
      p_encoded_allocation[-3] = static_cast<unsigned char>(index);

      uword const start_offset = uword(p_allocation - p_start) / musl_quanta;
      if (start_offset <= 0xffffu) {
         uint2::raw_type const raw_start_offset =
            static_cast<uint2::raw_type>(start_offset);
         // Misaligned store.
         __builtin_memcpy_inline(
            encoded_bytes(p_start) - 2u, &raw_start_offset,
            sizeof(raw_start_offset)
         );
         encoded_bytes(p_start)[-3] = 7u << 5u;
      }
   }
   uword allocation_bytes = bytes;
   if (p_feedback_bytes != nullptr) {
      allocation_bytes = feedback_size(p_allocation, p_end, bytes);
      *p_feedback_bytes = allocation_bytes;
   }
   set_size(p_allocation, p_end, allocation_bytes);
   musl_add_counter<is_shared>(this->m_live_bytes, allocation_bytes);
   unpoison_memory_region(p_allocation, allocation_bytes);
   return p_allocation;
}

template <bool is_shared>
auto
musl_context<is_shared>::resize_in_place(
   byte* _Nonnull& p_allocation, uword old_allocation_bytes, uword new_bytes,
   bool may_move, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> bool {
   if (new_bytes >= limits<uword>::max() / 2u - musl_page_bytes) {
      return false;
   }

   meta<is_shared>* const p_metadata = get_meta(p_allocation);
   uint4 const index = slot_index(p_allocation);
   auto const bounds = slot_bounds(p_metadata, index);
   byte* const p_start = bounds.first();
   byte* const p_end = bounds.second();
   uword const old_bytes = nominal_size(p_allocation, p_end);
   verify(old_bytes == old_allocation_bytes);
   uword const available = uword(p_end - p_allocation);

   if (
      new_bytes <= available && new_bytes < musl_mmap_threshold
      && size_to_class(new_bytes) + 1u >= p_metadata->size_class
   ) {
      uword const allocation_bytes =
         p_feedback_bytes == nullptr
            ? new_bytes
            : feedback_size(p_allocation, p_end, new_bytes);
      if (allocation_bytes > old_bytes) {
         musl_add_counter<is_shared>(
            this->m_live_bytes, allocation_bytes - old_bytes
         );
         unpoison_memory_region(
            p_allocation + old_bytes, allocation_bytes - old_bytes
         );
      } else {
         musl_subtract_counter<is_shared>(
            this->m_live_bytes, old_bytes - allocation_bytes
         );
         poison_memory_region(
            p_allocation + allocation_bytes, old_bytes - allocation_bytes
         );
      }
      unpoison_memory_region(p_allocation + allocation_bytes, 1u);
      unpoison_memory_region(p_end - 5u, 6u);
      set_size(p_allocation, p_end, allocation_bytes);
      if (p_feedback_bytes != nullptr) {
         *p_feedback_bytes = allocation_bytes;
      }
      return true;
   }

   if (p_metadata->size_class >= 48u && new_bytes >= musl_mmap_threshold) {
      verify(p_metadata->size_class == 63u);
      uword const base = uword(p_allocation - p_start);
      uword const needed =
         (new_bytes + base + musl_quanta + musl_in_band + musl_page_bytes - 1u)
         & -musl_page_bytes.raw;
      uword const old_mapping_bytes =
         uword{p_metadata->map_length} * musl_page_bytes;
      byte* p_new_mapping;
      if (old_mapping_bytes == needed) {
         p_new_mapping = bit_cast<byte*>(p_metadata->p_memory);
      } else {
         auto const remapped = nix::sys_mremap(
            p_metadata->p_memory, idx(old_mapping_bytes), idx(needed),
            may_move ? nix::mremap_flags::may_move : nix::mremap_flags::none
         );
         if (remapped.is_empty()) {
            return false;
         }
         p_new_mapping = remapped.value();
         if (needed > old_mapping_bytes) {
            musl_add_counter<is_shared>(
               this->m_mapped_bytes, needed - old_mapping_bytes
            );
         } else {
            musl_subtract_counter<is_shared>(
               this->m_mapped_bytes, old_mapping_bytes - needed
            );
         }
      }
      p_metadata->p_memory = bit_cast<group<is_shared>*>(p_new_mapping);
      p_metadata->p_memory->p_meta = p_metadata;
      p_metadata->map_length = needed.raw / musl_page_bytes.raw;
      p_allocation = p_metadata->p_memory->storage + base;
      byte* const p_new_end =
         p_metadata->p_memory->storage + (needed - musl_quanta - musl_in_band);
      *p_new_end = byte(0u);
      uword const allocation_bytes =
         p_feedback_bytes == nullptr
            ? new_bytes
            : feedback_size(p_allocation, p_new_end, new_bytes);
      set_size(p_allocation, p_new_end, allocation_bytes);

      if (allocation_bytes > old_bytes) {
         musl_add_counter<is_shared>(
            this->m_live_bytes, allocation_bytes - old_bytes
         );
      } else {
         musl_subtract_counter<is_shared>(
            this->m_live_bytes, old_bytes - allocation_bytes
         );
      }

      unpoison_memory_region(p_allocation, allocation_bytes);
      if (p_feedback_bytes != nullptr) {
         *p_feedback_bytes = allocation_bytes;
      }

      return true;
   }

   return false;
}

template <bool is_shared>
void
musl_context<is_shared>::release_mappings() noexcept {
   for (meta_area<is_shared>* p_area = this->m_p_meta_area_head;
        p_area != nullptr; p_area = p_area->p_next) {
      for (uint4 index = 0u; index < p_area->nslots; ++index) {
         meta<is_shared>* const p_metadata = p_area->slots + index;

         if (p_metadata->p_memory != nullptr && p_metadata->map_length != 0u) {
            uword const bytes = uword{p_metadata->map_length} * musl_page_bytes;
            byte* const p_mapping = bit_cast<byte*>(p_metadata->p_memory);
            p_metadata->p_memory = nullptr;
            this->deallocate_pages(p_mapping, bytes);
         }
      }
   }

   meta_area<is_shared>* p_mapping = this->m_p_meta_mapping_head;
   while (p_mapping != nullptr) {
      meta_area<is_shared>* const p_next = p_mapping->p_mapping_next;
      byte* const p_base = p_mapping->p_mapping_base;
      uword const bytes = p_mapping->mapping_bytes;
      this->deallocate_pages(p_base, bytes);
      p_mapping = p_next;
   }
}

}  // namespace cat::detail

namespace cat {

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::get_context() const noexcept
   -> context* _Nonnull {
   if constexpr (is_shared) {
      return m_p_context.order_acquire();
   } else {
      return m_p_context;
   }
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::exchange_context(
   context* _Nonnull p_desired
) noexcept -> context* _Nonnull {
   if constexpr (is_shared) {
      return m_p_context.exchange(p_desired, memory_order::acq_rel);
   } else {
      context* _Nonnull const p_context = m_p_context;
      m_p_context = p_desired;
      return p_context;
   }
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::ensure_context() noexcept(
   !__has_feature(cxx_exceptions)
) -> context* _Nullable {
   context* _Nonnull p_context = get_context();
   if (p_context != &detail::musl_empty_context<is_shared>) {
      return p_context;
   }

   context* const p_candidate = detail::make_context<is_shared>(m_secret);
   if (p_candidate == nullptr) {
      return nullptr;
   }

   if constexpr (is_shared) {
      context* p_expected = &detail::musl_empty_context<is_shared>;
      if (!m_p_context.compare_exchange_strong(
             p_expected, p_candidate, memory_order::release,
             memory_order::acquire
          )) {
         p_candidate->deallocate_pages(
            bit_cast<byte*>(p_candidate), detail::musl_page_bytes
         );

         return p_expected;
      }
   } else {
      m_p_context = p_candidate;
   }

   return p_candidate;
}

template <bool is_shared>
basic_allocator_musl<is_shared>::basic_allocator_musl(
   basic_allocator_musl&& other
) noexcept
    : m_p_context(
         other.exchange_context(&detail::musl_empty_context<is_shared>)
      ),
      m_secret(other.m_secret) {
   other.m_secret = 0u;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::operator=(
   basic_allocator_musl&& other
) noexcept -> basic_allocator_musl& {
   if (this != &other) {
      reset();

      m_secret = other.m_secret;
      other.m_secret = 0u;
      context* _Nonnull const p_context =
         other.exchange_context(&detail::musl_empty_context<is_shared>);

      if constexpr (is_shared) {
         m_p_context.store(p_context, memory_order::release);
      } else {
         m_p_context = p_context;
      }
   }

   return *this;
}

template <bool is_shared>
basic_allocator_musl<is_shared>::~basic_allocator_musl() noexcept {
   reset();
}

template <bool is_shared>
void
basic_allocator_musl<is_shared>::reset() noexcept {
   context* _Nonnull const p_context =
      exchange_context(&detail::musl_empty_context<is_shared>);
   if (p_context == &detail::musl_empty_context<is_shared>) {
      return;
   }

   if constexpr (is_shared) {
      p_context->m_mutex.lock();
   }

   p_context->release_mappings();
   p_context->deallocate_pages(
      bit_cast<byte*>(p_context), detail::musl_page_bytes
   );
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::allocation_bytes(
   ualign alignment, idx requested_bytes
) noexcept -> scaredy_alloc<idx> {
   uword const alignment_bytes = alignment;
   uword const bytes = requested_bytes == 0u ? 1u : requested_bytes;

   if (
      alignment_bytes == 0u
      || (alignment_bytes & -alignment_bytes.raw) != alignment_bytes
      || alignment_bytes >= detail::musl_maximum_alignment
      || bytes > limits<uword>::max() - alignment_bytes
   ) {
      return allocator_errors::bad_alloc;
   }

   return idx(bytes);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::allocate(idx requested_bytes) noexcept(
   !__has_feature(cxx_exceptions)
) -> void* _Nullable {
   context* const p_context = ensure_context();
   if (p_context == nullptr) {
      return nullptr;
   }
   return p_context->allocate_memory(requested_bytes);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::aligned_allocate(
   ualign alignment, idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> void* _Nullable {
   context* const p_context = ensure_context();
   if (p_context == nullptr) {
      return nullptr;
   }
   return p_context->aligned_allocate(alignment, requested_bytes);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::allocate_feedback(
   idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<sized_allocation<void*>> {
   context* const p_context = ensure_context();

   if (p_context == nullptr) {
      return allocator_errors::bad_alloc;
   }

   [[clang::uninitialized]]
   uword usable_bytes;

   byte* const p_result =
      p_context->allocate_memory(requested_bytes, &usable_bytes);

   if (p_result == nullptr) {
      return allocator_errors::bad_alloc;
   }

   return sized_allocation<void*>{p_result, idx(usable_bytes)};
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::aligned_allocate_feedback(
   ualign alignment, idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<sized_allocation<void*>> {
   context* const p_context = ensure_context();

   if (p_context == nullptr) {
      return allocator_errors::bad_alloc;
   }

   [[clang::uninitialized]]
   uword usable_bytes;
   byte* const p_result =
      p_context->aligned_allocate(alignment, requested_bytes, &usable_bytes);

   if (p_result == nullptr) {
      return allocator_errors::bad_alloc;
   }

   return sized_allocation<void*>{p_result, idx(usable_bytes)};
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::allocate_zeroed(idx requested_bytes) noexcept(
   !__has_feature(cxx_exceptions)
) -> void* _Nullable {
   context* const p_context = ensure_context();

   if (p_context == nullptr) {
      return nullptr;
   }

   byte* const p_result = p_context->allocate_memory(requested_bytes);

   if (p_result != nullptr && !p_context->is_all_zero(p_result)) {
      idx const bytes = requested_bytes == 0u ? 1u : requested_bytes;
      zero_memory(p_result, detail::fast_zero_bytes(p_result, bytes));
   }

   return p_result;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::allocate_zeroed_feedback(
   idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<sized_allocation<void*>> {
   scaredy_alloc<sized_allocation<void*>> result =
      allocate_feedback(requested_bytes);

   if (result.has_value()) {
      context* _Nonnull const p_context = get_context();

      auto* const p_result = bit_cast<byte*>(result.value().get_ptr());
      if (!p_context->is_all_zero(p_result)) {
         zero_memory_explicit(
            p_result, detail::fast_zero_bytes(p_result, result.value().bytes())
         );
      }
   }

   return result;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::aligned_allocate_zeroed(
   ualign alignment, idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> void* _Nullable {
   context* const p_context = ensure_context();

   if (p_context == nullptr) {
      return nullptr;
   }

   byte* const p_result =
      p_context->aligned_allocate(alignment, requested_bytes);

   if (p_result != nullptr && !p_context->is_all_zero(p_result)) {
      idx const bytes = requested_bytes == 0u ? 1u : requested_bytes;
      zero_memory(p_result, detail::fast_zero_bytes(p_result, bytes));
   }

   return p_result;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::aligned_allocate_zeroed_feedback(
   ualign alignment, idx requested_bytes
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<sized_allocation<void*>> {
   scaredy_alloc<sized_allocation<void*>> result =
      aligned_allocate_feedback(alignment, requested_bytes);

   if (result.has_value()) {
      context* _Nonnull const p_context = get_context();

      auto* const p_result = bit_cast<byte*>(result.value().get_ptr());
      if (!p_context->is_all_zero(p_result)) {
         zero_memory_explicit(
            p_result, detail::fast_zero_bytes(p_result, result.value().bytes())
         );
      }
   }

   return result;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::recorded_allocation_bytes(
   void const* p_storage
) noexcept(!__has_feature(cxx_exceptions)) -> idx {
   context* _Nonnull const p_context = get_context();
   auto* const p_allocation =
      const_cast<byte*>(bit_cast<byte const*>(p_storage));
   auto* const p_metadata = p_context->get_meta(p_allocation);
   uint4 const index = detail::slot_index(p_allocation);

   return idx(
      detail::nominal_size(
         p_allocation, detail::slot_bounds(p_metadata, index).second()
      )
   );
}

template <bool is_shared>
void
basic_allocator_musl<is_shared>::deallocate(
   void const* p_storage, idx allocation_bytes
) noexcept(!__has_feature(cxx_exceptions)) {
   context* _Nonnull const p_context = get_context();

   auto* const p_allocation =
      const_cast<byte*>(bit_cast<byte const*>(p_storage));
   auto const prepared = p_context->prepare_free(p_allocation);
   auto* const p_metadata = prepared.first();
   uint4 const index = prepared.second();
   uword const old_bytes = prepared.third();
   verify(old_bytes == (allocation_bytes == 0u ? 1u : allocation_bytes));

   if (p_context->deallocate_fast(p_allocation, p_metadata, index, old_bytes)) {
      return;
   }

   if constexpr (is_shared) {
      p_context->m_mutex.lock();
   }

   detail::musl_map_info<is_shared> const mapping =
      p_context->deallocate_locked(p_allocation, p_metadata, index, old_bytes);

   if constexpr (is_shared) {
      p_context->m_mutex.unlock();
   }

   p_context->finish_unmap(mapping);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::grow(
   span<byte> allocation, idx new_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> maybe<void> {
   context* _Nonnull const p_context = get_context();

   byte* p_allocation = allocation.data();
   idx const old_bytes =
      is_shared ? recorded_allocation_bytes(p_allocation) : allocation.size();

   bool const resized = p_context->resize_in_place(
      p_allocation, old_bytes == 0u ? 1u : old_bytes,
      new_bytes == 0u ? 1u : new_bytes, false
   );

   return resized ? maybe<void>(monostate) : maybe<void>(nullopt);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::grow_feedback(
   span<byte> allocation, idx new_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> maybe_non_zero<idx> {
   context* _Nonnull const p_context = get_context();

   byte* p_allocation = allocation.data();
   idx const old_bytes =
      is_shared ? recorded_allocation_bytes(p_allocation) : allocation.size();

   [[clang::uninitialized]]
   uword usable_bytes;

   bool const resized = p_context->resize_in_place(
      p_allocation, old_bytes == 0u ? 1u : old_bytes,
      new_bytes == 0u ? 1u : new_bytes, false, &usable_bytes
   );

   if (!resized) {
      return nullopt;
   }

   return idx(usable_bytes);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::reallocate_memory(
   span<byte> allocation, idx new_bytes, uword* _Nullable p_feedback_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> void* _Nullable {
   context* _Nonnull const p_context = get_context();

   byte* p_allocation = allocation.data();
   uword const settled_bytes = new_bytes == 0u ? 1u : new_bytes;

   if (
      p_context->resize_in_place(
         p_allocation, allocation.size() == 0u ? 1u : allocation.size(),
         settled_bytes, true, p_feedback_bytes
      )
   ) {
      return p_allocation;
   }

   auto* const p_metadata = p_context->get_meta(p_allocation);
   uint4 const index = detail::slot_index(p_allocation);

   uword const old_bytes = detail::nominal_size(
      p_allocation, detail::slot_bounds(p_metadata, index).second()
   );

   byte* const p_new =
      p_context->allocate_memory(settled_bytes, p_feedback_bytes);

   if (p_new == nullptr) {
      return nullptr;
   }

   copy_memory(
      p_allocation, p_new,
      idx(old_bytes < settled_bytes ? old_bytes : settled_bytes)
   );

   deallocate(p_allocation, idx(old_bytes));
   return p_new;
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::reallocate(
   span<byte> allocation, idx new_bytes
) noexcept(!__has_feature(cxx_exceptions)) -> void* _Nullable {
   return reallocate_memory(allocation, new_bytes, nullptr);
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::reallocate_feedback(
   span<byte> allocation, idx new_bytes
) noexcept(!__has_feature(cxx_exceptions))
   -> scaredy_alloc<sized_allocation<void*>> {
   [[clang::uninitialized]]
   uword usable_bytes;

   auto* const p_result =
      bit_cast<byte*>(reallocate_memory(allocation, new_bytes, &usable_bytes));

   if (p_result == nullptr) {
      return allocator_errors::bad_alloc;
   }

   return sized_allocation<void*>{p_result, idx(usable_bytes)};
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::bytes_used() const noexcept -> idx {
   context const* _Nonnull const p_context = get_context();

   if constexpr (is_shared) {
      return idx(p_context->m_live_bytes.load(memory_order::acquire));
   } else {
      return idx(p_context->m_live_bytes);
   }
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::bytes_capacity() const noexcept -> idx {
   context const* _Nonnull const p_context = get_context();

   if constexpr (is_shared) {
      return idx(p_context->m_mapped_bytes.load(memory_order::acquire));
   } else {
      return idx(p_context->m_mapped_bytes);
   }
}

template <bool is_shared>
auto
basic_allocator_musl<is_shared>::is_equivalent(
   basic_allocator_musl const& other
) const noexcept -> bool {
   if (this == &other) {
      return true;
   }

   context* _Nonnull const p_context = get_context();

   return p_context != &detail::musl_empty_context<is_shared>
          && p_context == other.get_context();
}

template class basic_allocator_musl<false>;
template class basic_allocator_musl<true>;

}  // namespace cat
