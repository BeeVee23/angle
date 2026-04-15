//
// Copyright 2014 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#ifndef COMMON_MEMORYBUFFER_H_
#define COMMON_MEMORYBUFFER_H_

#include <stdint.h>

#include "common/Optional.h"
#include "common/angleutils.h"
#include "common/debug.h"
#include "common/raw_ptr.h"
#include "common/span.h"
#include "common/unsafe_buffers.h"

namespace angle
{

// MemoryBuffers are used in place of std::vector<uint8_t> when an uninitialized buffer
// is needed. This can save significant time for large buffers.
class [[nodiscard]] MemoryBuffer final : angle::NonCopyable
{
  public:
    MemoryBuffer();
    ~MemoryBuffer();

    MemoryBuffer(MemoryBuffer &&other);
    MemoryBuffer &operator=(MemoryBuffer &&other);

    bool resize(size_t newSize);
    bool reserve(size_t newCapacity);

    void fill(uint8_t datum);

    // Only used by unit tests
    bool clearAndReserve(size_t newCapacity);
    void clear();

    size_t size() const { return mSize; }
    bool empty() const { return mSize == 0; }

    uint8_t *data()
    {
        ASSERT(mData || mSize == 0);
        return mData;
    }
    const uint8_t *data() const
    {
        ASSERT(mData || mSize == 0);
        return mData;
    }

    uint8_t &operator[](size_t pos)
    {
        ASSERT(mData && pos < mSize);
        // SAFETY: assert on previous line.
        return ANGLE_UNSAFE_BUFFERS(mData.get()[pos]);
    }
    const uint8_t &operator[](size_t pos) const
    {
        ASSERT(mData && pos < mSize);
        // SAFETY: assert on previous line.
        return ANGLE_UNSAFE_BUFFERS(mData.get()[pos]);
    }

    // Validate data buffer is no longer present. Needed because data() may
    // assert a non-null buffer.
    void assertDataBufferFreed() const { ASSERT(mData == nullptr); }

  private:
    friend class ScratchBuffer;

    size_t mSize           = 0;
    size_t mCapacity       = 0;
    raw_ptr<uint8_t> mData = nullptr;
#if defined(ANGLE_ENABLE_ASSERTS)
    size_t mTotalAllocatedBytes = 0;
    size_t mTotalCopiedBytes    = 0;
#endif  // ANGLE_ENABLE_ASSERTS

    void destroy();
};

class [[nodiscard]] ScratchBuffer final : angle::NonCopyable
{
  public:
    ScratchBuffer();
    explicit ScratchBuffer(uint32_t lifetime);
    ~ScratchBuffer();

    // Returns true if the reservation was successful, false otherwise.
    bool get(size_t requestedSize, MemoryBuffer **memoryBufferOut);

    // Same as get, but initializes the new data with a value.
    bool getInitialized(size_t requestedSize, MemoryBuffer **memoryBufferOut, uint8_t initValue);

    void tick();
    void clear();
    void destroy();

  private:
    bool getImpl(size_t requestedSize, MemoryBuffer **memoryBufferOut, Optional<uint8_t> initValue);

    uint32_t mLifetime;
    uint32_t mResetCounter;
    MemoryBuffer mScratchMemory;
};

}  // namespace angle

#endif  // COMMON_MEMORYBUFFER_H_
