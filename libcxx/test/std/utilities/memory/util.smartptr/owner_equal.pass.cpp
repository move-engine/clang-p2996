//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20, c++23

#include <cassert>
#include <memory>
#include <unordered_set>

int main(int, char**) {
  std::owner_hash hash;
  std::owner_equal equal;
  std::weak_ptr<int> empty;
  std::shared_ptr<const void> no_owner;
  static_assert(noexcept(hash(empty)) && noexcept(hash(no_owner)));
  static_assert(noexcept(equal(empty, no_owner)) && noexcept(equal(no_owner, empty)));
  assert(equal(empty, no_owner) && hash(empty) == hash(no_owner));

  auto first = std::make_shared<int>(1);
  auto other = std::make_shared<int>(2);
  std::shared_ptr<const void> alias(first, other.get());
  std::weak_ptr<const void> weak_alias = alias;
  std::weak_ptr<int> weak_first       = first;
  assert(equal(first, alias) && equal(alias, weak_first));
  assert(equal(weak_alias, first) && equal(weak_first, weak_alias));
  assert(!equal(alias, other) && !equal(weak_alias, other));
  assert(hash(alias) == hash(weak_first) && hash(first) == hash(weak_alias));

  std::unordered_set<std::weak_ptr<int>, std::owner_hash, std::owner_equal> owners{weak_first};
  assert(owners.contains(alias) && !owners.contains(other));
  first.reset();
  alias.reset();
  assert(weak_first.expired() && owners.contains(weak_alias));
  assert(weak_first.owner_equal(weak_alias) && !weak_first.owner_equal(empty));
  assert(weak_alias.owner_hash() == weak_first.owner_hash());
  return 0;
}
