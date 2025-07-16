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

#if defined(ANGLE_POOL_ALLOC_GUARD_BLOCKS)
constexpr uint8_t kGuardFillValue = 0xfe;
#endif

class PoolAllocator::Segment
{
  public:
    Segment() = default;
    Segment(std::unique_ptr<uint8_t[]> data, size_t size) : mData(std::move(data)), mSize(size) {}
    static Segment Allocate(size_t size)
    {
        // Add store to manually align the pointer. AlignAlloc is slow on Win+ASAN.
        size += kAlignment - 1;
        std::unique_ptr<uint8_t[]> result{new (std::nothrow) uint8_t[size]};
        if (ANGLE_UNLIKELY(result == nullptr))
        {
            return {};
        }
        return {std::move(result), size};
    }
    Span<uint8_t> data() const
    {
        uintptr_t ptr = reinterpret_cast<uintptr_t>(mData.get());
        size_t offset = rx::roundUpPow2<uintptr_t>(ptr, kAlignment) - ptr;
        return Span<uint8_t>(mData.get(), mSize).subspan(offset);
    }
    bool empty() const { return mData == nullptr; }

  private:
    std::unique_ptr<uint8_t[]> mData;
    size_t mSize = 0;
};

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
        Span<uint8_t> data = segment.data();
        __asan_unpoison_memory_region(data.data(), data.size());
    }
#    endif
#endif
    mSingleObjectSegments.clear();
}

#if !defined(ANGLE_DISABLE_POOL_ALLOC)

bool PoolAllocator::allocatePoolSegment()
{
    Segment segment;
    if (!mUnusedSegments.empty())
    {
        segment = std::move(mUnusedSegments.back());
        mUnusedSegments.pop_back();
    }
    else
    {
        segment = Segment::Allocate(kSegmentSize);
        if (ANGLE_UNLIKELY(segment.empty()))
        {
            return false;
        }
    }

    mCurrentPool = segment.data();
    mPoolSegments.push_back(std::move(segment));
    return true;
}

#endif

Span<uint8_t> PoolAllocator::allocateSingleObject(size_t size)
{
    Segment segment = Segment::Allocate(size);
    if (ANGLE_UNLIKELY(segment.empty()))
    {
        return {};
    }
    Span<uint8_t> result = segment.data();
    mSingleObjectSegments.push_back(std::move(segment));
    return result;
}

}  // namespace angle
