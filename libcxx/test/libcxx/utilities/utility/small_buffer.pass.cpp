//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// XFAIL: availability-aligned_allocation-missing

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20

#include "test_macros.h"

TEST_DIAGNOSTIC_PUSH
TEST_CLANG_DIAGNOSTIC_IGNORED("-Wprivate-header")
#include <__utility/small_buffer.h>
TEST_DIAGNOSTIC_POP

#include <cassert>

struct NotTriviallyRelocatable {
  char c_;

  NotTriviallyRelocatable(char c) : c_(c) {}
  ~NotTriviallyRelocatable() {}
};

struct alignas(16) Overaligned {
  int i;
};

int main(int, char**) {
  using BufferT = std::__small_buffer<8, 8>;
  static_assert(sizeof(BufferT) == 8);
  static_assert(alignof(BufferT) == 8);
  static_assert(BufferT::__fits_in_buffer<int>);
  static_assert(!BufferT::__fits_in_buffer<Overaligned>);
  static_assert(!BufferT::__fits_in_buffer<NotTriviallyRelocatable>);

  BufferT buf;

  { // construct/destroy in the same place
    buf.__construct<int>(3);
    assert(*buf.__get<int>() == 3);
    buf.__destroy<int>();

    buf.__construct<NotTriviallyRelocatable>(3);
    assert(buf.__get<NotTriviallyRelocatable>()->c_ == 3);
    buf.__destroy<NotTriviallyRelocatable>();
  }

  { // Move the buffer around
    buf.__construct<int>(3);
    assert(*buf.__get<int>() == 3);
    BufferT buf2;
    buf.__move_to<int>(buf2);
    assert(*buf2.__get<int>() == 3);
    buf2.__destroy<int>();

    buf.__construct<NotTriviallyRelocatable>(3);
    auto* target = buf.__get<NotTriviallyRelocatable>();
    assert(target->c_ == 3);
    buf.__move_to<NotTriviallyRelocatable>(buf2);
    assert(buf2.__get<NotTriviallyRelocatable>() == target);
    buf2.__destroy<NotTriviallyRelocatable>();
  }

  return 0;
}
