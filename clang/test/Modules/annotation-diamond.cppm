// RUN: rm -rf %t && split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface %t/Base.cppm -o %t/Base.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface -fprebuilt-module-path=%t %t/A.cppm -o %t/A.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface -fprebuilt-module-path=%t %t/B.cppm -o %t/B.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fprebuilt-module-path=%t %t/check.cpp -verify
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fprebuilt-module-path=%t %t/check.cpp -DREVERSE -verify

//--- Base.cppm
export module Base;
export template<class T> struct [[= 7]] Data {};
export template<class T> struct [[= 1, = 1]] Twice {};

//--- A.cppm
export module A;
import Base;
export struct AUses { Data<int> x; Twice<int> y; const Twice<long> *z; };

//--- B.cppm
export module B;
import Base;
export struct BUses { Data<int> x; Twice<int> y; Twice<long> z; };

//--- check.cpp
// expected-no-diagnostics
import Base;
#ifdef REVERSE
import B;
import A;
#else
import A;
import B;
#endif
struct End {};
using info = decltype(^^int);
consteval info annotation(info entity, unsigned index) {
  // std::meta::detail::__metafn_get_ith_annotation_of
  return __metafunction(112, entity, ^^End, index);
}
static_assert(annotation(^^Data<int>, 0) != ^^End);
static_assert(annotation(^^Data<int>, 1) == ^^End);
template<class T> consteval bool exactlyTwo() {
  auto first = annotation(^^Twice<T>, 0);
  auto second = annotation(^^Twice<T>, 1);
  return first != (^^End) && second != (^^End) && first != second &&
         annotation(^^Twice<T>, 2) == ^^End;
}
static_assert(exactlyTwo<int>());
static_assert(exactlyTwo<long>());
