//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26
// UNSUPPORTED: clang-modules-build, gcc
// XFAIL: has-no-cxx-module-support

// MODULE_DEPENDENCIES: std

import std;

struct Total {
  int value = 0;

  Total() = default;
  Total(const Total&) = delete;

  int add(int n) noexcept { return value += n; }
  int operator()() const noexcept { return value; }
};

int main(int, char**) {
  Total total;
  std::optional<std::function_ref<int(int) noexcept>> add;
  if (add)
    return 1;

  add.emplace(std::cw<&Total::add>, total);
  const std::function_ref<int() const noexcept> read = total;
  static_assert(noexcept((*add)(3)));
  static_assert(noexcept(read()));
  static_assert(std::is_same_v<decltype(std::cw<3> + std::cw<4>), std::constant_wrapper<7>>);
  return (*add)(3) == 3 && (*add)(4) == 7 && read() == 7 ? 0 : 2;
}
