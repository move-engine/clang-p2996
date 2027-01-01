// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -fmodule-file=M=%t/M.pcm -fsyntax-only -verify %t/use.cpp

//--- M.cppm
export module M;

export template <typename T>
struct Box { using type = T; };

// Instantiating Box<T> during ASTWriter::VisitVarDecl's hasInitWithSideEffects
// check for local variable `U` previously hit `!WritingAST` in
// ASTWriter::AddedCXXTemplateSpecialization.
export template <auto R>
consteval auto wrap_type() {
  constexpr unsigned kSubstitute = 23;
  decltype(^^int) args[1] = {R};
  auto U = __metafunction(kSubstitute, ^^Box, &args[0], 1, true);
  return U;
}

export constexpr auto kBoxedInt = wrap_type<^^int>();

//--- use.cpp
// expected-no-diagnostics
import M;

static_assert(kBoxedInt == ^^Box<int>);
