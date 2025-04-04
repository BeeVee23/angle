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

#include <zlib.h>
#include "common/debug.h"

#include <stddef.h>
#include <fstream>
#include <vector>

// The DataBlockSize constant is used for creating blocked binary files
//   while the private version is used for reading the binary files.
constexpr size_t kMaxDataBlockSize       = 512 * 1024 * 1024;
constexpr size_t kBinaryAlignment        = 16;
constexpr size_t kCompressBufferSize     = 256 * 1024;
constexpr int kZlibMemoryLevel           = 8;
constexpr int kWindowBitsToGetGzipHeader = 16;
constexpr size_t kMinBlock               = 0;

struct SaveFileHelper
{
  public:
    // We always use ios::binary to avoid inconsistent line endings when captured on Linux vs Win.
    SaveFileHelper(const std::string &filePathIn)
        : mOfs(filePathIn, std::ios::binary | std::ios::out), mFilePath(filePathIn)
    {
        if (!mOfs.is_open())
        {
            FATAL() << "Could not open " << filePathIn;
        }
    }
    ~SaveFileHelper() { printf("Saved '%s'.\n", mFilePath.c_str()); }

    template <typename T>
    SaveFileHelper &operator<<(const T &value)
    {
        mOfs << value;
        if (mOfs.bad())
        {
            FATAL() << "Error writing to " << mFilePath;
        }
        return *this;
    }

    void write(const uint8_t *data, size_t size)
    {
        mOfs.write(reinterpret_cast<const char *>(data), size);
    }

  private:
    void checkError();

    std::ofstream mOfs;
    std::string mFilePath;
};

class FrameCaptureBinaryData
{
  public:
    void initializeLoad(std::string fileName,
                        const bool isBinaryDataCompressed,
                        const size_t binaryDataBlockSize);

    void initializeSave(bool compression, const std::string &fileName);

    const std::vector<std::vector<uint8_t>> &data() const { return mData; }
    size_t totalSize() const
    {
        return (std::max((mData.size() - 1), kMinBlock) * mMaxDataBlockSize) + mBlockOffset;
    }

    size_t append(const void *data, size_t size);
    size_t copy(const void *data, size_t size);
    void clear();
    const uint8_t *getData(size_t offset);
    void LoadBlockBinaryData();
    void SaveBinaryData();

    void initializeStreamingSave(bool compression, const std::string &fileName);
    void streamingSaveBlock(std::vector<uint8_t> &saveBlock,
                            bool final);  // < - - We could always save the first one?
    void endStreamingSave(std::vector<uint8_t> &lastSaveBlock);

    void initializeStreamingLoad(bool compression, const std::string &fileName);
    bool streamingLoadBlock();
    void endStreamingLoad();

    // FOR TESTING
    /// void newSaveBinaryData();

  private:
    // Chrome's allocator disallows creating one allocation that's bigger than 2GB, so the following
    // is one large buffer that is split in multiple pieces in memory.
    // Note: Make sure compression on write is disabled with a Chrome capture
    // (ANGLE_CAPTURE_COMPRESSION=0), since that would require bundling all data in one big
    // allocation.
    std::vector<std::vector<uint8_t>> mData;
    // Total size of mData, used to write the offset of data in the captured output.
    size_t mBlockOffset = 0;  // Note, this is for WRITES. Could repurpose it for reads?

    std::string mBinaryDataFileName;
    size_t mMaxDataBlockSize;
    bool mIsBinaryDataCompressed;
    bool mStreamInitialized = false;

    SaveFileHelper *mUncompressedBinaryDataFile = nullptr;
    FILE *mBinaryDataFile;
    z_stream mStream;

    // LUGMAL
    // Hey.  For reading, we could cache the current block index and the current base offset
    //       and update in getData. That might be a quicker calc than looping through all subAllocs.
};

#endif  // FRAME_CAPTURE_BINARY_DATA_H_
