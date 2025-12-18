//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// BlobCacheIncremental.h:
//    Defines the class interface for BlobCacheIncremental.
//

#ifndef LIBANGLE_RENDERER_VULKAN_BLOBCACHEINCREMENTAL_H_
#define LIBANGLE_RENDERER_VULKAN_BLOBCACHEINCREMENTAL_H_

#include "common/WorkerThread.h"
#include "common/vulkan/vk_headers.h"
#include "libANGLE/angletypes.h"
#include "libANGLE/renderer/BlobCacheImpl.h"
#include "platform/autogen/FeaturesVk_autogen.h"

namespace rx
{

namespace vk
{
class ErrorContext;
class PipelineCache;

enum class SyncPipelineCacheMode
{
    Immediate,
    Asynchronous
};

// Header data type used for blob cache incremental.
ANGLE_ENABLE_STRUCT_PADDING_WARNINGS

class BlobCacheIncrementalHeader
{
  public:
    void setData(uint32_t dataCRC, uint32_t cacheDataSize, size_t numChunks)
    {
        mDataCRC       = dataCRC;
        mCacheDataSize = cacheDataSize;
        mNumChunks     = numChunks;
        mPadding       = 0;
    }

    void getData(uint32_t *dataCRCOut, uint32_t *cacheDataSizeOut, size_t *numChunksOut) const
    {
        *dataCRCOut       = mDataCRC;
        *cacheDataSizeOut = mCacheDataSize;
        *numChunksOut     = static_cast<size_t>(mNumChunks);
    }

  private:
    uint32_t mDataCRC;
    uint32_t mCacheDataSize;
    uint16_t mNumChunks;
    uint16_t mPadding;
};

constexpr angle::BlobCacheKey kInvalidHash{};

struct BlobCacheIncrementalKey
{
    angle::BlobCacheKey key;
    BlobCacheIncrementalHeader header;
};

ANGLE_DISABLE_STRUCT_PADDING_WARNINGS

// EntryIndex is the index of the entry in the list of keys
// ChunkIndex is the index of the chunk of the entry
// EntryChunkInfo will uniquely identify a particular {entry, chunk} combination
using EntryIndex     = size_t;
using ChunkIndex     = size_t;
using EntryChunkInfo = std::pair<EntryIndex, ChunkIndex>;

// Use a unique EntryChunkInfo that will be used to calculate the hash for the list of keys file
// EntryIndex and ChunkIndex can never reach these limits
constexpr EntryChunkInfo kListOfKeysFileEntryChunkInfo = {std::numeric_limits<EntryIndex>::max(),
                                                          std::numeric_limits<ChunkIndex>::max()};

struct BlobCacheIncrementalOptions
{
    BlobCacheIncrementalOptions() : value(0) {}
    void initialize(const angle::FeaturesVk &featuresVk)
    {
        performBlobCacheDataCompression    = featuresVk.enablePipelineCacheDataCompression.enabled;
        consolidateMultifileBlobCacheFiles = featuresVk.consolidateMultifileBlobCacheFiles.enabled;
        ignorePipelineCacheStepThreshold   = featuresVk.ignorePipelineCacheStepThreshold.enabled;
        enableAsyncPipelineCacheCompression =
            featuresVk.enableAsyncPipelineCacheCompression.enabled;
    }

    union
    {
        struct
        {
            uint8_t performBlobCacheDataCompression : 1;
            uint8_t consolidateMultifileBlobCacheFiles : 1;
            uint8_t ignorePipelineCacheStepThreshold : 1;
            uint8_t enableAsyncPipelineCacheCompression : 1;
            uint8_t padding : 4;
        };
        uint8_t value;
    };
};

class BlobCacheIncremental : public BlobCacheImpl
{
  public:
    BlobCacheIncremental();
    ~BlobCacheIncremental() override;

    void initialize(EGLSetBlobFuncANDROID set,
                    EGLGetBlobFuncANDROID get,
                    const angle::FeaturesVk &features,
                    const VkPhysicalDeviceProperties &physicalDeviceProperties);

    void destroy() override;
    void logStats() const;
    bool valid() const { return mInitialized; }

    angle::Result initPipelineCache(ErrorContext *context, PipelineCache *pipelineCache);

    void onPipelineCacheDestroy(VkDevice device, const PipelineCache &pipelineCache);
    void ensureBlobCacheDataIsLoadedFromDisk();
    void loadBlobCacheDataFromDisk();

    angle::Result syncPipelineCache(VkDevice device, const PipelineCache &pipelineCache);

    void compressAndStorePipelineCache(VkDevice device, const PipelineCache &pipelineCache);

  private:
    void waitAndResetLoadTask();
    void waitAndResetStoreTask();
    void computeBlobCacheChunkKey(const EntryChunkInfo &entryChunkInfo,
                                  angle::BlobCacheKey *hashOut);

    bool getKeysData(angle::MemoryBuffer *scratchBuffer, uint32_t *uncompressedCacheDataSize);
    void putKeysData(size_t uncompressedCacheDataSize, size_t compressedCacheDataSize);

    angle::Result syncPipelineCacheImpl(VkDevice device,
                                        const PipelineCache &pipelineCache,
                                        const SyncPipelineCacheMode mode);

    bool getAndDecompressEntry(uint32_t entryIndex,
                               angle::MemoryBuffer *compressedData,
                               angle::MemoryBuffer *uncompressedData);

    bool getAndDecompressBlobCacheData();

    void compressAndStoreBlob(const angle::MemoryBuffer &pipelineCacheData);
    void storeBlob(const angle::MemoryBuffer &cacheData, const size_t uncompressedSize);

    void clearBlobCacheFiles();
    void consolidateBlobCache();

    void reset()
    {
        // Reset members modified by pipelineCacheIncrementalMode
        mUncompressedBlobCacheSize         = 0;
        mStoredBlobCacheSize               = 0;
        mSizeOfBlobCacheDataLoadedFromDisk = 0;
        mSyncBlobCacheTaskCount            = 0;
        mPipelineCacheSizeAtLastSync       = 0;
        mSkipBlobCacheStore                = false;
        mKeys.clear();
        mBlobCacheData.clear();
    }

    bool mInitialized;

    EGLSetBlobFuncANDROID mSetBlob;
    EGLGetBlobFuncANDROID mGetBlob;
    size_t mPipelineCacheSizeAtLastSync;

    size_t mUncompressedBlobCacheSize;
    size_t mStoredBlobCacheSize;
    size_t mSizeOfBlobCacheDataLoadedFromDisk;
    size_t mSyncBlobCacheTaskCount;
    BlobCacheIncrementalOptions mOptions;
    angle::BlobCacheKey mListOfKeysFileHash;
    std::ostringstream mHashSeed;
    bool mSkipBlobCacheStore;

    std::vector<BlobCacheIncrementalKey> mKeys;

    // Used to hold the uncompressed blobcache data loaded from disk
    angle::MemoryBuffer mBlobCacheData;
    // Holds the WaitableEvent for the task to load the blobcache from disk
    std::shared_ptr<angle::WaitableEvent> mLoadBlobCacheDataFromDiskEvent;
    // Use thread pool to sync cache data.
    std::shared_ptr<angle::WorkerThreadPool> mThreadPool;
    // Holds the WaitableEvent for the task to store blobcache data to disk
    std::shared_ptr<angle::WaitableEvent> mStoreBlobCacheDataToDiskEvent;
    // Holds the AsyncWaitableEvent tracking an in-progress call to syncPipelineCacheImpl
    std::shared_ptr<angle::AsyncWaitableEvent> mSyncInProgressEvent;
    // Protects access to mSyncInProgressEvent
    angle::SimpleMutex mMutex;
};
}  // namespace vk
}  // namespace rx

#endif  // LIBANGLE_RENDERER_VULKAN_BLOBCACHEINCREMENTAL_H_
