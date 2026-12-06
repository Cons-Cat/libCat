#include <cat/array>
#include <cat/demangle>

#include "../unit_tests.hpp"

namespace {

struct demangle_case {
   cat::str_view mangled;
   cat::str_view expected;
};

void
verify_cases(cat::span<demangle_case const> cases) {
   for (demangle_case const& current : cases) {
      cat::maybe<cat::demangled_name> const result =
         cat::demangle(g_tests_alloc, current.mangled);
      cat::verify(result.has_value());
      cat::verify(current.expected == result.value());
   }
}

}  // namespace

$test(demangle_names_and_types) {
   constexpr cat::array cases{
      demangle_case{
                    .mangled = "_Z11print_traceRN3cat14allocator_pageE",
                    .expected = "print_trace(cat::allocator_page&)",
                    },
      demangle_case{
                    .mangled = "_ZN3foo3barERKN3cat14allocator_pageE",
                    .expected = "foo::bar(cat::allocator_page const&)",
                    },
      demangle_case{
                    .mangled = "_Z3fooPKViOif",
                    .expected = "foo(int volatile const*, int&&, float)",
                    },
      demangle_case{
                    .mangled = "_Z3fooijlmcahstfdbPv",
                    .expected =
            "foo(int, unsigned int, long, unsigned long, char, signed char, "
            "unsigned char, short, unsigned short, float, double, bool, void*)", },
   };
   verify_cases(cases);
}

$test(demangle_substitutions_and_templates) {
   constexpr cat::array cases{
      demangle_case{
                    .mangled = "_ZN3foo3BoxIiE3setERKS1_",
                    .expected = "foo::Box<int>::set(foo::Box<int> const&)",
                    },
      demangle_case{
                    .mangled = "_ZN3foo3barEN3cat4spanIiEE",
                    .expected = "foo::bar(cat::span<int>)",
                    },
      demangle_case{
                    .mangled = "_ZN3foo3bazIN3cat4spanIiEEEEvT_",
                    .expected = "void foo::baz<cat::span<int> >(cat::span<int>)",
                    },
      demangle_case{
                    .mangled = "_Z3fooIiEvT_", .expected = "void foo<int>(int)"
      },
      demangle_case{.mangled = "_Z3fooILi42EEvv", .expected = "void foo<42>()"},
      demangle_case{.mangled = "_ZN1a1bEPiS0_", .expected = "a::b(int*, int*)"},
      demangle_case{.mangled = "_Z3fooPiS_", .expected = "foo(int*, int*)"},
      demangle_case{
                    .mangled = "_Z3fooIiEvT_S0_", .expected = "void foo<int>(int, int)"
      },
      demangle_case{
                    .mangled = "_ZN1aIiE1bIcEEvT_",
                    .expected = "void a<int>::b<char>(char)"
      },
      demangle_case{
                    .mangled = "_Z3fooIRiEvOT_", .expected = "void foo<int&>(int&)"
      },
      demangle_case{
                    .mangled = "_Z3fooIOiEvRT_", .expected = "void foo<int&&>(int&)"
      },
      demangle_case{
                    .mangled = "_Z3fooIOiEvOT_", .expected = "void foo<int&&>(int&&)"
      },
      demangle_case{
                    .mangled = "_ZSt9terminatev", .expected = "std::terminate()"
      },
      demangle_case{
                    .mangled = "_ZN3foo3BoxIN1a1bEEC2Ev",
                    .expected = "foo::Box<a::b>::Box()",
                    },
      demangle_case{
                    .mangled = "_Z3fooIiEvPiS0_",
                    .expected = "void foo<int>(int*, int*)",
                    },
   };
   verify_cases(cases);
}

// The expected names are those that `llvm-cxxfilt` prints.
$test(demangle_class_template_arguments) {
   constexpr cat::array cases{
      demangle_case{
                    .mangled = "_Z3fooIXtl1AEEEvv", .expected = "void foo<A{}>()"
      },
      demangle_case{
                    .mangled = "_Z3fooIXtl1ALi1ELb0EEEEvv",
                    .expected = "void foo<A{1, false}>()",
                    },
      demangle_case{
                    .mangled = "_Z3fooIXtl1AtlNS_1BEEEEEvv",
                    .expected = "void foo<A{foo::B{}}>()",
                    },
      demangle_case{
                    .mangled = "_Z3fooIXtl1AilEilLin1EEEEEvv",
                    .expected = "void foo<A{{}, {-1}}>()",
                    },
      demangle_case{
                    .mangled = "_Z3fooIL1E1EEvv", .expected = "void foo<(E)1>()"
      },
      demangle_case{
                    .mangled = "_Z3fooILm64ELj1ELc65EEvv",
                    .expected = "void foo<64ul, 1u, (char)65>()",
                    },
      demangle_case{
                    .mangled = "_Z3fooIJicEEvv", .expected = "void foo<int, char>()"
      },
      demangle_case{.mangled = "_Z3fooIiJEEvv", .expected = "void foo<int>()"},
      demangle_case{
                    .mangled = "_Z3fooPFvvES0_S_",
                    .expected = "foo(void (*)(), void (*)(), void ())",
                    },
      demangle_case{
                    .mangled = "_Z3fooRFvicE",
                    .expected = "foo(void (&)(int, char))",
                    },
      demangle_case{
                    .mangled = "_Z17run_test_prologueN3cat14basic_str_spanIKcXtlNS_9str_"
                    "flagsEEEEEPFvvE", .expected = "run_test_prologue(cat::basic_str_span<char const, "
                     "cat::str_flags{}>, void (*)())", },
   };
   verify_cases(cases);
}

$test(demangle_special_names) {
   constexpr cat::array cases{
      demangle_case{
                    .mangled = "_ZN3foo3BoxIiEC1Ev",
                    .expected = "foo::Box<int>::Box()",
                    },
      demangle_case{
                    .mangled = "_ZN3foo3BoxIiED1Ev",
                    .expected = "foo::Box<int>::~Box()",
                    },
      demangle_case{.mangled = "_Zplii", .expected = "operator+(int, int)"},
      demangle_case{
                    .mangled = "_ZNK3foo3BoxIiE3getEv",
                    .expected = "foo::Box<int>::get() const",
                    },
      demangle_case{
                    .mangled = "_ZlsRN3foo6streamEPKc",
                    .expected = "operator<<(foo::stream&, char const*)",
                    },
   };
   verify_cases(cases);
}

$test(demangle_malformed_and_unsupported) {
   constexpr cat::array<cat::str_view, 10u> names{
      "main",
      "_start",
      "_Z",
      "_Z3fo",
      "_Z3fooX",
      "_Z3fooS9_",
      "_Z3fooILd3ff0000000000000EEvv",
      "_Z3fooIXtl1AEEvv",
      "_Z3fooIXadL_Z3barvEEEvv",
      "_Z3fooIFvvEEPT_v",
   };

   for (cat::str_view const name : names) {
      cat::verify(cat::demangle(g_tests_alloc, name).is_empty());
   }
}

// Nesting is bounded, so a hostile name cannot overflow the stack.
$test(demangle_deep_nesting) {
   constexpr cat::idx depth = 100'000u;
   cat::span name = g_tests_alloc.alloc_multi<char>(depth + 7u).verify();
   $defer {
      g_tests_alloc.free(name);
   };

   cat::str_view const prefix = "_Z3foo";

   for (cat::idx index = 0u; index < prefix.size(); ++index) {
      name[index] = prefix[index];
   }

   for (cat::idx index = prefix.size(); index < name.size() - 1u; ++index) {
      name[index] = 'P';
   }

   name[cat::idx(name.size() - 1u)] = 'i';
   cat::verify(
      cat::demangle(g_tests_alloc, cat::str_view(name.data(), name.size()))
         .is_empty()
   );

   // Nesting that real names reach is unaffected.
   cat::str_view const expected = "foo(int********************************)";
   cat::verify(
      expected
      == cat::demangle(g_tests_alloc, "_Z3fooPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPPi")
            .value()
   );
}
