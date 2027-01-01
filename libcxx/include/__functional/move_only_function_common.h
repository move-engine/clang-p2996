//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___FUNCTIONAL_MOVE_ONLY_FUNCTION_COMMON_H
#define _LIBCPP___FUNCTIONAL_MOVE_ONLY_FUNCTION_COMMON_H

#include <__config>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 23 && _LIBCPP_HAS_EXPERIMENTAL_MOVE_ONLY_FUNCTION

_LIBCPP_BEGIN_NAMESPACE_STD

template <class>
class move_only_function;

template <class>
inline constexpr bool __is_move_only_function_v = false;

template <class _Sig>
inline constexpr bool __is_move_only_function_v<move_only_function<_Sig>> = true;

template <class _BufferT, class _ReturnT, bool _Noex, class... _ArgTypes>
struct _MoveOnlyFunctionVTable {
  using _CallFunc _LIBCPP_NODEBUG = _ReturnT(_BufferT&, _ArgTypes&&...) noexcept(_Noex);
  using _MoveFunc _LIBCPP_NODEBUG = void(_BufferT&, _BufferT&) noexcept;
  using _DestroyFunc _LIBCPP_NODEBUG = void(_BufferT&) noexcept;

  _CallFunc* __call_;
  _MoveFunc* __move_;
  _DestroyFunc* __destroy_;
};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 23 && _LIBCPP_HAS_EXPERIMENTAL_MOVE_ONLY_FUNCTION

#endif // _LIBCPP___FUNCTIONAL_MOVE_ONLY_FUNCTION_COMMON_H
