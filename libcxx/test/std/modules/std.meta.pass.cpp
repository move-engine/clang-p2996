//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17, c++20
// UNSUPPORTED: clang-modules-build
// UNSUPPORTED: gcc

// XFAIL: has-no-cxx-module-support

// MODULE_DEPENDENCIES: std
// ADDITIONAL_COMPILE_FLAGS: -freflection-latest
// ADDITIONAL_COMPILE_FLAGS: -fentity-proxy-reflection

import std;

struct reflected_type {
  int field;
};

struct [[=42, =1.0f]] annotated_type {};
struct [[nodiscard]] attributed_type {};

constexpr std::meta::info reflected = ^^reflected_type;

static_assert(std::meta::is_class_type(reflected));
static_assert(std::meta::identifier_of(reflected) == "reflected_type");

consteval bool test_members() {
  auto members = std::meta::nonstatic_data_members_of(
      reflected, std::meta::access_context::unchecked());
  static_assert(std::meta::reflection_range<decltype(members)>);
  return members.size() == 1 &&
         std::meta::identifier_of(members[0]) == "field";
}

static_assert(test_members());

static_assert(std::meta::annotations_of_with_type(
                  ^^annotated_type, ^^int).size() == 1);
static_assert(std::meta::extract<int>(
                  std::meta::annotations_of_with_type(
                      ^^annotated_type, ^^int)[0]) == 42);

template <std::meta::info entity, std::meta::info annotation>
constexpr bool has_annotation = [] {
  return !(std::define_static_array(
               std::meta::annotations_of(entity, annotation)) |
           std::views::filter([=](const auto& value) {
             return std::meta::type_of(value) == annotation;
           }))
              .empty();
}();

static_assert(has_annotation<^^annotated_type, ^^int>);
static_assert(!has_annotation<^^annotated_type, ^^double>);

static_assert(std::meta::attributes_of(^^attributed_type).size() == 1);
static_assert(std::meta::is_attribute(
                  std::meta::attributes_of(^^attributed_type)[0]));

constexpr auto static_array = std::define_static_array(std::array{1, 2, 3});
static_assert(static_array.size() == 3);
static_assert(static_array[0] == 1 && static_array[2] == 3);
static_assert(std::string_view(std::define_static_string("module std")) ==
              "module std");

int main(int, char**) {
  std::vector<int> values;
  std::println("{}", values.size());
  return 0;
}
