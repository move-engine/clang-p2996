// RUN: %clang_cc1 -std=c++2c -freflection -fannotation-attributes -fsyntax-only -verify %s

export module Exposure;
export void target();
export struct Addition { decltype(^^int) target; };
export [[= Addition{^^target}]] void work();

struct End {};
enum : unsigned { Extract = 24, GetIthAnnotationOf = 112 };
consteval auto annotation() {
  return __metafunction(GetIthAnnotationOf, ^^work, ^^End, 0);
}

// An annotation reflection is TU-local, not its extracted value.
static constexpr auto local = annotation();
export inline constexpr Addition value = __metafunction(Extract, ^^Addition, local);
static_assert(value.target == ^^target);
export inline constexpr auto bad = annotation(); // expected-error {{cannot export a reflection of an annotation}}
export struct Box { decltype(^^int) item; };
export inline constexpr Box nested{annotation()}; // expected-error {{cannot export a reflection of an annotation}}
export inline constexpr Box good[] = {{^^target}};
export inline constexpr Box array[] = {{^^target}, {local}}; // expected-error {{cannot export a reflection of an annotation}}
