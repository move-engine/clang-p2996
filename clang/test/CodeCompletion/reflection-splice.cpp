// RUN: %clang_cc1 -std=c++2c -freflection -fsyntax-only -code-completion-at=%s:7:15 %s -o - | FileCheck %s
// RUN: %clang_cc1 -std=c++2c -freflection -fsyntax-only -code-completion-at=%s:8:16 %s -o - | FileCheck %s

int run(int amount);
constexpr auto callable = ^^run;
void test() {
  ([:^^run:])(1);
  [:callable:](2);
}
// CHECK: OVERLOAD: [#int#]run(<#int amount#>)
