// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "common/partition_alloc/raw_ref.h"

#include <gtest/gtest.h>

namespace partition_alloc::internal
{

// Tests basic construction.
TEST(RawRefTest, Construction)
{
    int i = 42;
    raw_ref<int> r(i);
    EXPECT_EQ(&*r, &i);
    EXPECT_EQ(*r, 42);
}

// Tests copy construction.
TEST(RawRefTest, CopyConstruction)
{
    int i = 42;
    raw_ref<int> r1(i);
    raw_ref<int> r2(r1);
    EXPECT_EQ(&*r2, &i);
}

// Tests assignment.
TEST(RawRefTest, Assignment)
{
    int i1 = 42;
    int i2 = 43;
    raw_ref<int> r1(i1);
    raw_ref<int> r2(i2);
    r1 = r2;
    EXPECT_EQ(&*r1, &i2);
}

// Tests move construction.
TEST(RawRefTest, MoveConstruction)
{
    int i = 42;
    raw_ref<int> r1(i);
    raw_ref<int> r2(std::move(r1));
    EXPECT_EQ(&*r2, &i);
}

// Tests dereferencing.
TEST(RawRefTest, Dereference)
{
    struct S
    {
        int x;
    };
    S s = {42};
    raw_ref<S> r(s);
    EXPECT_EQ(r->x, 42);
    EXPECT_EQ((*r).x, 42);
}

// Tests comparison.
TEST(RawRefTest, Comparison)
{
    int i1 = 1;
    int i2 = 2;
    raw_ref<int> r1(i1);
    raw_ref<int> r2(i1);
    raw_ref<int> r3(i2);

    EXPECT_EQ(r1, r2);
    EXPECT_NE(r1, r3);
}

}  // namespace partition_alloc::internal
