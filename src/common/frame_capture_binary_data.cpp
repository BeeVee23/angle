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

namespace angle
{

// LUGMAL Revisit all the names
void FrameCaptureBinaryData::initializeLoad(std::string fileName,
                                            const bool isBinaryDataCompressed,
                                            const size_t binaryDataBlockSize)
{
    mBinaryDataFileName     = fileName;
    mMaxDataBlockSize       = binaryDataBlockSize;
    mIsBinaryDataCompressed = isBinaryDataCompressed;

    // LUGMAL for testing/debugging
    // initializeStreamingLoad(isBinaryDataCompressed, fileName);
}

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
        mData[0].resize(mMaxDataBlockSize);
    }

    const size_t offset    = totalSize();
    size_t bytesRemaining  = size;
    const uint8_t *dataPtr = static_cast<const uint8_t *>(data);

    while (bytesRemaining > 0)
    {
        size_t currentCapacity = mMaxDataBlockSize - mBlockOffset;
        size_t bytesToCopy     = std::min(bytesRemaining, currentCapacity);

        memcpy(mData.back().data() + mBlockOffset, dataPtr, bytesToCopy);
        mBlockOffset += bytesToCopy;
        bytesRemaining -= bytesToCopy;
        dataPtr += bytesToCopy;

        if (bytesRemaining > 0)
        {
            mData.emplace_back();
            mData.back().resize(mMaxDataBlockSize);
            mBlockOffset = 0;
        }
    }
    return offset;
}

const uint8_t *FrameCaptureBinaryData::getData(size_t offset)
{

    if (offset < mMaxDataBlockSize)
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

void FrameCaptureBinaryData::FullLoadBlockBinaryData()
{
    initializeStreamingLoad(mIsBinaryDataCompressed, mBinaryDataFileName);

    do
    {
    } while (streamingLoadBlock() == true);

    endStreamingLoad();
}

// For testing only, will be replaced by streaming functions
void FrameCaptureBinaryData::LoadBlockBinaryData()
{
    FILE *inputFile = fopen(mBinaryDataFileName.c_str(), "rb");
    if (!inputFile)
    {
        FATAL() << "Error loading binary data file: " << mBinaryDataFileName;
    }

    if (mIsBinaryDataCompressed)
    {
        int ret;
        size_t have;
        z_stream strm;
        unsigned char in[kCompressBufferSize];
        unsigned char out[kCompressBufferSize];

        strm.zalloc   = Z_NULL;
        strm.zfree    = Z_NULL;
        strm.opaque   = Z_NULL;
        strm.avail_in = 0;
        strm.next_in  = Z_NULL;

        ret = inflateInit2(&strm, MAX_WBITS + kWindowBitsToGetGzipHeader);
        if (ret != Z_OK)
        {
            FATAL() << "XXXX Zlib inflateInit2 failed: " << ret;
        }

        do
        {
            strm.avail_in = static_cast<uInt>(fread(in, 1, kCompressBufferSize, inputFile));
            if (ferror(inputFile))
            {
                (void)inflateEnd(&strm);
                fclose(inputFile);
                FATAL() << "XXXX LoadLargeTraceBinaryData file read failed";
            }

            if (strm.avail_in == 0)
            {
                break;
            }
            strm.next_in = in;

            do
            {
                strm.avail_out = kCompressBufferSize;
                strm.next_out  = out;
                ret            = inflate(&strm, Z_NO_FLUSH);
                assert(ret != Z_STREAM_ERROR);
                if (ret == Z_NEED_DICT || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR)
                {
                    (void)inflateEnd(&strm);
                    FATAL() << "XXXX Zlib inflate failed: " << ret;
                }

                have = kCompressBufferSize - strm.avail_out;
                copy(out, have);
            } while (strm.avail_out == 0);
        } while (ret != Z_STREAM_END);

        (void)inflateEnd(&strm);
        fclose(inputFile);
    }
    else
    {
        unsigned char buffer[kCompressBufferSize];
        size_t bytesRead;
        ////while ((bytesRead = fread(reinterpret_cast<char *>(buffer), kCompressBufferSize) ||
        /// inputFile.gcount() > 0)
        while ((bytesRead = fread(buffer, 1, kCompressBufferSize, inputFile)) > 0)
        {
            copy(buffer, bytesRead);
            if (ferror(inputFile))
            {
                fclose(inputFile);
                FATAL() << "Error reading uncompressed file.";
            }
        }
        fclose(inputFile);
    }
}

void FrameCaptureBinaryData::initializeStreamingLoad(bool compression, const std::string &fileName)
{
    mBinaryDataFile = fopen(mBinaryDataFileName.c_str(), "rb");
    if (!mBinaryDataFile)
    {
        FATAL() << "Error loading binary data file: " << mBinaryDataFileName;
    }

    if (mIsBinaryDataCompressed)
    {
        int ret;
        mStream.zalloc   = Z_NULL;
        mStream.zfree    = Z_NULL;
        mStream.opaque   = Z_NULL;
        mStream.avail_in = 0;
        mStream.next_in  = Z_NULL;

        ret = inflateInit2(&mStream, MAX_WBITS + kWindowBitsToGetGzipHeader);
        if (ret != Z_OK)
        {
            FATAL() << "Zlib inflateInit2 failed: " << ret;
        }
        mStreamInitialized = true;  // stream initialized?
    }
}

bool FrameCaptureBinaryData::streamingLoadBlock()
{
    // mData.emplace_back();
    // std::vector<uint8_t> &newBlock = mData.back();
    ASSERT(mMaxDataBlockSize > 128 * 1024);
    // newBlock.resize(mMaxDataBlockSize);
    int ret;
    size_t have      = 0;
    size_t bytesRead = 0;
    static unsigned char in[kCompressBufferSize];
    unsigned char out[kCompressBufferSize];

    if (mIsBinaryDataCompressed)
    {
        // int ret;
        // mStream.avail_out = static_cast<uInt>(mMaxDataBlockSize);
        // mStream.next_out = newBlock.data();

        do
        {
            if (mStream.avail_in == 0)
            {
                mStream.avail_in =
                    static_cast<uInt>(fread(in, 1, kCompressBufferSize, mBinaryDataFile));
                if (ferror(mBinaryDataFile))
                {
                    (void)inflateEnd(&mStream);
                    fclose(mBinaryDataFile);
                    FATAL() << "Read from compressed data file read failed";
                }
                mStream.next_in = in;
            }

            if (mStream.avail_in == 0)
            {
                break;
            }

            do
            {
                int bufferSize = static_cast<int>(
                    std::min((kMaxDataBlockSize - bytesRead), kCompressBufferSize));
                mStream.avail_out = bufferSize;
                mStream.next_out  = out;
                ret               = inflate(&mStream, Z_NO_FLUSH);
                ASSERT(ret != Z_STREAM_ERROR);
                if (ret == Z_NEED_DICT || ret == Z_DATA_ERROR || ret == Z_MEM_ERROR)
                {
                    (void)inflateEnd(&mStream);
                    FATAL() << "Zlib inflate operation failed: " << ret;
                }

                have = bufferSize - mStream.avail_out;
                bytesRead += have;

                copy(out, have);
            } while (mStream.avail_out == 0 && bytesRead < kMaxDataBlockSize);
        } while (ret != Z_STREAM_END && bytesRead != kMaxDataBlockSize);
    }
    else
    {
        if (ferror(mBinaryDataFile))
        {
            fclose(mBinaryDataFile);
            FATAL() << "Error reading uncompressed file:" << mBinaryDataFileName;
        }
    }

    mBlockOffset = bytesRead;
    mData.back().resize(mBlockOffset);
    return (kMaxDataBlockSize == bytesRead);
}

void FrameCaptureBinaryData::endStreamingLoad()
{
    if (mIsBinaryDataCompressed && mStreamInitialized)
    {
        (void)inflateEnd(&mStream);
        mStreamInitialized = false;
    }

    if (mBinaryDataFile)
    {
        fclose(mBinaryDataFile);
        mBinaryDataFile = nullptr;
    }
}

void FrameCaptureBinaryData::initializeSave(bool compression, const std::string &fileName)
{
    mIsBinaryDataCompressed = compression;
    mBinaryDataFileName     = fileName;

    // LUGMAL, for testing purposes.  Containing function is redundant and to be removed.
    initializeStreamingSave(compression, fileName);
}

// FOR TESTING ONLY, to hook up and call the streaming entrypoints!
void FrameCaptureBinaryData::SaveBinaryData()
{
    for (auto &subBuffer : mData)
    {
        if (subBuffer != mData.back())
        {
            streamingSaveBlock(subBuffer, false);
        }
    }
    endStreamingSave(mData.back());
}

void FrameCaptureBinaryData::initializeStreamingSave(bool compression, const std::string &fileName)
{
    mIsBinaryDataCompressed = compression;
    mBinaryDataFileName     = fileName;

    if (mIsBinaryDataCompressed)
    {
        mBinaryDataFile = fopen(mBinaryDataFileName.c_str(), "wb");
        if (!mBinaryDataFile)
        {
            FATAL() << "Error opening streamed compressed file: " << mBinaryDataFileName;
        }

        mStream.zalloc = Z_NULL;
        mStream.zfree  = Z_NULL;
        mStream.opaque = Z_NULL;
        int ret        = deflateInit2(&mStream, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
                                      MAX_WBITS + kWindowBitsToGetGzipHeader, kZlibMemoryLevel,
                                      Z_DEFAULT_STRATEGY);
        if (ret != Z_OK)
        {
            fclose(mBinaryDataFile);
            FATAL() << "Failure initializing Zlib for compression. Zlib, returned " << ret;
        }
    }
    else
    {
        mUncompressedBinaryDataFile = new SaveFileHelper(mBinaryDataFileName);
    }
}

// The old SaveBinaryData will NEVER be used again.  Nuke it and re-use the name.
void FrameCaptureBinaryData::streamingSaveBlock(std::vector<uint8_t> &saveBlock, bool final)
{
    // ASSERT(saveBlock.size() == mMaxDataBlockSize);
    if (mIsBinaryDataCompressed)
    {
        unsigned char out[kCompressBufferSize];

        const unsigned char *in = saveBlock.data();
        size_t remaining        = saveBlock.size();

        while (remaining > 0)
        {
            size_t chunkToProcess = std::min(remaining, static_cast<size_t>(kCompressBufferSize));
            mStream.avail_in      = static_cast<uInt>(chunkToProcess);
            mStream.next_in       = const_cast<unsigned char *>(in);

            do
            {
                mStream.avail_out = kCompressBufferSize;
                mStream.next_out  = out;
                int ret           = deflate(
                    &mStream, (remaining <= kCompressBufferSize && final) ? Z_FINISH : Z_NO_FLUSH);
                if (ret == Z_STREAM_ERROR)
                {
                    deflateEnd(&mStream);
                    fclose(mBinaryDataFile);
                    FATAL() << "Error during deflate: Z_STREAM_ERROR";
                }
                unsigned have = kCompressBufferSize - mStream.avail_out;
                if (fwrite(out, 1, have, mBinaryDataFile) != have || ferror(mBinaryDataFile))
                {
                    deflateEnd(&mStream);
                    fclose(mBinaryDataFile);
                    FATAL() << "Error writing compressed data to file.";
                }
            } while (mStream.avail_out == 0);

            in += chunkToProcess;
            remaining -= chunkToProcess;
        }
    }
    else
    {
        mUncompressedBinaryDataFile->write(saveBlock.data(), saveBlock.size());
    }
}

void FrameCaptureBinaryData::endStreamingSave(std::vector<uint8_t> &lastSaveBlock)
{
    // Resize final block to remove any unused memory and stream out
    lastSaveBlock.resize(mBlockOffset);
    streamingSaveBlock(lastSaveBlock, true);

    if (mIsBinaryDataCompressed)
    {
        int ret = deflateEnd(&mStream);
        if (ret != Z_OK && ret != Z_STREAM_END)
        {
            FATAL() << "Error in deflateEnd while compressing file";
        }
        fclose(mBinaryDataFile);
    }
    else
    {
        delete mUncompressedBinaryDataFile;
    }
}
}  // namespace angle
