// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -fmodule-file=M=%t/M.pcm -fsyntax-only \
// RUN:   -verify %t/use.cpp

// Verify that explicitly dependent calls retain their wrapped expression and
// template depth when a named module is serialized and imported.

//--- M.cppm
export module M;

export namespace exported {

struct Context {
  [[clang::instantiation_dependent]] static consteval int current() {
    return 42;
  }
};

consteval int zero_depth() {
  return Context::current();
}

inline constexpr int zero_depth_value = zero_depth();

template <class T>
consteval int one_depth() {
  return Context::current();
}

template <class T>
struct Outer {
  template <class U>
  static consteval int two_depth() {
    return Context::current();
  }
};

} // namespace exported

//--- use.cpp
// expected-no-diagnostics
import M;

static_assert(exported::zero_depth() == 42);
static_assert(exported::zero_depth_value == 42);
static_assert(exported::one_depth<int>() == 42);
static_assert(exported::Outer<int>::two_depth<double>() == 42);
