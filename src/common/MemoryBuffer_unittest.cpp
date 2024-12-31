//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Unit tests for ANGLE's MemoryBuffer class.
//

#include "common/MemoryBuffer.h"

#include <gtest/gtest.h>

using namespace angle;

namespace
{

// Test usage of MemoryBuffer with multiple resizes
TEST(MemoryBufferTest, MultipleResizes)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 100u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 400u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 100u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 400u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 100u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 800u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 200u);
#endif  // ANGLE_ENABLE_ASSERTS
}

// Test usage of MemoryBuffer with reserve and then multiple resizes
TEST(MemoryBufferTest, ReserveThenResize)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.reserve(300));
    ASSERT_EQ(buffer.size(), 0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 700u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 100u);
#endif  // ANGLE_ENABLE_ASSERTS
}

// Test usage of MemoryBuffer with clearAndReserve and then multiple resizes
TEST(MemoryBufferTest, ClearAndReserveThenResize)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.clearAndReserve(300));
    ASSERT_EQ(buffer.size(), 0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 300u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(buffer.clearAndReserve(400));
    ASSERT_EQ(buffer.size(), 0u);

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(buffer.getTotalAllocatedBytes(), 700u);
    ASSERT_EQ(buffer.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS
}

// Test appending and destroying MemoryBuffer
TEST(MemoryBufferTest, AppendAndDestroy)
{
    MemoryBuffer bufferSrc;
    MemoryBuffer bufferDst;

    ASSERT_TRUE(bufferSrc.clearAndReserve(100));
    ASSERT_EQ(bufferSrc.size(), 0u);

    ASSERT_TRUE(bufferSrc.resize(100));
    ASSERT_EQ(bufferSrc.size(), 100u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(bufferSrc.getTotalAllocatedBytes(), 100u);
    ASSERT_EQ(bufferSrc.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(bufferDst.clearAndReserve(200));
    ASSERT_EQ(bufferDst.size(), 0u);

    ASSERT_TRUE(bufferDst.resize(100));
    ASSERT_EQ(bufferDst.size(), 100u);
    ASSERT_TRUE(bufferDst.append(bufferSrc));
    ASSERT_EQ(bufferDst.size(), 200u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(bufferDst.getTotalAllocatedBytes(), 200u);
    ASSERT_EQ(bufferDst.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(bufferDst.append(bufferSrc));
    ASSERT_EQ(bufferDst.size(), 300u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(bufferDst.getTotalAllocatedBytes(), 500u);
    ASSERT_EQ(bufferDst.getTotalCopiedBytes(), 200u);
#endif  // ANGLE_ENABLE_ASSERTS

    ASSERT_TRUE(bufferDst.append(bufferDst));
    ASSERT_EQ(bufferDst.size(), 600u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(bufferDst.getTotalAllocatedBytes(), 1100u);
    ASSERT_EQ(bufferDst.getTotalCopiedBytes(), 500u);
#endif  // ANGLE_ENABLE_ASSERTS

    bufferDst.destroy();
    ASSERT_EQ(bufferDst.size(), 0u);
#if defined(ANGLE_ENABLE_ASSERTS)
    ASSERT_EQ(bufferDst.getTotalAllocatedBytes(), 0u);
    ASSERT_EQ(bufferDst.getTotalCopiedBytes(), 0u);
#endif  // ANGLE_ENABLE_ASSERTS
}

}  // namespace
