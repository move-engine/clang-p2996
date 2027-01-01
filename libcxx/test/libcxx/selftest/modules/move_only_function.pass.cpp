//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20
// UNSUPPORTED: clang-modules-build, gcc
// XFAIL: has-no-cxx-module-support
// MODULE_DEPENDENCIES: std

#include <cassert>
#include <version>

import std;

int main(int, char**) {
#if _LIBCPP_HAS_EXPERIMENTAL_MOVE_ONLY_FUNCTION
  static_assert(__cpp_lib_move_only_function == 202110L);
  std::move_only_function<int(int) const noexcept> f(
      [p = std::make_unique<int>(41)](int n) noexcept { return *p + n; });
  const auto g = std::move(f);
  assert(g(1) == 42);
#else
#  ifdef __cpp_lib_move_only_function
#    error "move_only_function must not be advertised without experimental library support"
#  endif
  std::function<int()> f([] { return 42; });
  assert(f() == 42);
#endif
  return 0;
}
