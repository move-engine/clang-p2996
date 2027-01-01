//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20

#include <cassert>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <string>
#include <tuple>
#include <vector>

constexpr bool test_constexpr() {
  int arr[] = {10, 20, 30};
  auto ev = arr | std::views::enumerate;
  static_assert(std::ranges::random_access_range<decltype(ev)>);
  static_assert(std::ranges::common_range<decltype(ev)>);
  static_assert(std::ranges::sized_range<decltype(ev)>);
  static_assert(std::ranges::borrowed_range<decltype(ev)>);

  assert(ev.size() == 3);
  std::ptrdiff_t expected_idx = 0;
  for (auto [idx, val] : ev) {
    assert(idx == expected_idx);
    assert(val == (expected_idx + 1) * 10);
    val += 1;
    ++expected_idx;
  }
  assert(arr[0] == 11 && arr[1] == 21 && arr[2] == 31);

  auto it = ev.begin();
  assert(it.index() == 0);
  auto [i2, v2] = it[2];
  assert(i2 == 2 && v2 == 31);
  auto it2 = it + 2;
  assert(it2 - it == 2);
  assert(it < it2);
  --it2;
  assert(it2.index() == 1);

  // Filter view produces non-common/non-sized view -> sentinel path
  auto fv = arr | std::views::filter([](int x) { return x != 21; }) | std::views::enumerate;
  static_assert(!std::ranges::sized_range<decltype(fv)>);
  std::ptrdiff_t sum_idx = 0;
  int sum_val = 0;
  for (const auto& [idx, val] : fv) {
    sum_idx += idx;
    sum_val += val;
  }
  assert(sum_idx == 1); // 0 + 1
  assert(sum_val == 42); // 11 + 31

  return true;
}

int main(int, char**) {
  static_assert(test_constexpr());
  assert(test_constexpr());

  std::vector<std::string> names = {"a", "bb", "ccc"};
  std::ptrdiff_t count = 0;
  for (auto [idx, name] : std::views::enumerate(names)) {
    assert(static_cast<std::size_t>(idx) + 1 == name.size());
    ++count;
  }
  assert(count == 3);

  const auto& cnames = names;
  for (const auto& [idx, name] : cnames | std::views::enumerate) {
    assert(static_cast<std::size_t>(idx) + 1 == name.size());
  }

  // iter_move check
  auto ev = names | std::views::enumerate;
  auto [mi, mv] = std::ranges::iter_move(ev.begin());
  assert(mi == 0 && mv == "a");

  return 0;
}
