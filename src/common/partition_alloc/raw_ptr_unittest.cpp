// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "common/partition_alloc/raw_ptr.h"

#include <gtest/gtest.h>
#include <type_traits>

namespace partition_alloc::internal
{

// Tests that default construction initializes to nullptr.
TEST(RawPtrTest, DefaultConstruction)
{
    raw_ptr<int> p;
    EXPECT_EQ(p.get(), nullptr);
}

// Tests that construction from nullptr works.
TEST(RawPtrTest, NullConstruction)
{
    raw_ptr<int> p = nullptr;
    EXPECT_EQ(p.get(), nullptr);
}

// Tests that construction from a raw pointer works.
TEST(RawPtrTest, PointerConstruction)
{
    int i          = 42;
    raw_ptr<int> p = &i;
    EXPECT_EQ(p.get(), &i);
    EXPECT_EQ(*p, 42);
}

// Tests that copy construction works.
TEST(RawPtrTest, CopyConstruction)
{
    int i           = 42;
    raw_ptr<int> p1 = &i;
    raw_ptr<int> p2 = p1;
    EXPECT_EQ(p2.get(), &i);
}

// Tests that assignment from a raw pointer works.
TEST(RawPtrTest, Assignment)
{
    int i = 42;
    raw_ptr<int> p;
    p = &i;
    EXPECT_EQ(p.get(), &i);
}

// Tests that move construction works.
TEST(RawPtrTest, MoveConstruction)
{
    int i           = 42;
    raw_ptr<int> p1 = &i;
    raw_ptr<int> p2 = std::move(p1);
    EXPECT_EQ(p2.get(), &i);
#if defined(RAW_PTR_ZERO_ON_MOVE)
    EXPECT_EQ(p1.get(), nullptr);
#endif
}

// Tests that dereferencing works.
TEST(RawPtrTest, Dereference)
{
    struct S
    {
        int x;
    };
    S s          = {42};
    raw_ptr<S> p = &s;
    EXPECT_EQ(p->x, 42);
    EXPECT_EQ((*p).x, 42);
}

// Tests that operator bool works.
TEST(RawPtrTest, OperatorBool)
{
    raw_ptr<int> p = nullptr;
    EXPECT_FALSE(p);
    int i = 42;
    p     = &i;
    EXPECT_TRUE(p);
}

// Tests that comparison operators work.
TEST(RawPtrTest, Comparison)
{
    int i1          = 1;
    int i2          = 2;
    raw_ptr<int> p1 = &i1;
    raw_ptr<int> p2 = &i1;
    raw_ptr<int> p3 = &i2;

    EXPECT_EQ(p1, p2);
    EXPECT_NE(p1, p3);
    EXPECT_EQ(p1, &i1);
    EXPECT_NE(p1, &i2);
}

}  // namespace partition_alloc::internal
