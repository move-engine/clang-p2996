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
#include <type_traits>
#include <utility>

struct Qualified {
  int operator()() & noexcept { return 1; }
  int operator()() && noexcept { return 2; }
  int operator()() const& noexcept { return 3; }
  int operator()() const&& noexcept { return 4; }
};

struct LvalueOnly {
  void operator()() & noexcept;
};

struct RvalueOnly {
  void operator()() && noexcept;
};

struct ThrowingRvalue {
  void operator()() & noexcept;
  void operator()() &&;
};

struct ThrowingConversion {
  operator int() const;
};

using std::move_only_function;

static_assert(!std::is_constructible_v<move_only_function<void()>, LvalueOnly>);
static_assert(!std::is_constructible_v<move_only_function<void()>, RvalueOnly>);
static_assert(std::is_constructible_v<move_only_function<void() & noexcept>, LvalueOnly>);
static_assert(std::is_constructible_v<move_only_function<void() && noexcept>, RvalueOnly>);
static_assert(!std::is_constructible_v<move_only_function<void() const>, LvalueOnly>);
static_assert(!std::is_constructible_v<move_only_function<void() noexcept>, ThrowingRvalue>);
static_assert(!std::is_constructible_v<move_only_function<int() noexcept>,
                                       decltype([]() noexcept { return ThrowingConversion{}; })>);
static_assert(!std::is_constructible_v<move_only_function<void() const>, decltype([n = 0]() mutable { return ++n; })>);
static_assert(!std::is_invocable_v<const move_only_function<void()>&>);
static_assert(!std::is_invocable_v<move_only_function<void() &>&&>);
static_assert(!std::is_invocable_v<move_only_function<void() &&>&>);

template <bool Noex>
void test_qualifiers() {
  using F = move_only_function<int() noexcept(Noex)>;
  static_assert(std::is_same_v<typename F::result_type, int>);
  static_assert(!std::is_copy_constructible_v<F>);
  static_assert(!std::is_copy_assignable_v<F>);
  static_assert(std::is_nothrow_move_constructible_v<F>);
  static_assert(std::is_nothrow_move_assignable_v<F>);
  static_assert(noexcept(std::declval<F&>()()) == Noex);

  F f(Qualified{});
  move_only_function<int() & noexcept(Noex)> l(Qualified{});
  move_only_function<int() && noexcept(Noex)> r(Qualified{});
  const move_only_function<int() const noexcept(Noex)> c(Qualified{});
  const move_only_function<int() const& noexcept(Noex)> cl(Qualified{});
  const move_only_function<int() const&& noexcept(Noex)> cr(Qualified{});
  assert(f() == 1 && std::move(f)() == 1);
  assert(l() == 1 && std::move(r)() == 2);
  assert(c() == 3 && std::move(c)() == 3);
  assert(cl() == 3 && std::move(cr)() == 4);
}

int main(int, char**) {
  test_qualifiers<false>();
  test_qualifiers<true>();
  return 0;
}
