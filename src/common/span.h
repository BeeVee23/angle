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

#include "absl/types/span.h"

namespace angle
{

template <typename T>
using Span = absl::Span<T>;

}  // namespace angle

#endif  // COMMON_SPAN_
