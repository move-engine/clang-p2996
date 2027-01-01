void Setup();
struct Sensor {};
template <auto> struct RunAfter {};
RunAfter<^^Setup> dependency;
void f(int course) { auto info = ^^course; }

// RUN: %clang_cc1 -std=c++26 -freflection -fsyntax-only -code-completion-at=%s:4:14 %s | FileCheck %s --check-prefix=NAME
// NAME-DAG: COMPLETION: Setup : [#void#]Setup()
// NAME-DAG: COMPLETION: Sensor : Sensor
// RUN: %clang_cc1 -std=c++26 -freflection -fsyntax-only -code-completion-at=%s:5:38 %s | FileCheck %s --check-prefix=PARAM
// PARAM: COMPLETION: course : [#int#]course
