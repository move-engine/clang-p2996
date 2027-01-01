//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20
// UNSUPPORTED: libcpp-has-no-experimental-move-only-function

#include <cassert>
#include <functional>
#include <initializer_list>
#include <memory>
#include <utility>

#include "count_new.h"
#include "test_macros.h"

struct Immovable {
  int& destructions;
  int value;

  Immovable(int& count, int n) : destructions(count), value(n) {}
  Immovable(std::initializer_list<int>& values, int& count) : Immovable(count, *values.begin()) {}
  Immovable(Immovable&&) = delete;
  ~Immovable() { ++destructions; }
  const int& operator()() const noexcept { return value; }
};

struct CountDelete {
  int& destructions;
  void operator()(int* p) const noexcept {
    ++destructions;
    delete p;
  }
};

struct Operands {
  int value;
};

void test_move_and_swap() {
  using Fn = std::move_only_function<const int&() const noexcept>;
  int destructions = 0;
  const int result = 41;
  Fn a([&result]() noexcept -> const int& { return result; });
  LIBCPP_ASSERT(globalMemCounter.checkNewCalledEq(0));
  Fn b(std::in_place_type<Immovable>, {42}, destructions);
  const int* address = &b();
  a.swap(b);
  assert(a() == 42 && &a() == address && &b() == &result);

  Fn c(std::move(a));
  b = std::move(c);
  assert(&b() == address && destructions == 0);
  b = nullptr;
  assert(nullptr == b && destructions == 1);
  LIBCPP_ASSERT(globalMemCounter.checkOutstandingNewEq(0));

  b = Fn(std::in_place_type<Immovable>, destructions, 43);
  assert(b() == 43);
  b = [&result]() noexcept -> const int& { return result; };
  assert(b() == 41 && destructions == 2);
}

void test_unique_capture() {
  int destructions = 0;
  {
    std::unique_ptr<int, CountDelete> p(new int(33), CountDelete{destructions});
    std::move_only_function<int(Operands) const> f([p = std::move(p)](Operands op) { return *p + op.value; });
    assert(!p);
    const auto g = std::move(f);
    assert(g(Operands{9}) == 42 && destructions == 0);
  }
  assert(destructions == 1);
}

void test_signature_conversion() {
  std::move_only_function<int(int) && noexcept> f([](int n) noexcept { return n + 1; });
  std::move_only_function<long(short) &&> g(std::move(f));
  assert(std::move(g)(41) == 42);

  std::move_only_function<int(int)> empty;
  std::move_only_function<void(short)> discard(std::move(empty));
  assert(!discard);
  int result = 0;
  discard = std::move_only_function<int(int)>([&result](int x) { return result = x; });
  discard(43);
  assert(result == 43);
}

void test_invocation() {
  struct Target {
    int value;
    int call() const { return value; }
  } target{42};
  int Target::* member = nullptr;
  std::move_only_function<int&(Target&)> data(member);
  assert(!data);
  data = &Target::value;
  assert(&data(target) == &target.value);
  int (Target::*method)() const = nullptr;
  std::move_only_function<int(const Target&)> function(method);
  assert(!function);
  function = &Target::call;
  assert(function(target) == 42);

  int (*ptr)() = nullptr;
  std::move_only_function<int()> free_function(ptr);
  assert(!free_function);

  struct Argument {
    Argument()           = default;
    Argument(Argument&&) = delete;
  };
  std::move_only_function<int(Argument) noexcept> consume([](Argument&&) noexcept { return 42; });
  assert(consume(Argument{}) == 42);
}

int main(int, char**) {
  test_move_and_swap();
  test_unique_capture();
  test_signature_conversion();
  test_invocation();
  return 0;
}
