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
constexpr size_t kMaxDataBlockSize               = 32 * 1024 * 1024;
constexpr size_t kBinaryAlignment                = 16;
constexpr size_t kCompressBufferSize             = 256 * 1024;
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

    // FILE *mBinaryDataFile  = nullptr;
    FileStream *mFileStream = nullptr;
};

constexpr std::ios_base::seekdir kSeekBegin = std::ios_base::beg;
constexpr std::ios_base::seekdir kSeekEnd   = std::ios_base::end;

class FileStream
{
  public:
    explicit FileStream(const std::string &filePath, FrameCaptureBinaryData::Mode mode)
        : mMode(mode),
          mFileStream(filePath,
                      std::ios::binary | ((mMode == FrameCaptureBinaryData::Mode::Load)
                                              ? std::ios::in
                                              : std::ios::out | std::ios::trunc)),
          mFilePath(filePath)
    {
        if (!mFileStream.is_open())
        {
            FATAL() << "Could not open " << mFilePath << " for reading/writing.";
        }
    }

    ~FileStream() {}

    FileStream(const FileStream &)            = delete;
    FileStream &operator=(const FileStream &) = delete;
    FileStream(FileStream &&)                 = delete;
    FileStream &operator=(FileStream &&)      = delete;

    void write(const uint8_t *data, size_t size)
    {
        mFileStream.write(reinterpret_cast<const char *>(data), size);
        if (!mFileStream)  // Check stream state after write
        {
            FATAL() << "Error writing to binary data file.";
        }
        mFileStream.flush();
    }

    size_t read(uint8_t *buffer, size_t size)
    {
        mFileStream.read(reinterpret_cast<char *>(buffer), size);
        if (!mFileStream && !mFileStream.eof())
        {
            FATAL() << "Error reading from binary data file";
        }
        return static_cast<size_t>(mFileStream.gcount());
    }

    void seek(long long offset, std::ios_base::seekdir whence)
    {
        if (mMode == FrameCaptureBinaryData::Mode::Load)
        {
            mFileStream.seekg(offset, whence);
        }
        else
        {
            mFileStream.seekp(offset, whence);
        }

        if (!mFileStream)
        {
            FATAL() << "Error seeking in binary data file";
        }
    }

    std::streampos getPosition()
    {
        std::streampos pos = mFileStream.tellg();
        if (pos == std::streampos(-1))
        {
            FATAL() << "Error getting position in " << mFilePath;
        }
        return pos;
    }

  private:
    FrameCaptureBinaryData::Mode mMode;
    std::fstream mFileStream;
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
