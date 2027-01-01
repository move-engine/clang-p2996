// RUN: %clang_cc1 -std=c++26 -fexpansion-statements -fsyntax-only -verify %s
// expected-no-diagnostics

struct Stream {
  template <class F>
  constexpr void descend(F &&fn) { fn(); }

  template <int... Ns, class T>
  constexpr int sum_inside_lambda(T &value) {
    int total = 0;
    descend([&] {
      template for (constexpr int N : {Ns...})
        total += value + N;
    });
    return total;
  }
};

constexpr int test() {
  Stream S;
  int v = 10;
  return S.sum_inside_lambda<1, 2, 3>(v);
}

static_assert(test() == 36);
