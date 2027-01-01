// RUN: rm -rf %t && split-file %s %t
// RUN: %clang_cc1 -std=c++20 -emit-module-interface %t/Base.cppm -o %t/Base.pcm
// RUN: %clang_cc1 -std=c++20 -emit-module-interface -fmodule-file=Base=%t/Base.pcm %t/A.cppm -o %t/A.pcm
// RUN: %clang_cc1 -std=c++20 -emit-module-interface -fmodule-file=Base=%t/Base.pcm %t/B.cppm -o %t/B.pcm
// RUN: %clang_cc1 -std=c++20 -fmodule-file=Base=%t/Base.pcm -fmodule-file=A=%t/A.pcm -fmodule-file=B=%t/B.pcm %t/AB.cpp -verify
// RUN: %clang_cc1 -std=c++20 -fmodule-file=Base=%t/Base.pcm -fmodule-file=A=%t/A.pcm -fmodule-file=B=%t/B.pcm %t/BA.cpp -verify
// RUN: %clang_cc1 -std=c++20 -fmodule-file=Base=%t/Base.pcm %t/hidden.cpp -verify

//--- Base.cppm
export module Base;
template<class T> inline constexpr auto fn = [](T n) { return n + 4; };
export template<class T> constexpr T invoke(T n) { return fn<T>(n); }

//--- A.cppm
export module A;
import Base;
export constexpr int fromA(int n) { return invoke(n); }

//--- B.cppm
export module B;
import Base;
export constexpr int fromB(int n) { return invoke(n); }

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

//--- hidden.cpp
import Base;
int outside() { return fn<int>(10); } // expected-error {{use of undeclared identifier 'fn'}}
