// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify
// RUN: %clang_cc1 -std=c++2c -freflection %t/M.cppm -emit-reduced-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c -freflection %t/use.cpp -fmodule-file=M=%t/M.pcm -verify

//--- M.cppm
export module M;
export namespace api { int first; }
struct End {};
consteval int count() {
  int n = 0;
  for (auto it = __metafunction(4, ^^api, ^^End); it != ^^End;
       it = __metafunction(5, it, ^^End))
    ++n;
  return n;
}
export struct Snapshot { int size; };
export inline constexpr Snapshot frozen{count()};
export consteval int local() {
  static constexpr Snapshot saved{count()};
  return saved.size;
}
export inline constexpr const int *selected = count() == 1 ? &api::first : nullptr;
static_assert(frozen.size == 1 && local() == 1);
export namespace api { int second; }
export inline constexpr Snapshot later{count()};
static_assert(later.size == 2);

//--- use.cpp
// expected-no-diagnostics
import M;
static_assert(frozen.size == 1);
static_assert(local() == 1);
static_assert(selected == &api::first);
static_assert(later.size == 2);
