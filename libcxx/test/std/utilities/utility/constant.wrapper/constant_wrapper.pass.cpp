//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26

#include <cassert>
#include <type_traits>
#include <utility>

constexpr int square(int n) noexcept { return n * n; }

static_assert(std::is_same_v<decltype(std::cw<2> + std::cw<3>), std::constant_wrapper<5>>);
static_assert(std::is_same_v<decltype(std::cw<&square>(std::cw<3>)), std::constant_wrapper<9>>);
static_assert(std::is_same_v<decltype(std::cw<&square>(3)), int>);
static_assert(noexcept(std::cw<&square>(3)));

int main(int argc, char**) {
  assert(std::cw<&square>(argc) == argc * argc);
  return 0;
}
