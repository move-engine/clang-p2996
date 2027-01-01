// RUN: rm -rf %t
// RUN: split-file %s %t
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-module-interface %t/M.cppm -o %t/M.pcm
// RUN: %clang_cc1 -std=c++26 -freflection -freflection-latest -emit-llvm -O0 %t/M.pcm -o %t/M.ll

//--- M.cppm
export module M;

export int target_var = 42;

template <int &V>
struct Holder {
  static constexpr int value = 1;
};

constexpr unsigned kSubstitute = 23;

consteval auto make_holder() {
  decltype(^^int) args[1] = {^^target_var};
  return __metafunction(kSubstitute, ^^Holder, &args[0], 1, true);
}

export int read_holder() {
  constexpr auto H = make_holder();
  return [:H:]::value;
}
