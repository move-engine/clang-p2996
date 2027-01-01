// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -fsyntax-only -verify %s
// expected-no-diagnostics

struct Controller {
  int value = 1;
  constexpr void bump() { ++value; }
  constexpr int get() const { return value; }
};

template <decltype(^^int) Method, decltype(^^int) Field>
constexpr int invoke_lvalue_ptr(Controller *Owner) {
  auto fn = [Owner] {
    Owner->[:Method:]();
  };
  fn();
  Controller *const &Ref = Owner;
  return Ref->[:Field:];
}

consteval int run() {
  Controller C;
  return invoke_lvalue_ptr<^^Controller::bump, ^^Controller::value>(&C);
}

static_assert(run() == 2);
