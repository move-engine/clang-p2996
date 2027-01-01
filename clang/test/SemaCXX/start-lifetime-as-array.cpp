// RUN: %clang_cc1 -std=c++23 -triple x86_64-unknown-linux-gnu -Wno-vla-cxx-extension -fsyntax-only -verify %s
// RUN: %clang_cc1 -std=c++23 -triple aarch64-unknown-linux-gnu -fsyntax-only -verify=target %s -DOTHER_TARGET

#ifdef OTHER_TARGET
void unsupported(int *p) {
  __builtin_start_lifetime_as_array(p, 1); // target-error {{builtin is not supported on this target}}
}
#else
struct Incomplete; // expected-note {{forward declaration of 'Incomplete'}}
struct Nontrivial {
  Nontrivial();
  ~Nontrivial();
};
using Row = int[3];
using OtherAddress = int __attribute__((address_space(1)));

template<class T> T *begin(T *p, __SIZE_TYPE__ n) {
  return __builtin_start_lifetime_as_array(p, n);
}

template<class T> void accepts(T *p, unsigned short n) {
  static_assert(__is_same(T *, decltype(__builtin_start_lifetime_as_array(p, n))));
  static_assert(noexcept(__builtin_start_lifetime_as_array(p, n)));
  (void)begin(p, n);
}

template void accepts(int*, unsigned short);
template void accepts(const int*, unsigned short);
template void accepts(volatile int*, unsigned short);
template void accepts(const volatile int*, unsigned short);
template void accepts(Nontrivial*, unsigned short);
template void accepts(Row*, unsigned short);

void rejects(Nontrivial *p, Incomplete *incomplete, void *erased,
             void (*function)(), OtherAddress *other, unsigned rows) {
  enum class Scoped { one = 1 };
  __builtin_start_lifetime_as_array(p); // expected-error {{too few arguments}}
  __builtin_start_lifetime_as_array(p, 1, 1); // expected-error {{too many arguments}}
  __builtin_start_lifetime_as_array(incomplete, 0); // expected-error {{incomplete type 'Incomplete'}}
  __builtin_start_lifetime_as_array(erased, 1); // expected-error {{must be a pointer to an object in the default address space}}
  __builtin_start_lifetime_as_array(function, 1); // expected-error {{must be a pointer to an object in the default address space}}
  __builtin_start_lifetime_as_array(other, 1); // expected-error {{must be a pointer to an object in the default address space}}
  __builtin_start_lifetime_as_array(nullptr, 0); // expected-error {{must be a pointer to an object in the default address space}}
  __builtin_start_lifetime_as_array(p, 1.0); // expected-error {{must be an integer or unscoped enumeration}}
  __builtin_start_lifetime_as_array(p, Scoped::one); // expected-error {{must be an integer or unscoped enumeration}}
  __builtin_start_lifetime_as_array(static_cast<Row *>(nullptr), __SIZE_MAX__); // expected-error {{array size in '__builtin_start_lifetime_as_array' exceeds SIZE_MAX}}
  using Empty = int[0];
  __builtin_start_lifetime_as_array(static_cast<Empty *>(nullptr), 1); // expected-error {{requires an element type with a fixed, nonzero size}}
  using VLA = int[rows];
  __builtin_start_lifetime_as_array((VLA *)nullptr, 1); // expected-error {{requires an element type with a fixed, nonzero size}}
  constexpr auto not_constant = __builtin_start_lifetime_as_array(static_cast<int *>(nullptr), 0); // expected-error {{must be initialized by a constant expression}} expected-note {{subexpression not valid in a constant expression}}
}
#endif
