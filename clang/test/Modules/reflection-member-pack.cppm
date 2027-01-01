// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-reduced-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify

//--- M.cppm
export module M;
export template<class... Ts> class Interface {
  consteval { static_assert(sizeof...(Ts) < 4); }
public:
  static consteval auto at(unsigned index) {
    constexpr decltype(^^int) types[] = {^^Ts..., ^^void};
    return types[index];
  }
};
static_assert(Interface<char>::at(0) == ^^char);

//--- use.cpp
// expected-no-diagnostics
import M;
static_assert(Interface<>::at(0) == ^^void);
static_assert(Interface<int, double, int>::at(0) == ^^int);
static_assert(Interface<int, double, int>::at(1) == ^^double);
static_assert(Interface<int, double, int>::at(2) == ^^int);
static_assert(Interface<int, double, int>::at(3) == ^^void);
