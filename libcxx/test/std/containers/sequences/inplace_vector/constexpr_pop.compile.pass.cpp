//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26, c++experimental

#include <concepts>
#include <inplace_vector>
#include <optional>
#include <utility>

constexpr bool test() {
  std::inplace_vector<int, 2> v;
  auto first = v.try_emplace_back(2);
  static_assert(std::same_as<decltype(first), std::optional<int&>>);
  if (!first || &*first != &v.back())
    return false;
  v.emplace_back(3);
  if (v.try_emplace_back(5))
    return false;
  v.pop_back();
  if (v.size() != 1 || &v.front() != &*first || *first != 2)
    return false;
  auto second = v.try_emplace_back(7);
  if (!second || &*second != &v.back() || *second != 7)
    return false;
  auto copy = v;
  auto moved = std::move(v);
  return copy.size() == 2 && moved.size() == 2 && copy[0] == 2 && copy[1] == 7 && moved[0] == 2 && moved[1] == 7;
}

static_assert(test());

constexpr bool test_bulk() {
  std::inplace_vector<int, 5> v{3, 4};
  v.resize(3);
  if (v.back() != 0)
    return false;
  v.resize(4, 9);
  const int more[] = {11};
  v.append_range(more);
  return v.size() == 5 && v[0] == 3 && v[2] == 0 && v[3] == 9 && v[4] == 11;
}

static_assert(test_bulk());
