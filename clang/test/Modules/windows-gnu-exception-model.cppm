// REQUIRES: x86-registered-target
// RUN: %clang -target x86_64-windows-gnu -std=c++20 -fmodule-output=%t.pcm -c %s -o %t.o
// RUN: %clang_cc1 -triple x86_64-windows-gnu -exception-model=seh -round-trip-args -Rround-trip-cc1-args -emit-llvm -o %t.ll -x pcm %t.pcm 2>&1 | FileCheck %s
// RUN: %clang_cc1 -triple x86_64-windows-gnu -exception-model=seh -round-trip-args -Rround-trip-cc1-args -emit-obj -o %t.ir.o -x ir %t.ll 2>&1 | FileCheck %s
// RUN: not %clang_cc1 -triple x86_64-windows-gnu -exception-model=invalid -emit-obj -o %t.bad.o -x pcm %t.pcm 2>&1 | FileCheck %s --check-prefix=INVALID
// CHECK: remark: generated arguments #{{.*}} in round-trip: {{.*}}-exception-model{{[^a-z]+}}seh
// INVALID: error: invalid value 'invalid' in '-exception-model=invalid'

export module fault;
export void raise_error() { throw 463; }
