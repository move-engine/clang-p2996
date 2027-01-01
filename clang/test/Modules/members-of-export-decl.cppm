// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection-latest -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use.cpp

//--- M.cppm
export module M;

export namespace demo {
  export constexpr int kValue = 42;
}

namespace empty_recent {
  export constexpr int kInner = 7;
}
namespace empty_recent {}

//--- use.cpp
// expected-no-diagnostics
import M;

struct Sentinel {};

consteval bool found_in_global(const char *target) {
  auto cur = __reflect_begin_member_decl_of(^^::, ^^Sentinel);
  while (cur != ^^Sentinel) {
    if (__reflect_is_namespace(cur) && __reflect_has_identifier(cur)) {
      if (cur == ^^demo)
        return true;
    }
    cur = __reflect_next_member_decl_of(cur, ^^Sentinel);
  }
  return false;
}

consteval bool found_in_empty_recent() {
  auto cur = __reflect_begin_member_decl_of(^^empty_recent, ^^Sentinel);
  return cur != ^^Sentinel;
}

static_assert(found_in_global("demo"));
static_assert(found_in_empty_recent());
