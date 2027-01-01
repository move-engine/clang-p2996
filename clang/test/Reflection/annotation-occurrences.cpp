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

consteval info parameter(info f, unsigned i) {
  return __metafunction(105, f, ^^End, i);
}
void compute([[= 7]] int input, int, [[= 19]] int other);
static constexpr auto input = parameter(^^compute, 0);
static constexpr auto initial = at(input, 0);
static_assert(value(initial) == 7 && at(input, 1) == (^^End));
void compute([[= 8, = 7]] int renamed, int, int) {}
static_assert(at(input, 0) == initial && value(at(input, 1)) == 8);
static_assert(value(at(input, 2)) == 7 && at(input, 2) != initial);
static_assert(at(input, 3) == (^^End));
static_assert(at(parameter(^^compute, 1), 0) == (^^End));
static_assert(value(at(parameter(^^compute, 2), 0)) == 19);

struct Controller {
  static void margin(int gap);
  static void padding([[= 11]] int inset);
};
static_assert(at(parameter(^^Controller::margin, 0), 0) == (^^End));
static_assert(value(at(parameter(^^Controller::padding, 0), 0)) == 11);
