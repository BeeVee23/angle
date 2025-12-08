//
// Copyright 2015 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// BinaryStream_unittest.cpp: Unit tests of the binary stream classes.

#ifdef UNSAFE_BUFFERS_BUILD
#    pragma allow_unsafe_buffers
#endif

#include "common/BinaryStream.h"

#include <vector>

#include "common/span.h"
#include "common/unsafe_buffers.h"
#include "gtest/gtest.h"

namespace angle
{

// Test that errors are properly generated for overflows.
TEST(BinaryInputStream, Overflow)
{
    const uint8_t goodValue = 2;
    const uint8_t badValue  = 255;

    const size_t dataSize = 1024;
    const size_t slopSize = 1024;

    std::vector<uint8_t> data(dataSize + slopSize);
    angle::Span<uint8_t> good_data = angle::Span(data).first(dataSize);
    angle::Span<uint8_t> bad_data  = angle::Span(data).subspan(dataSize);
    std::fill(good_data.begin(), good_data.end(), goodValue);
    std::fill(bad_data.begin(), bad_data.end(), badValue);

    auto checkDataIsSafe = [=](uint8_t item) { return item == goodValue; };

    {
        // One large read
        std::vector<uint8_t> outputData(dataSize);
        gl::BinaryInputStream stream(good_data);
        stream.readBytes(outputData);
        ASSERT_FALSE(stream.error());
        ASSERT_TRUE(std::all_of(outputData.begin(), outputData.end(), checkDataIsSafe));
        ASSERT_TRUE(stream.endOfStream());
    }

    {
        // Two half-sized reads
        std::vector<uint8_t> outputData(dataSize);
        gl::BinaryInputStream stream(good_data);
        stream.readBytes(angle::Span(outputData).first(dataSize / 2));
        ASSERT_FALSE(stream.error());
        stream.readBytes(angle::Span(outputData).subspan(dataSize / 2));
        ASSERT_FALSE(stream.error());
        ASSERT_TRUE(std::all_of(outputData.begin(), outputData.end(), checkDataIsSafe));
        ASSERT_TRUE(stream.endOfStream());
    }

    {
        // One large read that is too big
        std::vector<uint8_t> outputData(dataSize + 1);
        gl::BinaryInputStream stream(good_data);
        stream.readBytes(outputData);
        ASSERT_TRUE(stream.error());
    }

    {
        // Two reads, one that overflows the offset
        std::vector<uint8_t> outputData(dataSize - 1);
        gl::BinaryInputStream stream(good_data);
        stream.readBytes(outputData);
        ASSERT_FALSE(stream.error());
        // SAFETY: required for test, span is not legitimate.
        stream.readBytes(
            angle::Span(outputData.data(), std::numeric_limits<size_t>::max() - dataSize - 2));
        ASSERT_TRUE(stream.error());
    }
}

// Test that readVector and writeVector match.
TEST(BinaryStream, IntVector)
{
    std::vector<unsigned int> writeData = {1, 2, 3, 4, 5};
    std::vector<unsigned int> readData;

    gl::BinaryOutputStream out;
    out.writeVector(writeData);

    gl::BinaryInputStream in(out.data_span());
    in.readVector(&readData);

    ASSERT_EQ(writeData.size(), readData.size());

    for (size_t i = 0; i < writeData.size(); ++i)
    {
        ASSERT_EQ(writeData[i], readData[i]);
    }
}
}  // namespace angle
