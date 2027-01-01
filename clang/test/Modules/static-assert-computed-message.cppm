// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++2c %t/M.cppm -emit-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c %t/use.cpp -fmodule-file=M=%t/M.pcm -verify
// RUN: %clang_cc1 -std=c++2c %t/M.cppm -emit-reduced-module-interface -o %t/M.pcm
// RUN: %clang_cc1 -std=c++2c %t/use.cpp -fmodule-file=M=%t/M.pcm -verify

//--- M.cppm
export module M;
struct Message {
  constexpr unsigned size() const { return 8; }
  constexpr const char *data() const { return "mismatch"; }
};
export template<bool Valid> struct Stage {
  static constexpr Message Reason{};
  static_assert(Valid, Reason);
  static_assert(Valid || !Valid, "literal");
  static_assert(Valid || !Valid);
};

//--- use.cpp
import M;
Stage<true> good;
Stage<false> bad; // expected-note {{in instantiation of template class 'Stage<false>' requested here}}
// expected-error@M.cppm:8 {{static assertion failed: mismatch}}
