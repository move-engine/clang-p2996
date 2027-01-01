// RUN: %clang_cc1 -triple x86_64-unknown-linux-gnu -std=c++2c -freflection -fparameter-reflection -emit-llvm -o - %s | FileCheck %s

using info = decltype(^^int);
struct End {};
consteval info parameter(info f, unsigned i) {
  return __metafunction(105, f, ^^End, i);
}

struct UI {
  static void margin(int, int);
  static void padding(int, int);
};
constexpr info first = parameter(^^UI::margin, 0);
void UI::margin(int left, int right) {}
static_assert(first == parameter(^^UI::margin, 0));

template <info P> int argument() {
  if constexpr (P == first)
    return 11;
  if constexpr (P == parameter(^^UI::margin, 1))
    return 22;
  return 33;
}

// Equal signatures and parameter indices but different owners must not
// produce the same specialization. Parameter names are not part of the ABI.
int use() {
  return argument<first>() + argument<parameter(^^UI::margin, 1)>() +
         argument<parameter(^^UI::padding, 0)>();
}
// CHECK-DAG: define linkonce_odr {{.*}}@_Z8argumentIMp0__ZN2UI6marginEiiEEiv(
// CHECK-DAG: define linkonce_odr {{.*}}@_Z8argumentIMp1__ZN2UI6marginEiiEEiv(
// CHECK-DAG: define linkonce_odr {{.*}}@_Z8argumentIMp0__ZN2UI7paddingEiiEEiv(
