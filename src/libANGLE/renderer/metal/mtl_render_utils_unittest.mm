//
// Copyright 2017 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Unit tests for code in mtl_render_utils.cpp
//

#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include "libANGLE/renderer/metal/mtl_render_utils.h"

namespace
{

using namespace rx::mtl;

TEST(MtlRendererUtils, GenerateLineStripIndicesFromLineLoopIndiciesPrimitiveRestart)
{
    constexpr uint32_t r = 0xffffffff;
    uint8_t indices[16]  = {0xff, 0xff, 0xff, 1, 2, 3, 0xff, 4, 5, 6, 0xff, 0xff, 0xff, 7, 8, 9};
    // clang-format off
    struct {
        uint32_t start;
        uint32_t count;
        uint32_t expectedOutputIndexCount;
        uint32_t expectedOutputIndices[32];
    } cases[] {
        // Consistency: no entires produces no entires.
        {0, 0, 0, {}},
        // Restarts only produces no entries.
        {0, 1, 0, {}},
        {0, 2, 0, {}},
        {0, 3, 0, {}},
        // Single index at end produces no indices.
        {0, 4, 0, {}},
        // Normal logic tests.
        {0, 5, 3, {1, 2, 1,}},
        {0, 6, 4, {1, 2, 3, 1,}},
        // Restart at end does not produce restart at end.
        {0, 7, 4, {1, 2, 3, 1,}},
        // Normal logic tests.
        {0, 8, 4, {1, 2, 3, 1,}},
        {0, 9, 8, {1, 2, 3, 1, r, 4, 5, 4,}},
        {0, 10, 9, {1, 2, 3, 1, r, 4, 5, 6, 4,}},
        {0, 11, 9, {1, 2, 3, 1, r, 4, 5, 6, 4,}},
        {0, 12, 9, {1, 2, 3, 1, r, 4, 5, 6, 4,}},
        {0, 13, 9, {1, 2, 3, 1, r, 4, 5, 6, 4,}},
        {0, 14, 9, {1, 2, 3, 1, r, 4, 5, 6, 4,}},
        {0, 15, 13, {1, 2, 3, 1, r, 4, 5, 6, 4, r, 7, 8, 7,}},
        {0, 16, 14, {1, 2, 3, 1, r, 4, 5, 6, 4, r, 7, 8, 9, 7,}},
        // Consistency: single index produces zero, since single index + restart does, too.
        {3, 1, 0, {}},
        // Two indices produces loop with three.
        {3, 2, 3, {1, 2, 1,}},
        // Single index + restart produces zero.
        {5, 2, 0, {}}
    };
    // clang-format on
    for (auto &tc : cases)
    {
        SCOPED_TRACE((std::stringstream() << "start:" << tc.start << " count:" << tc.count).str());
        uint32_t outputIndices[32]{};
        uint32_t outputIndexCount = GenerateLineStripIndicesFromLineLoopIndicies(
            indices + tc.start, tc.count, true, outputIndices);
        EXPECT_EQ(tc.expectedOutputIndexCount, outputIndexCount);
        EXPECT_THAT(outputIndices, testing::ElementsAreArray(tc.expectedOutputIndices));
    }
}

TEST(MtlRendererUtils, GenerateLineStripIndicesFromLineLoopIndiciesNoPrimitiveRestart)
{
    uint8_t indices[16] = {0xff, 0xff, 0xff, 1, 2, 3, 0xff, 4, 5, 6, 0xff, 0xff, 0xff, 7, 8, 9};
    // clang-format off
    struct {
        uint32_t start;
        uint32_t count;
        uint32_t expectedOutputIndexCount;
        uint32_t expectedOutputIndices[32];
    }cases[] {
        // Consistency: no indices produces no indices.
        {0, 0, 0, {}},
        // Consistency: 1 entry produces no indices.
        {0, 1, 0, {}},
        // Normal logic: n entries produces n+1 entries, loops to first.
        {0, 2, 3, {0xff, 0xff, 0xff,}},
        {0, 3, 4, {0xff, 0xff, 0xff, 0xff,}},
        {0, 16, 17, {0xff, 0xff, 0xff, 1, 2, 3, 0xff, 4, 5, 6, 0xff, 0xff, 0xff, 7, 8, 9, 0xff,}},
        {3, 3, 4, {1, 2, 3, 1,}},
    };
    // clang-format on
    for (auto &tc : cases)
    {
        SCOPED_TRACE((std::stringstream() << "start:" << tc.start << " count:" << tc.count).str());
        uint32_t outputIndices[32]{};
        uint32_t outputIndexCount = GenerateLineStripIndicesFromLineLoopIndicies(
            indices + tc.start, tc.count, false, outputIndices);
        EXPECT_EQ(tc.expectedOutputIndexCount, outputIndexCount);
        EXPECT_THAT(outputIndices, testing::ElementsAreArray(tc.expectedOutputIndices));
    }
}

TEST(MtlRendererUtils, GenerateTriangleIndicesFromFanIndicesPrimitiveRestart)
{
    uint8_t indices[16] = {0xff, 0xff, 0xff, 1, 2, 3, 4, 0xff, 5, 6, 7, 8, 9, 0xff, 0xff};
    // clang-format off
    struct {
        uint32_t start;
        uint32_t count;
        uint32_t expectedOutputIndexCount;
        uint32_t expectedOutputIndices[48];
    } cases[] {
        // Consistency: no entires produces no entires.
        { 0, 0, 0, { 0, } },
        { 0, 1, 0, { 0, } },
        { 0, 2, 0, { 0, } },
        // Normal logic: n entries produces n+1 entries, loops to first.
        { 0, 3, 0, { 0 } },
        { 0, 4, 0, { 0 } },
        { 0, 5, 0, { 0 } },
        { 0, 6, 3, { 1, 2, 3 } },
        { 0, 7, 6, { 1, 2, 3, 1, 3, 4 } },
        { 0, 8, 6, { 1, 2, 3, 1, 3, 4 } },
        { 0, 9, 6, { 1, 2, 3, 1, 3, 4 } },
        { 0, 10, 6, { 1, 2, 3, 1, 3, 4 } },
        { 0, 11, 9, { 1, 2, 3, 1, 3, 4, 5, 6, 7} },
        { 0, 12, 12, { 1, 2, 3, 1, 3, 4, 5, 6, 7, 5, 7, 8} },
        { 0, 13, 15, { 1, 2, 3, 1, 3, 4, 5, 6, 7, 5, 7, 8, 5, 8, 9 }},
        { 0, 14, 15, { 1, 2, 3, 1, 3, 4, 5, 6, 7, 5, 7, 8, 5, 8, 9 }},
        { 0, 15, 15, { 1, 2, 3, 1, 3, 4, 5, 6, 7, 5, 7, 8, 5, 8, 9 }},
    };
    // clang-format on
    for (auto &tc : cases)
    {
        SCOPED_TRACE((std::stringstream() << "start:" << tc.start << " count:" << tc.count).str());
        uint32_t outputIndices[48]{};
        uint32_t outputIndexCount = GenerateTriangleIndicesFromFanIndices(
            indices + tc.start, tc.count, true, outputIndices);
        EXPECT_EQ(tc.expectedOutputIndexCount, outputIndexCount);
        EXPECT_THAT(outputIndices, testing::ElementsAreArray(tc.expectedOutputIndices));
    }
}

}  // namespace
