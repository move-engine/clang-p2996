// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes %t/M.cppm -emit-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes %t/use.cpp -fmodule-file=M=%t/M.pcm -verify
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes %t/M.cppm -emit-reduced-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes %t/use.cpp -fmodule-file=M=%t/M.pcm -verify

//--- M.cppm
export module M;
export namespace input {
class Feed;
class View {
  friend class Session;
  friend class Hidden;
  friend class Feed;
  template <class> friend class Handle;
};
class Session;
}
export namespace input {
class Session;
class [[= 7]] Session {};
class Feed {};
template <class> class Handle {};
}
#include "check.h"

//--- use.cpp
// expected-no-diagnostics
import M;
#include "check.h"

//--- check.h
struct End {};
using info = decltype(^^int);
consteval int count(info scope, info target) {
  int n = 0;
  for (auto it = __metafunction(4, scope, ^^End); it != ^^End;
       it = __metafunction(5, it, ^^End))
    n += __metafunction(7, it) == target;
  return n;
}
static_assert(count(^^input, ^^input::Feed) == 1);
static_assert(count(^^input, ^^input::Session) == 1);
static_assert(count(^^input, ^^input::Handle) == 1);
static_assert(count(^^input::View, ^^input::Session) == 0);
// Neither a friend-only declaration nor a later-defined friend is a nested type.
static_assert([] consteval {
  for (auto it = __metafunction(4, ^^input::View, ^^End); it != ^^End;
       it = __metafunction(5, it, ^^End))
    if (__metafunction(61, __metafunction(7, it)))
      return false;
  return true;
}());
static_assert(__metafunction(112, ^^input::Session, ^^End, 0) != ^^End);
