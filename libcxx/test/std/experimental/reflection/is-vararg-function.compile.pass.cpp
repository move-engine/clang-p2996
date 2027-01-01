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

using std::meta::is_vararg_function;
using Signature = void(int, ...);
Signature declared_by_type;
struct Compute {
  int value;
  static void fixed(int);
  static void variadic(int, ...);
  void member(...) const;
};
template <class... Args> void pack(Args...);

static_assert(is_vararg_function(^^declared_by_type));
static_assert(is_vararg_function(^^Signature));
static_assert(is_vararg_function(^^Compute::variadic));
static_assert(is_vararg_function(^^Compute::member));
static_assert(is_vararg_function(type_of(^^Compute::member)));
static_assert(!is_vararg_function(^^Compute::fixed));
static_assert(!is_vararg_function(type_of(^^Compute::fixed)));
static_assert(!is_vararg_function(^^pack));
static_assert(!is_vararg_function(^^pack<int>));
static_assert(!is_vararg_function(^^Signature*));
static_assert(!is_vararg_function(^^Compute::value));
static_assert(!is_vararg_function(^^int));
static_assert(!is_vararg_function(^^::));
static_assert(!is_vararg_function(std::meta::info{}));
