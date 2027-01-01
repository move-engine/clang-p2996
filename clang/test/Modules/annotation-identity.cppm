// RUN: rm -rf %t && split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface %t/Base.cppm -o %t/Base.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface -fmodule-file=Base=%t/Base.pcm %t/A.cppm -o %t/A.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface -fmodule-file=Base=%t/Base.pcm %t/B.cppm -o %t/B.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fmodule-file=Base=%t/Base.pcm -fmodule-file=A=%t/A.pcm -fmodule-file=B=%t/B.pcm %t/use.cpp -verify
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fmodule-file=Base=%t/Base.pcm -fmodule-file=A=%t/A.pcm -fmodule-file=B=%t/B.pcm -DREVERSE %t/use.cpp -verify
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fmodule-file=Base=%t/Base.pcm -fmodule-file=A=%t/A.pcm -fmodule-file=B=%t/B.pcm -DLOCAL %t/use.cpp -verify

//--- Base.cppm
export module Base;
export struct End {};
export using info = decltype(^^int);
export consteval info at(info r, unsigned i) {
  return __metafunction(112, r, ^^End, i);
}
export consteval int value(info a) { return __metafunction(24, ^^int, a); }
export template<class T> struct [[= 7]] Data {};
#define MARK = 1
export template<class T> struct [[maybe_unused]] [[MARK, MARK]] Twice {};

//--- A.cppm
export module A;
import Base;
export struct AUses { Data<int> x; Twice<int> y; Twice<long> z; };
export consteval info queryA(info r, unsigned i) { return at(r, i); }

//--- B.cppm
export module B;
import Base;
export struct BUses { Data<int> x; Twice<int> y; Twice<long> z; };
export consteval info queryB(info r, unsigned i) { return at(r, i); }

//--- use.cpp
// expected-no-diagnostics
import Base;
#ifdef LOCAL
static_assert(sizeof(Data<int>) == 1);
#endif
#ifdef REVERSE
import B;
static_assert(sizeof(BUses::x) > 0 && sizeof(BUses::y) > 0 && sizeof(BUses::z) > 0);
#define FIRST queryB
#else
import A;
static_assert(sizeof(AUses::x) > 0 && sizeof(AUses::y) > 0 && sizeof(AUses::z) > 0);
#define FIRST queryA
#endif
static constexpr info saved = FIRST(^^Data<int>, 0);
static_assert(value(saved) == 7);
static constexpr info one = FIRST(^^Twice<int>, 0);
static constexpr info two = FIRST(^^Twice<int>, 1);
static constexpr info other = FIRST(^^Twice<long>, 0);
static constexpr info last = FIRST(^^Twice<long>, 1);
static_assert(one != two && other != last && one != other && two != last);
#ifdef REVERSE
import A;
#else
import B;
#endif
static_assert(sizeof(AUses::x) > 0 && sizeof(BUses::x) > 0);
static_assert(sizeof(AUses::y) > 0 && sizeof(BUses::y) > 0);
static_assert(sizeof(AUses::z) > 0 && sizeof(BUses::z) > 0);
consteval bool same(info before, info r, unsigned i) {
  return before == queryA(r, i) && before == queryB(r, i) && before == at(r, i);
}
static_assert(queryA(^^Data<int>, 0) == queryB(^^Data<int>, 0));
static_assert(queryB(^^Data<int>, 0) == at(^^Data<int>, 0));
static_assert(same(saved, ^^Data<int>, 0));
static_assert(at(^^Data<int>, 1) == (^^End));
static_assert(same(one, ^^Twice<int>, 0) && same(two, ^^Twice<int>, 1));
static_assert(same(other, ^^Twice<long>, 0) && same(last, ^^Twice<long>, 1));
static_assert(at(^^Twice<int>, 2) == (^^End));
static_assert(at(^^const Twice<long>, 2) == (^^End));
