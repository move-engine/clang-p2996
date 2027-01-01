// Tests that we can use modules and ftime-trace together.
// Address https://github.com/llvm/llvm-project/issues/60544
//
// RUN: rm -rf %t
// RUN: mkdir -p %t
// RUN: split-file %s %t
//
// RUN: %clang_cc1 -std=c++20 %t/a.cppm -emit-module-interface -o %t/a.pcm
// RUN: %clang_cc1 -std=c++20 %t/a.pcm -ftime-trace=%t/a.json -o -
// RUN: ls %t | grep "a.json"
// RUN: %clang_cc1 -std=c++20 -fmodule-file=a=%t/a.pcm -fsyntax-only %t/use.cpp -ftime-trace=%t/use.json

// Test again with reduced BMI.
// RUN: rm -rf %t
// RUN: mkdir -p %t
// RUN: split-file %s %t
//
// RUN: %clang_cc1 -std=c++20 %t/a.cppm -emit-reduced-module-interface -o %t/a.pcm
// RUN: %clang_cc1 -std=c++20 %t/a.pcm -ftime-trace=%t/a.json -o -
// RUN: ls %t | grep "a.json"
// RUN: %clang_cc1 -std=c++20 -fmodule-file=a=%t/a.pcm -fsyntax-only %t/use.cpp -ftime-trace=%t/use.json

//--- a.cppm
export module a;
export namespace ns {
inline namespace v1 {
template<class T> constexpr int value(T) { return 1; }
template<> constexpr int value(int) { return 2; }
}
template<class T> constexpr int value(T, int) { return 3; }
template<> constexpr int value(int, int) { return 4; }
}

//--- use.cpp
import a;
// Printing the first trace name loads the other overload from ns.
static_assert(ns::v1::value(0) == 2);
static_assert(ns::value(0, 0) == 4);
