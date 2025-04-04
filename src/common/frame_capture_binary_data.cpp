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

#include <array>
#include <string>

namespace angle
{

size_t FrameCaptureBinaryData::totalSize() const
{
    return ((std::max(mBlockCount - 1, 0) * mMaxDataBlockSize) + mCurrentWriteBlockOffset);
}

void FrameCaptureBinaryData::saveResidentBlocks(bool endStream)
{
    // Write out all resident binary data blocks by calling streamingSaveBlock on each, deleting
    // front() from vector
    if (mSavedBlocks == 0)
    {
        while (mData.size() > 1)
        {
            streamingSaveBlock(false);
            mData.erase(mData.begin());
        }
    }

    streamingSaveBlock(endStream);
}

void FrameCaptureBinaryData::updateGetDataCache(size_t blockId)
{
    const ReplayBlockDescription &desc = mReplayBlockDescriptions[blockId];

    mCacheBlockId          = blockId;
    mCacheBlockBeginOffset = desc.beginDataOffset;
    mCacheBlockEndOffset   = desc.endDataOffset;
    mCacheBlockBaseAddress = desc.residentAddress;

    if (blockId >= mSwappingMemoryBlockIndex)
    {
        mCurrentTransientLoadedBlockId = blockId;
    }
}

void FrameCaptureBinaryData::setBlockSize(size_t blockSize)
{
    // ASSERT or just round down? Or specify in MegaBytes?
    ASSERT(gl::isPow2(blockSize));
    mMaxDataBlockSize = blockSize;
}

void FrameCaptureBinaryData::setBinaryDataSize(size_t binaryDataSize)
{
    // ASSERT or just round down? Or specify in MegaBytes?
    ASSERT(gl::isPow2(binaryDataSize));
    mMaxBinaryDataSize = binaryDataSize;
}

std::vector<uint8_t> &FrameCaptureBinaryData::prepareBlock(size_t blockId, Mode mode)
{
    size_t targetMemIndex = std::min(blockId, mSwappingMemoryBlockIndex);
    // Ensure mData has enough vectors up to the target index
    if (targetMemIndex >= mData.size())
    {
        mData.resize(targetMemIndex + 1);
    }

    if (mode == Mode::Load)
    {

        if (targetMemIndex == mSwappingMemoryBlockIndex)
        {
            // Mark the block previously occupying this slot as non-resident
            if (mCurrentTransientLoadedBlockId != kInvalidBlockId &&
                mCurrentTransientLoadedBlockId !=
                    blockId &&  // Don't unload if reloading same block
                mCurrentTransientLoadedBlockId < mReplayBlockDescriptions.size())
            {
                mReplayBlockDescriptions[mCurrentTransientLoadedBlockId].residentAddress = nullptr;
            }
            // Track which logical block is now in the swap slot
            mCurrentTransientLoadedBlockId = blockId;
        }
    }
    else  //  Mode::Save
    {
        mBlockCount = std::max(mBlockCount, static_cast<int>(blockId) + 1);
    }
    mData.back().resize(mMaxDataBlockSize);
    mCurrentWriteBlockOffset = 0;

    return mData.back();
}

// Gzip files end with a crc32 and size (4 bytes each) of the contained uncompressed data
constexpr uint32_t kGzipTailSize = 8;

void FrameCaptureBinaryData::writeFileIndexHeader()
{
    unsigned char header[kBinaryDataFileIndexReserveSize] = {0};
    ASSERT(mFileIndex.headerSize() < kBinaryDataFileIndexReserveSize);
    unsigned char gzipTailInfo[kGzipTailSize] = {0};

    std::streamoff crcOffset =
        static_cast<std::streamoff>(mFileStream->getPosition()) - kGzipTailSize;
    mFileStream->seek(crcOffset, kSeekBegin);
    mFileStream->read(gzipTailInfo, kGzipTailSize);

    // Copy index information into header
    memcpy(header, &mFileIndex.indexEntrySizeInBytes, sizeof(size_t));
    ASSERT(mFileIndex.indexEntrySizeInBytes == sizeof(FileBlockInfo));
    memcpy(header + sizeof(size_t), mFileIndex.indexEntries.data(),
           sizeof(FileBlockInfo) * mFileIndex.indexEntries.size());
    // Duplicate the gzip crc/size info at end of index header
    memcpy(header + kBinaryDataFileIndexReserveSize - kGzipTailSize, gzipTailInfo, kGzipTailSize);

    // Append the index data in header to the gzip file
    mFileStream->write(header, kBinaryDataFileIndexReserveSize);
}

void FrameCaptureBinaryData::constructFileIndex()
{
    size_t indexEntrySizeInBytes = 0;

    if (mIsBinaryDataCompressed)
    {
        mFileStream->seek(-kBinaryDataFileIndexReserveSize, kSeekEnd);

        unsigned char indexData[kBinaryDataFileIndexReserveSize] = {0};
        mFileStream->read(indexData, kBinaryDataFileIndexReserveSize);

        // Reset fileptr
        mFileStream->seek(0, kSeekBegin);

        FileBlockInfo *info   = reinterpret_cast<FileBlockInfo *>(indexData + sizeof(size_t));
        indexEntrySizeInBytes = *(reinterpret_cast<size_t *>(&indexData));
        do
        {
            if (info->dataSize == 0)
            {
                break;
            }
            mReplayBlockDescriptions.emplace_back(info->fileOffset, info->dataOffset,
                                                  info->dataOffset + info->dataSize - 1,
                                                  info->dataSize, nullptr);
            info++;
        } while (((mReplayBlockDescriptions.size() + 1) * indexEntrySizeInBytes) <
                 kBinaryDataFileIndexReserveSize);
    }
    else
    {
        // Create block descriptions from fixed size calculations
        mFileStream->seek(0, kSeekEnd);
        size_t size = mFileStream->getPosition();
        mFileStream->seek(0, kSeekBegin);

        size_t remaining = size;
        while (remaining > 0)
        {
            size_t dataSize = std::min(remaining, mMaxDataBlockSize);
            size_t offset   = size - remaining;
            mReplayBlockDescriptions.emplace_back(offset, offset, offset + dataSize - 1, dataSize,
                                                  nullptr);
            remaining -= dataSize;
        }
    }
}

void FrameCaptureBinaryData::addBlockToFileIndex(size_t fileOffset,
                                                 size_t dataOffset,
                                                 size_t dataSize)
{
    mFileIndex.indexEntries.emplace_back(fileOffset, dataOffset, dataSize);
}

size_t FrameCaptureBinaryData::append(const void *data, size_t size)
{
    if (mData.empty())
    {
        prepareBlock(0, Mode::Save);
    }

    ASSERT(totalSize() % kBinaryAlignment == 0);
    size_t offset               = totalSize();
    const size_t sizeToIncrease = rx::roundUpPow2(size, kBinaryAlignment);

    if (mCurrentWriteBlockOffset + sizeToIncrease > mMaxDataBlockSize)
    {
        size_t blockId = (offset + sizeToIncrease) / mMaxDataBlockSize;
        if (mSavedBlocks == 0)
        {
            if (blockId > mSwappingMemoryBlockIndex)
            {
                saveResidentBlocks(false);
                mSwappingMemoryBlockIndex = 0;
            }
        }
        else
        {
            streamingSaveBlock(false);
        }
        prepareBlock(blockId, Mode::Save);
        offset = totalSize();
    }

    memcpy(mData.back().data() + mCurrentWriteBlockOffset, data, size);
    mCurrentWriteBlockOffset += sizeToIncrease;
    return offset;
}

const uint8_t *FrameCaptureBinaryData::getData(size_t offset)
{
    if (offset >= mCacheBlockBeginOffset && offset < mCacheBlockEndOffset)
    {
        return (mCacheBlockBaseAddress + (offset - mCacheBlockBeginOffset));
    }

    // Calculate new block id for binary data to be loaded
    size_t newBlockId = offset / mMaxDataBlockSize;

    if (newBlockId < mSwappingMemoryBlockIndex)
    {
        // Load unnecessary, block is resident
        updateGetDataCache(newBlockId);
    }
    else
    {
        streamingLoadBlock(newBlockId);
    }
    return (mCacheBlockBaseAddress + (offset - mCacheBlockBeginOffset));
}

void FrameCaptureBinaryData::clear()
{
    mCurrentWriteBlockOffset = 0;
    mFileIndex.indexEntries.clear();
    mReplayBlockDescriptions.clear();
    mData.clear();
}

void FrameCaptureBinaryData::initializeStreamingSave(bool compression,
                                                     const std::string &outDir,
                                                     const std::string &fileName)
{
    std::string binaryDataFileName = outDir + fileName;

    mFileIndex.indexEntrySizeInBytes = sizeof(FileBlockInfo);
    mSavedBlocks                     = 0;
    mIsBinaryDataCompressed          = compression;
    mMaxResidentBlocks               = mMaxBinaryDataSize / mMaxDataBlockSize;
    ASSERT(mMaxResidentBlocks > 1);
    mSwappingMemoryBlockIndex = std::max(size_t(1), mMaxResidentBlocks) - 1;

    mFileStream = new FileStream(binaryDataFileName, Mode::Save);
}

void FrameCaptureBinaryData::streamingSaveBlock(bool lastBlock)
{
    std::vector<uint8_t> &saveBlock = mData.front();

    if (mIsBinaryDataCompressed)
    {
        ZLibHelper deflater(Mode::Save);
        z_stream *zStream = deflater.getStream();

        int ret          = 0;
        using ZlibBuffer = std::array<unsigned char, kZlibBufferSize>;
        std::unique_ptr<ZlibBuffer> out(new ZlibBuffer());

        if (lastBlock)
        {
            // Resize final block to fit used data
            saveBlock.resize(mCurrentWriteBlockOffset);
        }

        addBlockToFileIndex(mFileStream->getPosition(), mSavedBlocks * mMaxDataBlockSize,
                            saveBlock.size());

        const unsigned char *in = saveBlock.data();
        size_t remaining        = saveBlock.size();

        while (remaining > 0)
        {
            size_t bytesToCompress = std::min(remaining, static_cast<size_t>(kZlibBufferSize));
            zStream->avail_in      = static_cast<uInt>(bytesToCompress);
            zStream->next_in       = const_cast<unsigned char *>(in);

            do
            {
                zStream->avail_out = kZlibBufferSize;
                zStream->next_out  = out->data();

                int flush = Z_NO_FLUSH;
                if (remaining <= kZlibBufferSize)
                {
                    flush = Z_FINISH;
                }
                ret = deflate(zStream, flush);
                if (ret == Z_STREAM_ERROR)
                {
                    FATAL() << "Error during deflate: Z_STREAM_ERROR";
                }
                unsigned have = kZlibBufferSize - zStream->avail_out;
                mFileStream->write(out->data(), have);
            } while (zStream->avail_out == 0);

            in += bytesToCompress;
            remaining -= bytesToCompress;
        }
    }
    else
    {
        mFileStream->write(saveBlock.data(), saveBlock.size());
    }

    mSavedBlocks++;
}

void FrameCaptureBinaryData::endStreamingSave()
{
    saveResidentBlocks(true);
    if (mIsBinaryDataCompressed)
    {
        writeFileIndexHeader();
    }
    clear();
}

void FrameCaptureBinaryData::initializeStreamingLoad(bool compression,
                                                     size_t binaryDataBlockSize,
                                                     const std::string &fileName)
{
    mIsBinaryDataCompressed = compression;
    mMaxDataBlockSize       = binaryDataBlockSize;
    mMaxResidentBlocks      = mMaxBinaryDataSize / mMaxDataBlockSize;
    ASSERT(mMaxResidentBlocks > 1);
    mSwappingMemoryBlockIndex = std::max(size_t(1), mMaxResidentBlocks) - 1;

    mFileStream = new FileStream(fileName.c_str(), Mode::Load);

    constructFileIndex();

    // Load binary data blocks up to limit
    size_t blocksToPreload = std::min(mReplayBlockDescriptions.size(), mMaxResidentBlocks);
    for (size_t i = 0; i < blocksToPreload; i++)
    {
        streamingLoadBlock(i);
    }
}

void FrameCaptureBinaryData::streamingLoadBlock(size_t blockId)
{
    std::vector<uint8_t> &newBlock = prepareBlock(blockId, Mode::Load);
    mCurrentWriteBlockOffset       = 0;

    // Move to start of this data block in the data file
    mFileStream->seek(mReplayBlockDescriptions[blockId].fileOffset, kSeekBegin);

    if (mIsBinaryDataCompressed)
    {
        ZLibHelper inflater(Mode::Load);
        z_stream *zStream = inflater.getStream();
        int ret           = 0;
        size_t have       = 0;

        using ZlibBuffer = std::array<unsigned char, kZlibBufferSize>;
        std::unique_ptr<ZlibBuffer> in(new ZlibBuffer());
        zStream->avail_out = static_cast<uInt>(mMaxDataBlockSize);
        zStream->next_out  = newBlock.data();

        do
        {
            if (zStream->avail_in == 0)
            {
                zStream->avail_in =
                    static_cast<uInt>(mFileStream->read(in->data(), kZlibBufferSize));
                zStream->next_in = in->data();
            }

            do
            {
                int bufferSize     = static_cast<int>(mMaxDataBlockSize - mCurrentWriteBlockOffset);
                zStream->avail_out = bufferSize;
                zStream->next_out  = newBlock.data() + mCurrentWriteBlockOffset;
                ret                = inflate(zStream, Z_NO_FLUSH);
                ASSERT(ret != Z_STREAM_ERROR);
                if (ret == Z_NEED_DICT || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR)
                {
                    FATAL() << "Zlib inflate failed: " << ret;
                }
                have = bufferSize - zStream->avail_out;
                mCurrentWriteBlockOffset += have;
            } while (zStream->avail_out == 0 && mCurrentWriteBlockOffset < mMaxDataBlockSize);
        } while (ret != Z_STREAM_END && mCurrentWriteBlockOffset != mMaxDataBlockSize);
    }
    else
    {
        mCurrentWriteBlockOffset = mFileStream->read(newBlock.data(), mMaxDataBlockSize);
    }

    newBlock.resize(mCurrentWriteBlockOffset);
    mReplayBlockDescriptions[blockId].residentAddress = newBlock.data();
    updateGetDataCache(blockId);
}

void FrameCaptureBinaryData::endStreamingLoad()
{
    clear();
}
}  // namespace angle
