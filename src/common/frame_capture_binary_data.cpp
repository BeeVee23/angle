//
// Copyright 2021 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// frame_capture_binary_data.cpp:
//   Common code for the ANGLE trace replay large trace binary data definition.
//

#include "frame_capture_binary_data.h"
#include "common/mathutil.h"

#include <string>

// LUGMAL   ADD NAMESPACES here and to cpp file?

size_t FrameCaptureBinaryData::append(const void *data, size_t size)
{
    if (mData.empty())
    {
        mData.resize(1);
        mData[0].resize(kMaxDataBlockSize);
    }

    ASSERT(totalSize() % kBinaryAlignment == 0);
    size_t offset               = totalSize();
    const size_t sizeToIncrease = rx::roundUpPow2(size, kBinaryAlignment);

    if (mBlockOffset + sizeToIncrease > kMaxDataBlockSize)
    {
        mData.emplace_back();
        mData.back().resize(kMaxDataBlockSize);
        mBlockOffset = 0;
        offset       = totalSize();
    }

    memcpy(mData.back().data() + mBlockOffset, data, size);
    mBlockOffset += sizeToIncrease;
    return offset;
}

size_t FrameCaptureBinaryData::copy(const void *data, size_t size)
{
    if (mData.empty())
    {
        mData.resize(1);
        mData[0].resize(kMaxDataBlockSize);
    }

    const size_t offset    = totalSize();
    size_t bytesRemaining  = size;
    const uint8_t *dataPtr = static_cast<const uint8_t *>(data);

    while (bytesRemaining > 0)
    {
        size_t currentCapacity = kMaxDataBlockSize - mBlockOffset;
        size_t bytesToCopy     = std::min(bytesRemaining, currentCapacity);

        memcpy(mData.back().data() + mBlockOffset, dataPtr, bytesToCopy);
        mBlockOffset += bytesToCopy;
        bytesRemaining -= bytesToCopy;
        dataPtr += bytesToCopy;

        if (bytesRemaining > 0)
        {
            mData.emplace_back();
            mData.back().resize(kMaxDataBlockSize);
            mBlockOffset = 0;
        }
    }
    return offset;
}

const uint8_t *FrameCaptureBinaryData::getData(size_t offset)
{

    if (offset < kMaxDataBlockSize)
    {
        return &(mData[0][offset]);
    }
    size_t current_offset = 0;
    for (const auto &inner_vector : mData)
    {
        if (offset >= current_offset && offset < current_offset + inner_vector.size())
        {
            return (inner_vector.data() + (offset - current_offset));
        }
        current_offset += inner_vector.size();
    }
    UNREACHABLE();
    return nullptr;
}

void FrameCaptureBinaryData::clear()
{
    mData.clear();
    mBlockOffset = 0;
}
