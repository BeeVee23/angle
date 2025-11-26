// Copyright 2025 The ANGLE Project Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "common/span_util.h"

#include <array>
#include <vector>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace angle
{
namespace
{

// Test that spancpy() can copy two same-size spans.
TEST(Spancpy, FitsEntirely)
{
    std::vector<char> src(4, 'A');
    std::vector<char> dst(4, 'B');
    angle::spancpy(angle::Span(dst), angle::Span(src));
    EXPECT_EQ(dst[0], 'A');
    EXPECT_EQ(dst[1], 'A');
    EXPECT_EQ(dst[2], 'A');
    EXPECT_EQ(dst[3], 'A');
}

// Test that spancpy() can copy a smaller span into a larger one.
TEST(Spancpy, FitsWithin)
{
    std::vector<char> src(2, 'A');
    std::vector<char> dst(4, 'B');
    // Also show that a const src argument is acceptable.
    angle::spancpy(angle::Span(dst).subspan<1u>(), angle::Span<const char>(src));
    EXPECT_EQ(dst[0], 'B');
    EXPECT_EQ(dst[1], 'A');
    EXPECT_EQ(dst[2], 'A');
    EXPECT_EQ(dst[3], 'B');
}

// Test that spancpy() tolerates empty src arguments.
TEST(Spancpy, EmptyCopyWithin)
{
    std::vector<char> src(2, 'A');
    std::vector<char> dst(4, 'B');
    angle::spancpy(angle::Span(dst).subspan<1u>(), angle::Span(src).subspan<2u>());
    EXPECT_EQ(dst[0], 'B');
    EXPECT_EQ(dst[1], 'B');
    EXPECT_EQ(dst[2], 'B');
    EXPECT_EQ(dst[3], 'B');
}

// Test that spancpy() tolerates copies between two empty spans.
TEST(Spancpy, EmptyCopyToEmpty)
{
    std::vector<char> src(2, 'A');
    std::vector<char> dst(4, 'B');
    angle::spancpy(angle::Span(dst).subspan<4u>(), angle::Span(src).subspan<2u>());
    EXPECT_EQ(dst[0], 'B');
    EXPECT_EQ(dst[1], 'B');
    EXPECT_EQ(dst[2], 'B');
    EXPECT_EQ(dst[3], 'B');
}

// Test that spanmove() actually moves characters.
TEST(Spanmove, FitsWithin)
{
    std::vector<char> src(2, 'A');
    std::vector<char> dst(4, 'B');
    // Also show that a const src argument is acceptable.
    angle::spanmove(angle::Span(dst).subspan<1u>(), angle::Span<const char>(src));
    EXPECT_EQ(dst[0], 'B');
    EXPECT_EQ(dst[1], 'A');
    EXPECT_EQ(dst[2], 'A');
    EXPECT_EQ(dst[3], 'B');
}

// Test that spanset() tolerates setting into an empty span.
TEST(Spanset, AllowsEmpty)
{
    angle::Span<unsigned int> empty;
    angle::spanset(empty, 0xff);
}

// Test that spanse() writes all the bytes of a larger type.
TEST(Spanset, WritesAll)
{
    std::vector<uint32_t> dst(2);
    angle::spanset(angle::Span(dst), 0xff);
    EXPECT_EQ(dst[0], 0xffffffff);
    EXPECT_EQ(dst[1], 0xffffffff);
}

}  // namespace
}  // namespace angle
