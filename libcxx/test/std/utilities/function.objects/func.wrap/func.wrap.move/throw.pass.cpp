//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20
// UNSUPPORTED: libcpp-has-no-experimental-move-only-function, no-exceptions

#include <cassert>
#include <functional>
#include <type_traits>
#include <utility>

#include "count_new.h"
#include "test_macros.h"

struct Error {
  int code;
};

struct Target {
  int& destructions;
  char padding[64] = {};

  explicit Target(int& count, bool fail = false) : destructions(count) {
    if (fail)
      throw Error{42};
  }
  Target(Target&& other) : destructions(other.destructions) { throw Error{41}; }
  ~Target() { ++destructions; }
  int operator()() const noexcept { return padding[0]; }
};

struct SmallTarget {
  SmallTarget() { throw Error{43}; }
  void operator()() const noexcept {}
};

int main(int, char**) {
  using Fn = std::move_only_function<int() noexcept>;
  static_assert(!std::is_nothrow_constructible_v<Fn, Target>);
  static_assert(!std::is_nothrow_constructible_v<Fn, std::in_place_type_t<Target>, int&, bool>);
  int destructions = 0;
  {
    Target target(destructions);
    const int outstanding = globalMemCounter.outstanding_new;
    try {
      Fn f(std::move(target));
      assert(false);
    } catch (const Error& error) {
      assert(error.code == 41);
    }
    assert(destructions == 0);
    assert(globalMemCounter.checkOutstandingNewEq(outstanding));

    try {
      Fn f(std::in_place_type<Target>, destructions, true);
      assert(false);
    } catch (const Error& error) {
      assert(error.code == 42);
    }
    assert(destructions == 0);
    assert(globalMemCounter.checkOutstandingNewEq(outstanding));

    Fn f([]() noexcept { return 17; });
    try {
      f = std::move(target);
      assert(false);
    } catch (const Error& error) {
      assert(error.code == 41);
    }
    assert(f() == 17 && destructions == 0);
    assert(globalMemCounter.checkOutstandingNewEq(outstanding));
  }
  assert(destructions == 1);

  const int outstanding = globalMemCounter.outstanding_new;
  try {
    std::move_only_function<void() noexcept> f(std::in_place_type<SmallTarget>);
    assert(false);
  } catch (const Error& error) {
    assert(error.code == 43);
  }
  assert(globalMemCounter.checkOutstandingNewEq(outstanding));
  return 0;
}
