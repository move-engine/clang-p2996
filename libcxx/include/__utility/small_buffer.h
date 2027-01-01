//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___UTILITY_SMALL_BUFFER_H
#define _LIBCPP___UTILITY_SMALL_BUFFER_H

#include <__config>
#include <__cstddef/byte.h>
#include <__cstddef/size_t.h>
#include <__memory/construct_at.h>
#include <__new/allocate.h>
#include <__new/launder.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_trivially_constructible.h>
#include <__type_traits/is_trivially_destructible.h>
#include <__utility/exception_guard.h>
#include <__utility/forward.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 23

// __small_buffer is a helper class to perform the well known SBO (small buffer optimization). It is mainly useful to
// allow type-erasing classes like move_only_function to store small objects in a local buffer without requiring an
// allocation.
//
// The caller tracks the stored type and uses it when moving or destroying the target. Do not copy the bytes of
// the buffer: they provide storage but copying them does not start the target's lifetime.

_LIBCPP_BEGIN_NAMESPACE_STD

template <size_t _BufferSize, size_t _BufferAlignment>
class __small_buffer {
  static_assert(_BufferSize >= sizeof(void*) && _BufferAlignment >= alignof(void*));

  template <class _Tp>
  _LIBCPP_HIDE_FROM_ABI _Tp* __address() noexcept {
    return reinterpret_cast<_Tp*>(__buffer_);
  }

public:
  template <class _Tp, class _Decayed = decay_t<_Tp>>
  static constexpr bool __fits_in_buffer =
      is_trivially_move_constructible_v<_Decayed> && is_trivially_destructible_v<_Decayed> &&
      sizeof(_Decayed) <= _BufferSize && alignof(_Decayed) <= _BufferAlignment;

  _LIBCPP_HIDE_FROM_ABI __small_buffer()           = default;
  __small_buffer(const __small_buffer&)            = delete;
  __small_buffer& operator=(const __small_buffer&) = delete;
  _LIBCPP_HIDE_FROM_ABI ~__small_buffer()          = default;

  template <class _Stored>
  _LIBCPP_HIDE_FROM_ABI _Stored* __get() noexcept {
    if constexpr (__fits_in_buffer<_Stored>)
      return std::launder(__address<_Stored>());
    else
      return static_cast<_Stored*>(*std::launder(__address<void*>()));
  }

  template <class _Stored, class... _Args>
  _LIBCPP_HIDE_FROM_ABI void __construct(_Args&&... __args) {
    if constexpr (__fits_in_buffer<_Stored>) {
      std::construct_at(__address<_Stored>(), std::forward<_Args>(__args)...);
    } else {
      _Stored* __allocation = std::__libcpp_allocate<_Stored>(__element_count(1));
      auto __guard = std::__make_exception_guard(
          [&] { std::__libcpp_deallocate<_Stored>(__allocation, __element_count(1)); });
      std::construct_at(__allocation, std::forward<_Args>(__args)...);
      std::construct_at(__address<void*>(), static_cast<void*>(__allocation));
      __guard.__complete();
    }
  }

  template <class _Stored>
  _LIBCPP_HIDE_FROM_ABI void __move_to(__small_buffer& __dest) noexcept {
    if constexpr (__fits_in_buffer<_Stored>) {
      _Stored* __target = __get<_Stored>();
      std::construct_at(__dest.__address<_Stored>(), std::move(*__target));
      std::destroy_at(__target);
    } else {
      void** __ptr = std::launder(__address<void*>());
      std::construct_at(__dest.__address<void*>(), *__ptr);
      std::destroy_at(__ptr);
    }
  }

  template <class _Stored>
  _LIBCPP_HIDE_FROM_ABI void __destroy() noexcept {
    _Stored* __target = __get<_Stored>();
    if constexpr (!__fits_in_buffer<_Stored>)
      std::destroy_at(std::launder(__address<void*>()));
    std::destroy_at(__target);
    if constexpr (!__fits_in_buffer<_Stored>)
      std::__libcpp_deallocate<_Stored>(__target, __element_count(1));
  }

private:
  alignas(_BufferAlignment) byte __buffer_[_BufferSize];
};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 23

#endif // _LIBCPP___UTILITY_SMALL_BUFFER_H
