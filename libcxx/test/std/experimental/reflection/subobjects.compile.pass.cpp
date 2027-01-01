//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03 || c++11 || c++14 || c++17 || c++20 || c++23
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest

#include <meta>

using namespace std::meta;
struct A {};
struct B {};
struct Derived : A, private B {
  int first;
  static int shared;
  void method();
private:
  int second;
};
union Choice { int i; float f; };
struct Managed { Managed(); ~Managed(); };
using Alias = Derived;
constexpr auto all = access_context::unchecked();
constexpr auto outside = access_context::unprivileged();
static_assert(subobjects_of(^^A, all).empty());
static_assert(subobjects_of(^^Alias, all).size() == 4);
static_assert(subobjects_of(^^Derived, all)[0] == bases_of(^^Derived, all)[0]);
static_assert(subobjects_of(^^Derived, all)[1] == bases_of(^^Derived, all)[1]);
static_assert(subobjects_of(^^Derived, all)[2] == ^^Derived::first);
static_assert(identifier_of(subobjects_of(^^Derived, all)[3]) == "second");
static_assert(subobjects_of(^^Derived, outside).size() == 2);
static_assert(subobjects_of(^^Derived, outside)[1] == ^^Derived::first);
static_assert(subobjects_of(^^Choice, all).size() == 2);
static_assert(subobjects_of(^^Choice, all)[1] == ^^Choice::f);
static_assert(is_implicit_lifetime_type(^^A));
static_assert(is_implicit_lifetime_type(^^int));
static_assert(!is_implicit_lifetime_type(^^Managed));
