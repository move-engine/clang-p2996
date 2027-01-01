//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: c++03, c++11, c++14, c++17

#include <functional>
#include "test_macros.h"

#if TEST_STD_VER < 23 || !_LIBCPP_HAS_EXPERIMENTAL_MOVE_ONLY_FUNCTION
using Fn = std::move_only_function<void()>; // expected-error {{no template named 'move_only_function' in namespace 'std'}}
#else
// expected-no-diagnostics
using Fn = std::move_only_function<void()>;
#endif
