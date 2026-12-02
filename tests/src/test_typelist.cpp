#include <cat/type_list>

#include "../unit_tests.hpp"

$test(typelist) {
   using types = cat::type_list<int, char>;
   using type_0 = types::get<0>;
   using type_1 = types::get<1>;

   static_assert(cat::is_same<type_0, int>);
   static_assert(cat::is_same<type_1, char>);

   static_assert(types::has_type<int>);
   static_assert(types::has_type<type_0>);
   static_assert(types::has_type<char>);
   static_assert(!types::has_type<bool>);

   static_assert(types::count_type<int> == 1);
   static_assert(!(types::count_type<int> == 2));
   static_assert(types::count_type<char> == 1);
   static_assert(types::count_type<bool> == 0);

   static_assert(types::is_unique<int>);
   static_assert(types::is_unique<char>);
   static_assert(!types::is_unique<bool>);

   using types2 = cat::type_list<int, int, char>;
   static_assert(types::is_unique_list);
   static_assert(!types2::is_unique_list);
   static_assert(cat::type_list<>::is_unique_list);
   static_assert(!cat::type_list<int, char, int>::is_unique_list);
   static_assert(cat::type_list<int, int const, int&>::is_unique_list);
   static_assert(types2::count_type<int> == 2);

   using concat_types = types::concat_types<types2>;
   static_assert(
      cat::is_same<concat_types, cat::type_list<int, char, int, int, char>>
   );

   using merge_types = types::merge<float, double>;
   static_assert(
      cat::is_same<merge_types, cat::type_list<int, char, float, double>>
   );

   using fill_types = cat::type_list_filled<int, 3u>;
   static_assert(cat::is_same<fill_types, cat::type_list<int, int, int>>);

   // Reference-aware list-level predicates.
   using all_refs = cat::type_list<int&, char const&, double&&>;
   using no_refs = cat::type_list<int, char, double>;
   using mixed = cat::type_list<int, char&, double>;
   using empty = cat::type_list<>;

   static_assert(all_refs::is_all_references);
   static_assert(all_refs::is_any_reference);

   static_assert(!no_refs::is_all_references);
   static_assert(!no_refs::is_any_reference);

   static_assert(!mixed::is_all_references);
   static_assert(mixed::is_any_reference);

   // The empty list is vacuously all-references and trivially has no
   // reference element.
   static_assert(empty::is_all_references);
   static_assert(!empty::is_any_reference);
}
