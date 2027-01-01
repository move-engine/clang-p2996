// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection-latest -fexpansion-statements -emit-module-interface %t/Exp.cppm -o %t/Exp.pcm
// RUN: %clang_cc1 -std=c++26 -freflection-latest -fexpansion-statements -fmodule-file=Exp=%t/Exp.pcm -fsyntax-only -verify %t/use.cpp

//--- Exp.cppm
export module Exp;

export template <typename T>
constexpr int sum_members() {
  int total = 0;
  template for (constexpr auto v : T::Values) {
    total += v;
  }
  return total;
}

export template <int... Ns>
constexpr int sum_pack() {
  int total = 0;
  template for (constexpr int n : {Ns...}) {
    total += n;
  }
  return total;
}

//--- use.cpp
// expected-no-diagnostics
import Exp;

struct S {
  static constexpr int Values[3] = {2, 5, 7};
};

static_assert(sum_members<S>() == 14);
static_assert(sum_pack<1, 2, 3, 4>() == 10);
static_assert(sum_pack<>() == 0);
