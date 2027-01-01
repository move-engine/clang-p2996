// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection-latest -fexpansion-statements -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection-latest -fexpansion-statements -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use.cpp

//--- M.cppm
export module M;

export template <int N>
struct SmallArray {
  int data[N];
  constexpr int *begin() { return data; }
  constexpr const int *begin() const { return data; }
  constexpr int *end() { return data + N; }
  constexpr const int *end() const { return data + N; }
};

export template <int... Vs>
constexpr int sum_array() {
  int acc = 0;
  template for (constexpr int v : SmallArray<sizeof...(Vs)>{Vs...}) {
    acc += v;
  }
  return acc;
}

//--- use.cpp
// expected-no-diagnostics
import M;

static_assert(sum_array<2, 5, 11>() == 18);
