//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26, c++experimental
// Clang 21 attempts to read the inactive union array element in a trivial copy/move.
// XFAIL: clang-21

#include <inplace_vector>
#include <utility>

constexpr bool test() {
  std::inplace_vector<int, 2> v{4, 9};
  v.pop_back();
  auto copy = v;
  auto moved = std::move(v);
  return copy.size() == 1 && moved.size() == 1 && copy.front() == 4 && moved.front() == 4;
}

static_assert(test());
