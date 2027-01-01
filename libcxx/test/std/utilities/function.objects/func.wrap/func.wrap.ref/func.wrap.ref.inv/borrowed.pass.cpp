//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26

#include <cassert>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

#include "count_new.h"

using Visit = std::function_ref<int(int) noexcept>;
using ConstVisit = std::function_ref<int(int) const noexcept>;

struct Callback {
  int sum = 0;

  Callback() = default;
  Callback(const Callback&) = delete;

  int operator()(int n) noexcept { return sum += n; }
  int operator()(int n) const noexcept { return sum - n; }
};

struct MutableOnly {
  int operator()(int) noexcept;
};

struct MayThrow {
  int operator()(int) const;
};

static_assert(!std::is_default_constructible_v<Visit>);
static_assert(!std::is_constructible_v<ConstVisit, MutableOnly&>);
static_assert(!std::is_constructible_v<Visit, const MutableOnly&>);
static_assert(!std::is_constructible_v<Visit, MayThrow&>);
static_assert(!std::is_constructible_v<ConstVisit, MayThrow&>);
static_assert(!std::is_constructible_v<Visit, int (*)(int)>);
static_assert(noexcept(std::declval<const Visit&>()(0)));
static_assert(noexcept(std::declval<const ConstVisit&>()(0)));

int invoke(std::optional<Visit> visit = std::nullopt) {
  if (!visit)
    return -1;
  const Visit ref = *visit;
  assert(ref(5) == 5);
  return ref(8);
}

int twice(int n) noexcept { return 2 * n; }

int main(int, char**) {
  DisableAllocationGuard no_allocations;
  Callback target;
  assert(invoke() == -1);
  assert(target.sum == 0);

  assert(invoke(Visit(target)) == 13);
  assert(target.sum == 13);

  const ConstVisit cref(target);
  assert(cref(4) == 9);
  assert(target.sum == 13);

  const Visit ptr(&twice);
  assert(ptr(6) == 12);
  const Visit known(std::cw<&twice>);
  assert(known(7) == 14);
  return 0;
}
