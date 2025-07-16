//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// PoolAlloc.cpp:
//    Implements the PoolAllocator.
//

#include "common/PoolAlloc.h"

#include <stdint.h>

#include "common/aligned_memory.h"
#include "common/platform.h"

#if defined(ANGLE_WITH_ASAN)
#    include <sanitizer/asan_interface.h>
#endif

namespace angle
{

// The PoolAllocator memory is aligned by starting with an aligned pointer
// and reserving aligned size amount of memory.
// This is, as opposed to aligning the current pointer and reserving the
// exact amount.
// The layout is:
//   [client][pad][client][pad]...
// With ANGLE_POOL_ALLOC_GUARD_BLOCKS, the layout is:
//   [guard][client][pad/guard][guard][client][pad/guard]
// ANGLE_POOL_ALLOC_GUARD_BLOCKS asserts that guards and pads are not overwritten
// by the client.

namespace
{

#if defined(ANGLE_POOL_ALLOC_GUARD_BLOCKS)
constexpr uint8_t kGuardFillValue = 0xfe;
#endif

std::unique_ptr<uint8_t[]> AllocatePoolSegment(size_t size, size_t alignment)
{
    // Add store to manually align the pointer. AlignAlloc is slow on Win+ASAN.
    size += alignment - 1;
    return std::unique_ptr<uint8_t[]>{new (std::nothrow) uint8_t[size]};
}

Span<uint8_t> AlignPoolSegmentClientData(uint8_t *segment, size_t size, size_t alignment)
{
    return {reinterpret_cast<uint8_t *>(
                rx::roundUpPow2<uintptr_t>(reinterpret_cast<uintptr_t>(segment), alignment)),
            size};
}
}

PoolAllocator::PoolAllocator() = default;

PoolAllocator::~PoolAllocator()
{
    reset();
}

void PoolAllocator::lock()
{
    ASSERT(!mLocked);
    mLocked = true;
}

void PoolAllocator::unlock()
{
    ASSERT(mLocked);
    mLocked = false;
}

#if defined(ANGLE_POOL_ALLOC_GUARD_BLOCKS)

void PoolAllocator::addGuard(Span<uint8_t> guardData)
{
    memset(guardData.data(), kGuardFillValue, guardData.size());
    mGuards.push_back(guardData);
}

#endif

void PoolAllocator::reset()
{
#if defined(ANGLE_POOL_ALLOC_GUARD_BLOCKS)
    for (Span<uint8_t> guard : mGuards)
    {
        for (uint8_t value : guard)
        {
            ASSERT(value == kGuardFillValue);
        }
    }
    mGuards.clear();
#endif
#if !defined(ANGLE_DISABLE_POOL_ALLOC)
    mCurrentPool    = {};
    mUnusedSegments = std::exchange(mPoolSegments, {});
#    if defined(ANGLE_WITH_ASAN)
    for (auto &segment : mUnusedSegments)
    {
        // Clear any container annotations left over from when the memory
        // was last used. (crbug.com/1419798)
        Span<uint8_t> data = AlignPoolSegmentClientData(segment.get(), kSegmentSize, kAlignment);
        __asan_unpoison_memory_region(data.data(), data.size());
    }
#    endif
#endif
    mSingleObjectSegments.clear();
}

#if !defined(ANGLE_DISABLE_POOL_ALLOC)

bool PoolAllocator::allocateNewPoolSegment()
{
    std::unique_ptr<uint8_t[]> segment;
    if (!mUnusedSegments.empty())
    {
        segment = std::move(mUnusedSegments.back());
        mUnusedSegments.pop_back();
    }
    else
    {
        segment = AllocatePoolSegment(kSegmentSize, kAlignment);
        if (ANGLE_UNLIKELY(segment == nullptr))
        {
            return false;
        }
    }

    mCurrentPool = AlignPoolSegmentClientData(segment.get(), kSegmentSize, kAlignment);
    mPoolSegments.push_back(std::move(segment));
    return true;
}

#endif

Span<uint8_t> PoolAllocator::allocateSingleObject(size_t size)
{
    std::unique_ptr<uint8_t[]> segment = AllocatePoolSegment(size, kAlignment);
    if (ANGLE_UNLIKELY(segment == nullptr))
    {
        return {};
    }
    Span<uint8_t> result = AlignPoolSegmentClientData(segment.get(), size, kAlignment);
    mSingleObjectSegments.push_back(std::move(segment));
    return result;
}

}  // namespace angle
