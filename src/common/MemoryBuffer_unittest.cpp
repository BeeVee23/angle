//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Unit tests for ANGLE's MemoryBuffer class.
//

#include "common/MemoryBuffer.h"

#include <array>

#include "common/span.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

using namespace angle;

namespace
{

// Test usage of MemoryBuffer with multiple resizes and chunks rounded up
// to 8 byte multiples
TEST(MemoryBuffer, MultipleResizes)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(104u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(101));
    ASSERT_EQ(buffer.size(), 101u);
    buffer.assertTotalAllocatedBytes(104u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(102));
    ASSERT_EQ(buffer.size(), 102u);
    buffer.assertTotalAllocatedBytes(104u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(103));
    ASSERT_EQ(buffer.size(), 103u);
    buffer.assertTotalAllocatedBytes(104u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(104));
    ASSERT_EQ(buffer.size(), 104u);
    buffer.assertTotalAllocatedBytes(104u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
    buffer.assertTotalAllocatedBytes(408u);
    buffer.assertTotalCopiedBytes(104u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(408u);
    buffer.assertTotalCopiedBytes(104u);

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
    buffer.assertTotalAllocatedBytes(808u);
    buffer.assertTotalCopiedBytes(204u);
}

// Test usage of MemoryBuffer with reserve and then multiple resizes with
// chunks rounded up to 8 byte multiples
TEST(MemoryBuffer, ReserveThenResize)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.reserve(300));
    ASSERT_EQ(buffer.size(), 0u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
    buffer.assertTotalAllocatedBytes(704u);
    buffer.assertTotalCopiedBytes(100u);
}

// Test usage of MemoryBuffer with clearAndReserve and then multiple resizes with
// chunks rounded up to 8 byte multiples
TEST(MemoryBuffer, ClearAndReserveThenResize)
{
    MemoryBuffer buffer;

    ASSERT_TRUE(buffer.clearAndReserve(300));
    ASSERT_EQ(buffer.size(), 0u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(300));
    ASSERT_EQ(buffer.size(), 300u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(100));
    ASSERT_EQ(buffer.size(), 100u);
    buffer.assertTotalAllocatedBytes(304u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.clearAndReserve(400));
    ASSERT_EQ(buffer.size(), 0u);
    buffer.assertTotalAllocatedBytes(704u);
    buffer.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(buffer.resize(400));
    ASSERT_EQ(buffer.size(), 400u);
    buffer.assertTotalAllocatedBytes(704u);
    buffer.assertTotalCopiedBytes(0u);
}

// Test appending and destroying MemoryBuffer
TEST(MemoryBuffer, AppendAndDestroy)
{
    std::array<const uint8_t, 100> rawData = {};

    MemoryBuffer bufferSrc;
    MemoryBuffer bufferDst;

    ASSERT_TRUE(bufferSrc.clearAndReserve(100));
    ASSERT_EQ(bufferSrc.size(), 0u);

    ASSERT_TRUE(bufferSrc.resize(100));
    ASSERT_EQ(bufferSrc.size(), 100u);
    bufferSrc.assertTotalAllocatedBytes(104u);
    bufferSrc.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(bufferDst.clearAndReserve(200));
    ASSERT_EQ(bufferDst.size(), 0u);

    ASSERT_TRUE(bufferDst.resize(100));
    ASSERT_EQ(bufferDst.size(), 100u);
    ASSERT_TRUE(bufferDst.appendSpan(rawData));
    ASSERT_EQ(bufferDst.size(), 200u);
    bufferDst.assertTotalAllocatedBytes(200u);
    bufferDst.assertTotalCopiedBytes(0u);

    ASSERT_TRUE(bufferDst.append(bufferSrc));
    ASSERT_EQ(bufferDst.size(), 300u);
    bufferDst.assertTotalAllocatedBytes(504u);
    bufferDst.assertTotalCopiedBytes(200u);

    ASSERT_TRUE(bufferDst.append(bufferDst));
    ASSERT_EQ(bufferDst.size(), 600u);
    bufferDst.assertTotalAllocatedBytes(1104u);
    bufferDst.assertTotalCopiedBytes(500u);

    bufferDst.destroy();
    ASSERT_EQ(bufferDst.size(), 0u);
    bufferDst.assertTotalAllocatedBytes(0u);
    bufferDst.assertTotalCopiedBytes(0u);
}

// Test that the span() method returns entire buffer.
TEST(MemoryBuffer, Span)
{
    MemoryBuffer buf;
    {
        Span<uint8_t> s = buf.span();
        EXPECT_EQ(s.size(), 0u);
        EXPECT_EQ(s.data(), nullptr);
    }
    ASSERT_TRUE(buf.resize(2u));
    {
        Span<uint8_t> s = buf.span();
        EXPECT_EQ(s.size(), 2u);
        EXPECT_EQ(s.data(), buf.data());
    }
}

// Test that the subspan() method returns correct portion of buffer.
TEST(MemoryBuffer, Subspan)
{
    MemoryBuffer buf;
    {
        Span<uint8_t> s = buf.subspan(0);
        EXPECT_EQ(s.size(), 0u);
        EXPECT_EQ(s.data(), nullptr);
    }
    {
        Span<uint8_t> s = buf.subspan(0, 0);
        EXPECT_EQ(s.size(), 0u);
        EXPECT_EQ(s.data(), nullptr);
    }
    ASSERT_TRUE(buf.resize(4u));
    for (size_t i = 0; i < buf.size(); ++i)
    {
        buf[i] = i;
    }
    {
        Span<uint8_t> s = buf.subspan(0, 0);
        EXPECT_EQ(s.size(), 0u);
    }
    {
        Span<uint8_t> s = buf.subspan(2, 0);
        EXPECT_THAT(s.size(), 0u);
    }
    {
        Span<uint8_t> s = buf.subspan(0, 1);
        EXPECT_THAT(s, testing::ElementsAre(0u));
    }
    {
        Span<uint8_t> s = buf.subspan(1, 2);
        EXPECT_THAT(s, testing::ElementsAre(1u, 2u));
    }
    {
        Span<uint8_t> s = buf.subspan(3);
        EXPECT_THAT(s, testing::ElementsAre(3u));
    }
    {
        Span<uint8_t> s = buf.subspan(4);
        EXPECT_THAT(s.size(), 0u);
    }
}

// Test that the first() method returns correct portion of buffer.
TEST(MemoryBuffer, First)
{
    MemoryBuffer buf;
    {
        Span<uint8_t> s = buf.first(0);
        EXPECT_EQ(s.size(), 0u);
        EXPECT_EQ(s.data(), nullptr);
    }
    ASSERT_TRUE(buf.resize(4u));
    for (size_t i = 0; i < buf.size(); ++i)
    {
        buf[i] = i;
    }
    {
        Span<uint8_t> s = buf.first(0);
        EXPECT_EQ(s.size(), 0u);
    }
    {
        Span<uint8_t> s = buf.first(2u);
        EXPECT_THAT(s, testing::ElementsAre(0u, 1u));
    }
}

// Test that the last() method returns correct portion of buffer.
TEST(MemoryBuffer, Last)
{
    MemoryBuffer buf;
    {
        Span<uint8_t> s = buf.last(0);
        EXPECT_EQ(s.size(), 0u);
        EXPECT_EQ(s.data(), nullptr);
    }
    ASSERT_TRUE(buf.resize(4u));
    for (size_t i = 0; i < buf.size(); ++i)
    {
        buf[i] = i;
    }
    {
        Span<uint8_t> s = buf.last(0);
        EXPECT_EQ(s.size(), 0u);
    }
    {
        Span<uint8_t> s = buf.last(2u);
        EXPECT_THAT(s, testing::ElementsAre(2u, 3u));
    }
}

// Test that filling a memory buffer writes the expected value.
TEST(MemoryBuffer, Fill)
{
    MemoryBuffer buf;

    // Test fill is a no-op on an empty buffer.
    buf.fill(0x41);

    ASSERT_TRUE(buf.resize(2));
    buf.fill(0x41);
    EXPECT_EQ(0x41u, buf[0]);
    EXPECT_EQ(0x41u, buf[1]);
}

}  // namespace
