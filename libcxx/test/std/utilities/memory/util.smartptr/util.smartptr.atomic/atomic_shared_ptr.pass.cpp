//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17
// UNSUPPORTED: no-threads

#include <atomic>
#include <cassert>
#include <memory>
#include <thread>

struct Tracked {
  int value;
  int* destroyed;
  Tracked(int v, int* d) : value(v), destroyed(d) {}
  ~Tracked() {
    if (destroyed)
      ++(*destroyed);
  }
};

int main(int, char**) {
  static_assert(!std::atomic<std::shared_ptr<int>>::is_always_lock_free);
  static_assert(!std::atomic<std::weak_ptr<int>>::is_always_lock_free);

  int destroyed = 0;
  {
    auto p1 = std::make_shared<Tracked>(10, &destroyed);
    auto p2 = std::make_shared<Tracked>(20, &destroyed);
    std::atomic<std::shared_ptr<Tracked>> asp(p1);
    assert(!asp.is_lock_free());
    assert(asp.load()->value == 10);

    auto prev = asp.exchange(p2);
    assert(prev.get() == p1.get());
    assert(asp.load()->value == 20);

    std::shared_ptr<Tracked> expected = p1;
    assert(!asp.compare_exchange_strong(expected, p1));
    assert(expected.get() == p2.get());
    assert(asp.compare_exchange_strong(expected, p1));
    assert(asp.load()->value == 10);

    // Aliasing shared_ptr shares control block but differs in stored pointer
    int other_val = 99;
    std::shared_ptr<int> owner = std::make_shared<int>(42);
    std::shared_ptr<int> alias(owner, &other_val);
    std::atomic<std::shared_ptr<int>> aalias(owner);
    std::shared_ptr<int> exp_alias = alias;
    assert(!aalias.compare_exchange_strong(exp_alias, nullptr));
    assert(exp_alias.get() == owner.get());

    // atomic<weak_ptr>
    std::atomic<std::weak_ptr<Tracked>> awp;
    assert(awp.load().expired());
    awp.store(p2, std::memory_order_release);
    auto locked = awp.load(std::memory_order_acquire).lock();
    assert(locked && locked->value == 20);

    std::weak_ptr<Tracked> wexp = p1;
    assert(!awp.compare_exchange_strong(wexp, p1));
    assert(wexp.lock().get() == p2.get());
    assert(awp.compare_exchange_strong(wexp, p1));
    assert(awp.load().lock().get() == p1.get());

    // wait / notify_one
    std::atomic<std::shared_ptr<int>> waiter(owner);
    std::thread t([&] {
      waiter.store(alias, std::memory_order_release);
      waiter.notify_one();
    });
    waiter.wait(owner, std::memory_order_acquire);
    t.join();
    assert(waiter.load().get() == &other_val);

    asp.store(nullptr);
  }
  assert(destroyed == 2);
  return 0;
}
