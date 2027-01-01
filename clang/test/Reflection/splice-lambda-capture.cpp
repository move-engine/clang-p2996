// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -verify %s

struct Controller {
  int hits = 0;
  constexpr void press() { ++hits; }
};

template <class C> constexpr auto listen(C &target) {
  auto *owner = &target;
  constexpr auto method = ^^C::press;
  return [owner] { owner->[:method:](); };
}

constexpr int dispatch() {
  Controller c;
  auto callback = listen(c);
  static_assert(sizeof(callback) == sizeof(Controller *));
  callback();
  return c.hits;
}
static_assert(dispatch() == 1);

template <class C> constexpr auto connect() -> void (*)(C &) {
  constexpr auto method = ^^C::press;
  return [](C &target) {
    [&](auto... args) { target.[:method:](args...); }();
  };
}

static_assert([] {
  Controller c;
  connect<Controller>()(c);
  return c.hits == 1;
}());

void explicit_capture() {
  constexpr auto method = ^^Controller::press;
  (void)[method] {}; // expected-error 2 {{expressions of consteval-only type}}
}
