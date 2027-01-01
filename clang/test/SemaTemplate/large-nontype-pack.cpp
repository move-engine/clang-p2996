// RUN: %clang_cc1 -std=c++20 -fsyntax-only -verify %s
// RUN: %clang_cc1 -std=c++20 -emit-pch -o %t %s
// RUN: %clang_cc1 -std=c++20 -include-pch %t -fsyntax-only -verify %s
// expected-no-diagnostics

#ifndef LARGE_NONTYPE_PACK
#define LARGE_NONTYPE_PACK

template <class T, T... Values> struct Sequence {
  static constexpr unsigned count = sizeof...(Values);
  static constexpr T data[sizeof...(Values)] = {Values...};

  template <T... Other> struct Zip {
    static constexpr T sums[] = {(Values + Other)...};
  };
};

template <unsigned N> using Range = __make_integer_seq<Sequence, unsigned, N>;
using Large = Range<32768>;
static_assert(Large::count == 32768);
static_assert(Large::data[0] == 0 && Large::data[32767] == 32767);

template <class> struct Check;
template <unsigned... I> struct Check<Sequence<unsigned, I...>> {
  static_assert(Large::Zip<I...>::sums[32767] == 65534);
};
#endif

// Expand a previously substituted pack, including after deserialization.
static_assert(sizeof(Check<Large>) > 0);
static_assert(Range<65537>::count == 65537);
