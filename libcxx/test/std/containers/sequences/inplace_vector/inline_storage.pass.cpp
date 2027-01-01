//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26, c++experimental
// UNSUPPORTED: no-exceptions

#include <cassert>
#include <concepts>
#include <inplace_vector>
#include <iterator>
#include <new>
#include <optional>
#include <ranges>
#include <sstream>
#include <type_traits>
#include <utility>

#include "count_new.h"

struct Reject {};

struct alignas(64) Immovable {
  int& destroyed;
  int value;
  explicit Immovable(int& count, int n) : destroyed(count), value(n) {
    if (n < 0)
      throw Reject{};
  }
  Immovable(const Immovable&) = delete;
  ~Immovable() { ++destroyed; }
};

struct TrivialCopy {
  int value;
  explicit TrivialCopy(int n) : value(n) {}
};

int main(int, char**) {
  using Vector = std::inplace_vector<Immovable, 2>;
  using Zero = std::inplace_vector<Immovable, 0>;
  static_assert(Vector::capacity() == 2 && Zero::capacity() == 0);
  static_assert(std::contiguous_iterator<Vector::iterator> && std::contiguous_iterator<Vector::const_iterator>);
  static_assert(std::same_as<decltype(std::declval<Vector&>().try_emplace_back(std::declval<int&>(), 1)),
                             std::optional<Immovable&>>);
  static_assert(std::same_as<decltype(std::declval<Zero&>().try_emplace_back(std::declval<int&>(), 1)),
                             std::optional<Immovable&>>);
  static_assert(alignof(Vector) >= alignof(Immovable));
  int destroyed = 0;
  {
    DisableAllocationGuard no_storage_allocation;
    Zero zero;
    assert(!zero.try_emplace_back(destroyed, -1) && zero.empty());
    try {
      zero.emplace_back(destroyed, -1);
      assert(false);
    } catch (const std::bad_alloc&) {}
    Vector v;
    const auto first = v.try_emplace_back(destroyed, 42);
    assert(first && &*first == &v.back());
    auto* address = &*first;
    try {
      (void)v.try_emplace_back(destroyed, -1);
      assert(false);
    } catch (const Reject&) {}
    assert(v.size() == 1 && &v.back() == address && v.back().value == 42 && destroyed == 0);
    const auto second = v.try_emplace_back(destroyed, 43);
    assert(second && &*second == &v.back());
    assert(v.end() - v.begin() == 2 && &*v.begin() == address);
    assert(!v.try_emplace_back(destroyed, -1));
    try {
      v.emplace_back(destroyed, -1);
      assert(false);
    } catch (const std::bad_alloc&) {}
    assert(v.size() == 2 && &v.front() == address && v[0].value == 42 && v[1].value == 43);
    v.pop_back();
    assert(v.size() == 1 && destroyed == 1);
    auto reused = v.try_emplace_back(destroyed, 44);
    assert(reused && &*reused == address + 1 && v.back().value == 44);
    v.clear();
    assert(v.empty() && destroyed == 3);
    assert(&v.emplace_back(destroyed, 45) == address);
  }
  assert(destroyed == 4);

  // Trivial copies must still start the corresponding array and element lifetimes.
  using Copied = std::inplace_vector<TrivialCopy, 3>;
  static_assert(std::is_trivially_copy_constructible_v<Copied>);
  static_assert(std::is_trivially_move_constructible_v<Copied>);
  Copied source;
  source.emplace_back(5);
  source.emplace_back(6);
  source.pop_back();
  Copied copy = source;
  Copied moved = std::move(source);
  copy.emplace_back(7);
  moved.emplace_back(8);
  assert(copy.size() == 2 && copy[0].value == 5 && copy[1].value == 7);
  assert(moved.size() == 2 && moved[0].value == 5 && moved[1].value == 8);

  std::inplace_vector<int, 3> range_dest{9};
  std::istringstream too_many("1 2 3");
  try {
    range_dest.append_range(std::ranges::istream_view<int>(too_many));
    assert(false);
  } catch (const std::bad_alloc&) {}
  assert(range_dest.size() == 1 && range_dest.back() == 9);
  std::istringstream fits("10 11");
  range_dest.append_range(std::ranges::istream_view<int>(fits));
  assert((range_dest == std::inplace_vector<int, 3>{9, 10, 11}));
  return 0;
}
