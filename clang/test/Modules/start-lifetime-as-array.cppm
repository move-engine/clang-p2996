// REQUIRES: native, system-linux, target={{x86_64.*-linux.*}}
// RUN: split-file %s %t
// RUN: %clangxx -std=c++23 -fno-strict-aliasing --precompile %t/Storage.cppm -o %t/Storage.pcm
// RUN: %clangxx -std=c++23 -fno-strict-aliasing -O0 -c %t/Storage.pcm -o %t/Storage.O0.o
// RUN: %clangxx -std=c++23 -fno-strict-aliasing -O3 -c %t/Storage.pcm -o %t/Storage.O3.o
// RUN: %clangxx -std=c++23 -fno-strict-aliasing -O0 -fmodule-file=Storage=%t/Storage.pcm -nostdlib++ %t/use.cpp %t/Storage.O0.o -o %t/use.O0
// RUN: %clangxx -std=c++23 -fno-strict-aliasing -O3 -fmodule-file=Storage=%t/Storage.pcm -nostdlib++ %t/use.cpp %t/Storage.O3.o -o %t/use.O3
// RUN: %t/use.O0
// RUN: %t/use.O3
// RUN: %clangxx -std=c++23 -fno-strict-aliasing -O3 -fmodule-file=Storage=%t/Storage.pcm -S -emit-llvm %t/use.cpp -o - | FileCheck %s

//--- Storage.cppm
export module Storage;

export template<class T> __attribute__((always_inline))
T *begin_inline(void *p, __SIZE_TYPE__ n) {
  return __builtin_start_lifetime_as_array(static_cast<T *>(p), n);
}

export __attribute__((noinline)) float *begin_outline(void *p, __SIZE_TYPE__ n) {
  return __builtin_start_lifetime_as_array(static_cast<float *>(p), n);
}

//--- use.cpp
import Storage;

using Size = __SIZE_TYPE__;
using Word = __UINT32_TYPE__;
static_assert(sizeof(float) == sizeof(Word));
constexpr Word one = __builtin_bit_cast(Word, 1.0f);
constexpr Word two = __builtin_bit_cast(Word, 2.0f);

extern "C" __attribute__((noinline))
float rewrite(void *words, void *floats, Size n) {
  begin_inline<float>(floats, n)[n - 1] = 1.0f;
  begin_inline<Word>(words, n)[n - 1] = two;
  return begin_inline<float>(floats, n)[n - 1];
}
// CHECK-LABEL: define {{.*}} @rewrite(
// CHECK: call void asm sideeffect
// CHECK: store float
// CHECK: call void asm sideeffect
// CHECK: store i32
// CHECK: call void asm sideeffect
// CHECK: load float
// CHECK-NOT: !tbaa
// CHECK: ret float

extern "C" __attribute__((noinline))
float rewrite_outline(void *words, void *floats, Size n) {
  begin_outline(floats, n)[n - 1] = 1.0f;
  begin_inline<Word>(words, n)[n - 1] = two;
  return begin_outline(floats, n)[n - 1];
}

using Row = float (*)(void *, void *, Size);
void check_row(Row rewrite, Size n, bool aliases) {
  // Byte arrays supply the storage. The second slot is the first element.
  alignas(64) unsigned char words[sizeof(Word) * 5]{};
  alignas(64) unsigned char floats[sizeof(Word) * 5]{};
  unsigned char *p = words + sizeof(Word);
  unsigned char *q = aliases ? p : floats + sizeof(Word);
  float actual = rewrite(p, q, n);
  if (actual != (aliases ? 2.0f : 1.0f))
    __builtin_abort();

  // Observe the whole byte arrays, not pointers from ended lifetimes.
  for (Size i = 0; i != 5; ++i) {
    Word w, f;
    __builtin_memcpy(&w, words + i * sizeof(Word), sizeof(Word));
    __builtin_memcpy(&f, floats + i * sizeof(Word), sizeof(Word));
    if (w != (i == n ? two : 0) || f != (!aliases && i == n ? one : 0))
      __builtin_abort();
  }
}

int main() {
  // Zero is a separate test. No seed object or representation changes here.
  alignas(64) unsigned char empty[sizeof(float)] = {42};
  if (begin_inline<float>(nullptr, 0) != nullptr ||
      begin_outline(nullptr, 0) != nullptr ||
      static_cast<void *>(begin_inline<float>(empty, 0)) != empty ||
      static_cast<void *>(begin_outline(empty, 0)) != empty)
    return 1;
  for (Size i = 0; i != sizeof(empty); ++i)
    if (empty[i] != (i == 0 ? 42 : 0))
      return 1;

  for (Size n = 1; n <= 3; n += 2) {
    check_row(rewrite, n, false);
    check_row(rewrite, n, true);
    check_row(rewrite_outline, n, false);
    check_row(rewrite_outline, n, true);
  }
}
