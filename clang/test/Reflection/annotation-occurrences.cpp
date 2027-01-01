// RUN: %clang_cc1 %s -std=c++2c -freflection -fannotation-attributes -verify
// expected-no-diagnostics

using info = decltype(^^int);
struct End {};
consteval info at(info r, unsigned i) {
  return __metafunction(112, r, ^^End, i);
}
consteval int value(info a) { return __metafunction(24, ^^int, a); }

[[= 1]] int x, y;
static_assert(at(^^x, 0) == at(^^y, 0));
[[= 1]] int z;
static_assert(at(^^x, 0) != at(^^z, 0));

[[= 2, = 3, = 2]] void f();
static constexpr auto first = at(^^f, 0);
void f [[= 4, = 2]] ();
static_assert(at(^^f, 0) == first);
static_assert(value(first) == 2 && value(at(^^f, 1)) == 3);
static_assert(value(at(^^f, 2)) == 2 && value(at(^^f, 3)) == 4);
static_assert(value(at(^^f, 4)) == 2);
static_assert(first != at(^^f, 2) && first != at(^^f, 4));
static_assert(at(^^f, 5) == (^^End));

template<int N> struct [[maybe_unused]] [[= N, = N]] C {};
static_assert(value(at(^^C<7>, 0)) == 7);
static_assert(value(at(^^const C<7>, 1)) == 7);
static_assert(at(^^C<7>, 0) != at(^^C<7>, 1));
static_assert(at(^^C<7>, 2) == (^^End));
