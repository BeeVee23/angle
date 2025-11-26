//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// struct_utils:
//   Struct helper functions.
//

#ifndef COMMON_STRUCT_UTIL_H_
#define COMMON_STRUCT_UTIL_H_

#include <string.h>

#include <compare>
#include <type_traits>

#include "common/unsafe_buffers.h"

namespace angle
{

// A class that ensures the wrapped class is safe to memset and memcpy. Upon construction,
// it memsets the entire wrapped class to zero, including padding bytes. It also provides
// copy constructors and copy-assignment operators that use a single memcpy() to move the
// wrapped class.
template <typename Wrapped>
class ZeroedStruct
{
  public:
    ZeroedStruct()
    {
        // Ensure no virtual functions exist, which means no vtable to clobber.
        static_assert(!std::has_virtual_destructor<Wrapped>::value,
                      "Wrapped class cannot have a virtual destructor; memset might corrupt vptr.");
        static_assert(!std::is_polymorphic<Wrapped>::value,
                      "Wrapped class cannot be polymorphic (have virtual functions); memset might "
                      "corrupt vptr.");

        // Ensure the class has a trivial default destructor.
        static_assert(
            std::is_trivially_destructible<Wrapped>::value,
            "Wrapped class must have a trivial destructor for safe memset initialization.");

        // Ensure the type is a standard-layout.
        // This guarantees a predictable memory layout and that all-bits-zero is a valid state.
        static_assert(std::is_standard_layout<Wrapped>::value,
                      "Wrapped class must be standard layout for safe memset "
                      "initialization/interoperability.");

        // Perform the zeroing of the entire object, including padding bytes.
        // SAFETY: compiler-deduced size plus the static_asserts above.
        ANGLE_UNSAFE_BUFFERS(memset(&wrapped_, 0, sizeof(Wrapped)));
    }

    ZeroedStruct(const ZeroedStruct &other)
    {
        // SAFETY: compiler-deduced size plus the static_asserts above.
        ANGLE_UNSAFE_BUFFERS(memcpy(&wrapped_, &other.wrapped_, sizeof(Wrapped)));
    }

    ZeroedStruct &operator=(const ZeroedStruct &other)
    {
        if (this != &other)
        {
            // SAFETY: compiler-deduced size plus the static_asserts above.
            ANGLE_UNSAFE_BUFFERS(memcpy(&wrapped_, &other.wrapped_, sizeof(Wrapped)));
        }
        return *this;
    }

    Wrapped *operator->() { return &wrapped_; }
    const Wrapped *operator->() const { return &wrapped_; }

    friend bool operator==(const ZeroedStruct &lhs, const ZeroedStruct &rhs)
    {
        // SAFETY: compiler-deduced sizes.
        return ANGLE_UNSAFE_BUFFERS(memcmp(&lhs.wrapped_, &rhs.wrapped_, sizeof(Wrapped))) == 0;
    }

    friend std::strong_ordering operator<=>(const ZeroedStruct &lhs, const ZeroedStruct &rhs)
    {
        // SAFETY: compiler-deduced sizes.
        const int result =
            ANGLE_UNSAFE_BUFFERS(memcmp(&lhs.wrapped_, &rhs.wrapped_, sizeof(Wrapped)));
        if (result < 0)
        {
            return std::strong_ordering::less;
        }
        if (result > 0)
        {
            return std::strong_ordering::greater;
        }
        return std::strong_ordering::equal;
    }

  private:
    Wrapped wrapped_;
};

}  // namespace angle

#endif  // COMMON_STRUCT_UTIL_H_
