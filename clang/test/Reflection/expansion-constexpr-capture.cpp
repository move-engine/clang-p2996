// RUN: %clang_cc1 -std=c++26 -fexpansion-statements -O1 -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -std=c++26 -fexpansion-statements -DNEGATIVE -fsyntax-only -verify -verify-ignore-unexpected=note %s

struct Key {
  int n;
  constexpr int size() const { return n; }
};

template <int... Ns> int snapshot() {
  int total = 0;
  template for (constexpr int i : {Ns...}) {
    constexpr auto key = Key{i};
    auto byRef = [&] { return key.size(); };
    auto byValue = [=] { return key.size(); };
    auto address = [&] { return &key; };
    total += byRef() + byValue() + (address() == &key) + [] { return i; }();
  }
  return total;
}

// CHECK-LABEL: define {{.*}}i32 @test(
// CHECK: ret i32 32
extern "C" int test() { return snapshot<3, 7>(); }

#ifdef NEGATIVE
void no_capture_default() {
  template for (constexpr int i : {1}) {
    constexpr Key key{i};
    (void)[] { return key.size(); }; // expected-error {{variable 'key' cannot be implicitly captured}}
    (void)[] { return *(&i); }; // expected-error {{variable 'i' cannot be implicitly captured}}
  }
}
#endif
