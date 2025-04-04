//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// frame_capture_binary_data.h:
//   Common code for the ANGLE trace replay large trace binary data definition.
//

#ifndef FRAME_CAPTURE_BINARY_DATA_H_
#define FRAME_CAPTURE_BINARY_DATA_H_

#include "common/debug.h"

#include <stddef.h>
#include <vector>

constexpr size_t kBinaryAlignment        = 16;
constexpr size_t kMaxDataBlockSize       = 512 * 1024 * 1024;
constexpr size_t kCompressBufferSize     = 256 * 1024;
constexpr int kZlibMemoryLevel           = 8;
constexpr int kWindowBitsToGetGzipHeader = 16;
constexpr size_t kMinBlock               = 0;

class FrameCaptureBinaryData
{
  public:
    const std::vector<std::vector<uint8_t>> &data() const { return mData; }
    size_t totalSize() const
    {
        return (std::max((mData.size() - 1), kMinBlock) * kMaxDataBlockSize) + mBlockOffset;
    }

    size_t append(const void *data, size_t size);
    size_t copy(const void *data, size_t size);
    void clear();
    const uint8_t *getData(size_t offset);

  private:
    // Chrome's allocator disallows creating one allocation that's bigger than 2GB, so the following
    // is one large buffer that is split in multiple pieces in memory.
    // Note: Make sure compression on write is disabled with a Chrome capture
    // (ANGLE_CAPTURE_COMPRESSION=0), since that would require bundling all data in one big
    // allocation.
    std::vector<std::vector<uint8_t>> mData;
    // Total size of mData, used to write the offset of data in the captured output.
    size_t mBlockOffset = 0;  // Note, this is for WRITES. Could repurpose it for reads?

    // LUGMAL
    // Hey.  For reading, we could cache the current block index and the current base offset
    //       and update in getData. That might be a quicker calc than looping through all subAllocs.
};

#endif  // FRAME_CAPTURE_BINARY_DATA_H_
