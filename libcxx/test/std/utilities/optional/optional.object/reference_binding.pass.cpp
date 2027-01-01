//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: std-at-least-c++26

#include <cassert>
#include <optional>
#include <type_traits>
#include <utility>

struct Base {
  int value;
};
struct Derived : Base {};
struct ProduceTemporary {
  constexpr operator int() const { return 42; }
};
struct Borrow {
  int* ptr;
  constexpr operator int&() const { return *ptr; }
};

using Ref = std::optional<const int&>;
using Owned = std::optional<int>;
static_assert(std::is_constructible_v<Ref, int&>);
static_assert(std::is_constructible_v<Ref, Borrow>);
static_assert(!std::is_constructible_v<Ref, int>);
static_assert(!std::is_constructible_v<Ref, const int>);
static_assert(!std::is_constructible_v<Ref, short&>);
static_assert(!std::is_constructible_v<Ref, ProduceTemporary&>);
static_assert(!std::is_constructible_v<Ref, std::in_place_t, ProduceTemporary&>);
static_assert(!std::is_constructible_v<Ref, Owned&&>);
static_assert(!std::is_constructible_v<Ref, const Owned&&>);
static_assert(!std::is_constructible_v<Ref, std::optional<short>&>);
static_assert(!std::is_assignable_v<Ref&, int>);
static_assert(!std::is_assignable_v<Ref&, Owned&&>);

template <class Arg>
concept CanEmplace = requires(Ref& ref, Arg&& arg) { ref.emplace(std::forward<Arg>(arg)); };
template <class Arg>
concept CanMake = requires(Arg&& arg) { std::make_optional<const int&>(std::forward<Arg>(arg)); };
static_assert(CanEmplace<Borrow> && CanMake<Borrow>);
static_assert(!CanEmplace<ProduceTemporary&> && !CanMake<ProduceTemporary&>);
static_assert(!CanEmplace<int> && !CanMake<int>);

constexpr bool test() {
  int i = 1;
  int j = 2;
  std::optional<int&> ref(i), other(j);
  const auto& observer = ref;
  static_assert(std::is_same_v<decltype(*observer), int&>);
  *observer = 3;
  ref = other;
  assert(i == 3 && j == 2 && &*ref == &j);
  ref = i;
  assert(&*ref == &i && j == 2);
  assert(&ref.emplace(Borrow{&i}) == &i);
  std::swap(ref, other);
  assert(&*ref == &j && &*other == &i);
  assert(other == std::make_optional<int&>(i));
  ref.reset();
  assert(!ref && j == 2);

  Owned owned(4), empty;
  assert(&*Ref(owned) == &*owned);
  assert(!Ref(empty));
  auto projected = owned.transform([](int& v) -> int& { return v; });
  static_assert(std::is_same_v<decltype(projected), std::optional<int&>>);
  assert(&*projected == &*owned);

  Derived d{{8}};
  const std::optional<const Base&> base(std::optional<Derived&>{d});
  assert(&*base == static_cast<Base*>(&d));
  auto projection = base.transform([](const Base& b) -> const int& { return b.value; });
  assert(&*projection == &d.value);
  return true;
}

int main(int, char**) {
  static_assert(test());
  assert(test());
  return 0;
}
