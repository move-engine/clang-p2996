// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use.cpp

//--- M.cppm
export module M;

namespace reopened {
  export constexpr int kFirst = 1;
  export {}
  export constexpr int kSecond = 2;
}
namespace reopened {
  export {}
}

namespace trailing {
  export {}
  export struct AfterEmptyExport {};
}

export namespace exported_trailing {
  struct Visible {};
}
namespace ordinary_after_empty {
  export {}
  int hidden_ordinary = 0;
  export constexpr int kAfterHidden = 3;
}

//--- use.cpp
// expected-no-diagnostics
import M;

struct Sentinel {};
constexpr unsigned kBeginMember = 4;
constexpr unsigned kNextMember = 5;
constexpr unsigned kMapDeclToEntity = 7;

consteval int count_members(decltype(^^int) ns) {
  int n = 0;
  auto cur = __metafunction(kBeginMember, ns, ^^Sentinel);
  while (cur != ^^Sentinel) {
    ++n;
    cur = __metafunction(kNextMember, cur, ^^Sentinel);
  }
  return n;
}

consteval bool has_entity(decltype(^^int) ns, decltype(^^int) target) {
  auto cur = __metafunction(kBeginMember, ns, ^^Sentinel);
  while (cur != ^^Sentinel) {
    if (__metafunction(kMapDeclToEntity, cur) == target)
      return true;
    cur = __metafunction(kNextMember, cur, ^^Sentinel);
  }
  return false;
}

static_assert(count_members(^^reopened) == 2);
static_assert(has_entity(^^reopened, ^^reopened::kFirst));
static_assert(has_entity(^^reopened, ^^reopened::kSecond));
static_assert(count_members(^^trailing) == 1);
static_assert(has_entity(^^trailing, ^^trailing::AfterEmptyExport));
static_assert(count_members(^^ordinary_after_empty) == 2);
static_assert(has_entity(^^ordinary_after_empty, ^^ordinary_after_empty::kAfterHidden));
