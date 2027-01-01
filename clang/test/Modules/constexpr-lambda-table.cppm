// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-reduced-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify

//--- M.cppm
export module M;
export template<class T> struct Dispatch {
  struct Table { int (*call)(T); int (*twice)(T); };
  template<class F> static constexpr Table table = {
      [](T x) { return F{}(x); }, [](T x) { return F{}(x) * 2; }};
  template<class F> static constexpr bool usable = [] { return sizeof(F) > 0; }();
};
export struct AddOne { constexpr int operator()(int x) const { return x + 1; } };
static_assert(Dispatch<int>::table<AddOne>.call(3) == 4);

//--- use.cpp
// expected-no-diagnostics
import M;
struct SubOne { constexpr int operator()(int x) const { return x - 1; } };
static_assert(Dispatch<int>::usable<SubOne>);
static_assert(Dispatch<int>::table<SubOne>.call(3) == 2);
static_assert(Dispatch<int>::table<AddOne>.twice(3) == 8);
