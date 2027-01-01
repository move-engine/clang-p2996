//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// REQUIRES: clang-start-lifetime-array-prototype
// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20, no-exceptions
// ADDITIONAL_COMPILE_FLAGS: -D_LIBCPP_ENABLE_ARRAY_LIFETIME_PROTOTYPE=1 -fno-strict-aliasing

#ifdef TEST_ARRAY_LIFETIME_IMPORT_STD
import std;
#else
#  include <bit>
#  include <cstddef>
#  include <cstdint>
#  include <cstdlib>
#  include <cstring>
#  include <memory>
#  include <type_traits>
#  include <version>
#  ifdef __cpp_lib_start_lifetime_as
#    error The array prototype must not advertise scalar and array support
#  endif
#endif

static_assert(std::is_same_v<decltype(std::start_lifetime_as_array<int>((void*)nullptr, 0)), int*>);
static_assert(std::is_same_v<decltype(std::start_lifetime_as_array<int>((const void*)nullptr, 0)), const int*>);
static_assert(std::is_same_v<decltype(std::start_lifetime_as_array<int>((volatile void*)nullptr, 0)), volatile int*>);
static_assert(
    std::is_same_v<decltype(std::start_lifetime_as_array<int>((const volatile void*)nullptr, 0)), const volatile int*>);
static_assert(noexcept(std::start_lifetime_as_array<int>((const volatile void*)nullptr, 0)));

void require(bool condition) {
  if (!condition)
    std::abort();
}

using Word = std::uint32_t;
static_assert(sizeof(float) == sizeof(Word));
constexpr Word one = std::bit_cast<Word>(1.0f);
constexpr Word two = std::bit_cast<Word>(2.0f);

void check_zero() {
  require(std::start_lifetime_as_array<float>((void*)nullptr, 0) == nullptr);
  require(std::start_lifetime_as_array<float>((const void*)nullptr, 0) == nullptr);
  require(std::start_lifetime_as_array<float>((volatile void*)nullptr, 0) == nullptr);
  require(std::start_lifetime_as_array<float>((const volatile void*)nullptr, 0) == nullptr);
  alignas(64) unsigned char bytes[3 * sizeof(float)] = {42};
  require(static_cast<void*>(std::start_lifetime_as_array<float>(bytes, 0)) == bytes);
  require(static_cast<const void*>(std::start_lifetime_as_array<float>((const void*)bytes, 0)) == bytes);
  require(static_cast<volatile void*>(std::start_lifetime_as_array<float>((volatile void*)bytes, 0)) == bytes);
  require(static_cast<const volatile void*>(std::start_lifetime_as_array<float>((const volatile void*)bytes, 0)) == bytes);
  for (std::size_t i = 0; i < sizeof(bytes); ++i)
    require(bytes[i] == (i == 0 ? 42 : 0));
}

void check_cv() {
  alignas(64) unsigned char bytes[3 * sizeof(Word)];
  const Word input[] = {3, 4, 5};
  std::memcpy(bytes, input, sizeof(bytes));
  require(std::start_lifetime_as_array<Word>((void*)bytes, 3)[2] == 5);
  require(std::start_lifetime_as_array<Word>((const void*)bytes, 3)[2] == 5);
  require(std::start_lifetime_as_array<Word>((volatile void*)bytes, 3)[2] == 5);
  require(std::start_lifetime_as_array<Word>((const volatile void*)bytes, 3)[2] == 5);
  require(std::memcmp(bytes, input, sizeof(bytes)) == 0);
}

[[gnu::always_inline]] inline void overwrite(void* words, std::size_t n) {
  std::start_lifetime_as_array<Word>(words, n)[n - 1] = two;
}

[[gnu::noinline]] float reuse(void* words, void* floats, std::size_t n) {
  std::start_lifetime_as_array<float>(floats, n)[n - 1] = 1.0f;
  overwrite(words, n);
  return std::start_lifetime_as_array<float>(floats, n)[n - 1];
}

void check_reuse(std::size_t n, bool alias) {
  // The byte arrays provide storage for each successive, potentially
  // overlapping array. Seed and read only objects whose lifetime has begun.
  alignas(64) unsigned char words[5 * sizeof(Word)]{};
  alignas(64) unsigned char floats[5 * sizeof(Word)]{};
  unsigned char* p = words + sizeof(Word);
  unsigned char* q = alias ? p : floats + sizeof(Word);
  require(reuse(p, q, n) == (alias ? 2.0f : 1.0f));
  for (std::size_t i = 0; i < 5; ++i) {
    Word w, f;
    std::memcpy(&w, words + i * sizeof(Word), sizeof(Word));
    std::memcpy(&f, floats + i * sizeof(Word), sizeof(Word));
    require(w == (i == n ? two : 0));
    require(f == (!alias && i == n ? one : 0));
  }
}

struct alignas(64) Item {
  static inline unsigned attempts = 0;
  static inline unsigned live = 0;
  static inline unsigned destroyed = 0;
  int value;

  explicit Item(int v) : value(v) {
    ++attempts;
    if (v < 0)
      throw v;
    ++live;
  }
  ~Item() {
    --live;
    ++destroyed;
  }
};

void check_page(std::size_t n) {
  alignas(Item) unsigned char page[4 * sizeof(Item)]{};
  Item::attempts = Item::live = Item::destroyed = 0;
  Item* items = std::start_lifetime_as_array<Item>(page, n);
  require(Item::attempts == 0 && Item::live == 0 && Item::destroyed == 0);
  Item* first = std::construct_at(items, 1);
  Item* last = std::construct_at(items + (n - 1), 2);
  require(first->value == 1 && last->value == 2);
  require(Item::attempts == 2 && Item::live == 2 && Item::destroyed == 0);

  std::destroy_at(last);
  try {
    std::construct_at(items + (n - 1), -7);
    std::abort();
  } catch (int v) {
    require(v == -7);
  }
  require(Item::attempts == 3 && Item::live == 1 && Item::destroyed == 1);
  require(first->value == 1);
  std::destroy_at(first);
  require(Item::live == 0 && Item::destroyed == 2);

  Item* again = std::start_lifetime_as_array<Item>(page, n);
  Item* reused = std::construct_at(again + (n - 1), 3);
  require(reused->value == 3);
  std::destroy_at(reused);
  require(Item::attempts == 4 && Item::live == 0 && Item::destroyed == 3);
  for (std::size_t i = n * sizeof(Item); i < sizeof(page); ++i)
    require(page[i] == 0);
}

int main() {
  check_zero();
  check_cv();
  check_reuse(1, false);
  check_reuse(1, true);
  check_reuse(3, false);
  check_reuse(3, true);
  check_page(4);
  check_page(2);
}
