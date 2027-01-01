// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -emit-pch %s -o %t
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -include-pch %t -verify %s
// expected-no-diagnostics

#ifndef HEADER_INCLUDED
#define HEADER_INCLUDED
struct End {};
struct [[= 7, = 7]] Work {};

enum : unsigned { Extract = 24, GetIthAnnotationOf = 112 };
consteval auto occurrence(unsigned i) {
  return __metafunction(GetIthAnnotationOf, ^^Work, ^^End, i);
}
static constexpr auto saved = occurrence(1);
static_assert(saved != occurrence(0));
#else
// The restored reflection must name the original second occurrence, not
// another attribute with the same value or a copy of the attribute.
static_assert(saved == occurrence(1));
static_assert(saved != occurrence(0));
static_assert(__metafunction(Extract, ^^int, saved) == 7);
#endif
