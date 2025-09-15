//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Span.h:
//   Basic implementation of C++20's span.
//

#ifndef COMMON_SPAN_H_
#define COMMON_SPAN_H_

#ifdef UNSAFE_BUFFERS_BUILD
#    pragma allow_unsafe_buffers
#endif

#include <algorithm>
#include <span>
#include <type_traits>

#include "common/log_utils.h"

namespace angle
{

template <typename T, size_t N = std::dynamic_extent>
using Span = std::span<T, N>;

}  // namespace angle

namespace std
{

template <typename T, typename U, size_t N, size_t M>
inline constexpr bool operator==(span<T, N> lhs, span<U, M> rhs)
{
    return lhs.size() == rhs.size() && std::equal(lhs.begin(), lhs.end(), rhs.begin());
}

}  // namespace std
#endif  // COMMON_SPAN_
