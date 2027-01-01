// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___MEMORY_START_LIFETIME_AS_ARRAY_H
#define _LIBCPP___MEMORY_START_LIFETIME_AS_ARRAY_H

#include <__config>
#include <__cstddef/size_t.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 23 && defined(_LIBCPP_ENABLE_ARRAY_LIFETIME_PROTOTYPE) && \
    _LIBCPP_ENABLE_ARRAY_LIFETIME_PROTOTYPE && defined(__linux__) && defined(__x86_64__) && \
    __SIZEOF_SIZE_T__ == 8 && __has_builtin(__builtin_start_lifetime_as_array)
#  define _LIBCPP_HAS_START_LIFETIME_AS_ARRAY_PROTOTYPE 1
#else
#  define _LIBCPP_HAS_START_LIFETIME_AS_ARRAY_PROTOTYPE 0
#endif

#if _LIBCPP_HAS_START_LIFETIME_AS_ARRAY_PROTOTYPE

_LIBCPP_BEGIN_NAMESPACE_STD

template <class _Tp>
_LIBCPP_HIDE_FROM_ABI _Tp* start_lifetime_as_array(void* __ptr, size_t __count) noexcept {
  return __builtin_start_lifetime_as_array(static_cast<_Tp*>(__ptr), __count);
}

template <class _Tp>
_LIBCPP_HIDE_FROM_ABI const _Tp* start_lifetime_as_array(const void* __ptr, size_t __count) noexcept {
  return __builtin_start_lifetime_as_array(static_cast<const _Tp*>(__ptr), __count);
}

template <class _Tp>
_LIBCPP_HIDE_FROM_ABI volatile _Tp* start_lifetime_as_array(volatile void* __ptr, size_t __count) noexcept {
  return __builtin_start_lifetime_as_array(static_cast<volatile _Tp*>(__ptr), __count);
}

template <class _Tp>
_LIBCPP_HIDE_FROM_ABI const volatile _Tp* start_lifetime_as_array(const volatile void* __ptr, size_t __count) noexcept {
  return __builtin_start_lifetime_as_array(static_cast<const volatile _Tp*>(__ptr), __count);
}

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_HAS_START_LIFETIME_AS_ARRAY_PROTOTYPE

#endif // _LIBCPP___MEMORY_START_LIFETIME_AS_ARRAY_H
