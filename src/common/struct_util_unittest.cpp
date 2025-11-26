//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// struct_util_unittests:
//   Unit tests for the struct utils.
//

#include "common/struct_util.h"

#include <stdint.h>

#include "common/unsafe_buffers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

using namespace angle;

namespace
{

struct NonZeroed
{
    char c;
    int i;
    short s;
};

struct Zeroed : public ZeroedStruct<Zeroed>
{
    char c;
    int i;
    short s;
};

static_assert(sizeof(NonZeroed) == sizeof(Zeroed));

// Test that the default ctor zeroes the memory.
TEST(StructUtilTest, DefaultConstruct)
{
    uint8_t storage[12] = {
        0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41,
    };

    static_assert(sizeof(storage) == sizeof(Zeroed));

    // Placement new on top of the initialized array.
    auto *ptr = new (static_cast<void *>(storage)) Zeroed;
    EXPECT_EQ(static_cast<void *>(ptr), static_cast<void *>(storage));
    EXPECT_THAT(storage, testing::Each(testing::Eq(0)));
}

// Test that the copy constructor copies all the memory, including pads
TEST(StructUtilTest, CopyConstruct)
{
    uint8_t storage1[12] = {};
    static_assert(sizeof(storage1) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr1 = new (static_cast<void *>(storage1)) Zeroed;
    EXPECT_EQ(static_cast<void *>(ptr1), static_cast<void *>(storage1));

    // Fill in test pattern.
    // SAFETY: required for test.
    ANGLE_UNSAFE_BUFFERS(memset(ptr1, 0x41, sizeof(*ptr1)));
    EXPECT_THAT(storage1, testing::Each(testing::Eq(0x41)));

    uint8_t storage2[12] = {};
    static_assert(sizeof(storage2) == sizeof(Zeroed));

    // Placement new (copy-construct) on top of the uninitialized array.
    auto *ptr2 = new (static_cast<void *>(storage2)) Zeroed(*ptr1);
    EXPECT_EQ(static_cast<void *>(ptr2), static_cast<void *>(storage2));
    EXPECT_THAT(storage2, testing::Each(testing::Eq(0x41)));
}

// Test that the copy assign copies all the memory, including pads
TEST(StructUtilTest, CopyAssign)
{
    uint8_t storage1[12] = {};
    static_assert(sizeof(storage1) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr1 = new (static_cast<void *>(storage1)) Zeroed;

    // Fill in test pattern.
    // SAFETY: required for test.
    ANGLE_UNSAFE_BUFFERS(memset(ptr1, 0x41, sizeof(*ptr1)));
    EXPECT_THAT(storage1, testing::Each(testing::Eq(0x41)));

    uint8_t storage2[12] = {};
    static_assert(sizeof(storage2) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr2 = new (static_cast<void *>(storage2)) Zeroed;
    EXPECT_EQ(static_cast<void *>(ptr2), static_cast<void *>(storage2));
    EXPECT_THAT(storage2, testing::Each(testing::Eq(0)));

    // Perform copy-assignment/
    *ptr2 = *ptr1;
    EXPECT_THAT(storage2, testing::Each(testing::Eq(0x41)));
}

// Test that operator equals/not equals works as expected in both directions.
TEST(StructUtilTest, Equals)
{
    uint8_t storage1[12] = {};
    static_assert(sizeof(storage1) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr1 = new (static_cast<void *>(storage1)) Zeroed;

    // Fill in test pattern.
    // SAFETY: required for test.
    ANGLE_UNSAFE_BUFFERS(memset(ptr1, 0x41, sizeof(*ptr1)));
    EXPECT_THAT(storage1, testing::Each(testing::Eq(0x41)));

    uint8_t storage2[12] = {};
    static_assert(sizeof(storage2) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr2 = new (static_cast<void *>(storage2)) Zeroed;
    EXPECT_EQ(static_cast<void *>(ptr2), static_cast<void *>(storage2));

    EXPECT_FALSE(*ptr1 == *ptr2);
    EXPECT_FALSE(*ptr2 == *ptr1);
    EXPECT_TRUE(*ptr1 != *ptr2);
    EXPECT_TRUE(*ptr2 != *ptr1);
}

// Test that comparison operator works as expected in both directions.
TEST(StructUtilTest, Comparison)
{
    uint8_t storage1[12] = {};
    static_assert(sizeof(storage1) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr1 = new (static_cast<void *>(storage1)) Zeroed;

    // Fill in test pattern.
    // SAFETY: required for test.
    ANGLE_UNSAFE_BUFFERS(memset(ptr1, 0x41, sizeof(*ptr1)));
    EXPECT_THAT(storage1, testing::Each(testing::Eq(0x41)));

    uint8_t storage2[12] = {};
    static_assert(sizeof(storage2) == sizeof(Zeroed));

    // Placement new on top of the uninitialized array.
    auto *ptr2 = new (static_cast<void *>(storage2)) Zeroed;
    EXPECT_THAT(storage2, testing::Each(testing::Eq(0)));

    EXPECT_TRUE(*ptr2 < *ptr1);
    EXPECT_TRUE(*ptr1 > *ptr2);
    EXPECT_TRUE(*ptr2 <= *ptr1);
    EXPECT_TRUE(*ptr1 >= *ptr2);
    EXPECT_FALSE(*ptr1 < *ptr2);
    EXPECT_FALSE(*ptr2 > *ptr1);
    EXPECT_FALSE(*ptr1 <= *ptr2);
    EXPECT_FALSE(*ptr2 >= *ptr1);
}

}  // anonymous namespace
