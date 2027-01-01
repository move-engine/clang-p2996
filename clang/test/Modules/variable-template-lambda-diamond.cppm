// RUN: rm -rf %t && split-file %s %t
// RUN: %clang_cc1 -std=c++20 -emit-module-interface %t/Base.cppm -o %t/Base.pcm
// RUN: %clang_cc1 -std=c++20 -emit-module-interface -fprebuilt-module-path=%t %t/A.cppm -o %t/A.pcm
// RUN: %clang_cc1 -std=c++20 -emit-module-interface -fprebuilt-module-path=%t %t/B.cppm -o %t/B.pcm
// RUN: %clang_cc1 -std=c++20 -fprebuilt-module-path=%t %t/AB.cpp -verify
// RUN: %clang_cc1 -std=c++20 -fprebuilt-module-path=%t %t/BA.cpp -verify

// Do not take the address of the operator: that can force an earlier load.
//--- Base.cppm
export module Base;
export template<class T> inline constexpr auto fn = [](T n) { return n + 4; };

//--- A.cppm
export module A;
import Base;
export constexpr int fromA(int n) { return fn<int>(n); }

//--- B.cppm
export module B;
import Base;
export constexpr int fromB(int n) { return fn<int>(n); }

//--- AB.cpp
// expected-no-diagnostics
import A;
import B;
static_assert(fromA(10) == 14);
static_assert(fromB(10) == 14);

//--- BA.cpp
// expected-no-diagnostics
import B;
import A;
static_assert(fromB(10) == 14);
static_assert(fromA(10) == 14);
