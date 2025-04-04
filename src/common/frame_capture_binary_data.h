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

namespace angle
{
// LUGMAL REDUCED FOR DEBUGGING constexpr size_t kMaxDataBlockSize       = 512 * 1024 * 1024;
constexpr size_t kMaxDataBlockSize               = 128 * 1024 * 1024;
constexpr size_t kBinaryAlignment                = 16;
constexpr size_t kZlibBufferSize                 = 256 * 1024;
constexpr uint32_t kInvalidBlockId               = 0XFFFFFFFF;
constexpr size_t kBinaryDataFileIndexReserveSize = 16 * 1024;
constexpr size_t kMaxResidentBlocks              = 3;
constexpr size_t kSwapMemBlockIndex              = kMaxResidentBlocks - 2;

class FileStream;

class FrameCaptureBinaryData
{
  public:
    enum class Mode
    {
        Load,
        Save
    };

    // Describes a block's location in the binary data file
    struct FileBlockInfo
    {
        size_t fileOffset;  // Offset within the binary disk file
        size_t dataOffset;  // Starting offset in the logical flat data view
        size_t dataSize;    // Actual size of data in this block

        FileBlockInfo(size_t fileOff, size_t dataOff, size_t size)
            : fileOffset(fileOff), dataOffset(dataOff), dataSize(size)
        {}
        FileBlockInfo() : fileOffset(0), dataOffset(0), dataSize(0) {}  // Default constructor
    };

    // Describes a block's state during replay
    struct ReplayBlockDescription
    {
        size_t fileOffset;         // Seek offset in binary data disk file
        size_t beginDataOffset;    // Beginning flat binary data offset
        size_t endDataOffset;      // Ending flat binary data offset (inclusive)
        size_t dataSize;           // Size of data in this block
        uint8_t *residentAddress;  // Memory address if resident, nullptr otherwise

        ReplayBlockDescription(size_t fileOff,
                               size_t beginOff,
                               size_t endOff,
                               size_t size,
                               uint8_t *adrs)
            : fileOffset(fileOff),
              beginDataOffset(beginOff),
              endDataOffset(endOff),
              dataSize(size),
              residentAddress(adrs)
        {}
    };

    // First 8 bytes of header are index entry size in bytes followed by packed index data
    struct FileIndex
    {
        size_t indexEntrySizeInBytes;
        std::vector<FileBlockInfo> indexEntries;

        size_t headerSize()
        {
            return sizeof(size_t) + (sizeof(FileBlockInfo) * indexEntries.size());
        }
    };

    std::vector<std::vector<uint8_t>> &data() { return mData; }
    size_t totalSize() const;

    void saveResidentBlocks(bool endStream);

    size_t getLoadSlotId(size_t blockId) { return std::min((kMaxResidentBlocks - 1), blockId); }

    // Format data for appending to compressed binary file
    void writeFileIndexHeader();
    // Create binary memory block index from binary file information
    void constructFileIndex();

    size_t getTargetMemoryBlockIndex(size_t blockId) const
    {
        // First mMaxResidentBlocks-1 blocks map directly.
        // All subsequent blocks map to the last slot (kSwapMemBlockIndex).
        return std::min(blockId, kSwapMemBlockIndex);
    }

    size_t append(const void *data, size_t size);
    void clear();
    const uint8_t *getData(size_t offset);
    void addBlockToFileIndex(size_t fileOffset, size_t dataOffset, size_t dataSize);

    void initializeStreamingSave(bool compression,
                                 const std::string &outDir,
                                 const std::string &fileName,
                                 const size_t maxDataBlockSize);
    void streamingSaveBlock(bool lastBlock);
    void endStreamingSave();
    void initializeStreamingLoad(bool compression,
                                 size_t binaryDataBlockSize,
                                 const std::string &fileName);
    void streamingLoadBlock(size_t blockId);
    void endStreamingLoad();
    void updateGetDataCache(size_t blockId);
    std::vector<uint8_t> &prepareBlock(size_t blockId, Mode mode);

  private:
    bool mIsBinaryDataCompressed;

    FileIndex mFileIndex;
    uint32_t mSavedBlocks                 = 0;
    int mBlockCount                       = 0;
    size_t mCurrentTransientLoadedBlockId = kInvalidBlockId;
    size_t mSwappingMemoryBlockIndex      = kInvalidBlockId;
    size_t mCurrentWriteBlockOffset       = 0;
    size_t mMaxDataBlockSize              = 0;

    // getData() fastpath cache information
    size_t mCacheBlockId            = kInvalidBlockId;
    size_t mCacheBlockBeginOffset   = 0;
    size_t mCacheBlockEndOffset     = 0;
    uint8_t *mCacheBlockBaseAddress = nullptr;

    std::vector<ReplayBlockDescription> mReplayBlockDescriptions;

    // Chrome's allocator disallows creating one allocation that's bigger than 2GB, so the following
    // is one large buffer that is split in multiple pieces in memory.
    // Note: Make sure compression on write is disabled with a Chrome capture
    // (ANGLE_CAPTURE_COMPRESSION=0), since that would require bundling all data in one big
    // allocation.
    std::vector<std::vector<uint8_t>> mData;

    FileStream *mFileStream = nullptr;
};

constexpr int kSeekBegin = SEEK_SET;
constexpr int kSeekEnd   = SEEK_END;

class FileStream
{
  public:
    explicit FileStream(const std::string &filePath, FrameCaptureBinaryData::Mode mode)
        : mMode(mode), mFile(nullptr), mFilePath(filePath)
    {
        std::string openMode = (mMode == FrameCaptureBinaryData::Mode::Save) ? "wb+" : "rb";
        mFile                = fopen(mFilePath.c_str(), openMode.c_str());

        if (!mFile)
        {
            FATAL() << "Could not open binary data file " << mFilePath;
        }
    }

    ~FileStream()
    {
        if (mFile)
        {
            fclose(mFile);
            mFile = nullptr;
        }
    }

    void write(const uint8_t *data, size_t size)
    {
        if (fwrite(data, 1, size, mFile) != size)
        {
            if (ferror(mFile))
            {
                FATAL() << "Error writing " << size << " bytes to binary data file.";
            }
        }

        if (fflush(mFile) != 0)
        {
            FATAL() << "Error flushing data to binary data file.";
        }
    }

    size_t read(uint8_t *buffer, size_t size)
    {
        size_t readBytes = fread(buffer, 1, size, mFile);

        if (readBytes < size && ferror(mFile))
        {
            FATAL() << "Error reading from binary data file.";
        }

        return readBytes;
    }

    void seek(long long offset, int whence)
    {
        if (fseeko(mFile, static_cast<off_t>(offset), whence) != 0)
        {
            FATAL() << "Error seeking in binary data file with offset " << offset << " and whence "
                    << whence;
        }
    }

    size_t getPosition()
    {
        off_t offset = ftello(mFile);

        if (offset == -1)
        {
            FATAL() << "Error getting position in binary data file " << mFilePath;
        }

        return offset;
    }

  private:
    FrameCaptureBinaryData::Mode mMode;
    FILE *mFile;
    std::string mFilePath;
};

class ZLibHelper
{
    static constexpr int kZlibMemoryLevel           = 8;
    static constexpr int kWindowBitsToGetGzipHeader = 16;

  public:
    ZLibHelper(FrameCaptureBinaryData::Mode mode) : mMode(mode), mStream(), mInitialized(false)
    {
        int ret          = 0;
        mStream.zalloc   = Z_NULL;
        mStream.zfree    = Z_NULL;
        mStream.opaque   = Z_NULL;
        mStream.avail_in = 0;
        mStream.next_in  = Z_NULL;

        if (mMode == FrameCaptureBinaryData::Mode::Load)
        {
            ret = inflateInit2(&mStream, MAX_WBITS + kWindowBitsToGetGzipHeader);
        }
        else
        {
            ret = deflateInit2(&mStream, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
                               MAX_WBITS + kWindowBitsToGetGzipHeader, kZlibMemoryLevel,
                               Z_DEFAULT_STRATEGY);
        }
        if (ret != Z_OK)
        {
            FATAL() << "Zlib helper initialization failed: " << ret;
        }
        mInitialized = true;
    }

    ~ZLibHelper()
    {
        if (mInitialized)
        {
            if (mMode == FrameCaptureBinaryData::Mode::Load)
            {
                inflateEnd(&mStream);
            }
            else
            {
                deflateEnd(&mStream);
            }
        }
    }

    z_stream *getStream() { return &mStream; }

    ZLibHelper(const ZLibHelper &)            = delete;
    ZLibHelper &operator=(const ZLibHelper &) = delete;
    ZLibHelper(ZLibHelper &&)                 = delete;
    ZLibHelper &operator=(ZLibHelper &&)      = delete;

  private:
    FrameCaptureBinaryData::Mode mMode;
    z_stream mStream;
    bool mInitialized;
};
}  // namespace angle
#endif  // FRAME_CAPTURE_BINARY_DATA_H_
