// RUN: rm -rf %t && split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface %t/Provider.cppm -o %t/Provider.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fprebuilt-module-path=%t %t/check.cpp -verify
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-module-interface -fprebuilt-module-path=%t %t/Relay.cppm -o %t/Relay.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fprebuilt-module-path=%t %t/check.cpp -DRELAY -verify

//--- query.h
struct End {};
// Values from std::meta::detail, without depending on a particular std BMI.
enum : unsigned { Extract = 24, GetIthAnnotationOf = 112 };
consteval Options options() {
  auto annotation = __metafunction(GetIthAnnotationOf, ^^Work, ^^End, 0);
  return __metafunction(Extract, ^^Options, annotation);
}
static_assert(options().affinity == 17);

//--- Provider.cppm
export module Provider;
export struct Options { int affinity; };
export struct [[= Options{17}]] Work {};
#include "query.h"

//--- Relay.cppm
export module Relay;
export import Provider;

//--- check.cpp
// expected-no-diagnostics
#ifdef RELAY
import Relay;
#else
import Provider;
#endif
#include "query.h"
