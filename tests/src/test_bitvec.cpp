#include <cat/allocator_null>
#include <cat/allocator_page>
#include <cat/bitset>
#include <cat/bitvec>
#include <cat/iterable>
#include <cat/raii_bitvec>

#include "../allocator_failing.hpp"
#include "../unit_tests.hpp"

namespace {

template <typename Vector>
void
verify_bitvec_niche() {
   static_assert(sizeof(cat::maybe<Vector>) == sizeof(Vector));
   cat::maybe<Vector> empty;
   cat::verify(empty.is_empty());

   static_assert(sizeof(cat::scaredy_alloc<Vector>) == sizeof(Vector));
   cat::scaredy_alloc<Vector> failed = cat::allocator_errors::bad_alloc;
   cat::verify(failed.is_empty());
   cat::verify(failed.error() == cat::allocator_errors::bad_alloc);
}

template <typename Vector>
concept can_change_manual_bitvec_size =
   requires(Vector& vector, cat::allocator_page& allocator) {
      vector.reserve(allocator, 1u);
      vector.resize(allocator, 1u);
      vector.push_back(allocator, true);
      vector.pop_back();
   };

template <typename Vector>
concept can_change_raii_bitvec_size = requires(Vector& vector) {
                                         vector.reserve(1u);
                                         vector.resize(1u);
                                         vector.push_back(true);
                                         vector.pop_back();
                                      };

}  // namespace

$test(bitvec_flags_and_niches) {
   verify_bitvec_niche<cat::bitvec>();
   verify_bitvec_niche<
      cat::basic_bitvec<cat::vec_flags::pointer_size_layout>>();
   verify_bitvec_niche<cat::bitvec_big<>>();
   verify_bitvec_niche<cat::basic_bitvec<
      cat::container_flags::inline_storage(1u)
      | cat::vec_flags::pointer_size_layout>>();

   verify_bitvec_niche<cat::raii::bitvec<>>();
   verify_bitvec_niche<cat::raii::basic_bitvec<
      cat::allocator_dyn, cat::vec_flags::pointer_size_layout>>();
   verify_bitvec_niche<cat::raii::bitvec_big<>>();
   verify_bitvec_niche<cat::raii::bitvec_big<
      cat::allocator_dyn, cat::vec_flags::pointer_size_layout>>();

   cat::bitvec small;
   small.resize(g_tests_alloc, 4u).verify();
   cat::verify(small.capacity() >= 4u);
   small.free(g_tests_alloc);

   cat::raii::bitvec<> managed{cat::allocator_dyn(g_tests_alloc)};
   managed.resize(4u).verify();
   cat::verify(managed.capacity() >= 4u);
}

$test(bitvec_fixed_size_variants) {
   static_assert(!can_change_manual_bitvec_size<cat::bitvec_fixed<>>);
   static_assert(!can_change_manual_bitvec_size<cat::bitvec_big_fixed<>>);
   static_assert(!can_change_raii_bitvec_size<cat::raii::bitvec_fixed<>>);
   static_assert(!can_change_raii_bitvec_size<cat::raii::bitvec_big_fixed<>>);

   cat::bitvec_fixed<> bits;
   bits.initialize_fixed(g_tests_alloc, 70u, true).verify();
   cat::verify(bits.size() == 70u);
   cat::verify(bits.capacity() == 128u);
   cat::verify(bits.all());
   bits.reset(69u);
   cat::verify(!bits[69u]);
   bits.free(g_tests_alloc);

   cat::raii::bitvec_fixed<> managed(cat::allocator_dyn(g_tests_alloc), 70u);
   cat::verify(managed.size() == 70u);
   managed.set(69u);
   cat::verify(managed[69u]);

   cat::bitset<5u> inplace;
   inplace[2u] = true;
   cat::verify(inplace.size() == 5u);
   cat::verify(inplace[2u]);

   auto filled = cat::make_bitvec_filled(g_tests_alloc, 5u, true).verify();
   auto small_filled =
      cat::make_bitvec_filled(g_tests_alloc, 5u, true).verify();
   auto fixed_filled =
      cat::make_bitvec_fixed_filled(g_tests_alloc, 5u, true).verify();
   auto small_fixed_filled =
      cat::make_bitvec_fixed_filled(g_tests_alloc, 5u, true).verify();
   cat::verify(filled.all());
   cat::verify(small_filled.all());
   cat::verify(fixed_filled.all());
   cat::verify(small_fixed_filled.all());
   filled.free(g_tests_alloc);
   small_filled.free(g_tests_alloc);
   fixed_filled.free(g_tests_alloc);
   small_fixed_filled.free(g_tests_alloc);

   auto raii_filled =
      cat::raii::make_bitvec_filled(g_tests_alloc, 5u, true).verify();
   auto raii_small_filled =
      cat::raii::make_bitvec_filled(g_tests_alloc, 5u, true).verify();
   auto raii_fixed_filled =
      cat::raii::make_bitvec_fixed_filled(g_tests_alloc, 5u, true).verify();
   auto raii_small_fixed_filled =
      cat::raii::make_bitvec_fixed_filled(g_tests_alloc, 5u, true).verify();
   auto ordered =
      cat::raii::make_bitvec_small_filled<8u, cat::allocator_musl_shared>(
         g_tests_alloc, 5u, true
      )
         .verify();
   cat::verify(raii_filled.all());
   cat::verify(raii_small_filled.all());
   cat::verify(raii_fixed_filled.all());
   cat::verify(raii_small_fixed_filled.all());
   cat::verify(ordered.all());

   auto inplace_filled = cat::make_bitset_filled<5u>(true);
   cat::verify(inplace_filled.all_of());
}

$test(bitvec_manual_clone) {
   cat::bitvec source;
   source.resize(g_tests_alloc, 70u).verify();
   source.set(0u).set(64u).set(69u);

   cat::bitvec cloned = source.clone(g_tests_alloc).verify();
   cat::verify(cloned == source);
   cat::verify(cloned.data() != source.data());

   cloned.flip(64u);
   cat::verify(!cloned[64u]);
   cat::verify(source[64u]);
   cat::verify(cloned != source);

   cloned.free(g_tests_alloc);
   source.free(g_tests_alloc);
}

$test(bitvec_manual_fixed_clone) {
   cat::bitvec_fixed<> source;
   source.initialize_fixed(g_tests_alloc, 70u).verify();
   source.set(0u).set(64u).set(69u);

   cat::bitvec_fixed<> cloned = source.clone(g_tests_alloc).verify();
   cat::verify(cloned == source);
   cat::verify(cloned.data() != source.data());

   cloned.reset(69u);
   cat::verify(!cloned[69u]);
   cat::verify(source[69u]);
   cat::verify(cloned != source);

   cloned.free(g_tests_alloc);
   source.free(g_tests_alloc);
}

$test(bitvec_raii_clone) {
   cat::raii::bitvec<> source{cat::allocator_dyn(g_tests_alloc)};
   source.resize(70u).verify();
   source.set(0u).set(64u).set(69u);

   cat::raii::bitvec<> cloned = source.clone().verify();
   cat::verify(cloned == source);
   cat::verify(cloned.data() != source.data());

   cloned.flip(0u);
   cat::verify(!cloned[0u]);
   cat::verify(source[0u]);
   cat::verify(cloned != source);
}

$test(bitvec_raii_fixed_clone) {
   cat::raii::bitvec_fixed<> source(cat::allocator_dyn(g_tests_alloc), 70u);
   source.set(0u).set(64u).set(69u);

   cat::raii::bitvec_fixed<> cloned = source.clone().verify();
   cat::verify(cloned == source);
   cat::verify(cloned.data() != source.data());

   cloned.reset(64u);
   cat::verify(!cloned[64u]);
   cat::verify(source[64u]);
   cat::verify(cloned != source);
}

$test(bitvec_equality) {
   cat::bitvec manual_left;
   cat::bitvec manual_right;
   manual_left.resize(g_tests_alloc, 70u).verify();
   manual_right.resize(g_tests_alloc, 70u).verify();
   manual_left.set(0u).set(69u);
   manual_right.set(0u).set(69u);
   cat::verify(manual_left == manual_right);
   manual_right.flip(69u);
   cat::verify(manual_left != manual_right);

   cat::bitvec manual_short;
   manual_short.resize(g_tests_alloc, 69u).verify();
   manual_short.set(0u);
   cat::verify(manual_left != manual_short);

   cat::raii::bitvec<> raii_left{cat::allocator_dyn(g_tests_alloc)};
   cat::raii::bitvec<> raii_right{cat::allocator_dyn(g_tests_alloc)};
   raii_left.resize(70u).verify();
   raii_right.resize(70u).verify();
   raii_left.set(0u).set(69u);
   raii_right.set(0u).set(69u);
   cat::verify(raii_left == raii_right);
   raii_right.flip(0u);
   cat::verify(raii_left != raii_right);

   cat::raii::bitvec<> raii_short{cat::allocator_dyn(g_tests_alloc)};
   raii_short.resize(69u).verify();
   raii_short.set(0u);
   cat::verify(raii_left != raii_short);

   manual_short.free(g_tests_alloc);
   manual_right.free(g_tests_alloc);
   manual_left.free(g_tests_alloc);
}

$test(bitvec_manual_core) {
   static_assert(cat::is_same<
                 cat::bitvec_small<65u>,
                 cat::basic_bitvec<cat::container_flags::inline_storage(2u)>>);
   static_assert(cat::is_same<
                 cat::bitvec_small_fixed<65u>,
                 cat::basic_bitvec<
                    cat::container_flags::inline_storage(2u)
                    | cat::vec_flags::fixed_size>>);
   static_assert(
      cat::is_same<
         cat::raii::bitvec_small<cat::allocator_dyn, 65u>,
         cat::raii::basic_bitvec<
            cat::allocator_dyn, cat::container_flags::inline_storage(2u)>>
   );
   static_assert(cat::is_same<cat::bitvec::storage_type, cat::uword>);
   static_assert(cat::is_same<cat::bitvec::value_type, cat::bit_value>);
   static_assert(
      cat::is_same<cat::bitvec::const_value_type, cat::bit_value const>
   );
   static_assert(
      cat::is_same<cat::bitvec::reference, cat::bit_reference<cat::uword>>
   );
   static_assert(
      cat::is_same<
         cat::bitvec::const_reference, cat::bit_reference<cat::uword const>>
   );
   static_assert(cat::is_same<cat::bitvec::pointer, cat::bit_ptr<cat::uword>>);
   static_assert(
      cat::is_same<cat::bitvec::const_pointer, cat::bit_ptr<cat::uword const>>
   );
   static_assert(cat::is_same<cat::bitvec::size_type, cat::idx>);
   static_assert(cat::is_same<cat::bitvec::difference_type, cat::iword>);
   static_assert(
      cat::is_same<cat::bitvec::iterator, cat::bit_span<cat::uword>::iterator>
   );
   static_assert(
      cat::is_same<
         cat::bitvec::const_iterator, cat::bit_span<cat::uword const>::iterator>
   );
   static_assert(cat::is_same<
                 cat::bitvec::reverse_iterator,
                 cat::bit_span<cat::uword>::reverse_iterator>);
   static_assert(cat::is_same<
                 cat::bitvec::const_reverse_iterator,
                 cat::bit_span<cat::uword const>::reverse_iterator>);
   using bitvec_context = cat::iterable_iteration_context_type<cat::bitvec>;
   static_assert(
      cat::is_same<bitvec_context::element_type, cat::bitvec::reference>
   );

   cat::bitvec bits;
   bits.resize(g_tests_alloc, 10u).verify();
   bits[3u] = true;
   cat::idx manual_range_count = 0u;
   for (cat::bit_reference bit : bits) {
      if (bit) {
         ++manual_range_count;
      }
   }
   cat::verify(bits.size() == 10u);
   cat::verify(bits.popcount() == 1u);
   cat::verify(bits.count() == 10u);
   cat::verify(
      (cat::ref(bits)
       | cat::filter([](auto bit) -> bool {
            return bit;
         })
       | cat::count())
      == 1u
   );
   cat::idx reverse_weight = 1u;
   cat::verify(
      (cat::ref(bits)
       | cat::reverse()
       | cat::transform([&reverse_weight](auto bit) -> cat::idx {
            cat::idx const weight = reverse_weight;
            ++reverse_weight;
            return bit ? weight : 0u;
         })
       | cat::sum())
      == 7u
   );
   bits | cat::reverse_inplace();
   cat::verify(bits[6u]);
   bits.reverse();
   cat::verify(bits[3u]);
   auto bit_slice = cat::slice(bits, 0u, 5u);
   cat::verify(
      (bit_slice
       | cat::filter([](auto bit) -> bool {
            return bit;
         })
       | cat::count())
      == 1u
   );
   cat::read_at(bit_slice, 4u).assign(true);
   cat::verify(bits[4u]);
   cat::verify(
      (bit_slice
       | cat::transform([](auto bit) -> cat::idx {
            return bit ? 1u : 0u;
         })
       | cat::sum())
      == 2u
   );
   cat::verify(manual_range_count == 1u);
   bits.free(g_tests_alloc);
}

$test(bitvec_core_operations) {
   static_assert(cat::is_same<cat::raii::bitvec<>::storage_type, cat::uword>);
   static_assert(cat::is_same<cat::raii::bitvec<>::value_type, cat::bit_value>);
   static_assert(
      cat::is_same<cat::raii::bitvec<>::const_value_type, cat::bit_value const>
   );
   static_assert(
      cat::is_same<
         cat::raii::bitvec<>::reference, cat::bit_reference<cat::uword>>
   );
   static_assert(cat::is_same<
                 cat::raii::bitvec<>::const_reference,
                 cat::bit_reference<cat::uword const>>);
   static_assert(
      cat::is_same<cat::raii::bitvec<>::pointer, cat::bit_ptr<cat::uword>>
   );
   static_assert(
      cat::is_same<
         cat::raii::bitvec<>::const_pointer, cat::bit_ptr<cat::uword const>>
   );
   static_assert(cat::is_same<cat::raii::bitvec<>::size_type, cat::idx>);
   static_assert(
      cat::is_same<cat::raii::bitvec<>::difference_type, cat::iword>
   );
   static_assert(
      cat::is_same<
         cat::raii::bitvec<>::iterator, cat::bit_span<cat::uword>::iterator>
   );
   static_assert(cat::is_same<
                 cat::raii::bitvec<>::const_iterator,
                 cat::bit_span<cat::uword const>::iterator>);
   static_assert(cat::is_same<
                 cat::raii::bitvec<>::reverse_iterator,
                 cat::bit_span<cat::uword>::reverse_iterator>);
   static_assert(cat::is_same<
                 cat::raii::bitvec<>::const_reverse_iterator,
                 cat::bit_span<cat::uword const>::reverse_iterator>);
   using raii_bitvec_context =
      cat::iterable_iteration_context_type<cat::raii::bitvec<>>;
   static_assert(
      cat::is_same<
         raii_bitvec_context::element_type, cat::raii::bitvec<>::reference>
   );

   cat::raii::bitvec<> bits{cat::allocator_dyn(g_tests_alloc)};

   cat::verify(bits.size() == 0u);
   cat::verify(bits.word_count() == 0u);
   cat::verify(bits.none());

   bits.resize(70u).verify();
   cat::verify(bits.size() == 70u);
   cat::verify(bits.word_count() == 2u);
   cat::verify(bits.popcount() == 0u);

   bits[0u] = true;
   bits[63u] = true;
   bits[69u] = true;
   cat::verify(bits[0u]);
   cat::verify(bits[63u]);
   cat::verify(bits[69u]);
   cat::idx range_count = 0u;
   for (cat::bit_reference bit : bits) {
      if (bit) {
         ++range_count;
      }
   }
   cat::verify(bits.popcount() == 3u);
   cat::verify(range_count == 3u);
   cat::verify(!bits.has_single_bit());
   cat::verify(bits.countl_one() == 1u);
   cat::verify(bits.countl_zero() == 0u);
   cat::verify(bits.countr_one() == 1u);
   cat::verify(bits.countr_zero() == 0u);
   cat::verify(bits.bit_width() == 70u);
   cat::verify(cat::bit_width(bits) == 70u);
   cat::verify(*bits.cbegin() == true);
   cat::verify(*(bits.cend() - 1u) == true);
   cat::verify(*bits.rbegin() == true);
   cat::verify(*(bits.rend() - 1u) == true);
   cat::verify(*bits.crbegin() == true);
   cat::verify(*(bits.crend() - 1u) == true);
   cat::verify(cat::popcount(bits) == 3u);
   cat::verify(bits.any());
   cat::verify(!bits.all());
   static_assert(cat::is_random_access_collection<cat::bitvec>);
   static_assert(cat::is_random_access_collection<cat::raii::bitvec<>>);
   cat::verify((bits | cat::count()) == 70u);
   cat::verify((bits | cat::popcount()) == 3u);
   cat::verify(bits.count() == 70u);
   cat::verify(
      (cat::ref(bits)
       | cat::filter([](auto bit) -> bool {
            return bit;
         })
       | cat::count())
      == 3u
   );
   cat::idx reverse_weight = 1u;
   cat::verify(
      (cat::ref(bits)
       | cat::reverse()
       | cat::transform([&reverse_weight](auto bit) -> cat::idx {
            cat::idx const weight = reverse_weight;
            ++reverse_weight;
            return bit ? weight : 0u;
         })
       | cat::sum())
      == 78u
   );
   bits | cat::reverse_inplace();
   cat::verify(bits[6u]);
   bits.reverse();
   cat::verify(bits[63u]);
   auto bit_slice = cat::slice(bits, 60u, 70u);
   cat::verify(
      (bit_slice
       | cat::filter([](auto bit) -> bool {
            return bit;
         })
       | cat::count())
      == 2u
   );
   cat::verify(
      (bit_slice
       | cat::reverse()
       | cat::transform([](auto bit) -> cat::idx {
            return bit ? 1u : 0u;
         })
       | cat::sum())
      == 2u
   );

   bits.flip(0u);
   cat::verify(!bits[0u]);
   bits.reset(63u);
   cat::verify(!bits[63u]);
   cat::verify(bits.popcount() == 1u);
   cat::verify(bits.has_single_bit());
   cat::verify(cat::has_single_bit(bits));

   bits.fill();
   cat::verify(bits.popcount() == 70u);
   cat::verify(bits.all());
   cat::verify((bits.data()[1u] & ~((cat::uword(1u) << 6u) - 1u)) == 0u);

   bits.resize(65u).verify();
   cat::verify(bits.size() == 65u);
   cat::verify(bits.popcount() == 65u);
   cat::verify((bits.data()[1u] & ~cat::uword(1u)) == 0u);
}

$test(bitvec_push_pop) {
   cat::raii::bitvec<> bits{cat::allocator_dyn(g_tests_alloc)};

   bits.reserve(130u).verify();
   cat::verify(bits.capacity() >= 130u);

   for (cat::idx bit_index = 0u; bit_index < 130u; ++bit_index) {
      bits.push_back(bit_index % 3u == 0u).verify();
   }

   cat::verify(bits.size() == 130u);
   cat::verify(bits[0u]);
   cat::verify(!bits[1u]);
   cat::verify(bits[3u]);
   cat::verify(bits.popcount() == 44u);

   cat::verify(bits.pop_back().verify() == true);
   cat::verify(bits.size() == 129u);
   cat::verify(bits.popcount() == 43u);
   cat::verify((bits.data()[2u] & ~cat::uword(1u)) == 0u);
}

$test(bitvec_append_range) {
   cat::array<bool, 5u> source{true, false, true, true, false};

   auto verify_manual = [&]<typename Vector> {
      Vector bits;
      bits.append_range(g_tests_alloc, source).verify();
      cat::verify(bits.size() == 5u);
      cat::verify(bits.popcount() == 3u);
      bits.free(g_tests_alloc);
   };
   verify_manual.template operator()<cat::bitvec>();
   verify_manual.template
   operator()<cat::basic_bitvec<cat::vec_flags::pointer_size_layout>>();
   verify_manual.template operator()<cat::bitvec_big<>>();
   verify_manual.template operator()<cat::basic_bitvec<
      cat::container_flags::inline_storage(1u)
      | cat::vec_flags::pointer_size_layout>>();

   auto verify_raii = [&]<typename Vector> {
      Vector bits{cat::allocator_dyn(g_tests_alloc)};
      bits.append_range(source).verify();
      cat::verify(bits.size() == 5u);
      cat::verify(bits.popcount() == 3u);
   };
   verify_raii.template operator()<cat::raii::bitvec<>>();
   verify_raii.template operator()<cat::raii::basic_bitvec<
      cat::allocator_dyn, cat::vec_flags::pointer_size_layout>>();
   verify_raii.template operator()<cat::raii::bitvec_big<>>();
   verify_raii.template operator()<cat::raii::bitvec_big<
      cat::allocator_dyn, cat::vec_flags::pointer_size_layout>>();

   cat::bitvec manual_bits;
   manual_bits.append_range(g_tests_alloc, source).verify();
   cat::verify(manual_bits.size() == 5u);
   cat::verify(manual_bits.popcount() == 3u);
   cat::verify(manual_bits[0u]);
   cat::verify(!manual_bits[1u]);
   cat::verify(manual_bits[3u]);

   cat::array<cat::uint1, 1u> packed_source{0b0000'0101_u1};
   cat::bit_span packed_bits(packed_source, 0u, 4u);
   manual_bits.append_range(g_tests_alloc, packed_bits).verify();
   cat::verify(manual_bits.size() == 9u);
   cat::verify(manual_bits.popcount() == 5u);
   cat::verify(manual_bits[5u]);
   cat::verify(!manual_bits[6u]);
   manual_bits.free(g_tests_alloc);

   cat::raii::bitvec<> raii_bits{cat::allocator_dyn(g_tests_alloc)};
   raii_bits.append_range(source).verify();
   cat::verify(raii_bits.size() == 5u);
   cat::verify(raii_bits.popcount() == 3u);
   raii_bits.append_range(packed_bits).verify();
   cat::verify(raii_bits.size() == 9u);
   cat::verify(raii_bits.popcount() == 5u);
}

$test(bitvec_iterable_range_modifiers) {
   cat::array<bool, 4u> source{true, false, true, false};
   cat::raii::bitvec<> bits{cat::allocator_dyn(g_tests_alloc)};
   auto set_bits = cat::ref(source) | cat::filter([](bool value) -> bool {
                      return value;
                   });
   bits.append_range(set_bits).verify();
   cat::verify(bits.size() == 2u);
   cat::verify(bits.popcount() == 2u);

   bits.insert_range(1u, source).verify();
   cat::verify(bits.size() == 6u);
   cat::verify(bits.popcount() == 4u);

   auto clear_bits = cat::ref(source) | cat::filter([](bool value) -> bool {
                        return !value;
                     });
   bits.replace_with_range(1u, 5u, clear_bits).verify();
   cat::verify(bits.size() == 4u);
   cat::verify(bits[0u]);
   cat::verify(!bits[1u]);
   cat::verify(!bits[2u]);
   cat::verify(bits[3u]);
}

$test(bitvec_contiguous_range_modifiers) {
   cat::array<bool, 3u> source{true, false, true};
   cat::array<bool, 2u> insertion{false, true};
   cat::array<bool, 1u> replacement{false};
   cat::raii::bitvec<> bits{cat::allocator_dyn(g_tests_alloc)};

   bits.append_range(source).verify();
   bits.insert_range(1u, insertion).verify();
   bits.replace_with_range(2u, 4u, replacement).verify();

   cat::verify(bits.size() == 4u);
   cat::verify(bits[0u]);
   cat::verify(!bits[1u]);
   cat::verify(!bits[2u]);
   cat::verify(bits[3u]);
}

$test(bitvec_bitwise_predicates) {
   cat::raii::bitvec<> left{cat::allocator_dyn(g_tests_alloc)};
   cat::raii::bitvec<> right{cat::allocator_dyn(g_tests_alloc)};
   left.resize(130u).verify();
   right.resize(130u).verify();

   left[0u] = true;
   left[64u] = true;
   right[64u] = true;
   right[129u] = true;

   cat::verify(left.intersects(right));
   cat::verify(!left.disjoint(right));
   cat::verify(!left.is_subset_of(right));
   left[0u] = false;
   cat::verify(left.is_subset_of(right));

   cat::raii::bitvec<> and_bits = left & right;
   cat::verify(and_bits.popcount() == 1u);
   cat::verify(and_bits[64u]);

   cat::raii::bitvec<> or_bits = left | right;
   cat::verify(or_bits.popcount() == 2u);
   cat::verify(or_bits[64u]);
   cat::verify(or_bits[129u]);

   cat::raii::bitvec<> xor_bits = left ^ right;
   cat::verify(xor_bits.popcount() == 1u);
   cat::verify(xor_bits[129u]);

   cat::raii::bitvec<> not_bits = ~left;
   cat::verify(not_bits.popcount() == 129u);
   cat::verify((not_bits.data()[2u] & ~cat::uword(0b11u)) == 0u);
}

$test(bitvec_clear_and_reset) {
   cat::bitvec bits;
   $defer {
      bits.free(pager);
   };
   for (idx i = 0u; i < 100u; ++i) {
      bits.push_back(pager, true).verify();
   }

   // `.reset()` zeroes every bit and keeps the size, like `std::bitset`.
   bits.reset();
   cat::verify(bits.size() == 100u && bits.none());

   // `.clear()` removes every bit, like `std::vector<bool>`.
   idx const capacity = bits.capacity();
   bits.clear();
   cat::verify(bits.size() == 0u && bits.capacity() == capacity);
   bits.push_back(pager, true).verify();
   cat::verify(bits.size() == 1u && bits[0u]);

   cat::raii::bitvec<> raii_bits{cat::allocator_dyn(g_tests_alloc)};
   raii_bits.push_back(true).verify();
   raii_bits.reset();
   cat::verify(raii_bits.size() == 1u && !raii_bits[0u]);
   raii_bits.clear();
   cat::verify(raii_bits.size() == 0u);
}

$test(bitvec_allocation_failure) {
   cat::allocator_null null_alloc;
   cat::bitvec_big<> bits;
   cat::verify(!bits.push_back(null_alloc, true).has_value());
   cat::verify(!bits.reserve(null_alloc, 1u).has_value());
   cat::verify(bits.size() == 0u);

   allocator_failing allocator;
   auto pattern = [](idx i) -> bool {
      return i % 3u == 0u;
   };
   for (idx i; i < 200u; ++i) {
      bits.push_back(allocator, pattern(i)).verify();
   }

   // Pushing fits in the last word, until the bits must grow and fail.
   allocator.fail_after(0u);
   while (bits.push_back(allocator, pattern(bits.size())).has_value()) {
      cat::verify(bits.size() < 1'000u);
   }

   idx const size = bits.size();
   cat::verify(!bits.reserve(allocator, idx(bits.capacity() * 2u)).has_value());
   cat::verify(!bits.clone(allocator).has_value());
   allocator.never_fail();
   cat::verify(bits.size() == size);
   for (idx i; i < size; ++i) {
      cat::verify(bits[i] == pattern(i));
   }

   bits.free(allocator);
   cat::verify(allocator.live_allocations == 0u);

   {
      cat::raii::bitvec_big<allocator_failing> managed(allocator);
      for (idx i; i < 100u; ++i) {
         managed.push_back(pattern(i)).verify();
      }

      allocator.fail_after(0u);
      cat::verify(!managed.clone().has_value());
      allocator.never_fail();
      cat::verify(managed.size() == 100u && managed[99u] == pattern(99u));
      cat::raii::bitvec_big<allocator_failing> copy = managed.clone().verify();
      cat::verify(copy == managed && allocator.live_allocations == 2u);
   }

   // The destructors freed everything.
   cat::verify(allocator.live_allocations == 0u);
}

$test(bitvec_swap) {
   auto left = cat::raii::make_bitvec_filled(g_tests_alloc, 3u, true).verify();
   auto right =
      cat::raii::make_bitvec_filled(g_tests_alloc, 5u, false).verify();
   left.swap(right);
   cat::verify(left.size() == 5u);
   cat::verify(right.size() == 3u);

   static_assert(noexcept(left.swap(right)));
   static_assert(cat::is_nothrow_swappable<cat::bitvec_big<>>);
}

$test(bitvec_resize_uninit) {
   cat::bitvec bits;
   bits.resize_uninit(g_tests_alloc, 200u).verify();
   cat::verify(bits.size() == 200u);
   bits.resize_uninit(g_tests_alloc, 70u).verify();
   cat::verify((bits.data()[1u] >> 6u) == 0u);
   bits.free(g_tests_alloc);

   cat::bitvec grown;
   grown.resize(g_tests_alloc, 3u, true).verify();
   grown.resize(g_tests_alloc, 140u, true).verify();
   for (idx i; i < 140u; ++i) {
      cat::verify(grown[i]);
   }

   cat::verify((grown.data()[2u] >> 12u) == 0u);
   grown.resize(g_tests_alloc, 150u, false).verify();
   cat::verify(grown[139u] && !grown[140u] && !grown[149u]);
   grown.free(g_tests_alloc);

   cat::raii::bitvec<__typeof_unqual(g_tests_alloc)> managed(g_tests_alloc);
   managed.resize_uninit(65u).verify();
   cat::verify(managed.size() == 65u);
}
