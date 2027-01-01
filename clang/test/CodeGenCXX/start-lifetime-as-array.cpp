// REQUIRES: x86-registered-target
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -relaxed-aliasing -O3 -emit-llvm -o - %s | FileCheck %s --check-prefix=IR
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -O3 -emit-llvm -verify=strict -DSTRICT -o %t %s
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -relaxed-aliasing -fsanitize=thread -O3 -emit-llvm -verify=strict -DSTRICT -o %t %s
// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -relaxed-aliasing -O3 -S -o - %s | FileCheck %s --check-prefix=ASM

extern "C" const volatile int *begin(const volatile int *p, __SIZE_TYPE__ n) {
  return __builtin_start_lifetime_as_array(p, n);
#ifdef STRICT
  // strict-error@-2 {{requires '-fno-strict-aliasing' and does not support ThreadSanitizer or TypeSanitizer in the prototype}}
#endif
}

// IR-LABEL: define {{.*}} @begin(
// IR-NOT: load
// IR-NOT: store
// IR: icmp eq i64 %n, 0
// IR: br i1 {{.*}}, label %[[DONE:[[:alnum:].]+]], label %[[POS:[[:alnum:].]+]]
// IR: [[POS]]:
// IR-NEXT: [[BYTES:%[^ ]+]] = shl nuw i64 %n, 2
// IR-NEXT: {{.*}}call void asm sideeffect "", "r,r,~{memory}"(ptr captures(none) %p, i64 [[BYTES]]) #[[ATTR:[0-9]+]]
// IR-NEXT: br label %[[DONE]]
// IR: [[DONE]]:
// IR-NEXT: ret ptr %p

#ifndef STRICT
extern "C" const volatile int *zero(const volatile int *p) {
  return __builtin_start_lifetime_as_array(p, 0);
}

// IR-LABEL: define {{.*}} @zero(
// IR-NEXT: entry:
// IR-NEXT: ret ptr %p

extern "C" const volatile int *positive(const volatile int *p) {
  return __builtin_start_lifetime_as_array(p, 3);
}

// ASM-LABEL: positive:
// ASM-NOT: {{\([^)]*\)}}
// ASM-NOT: {{call|mfence|lfence|sfence}}
// ASM: #APP
// ASM-NEXT: #NO_APP
// ASM-NOT: {{\([^)]*\)}}
// ASM: retq

int affected[4];
int unrelated;
extern "C" int scope(__SIZE_TYPE__ n) {
  unrelated = 17;
  __builtin_start_lifetime_as_array(affected, n);
  return unrelated;
}

// IR-LABEL: define {{.*}} @scope(
// IR: call void asm sideeffect
// IR-NOT: load
// IR: ret i32 17
// IR: attributes #[[ATTR]] = { nounwind memory(argmem: readwrite, inaccessiblemem: write) }
#endif
