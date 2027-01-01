// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use.cpp

//--- M.cppm
export module M;

export namespace demo {
  constexpr int kValue = 42;
}

export namespace empty_recent {
  constexpr int kInner = 7;
}
namespace empty_recent {}

//--- use.cpp
// expected-no-diagnostics
import M;

struct Sentinel {};

constexpr unsigned kBeginMember = 4;
constexpr unsigned kNextMember = 5;
constexpr unsigned kMapDeclToEntity = 7;

consteval bool found_demo_in_global() {
  auto cur = __metafunction(kBeginMember, ^^::, ^^Sentinel);
  while (cur != ^^Sentinel) {
    if (__metafunction(kMapDeclToEntity, cur) == ^^demo)
      return true;
    cur = __metafunction(kNextMember, cur, ^^Sentinel);
  }
  return false;
}

consteval bool found_in_empty_recent() {
  auto cur = __metafunction(kBeginMember, ^^empty_recent, ^^Sentinel);
  return cur != ^^Sentinel;
}

static_assert(found_demo_in_global());
static_assert(found_in_empty_recent());
