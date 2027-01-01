// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -Wreturn-type -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use_ok.cpp
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -Wreturn-type -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use_bad.cpp

//--- M.cppm
export module M;

export namespace demo {
  struct Widget {};
  inline void helper() {}
}

template <class T>
inline constexpr bool my_is_class_v = __is_class(T);

constexpr unsigned kSubstitute = 23;
constexpr unsigned kExtract = 24;
constexpr unsigned kIsType = 59;

export consteval bool my_is_type(decltype(^^int) r) {
  return __metafunction(kIsType, r);
}

export consteval bool my_is_class_type(decltype(^^int) r) {
  decltype(^^int) args[1] = {r};
  auto sub = __metafunction(kSubstitute, ^^my_is_class_v, &args[0], 1, true);
  return __metafunction(kExtract, ^^bool, sub);
}

// Guarded short-circuit must not trigger speculative Sema diagnostics on the
// unevaluated RHS when CFG construction (-Wreturn-type) analyzes the body.
export template <decltype(^^int) D>
consteval bool interested_in() {
  return my_is_type(D) && my_is_class_type(D);
}

//--- use_ok.cpp
// expected-no-diagnostics
import M;

struct LocalClass {};
void local_fn() {}

// Direct class and non-type reflections.
static_assert(interested_in<^^LocalClass>());
static_assert(!interested_in<^^local_fn>());
static_assert(interested_in<^^demo::Widget>());
static_assert(!interested_in<^^demo::helper>());

// Imported members_of-derived class and non-type reflections.
struct Sentinel {};
constexpr unsigned kBeginMember = 4;
constexpr unsigned kNextMember = 5;
constexpr unsigned kMapDeclToEntity = 7;

consteval int count_classes_in_demo() {
  int count = 0;
  auto cur = __metafunction(kBeginMember, ^^demo, ^^Sentinel);
  while (cur != ^^Sentinel) {
    auto entity = __metafunction(kMapDeclToEntity, cur);
    if (my_is_type(entity) && my_is_class_type(entity))
      ++count;
    cur = __metafunction(kNextMember, cur, ^^Sentinel);
  }
  return count;
}

static_assert(count_classes_in_demo() == 1);

//--- use_bad.cpp
import M;

// Unguarded non-type reflection passed to my_is_class_type must still be
// rejected (preserving [meta.reflection.traits]/2 non-type rejection).
static_assert(!my_is_class_type(^^demo::helper)); // expected-error {{static assertion expression is not an integral constant expression}} \
                                                  // expected-error {{template argument for template type parameter must be a type}}
// expected-note@M.cppm:* {{template parameter is declared here}}
// expected-note@M.cppm:* {{subexpression not valid in a constant expression}}
// expected-note@*:* {{in call to 'my_is_class_type}}
