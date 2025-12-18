//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// BlobCacheIncremental.cpp:
//    Implements the class methods for BlobCacheIncremental.
//

#ifdef UNSAFE_BUFFERS_BUILD
#    pragma allow_unsafe_buffers
#endif

#include "libANGLE/renderer/vulkan/BlobCacheIncremental.h"
#include "libANGLE/BlobCache.h"
#include "libANGLE/renderer/vulkan/vk_utils.h"
#include "libANGLE/trace.h"

#define USE_SYSTEM_ZLIB
#include "compression_utils_portable.h"

constexpr size_t kMaxBlobCacheChunkSize = 8 * 1024 * 1024;

// For games requiring large sized pipeline caches, set kMaxTotalCompressedDataSize to
// 256MB with 4000 entry limit.
constexpr size_t kMaxTotalCompressedDataSize = 256 * 1024 * 1024;
constexpr size_t kMaxEntries                 = 4000;

namespace rx
{
namespace vk
{

// Blob cache incremental version. It should be incremented any time there is an incompatible update
// to BlobCacheIncremental.
constexpr uint32_t kBlobCacheIncrementalVersion  = 1;
constexpr size_t kBlobCacheIncrementalHeaderSize = sizeof(BlobCacheIncrementalHeader);
constexpr size_t kBlobCacheIncrementalKeySize    = sizeof(BlobCacheIncrementalKey);

namespace
{
class CompressAndStorePipelineCacheTask : public angle::Closure
{
  public:
    CompressAndStorePipelineCacheTask(BlobCacheIncremental *blobCacheIncremental,
                                      VkDevice device,
                                      const PipelineCache &pipelineCache)
        : mBlobCacheIncremental(blobCacheIncremental),
          mDevice(device),
          mPipelineCache(pipelineCache)
    {}

    void operator()() override
    {
        ANGLE_TRACE_EVENT0("gpu.angle", "compressAndStorePipelineCache");
        ASSERT(mBlobCacheIncremental);
        mBlobCacheIncremental->compressAndStorePipelineCache(mDevice, mPipelineCache);
    }

  private:
    BlobCacheIncremental *mBlobCacheIncremental;
    VkDevice mDevice;
    const PipelineCache &mPipelineCache;
};

class LoadBlobCacheDataFromDiskTask : public angle::Closure
{
  public:
    LoadBlobCacheDataFromDiskTask(BlobCacheIncremental *blobCacheIncremental)
        : mBlobCacheIncremental(blobCacheIncremental)
    {}

    void operator()() override
    {
        ANGLE_TRACE_EVENT0("gpu.angle", "loadBlobCacheDataFromDisk");
        ASSERT(mBlobCacheIncremental);
        mBlobCacheIncremental->loadBlobCacheDataFromDisk();
    }

  private:
    BlobCacheIncremental *mBlobCacheIncremental;
};

// Validate that the CRC for data matches the expected CRC.
bool ValidateCrc(const uint8_t *data, const size_t size, const uint32_t expectedCrc)
{
    ASSERT(expectedCrc != 0);

    const uint32_t computedCRC = angle::GenerateCRC32(data, size);
    if (computedCRC != expectedCrc)
    {
        // If the expected CRC does not match the computed CRC from the data,
        // there has been an unexpected data corruption.
        ERR() << "Expected CRC = " << expectedCrc << ", Actual CRC = " << computedCRC;

        ERR() << "Data extracted from the cache headers: " << std::hex << ", expectedCrc = 0x"
              << expectedCrc;

        ERR() << "CRC check failed; possible pipeline cache data corruption.";
        return false;
    }

    return true;
}

size_t GetPipelineCacheStepThreshold(size_t pipelineCacheSizeIncrease)
{
    constexpr size_t kPipelineCacheSizeIncreaseHistorySize = 12;
    static size_t pipelineCacheSizeIncreaseTotal           = 0;
    static size_t pipelineCacheSizeIncreaseHistoryIndex    = 0;
    static std::array<size_t, kPipelineCacheSizeIncreaseHistorySize>
        pipelineCacheSizeIncreaseHistory = {};

    constexpr size_t kThresholdOverrideHistorySize = 4;
    static size_t thresholdOverrideIndex           = 0;
    static angle::BitSet<kThresholdOverrideHistorySize> thresholdOverride{0};

    constexpr size_t kThresholdOverrideResetHistorySize = 6;
    static size_t thresholdOverrideResetIndex           = 0;
    static angle::BitSet<kThresholdOverrideResetHistorySize> thresholdOverrideReset{0};

    constexpr size_t kThresholdOverrideMin = 8 * 1024;
    constexpr size_t kThresholdOverrideMax = 12 * 1024;
    constexpr size_t kOverrideThreshold    = 1024 * 1024;

    // Check if threshold override is necessary
    thresholdOverrideReset.set(thresholdOverrideResetIndex,
                               pipelineCacheSizeIncrease < kThresholdOverrideMin);
    thresholdOverrideResetIndex =
        (thresholdOverrideResetIndex + 1) % kThresholdOverrideResetHistorySize;

    if (thresholdOverrideReset.all())
    {
        thresholdOverride.reset();
        thresholdOverrideReset.reset();
    }

    if (thresholdOverride.all())
    {
        return kOverrideThreshold;
    }

    thresholdOverride.set(thresholdOverrideIndex,
                          pipelineCacheSizeIncrease > kThresholdOverrideMax);
    thresholdOverrideIndex = (thresholdOverrideIndex + 1) % kThresholdOverrideHistorySize;

    // Calculate the average and clamp it to [4 * 1024, 1024 * 1024]
    constexpr size_t kMin = 4 * 1024;
    constexpr size_t kMax = 1024 * 1024;
    size_t average        = pipelineCacheSizeIncreaseTotal / kPipelineCacheSizeIncreaseHistorySize;
    size_t threshold      = gl::clamp(average, kMin, kMax);

    // Threshold will be the mid-point of the round-up and round-down closest powers of 2
    threshold--;
    threshold |= threshold >> 1;
    threshold |= threshold >> 2;
    threshold |= threshold >> 4;
    threshold |= threshold >> 8;
    threshold |= threshold >> 16;
    size_t roundUpValue   = threshold + 1;
    size_t roundDownValue = threshold - (threshold >> 1);
    threshold             = (roundUpValue + roundDownValue) / 2;

    // Update trackers with new data
    pipelineCacheSizeIncreaseTotal =
        (pipelineCacheSizeIncreaseTotal -
         pipelineCacheSizeIncreaseHistory[pipelineCacheSizeIncreaseHistoryIndex]) +
        pipelineCacheSizeIncrease;
    pipelineCacheSizeIncreaseHistory[pipelineCacheSizeIncreaseHistoryIndex] =
        pipelineCacheSizeIncrease;
    pipelineCacheSizeIncreaseHistoryIndex =
        (pipelineCacheSizeIncreaseHistoryIndex + 1) % kPipelineCacheSizeIncreaseHistorySize;

    return threshold;
}

// Get value for key from blob cache and append it
egl::CacheGetResult GetBlobCacheData(EGLGetBlobFuncANDROID getBlobFunc,
                                     const angle::BlobCacheKey &key,
                                     angle::MemoryBuffer *scratchBuffer)
{
    EGLsizeiANDROID valueSize = getBlobFunc(key.data(), key.size(), nullptr, 0);
    if (valueSize <= 0)
    {
        return egl::CacheGetResult::NotFound;
    }

    if (static_cast<size_t>(valueSize) < kBlobCacheIncrementalHeaderSize)
    {
        // Blob is not large enough to contain a full header,
        // blob is corrupted.
        return egl::CacheGetResult::Rejected;
    }

    const EGLsizeiANDROID originalValueSize = valueSize;
    const size_t memoryBufferOffset         = scratchBuffer->size();
    ASSERT(memoryBufferOffset + valueSize <= scratchBuffer->capacity());
    valueSize =
        getBlobFunc(key.data(), key.size(), scratchBuffer->data() + memoryBufferOffset, valueSize);

    // Make sure the key/value pair still exists/is unchanged after the second call
    // (modifications to the application cache by another thread are a possibility)
    if (valueSize != originalValueSize)
    {
        // This warning serves to find issues with the application cache, none of which are
        // currently known to be thread-safe.  If such a use ever arises, this WARN can be
        // removed.
        WARN() << "Binary blob no longer available in cache (removed by a thread?)";
        return egl::CacheGetResult::Rejected;
    }

    bool resizeResult = scratchBuffer->resize(memoryBufferOffset + valueSize);
    ASSERT(resizeResult == true);
    return egl::CacheGetResult::Success;
}

bool DecompressData(const angle::MemoryBuffer &compressedData,
                    size_t expectedUncompressedDataSize,
                    angle::MemoryBuffer *uncompressedData)
{
    ASSERT(expectedUncompressedDataSize != 0);

    const size_t uncompressedDataOffset = uncompressedData->size();
    ASSERT(uncompressedDataOffset + expectedUncompressedDataSize <= uncompressedData->capacity());

    uLong destLen                = static_cast<uLong>(expectedUncompressedDataSize);
    uint8_t *uncompressedDataPtr = uncompressedData->data() + uncompressedDataOffset;

    int zResult =
        zlib_internal::GzipUncompressHelper(uncompressedDataPtr, &destLen, compressedData.data(),
                                            static_cast<uLong>(compressedData.size()));

    if (zResult != Z_OK)
    {
        WARN() << "Failed to decompress data: " << zResult << "\n";
        return false;
    }

    const size_t actualUncompressedDataSize = static_cast<size_t>(destLen);

    // Verify actual and expected size match
    if (actualUncompressedDataSize != expectedUncompressedDataSize)
    {
        WARN() << "Expected entry size = " << expectedUncompressedDataSize
               << ", Actual entry size = " << actualUncompressedDataSize;
        return false;
    }

    // Trim to actual size.
    const size_t newSize = uncompressedDataOffset + actualUncompressedDataSize;
    ASSERT(newSize <= uncompressedData->capacity());
    bool resizeResult = uncompressedData->resize(newSize);
    ASSERT(resizeResult == true);

    return true;
}

// A thread-safe and scoped AyncWaitableEvent that -
// 1. performs an atomic read-modify-write of <eventInOut>
// 2. waits for a prior AyncWaitableEvent, if requested
// 3. on success, object is considered valid and the wrapped AyncWaitableEvent
//    is marked ready when the object goes out of scope
class ScopedAyncWaitableEvent final
{
  public:
    ScopedAyncWaitableEvent(angle::SimpleMutex &mutex,
                            const bool waitForReady,
                            std::shared_ptr<angle::AsyncWaitableEvent> *eventInOut)
    {
        ASSERT(eventInOut);

        std::shared_ptr<angle::AsyncWaitableEvent> previousEvent;
        {
            std::lock_guard<angle::SimpleMutex> lock(mutex);

            previousEvent = *eventInOut;
            if (!waitForReady && previousEvent && !previousEvent->isReady())
            {
                return;
            }

            mEvent      = std::make_shared<angle::AsyncWaitableEvent>();
            *eventInOut = mEvent;
        }

        if (waitForReady && previousEvent)
        {
            previousEvent->wait();
        }
    }

    ~ScopedAyncWaitableEvent()
    {
        if (mEvent)
        {
            mEvent->markAsReady();
            mEvent.reset();
        }
    }

    bool valid() const { return mEvent != nullptr; }

  private:
    std::shared_ptr<angle::AsyncWaitableEvent> mEvent;
};
}  // anonymous namespace

BlobCacheIncremental::BlobCacheIncremental()
    : mInitialized(false),
      mSetBlob(nullptr),
      mGetBlob(nullptr),
      mPipelineCacheSizeAtLastSync(0),
      mUncompressedBlobCacheSize(0),
      mStoredBlobCacheSize(0),
      mSizeOfBlobCacheDataLoadedFromDisk(0),
      mSyncBlobCacheTaskCount(0),
      mListOfKeysFileHash(kInvalidHash),
      mSkipBlobCacheStore(false)
{}

BlobCacheIncremental::~BlobCacheIncremental()
{
    ASSERT(mKeys.empty());
    ASSERT(mBlobCacheData.empty());
}

void BlobCacheIncremental::initialize(EGLSetBlobFuncANDROID set,
                                      EGLGetBlobFuncANDROID get,
                                      const angle::FeaturesVk &featuresVk,
                                      const VkPhysicalDeviceProperties &physicalDeviceProperties)
{
    ASSERT(set != nullptr);
    ASSERT(get != nullptr);

    // If the same set and get functions are used and the load event is still
    // in progress, skip reinitialization and early-return.
    if (mLoadBlobCacheDataFromDiskEvent && set == mSetBlob && get == mGetBlob)
    {
        ASSERT(mInitialized);
        return;
    }

    // Wait for any load tasks spawned from a previous initialize call
    waitAndResetLoadTask();

    ASSERT(mBlobCacheData.empty());

    mSetBlob = set;
    mGetBlob = get;

    mOptions.initialize(featuresVk);

    mHashSeed.str("");
    mHashSeed << "ANGLE Pipeline Cache: BlobCacheIncrementalVersion:"
              << std::to_string(kBlobCacheIncrementalVersion)
              << "Options:" << std::to_string(mOptions.value);
    // Add the pipeline cache UUID to make sure the blob cache always gives a compatible pipeline
    // cache.  It's not particularly necessary to write it as a hex number as done here, so long as
    // there is no '\0' in the result.
    for (const uint32_t c : physicalDeviceProperties.pipelineCacheUUID)
    {
        mHashSeed << std::hex << c;
    }
    // Add the vendor and device id too for good measure.
    mHashSeed << std::hex << physicalDeviceProperties.vendorID;
    mHashSeed << std::hex << physicalDeviceProperties.deviceID;

    // Compute and store the mListOfKeysFileHash as this hash will be static for the lifetime of the
    // run
    computeBlobCacheChunkKey(kListOfKeysFileEntryChunkInfo, &mListOfKeysFileHash);

    mThreadPool = angle::WorkerThreadPool::Create(0, ANGLEPlatformCurrent());
    ASSERT(mThreadPool && mThreadPool->isAsync());

    // Post a job to the worker threadpool to load blob cache data from disk
    mLoadBlobCacheDataFromDiskEvent =
        mThreadPool->postWorkerTask(std::make_shared<LoadBlobCacheDataFromDiskTask>(this));

    mInitialized = true;
}

void BlobCacheIncremental::destroy()
{
    waitAndResetLoadTask();

    ASSERT(mStoreBlobCacheDataToDiskEvent == nullptr);

    // Destroy thread pool
    mThreadPool.reset();

    mInitialized = false;

    // Reset incremental mode member vars
    reset();

    // Reset blob funcs and keys data
    mSetBlob            = nullptr;
    mGetBlob            = nullptr;
    mOptions.value      = 0;
    mListOfKeysFileHash = kInvalidHash;
    mHashSeed.str("");
    mBlobCacheData.destroy();
}

angle::Result BlobCacheIncremental::initPipelineCache(ErrorContext *context,
                                                      PipelineCache *pipelineCache)
{
    ASSERT(pipelineCache);
    ASSERT(mInitialized || mBlobCacheData.empty());

    // Create pipeline cache with blob cache data from disk.
    VkPipelineCacheCreateInfo pipelineCacheCreateInfo = {};

    pipelineCacheCreateInfo.sType           = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    pipelineCacheCreateInfo.flags           = 0;
    pipelineCacheCreateInfo.initialDataSize = mBlobCacheData.size();
    pipelineCacheCreateInfo.pInitialData = mBlobCacheData.empty() ? nullptr : mBlobCacheData.data();

    ANGLE_VK_TRY(context, pipelineCache->init(context->getDevice(), pipelineCacheCreateInfo));

    // Pipeline initialization is complete, release blob cache data store
    mBlobCacheData.destroy();

    return angle::Result::Continue;
}

void BlobCacheIncremental::waitAndResetLoadTask()
{
    if (mLoadBlobCacheDataFromDiskEvent && !mLoadBlobCacheDataFromDiskEvent->isReady())
    {
        mLoadBlobCacheDataFromDiskEvent->wait();
    }
    mLoadBlobCacheDataFromDiskEvent.reset();
}

void BlobCacheIncremental::waitAndResetStoreTask()
{
    if (mStoreBlobCacheDataToDiskEvent && !mStoreBlobCacheDataToDiskEvent->isReady())
    {
        mStoreBlobCacheDataToDiskEvent->wait();
    }
    mStoreBlobCacheDataToDiskEvent.reset();
}

void BlobCacheIncremental::onPipelineCacheDestroy(VkDevice device,
                                                  const PipelineCache &pipelineCache)
{
    ASSERT(pipelineCache.valid());

    // Wait for in-progress calls to syncPipelineCacheImpl to complete
    ScopedAyncWaitableEvent scopedEvent(mMutex, true, &mSyncInProgressEvent);
    ASSERT(scopedEvent.valid());

    // Wait for existing store tasks to complete.
    waitAndResetStoreTask();

    angle::Result result =
        syncPipelineCacheImpl(device, pipelineCache, SyncPipelineCacheMode::Immediate);
    if (result != angle::Result::Continue)
    {
        // Log that there was an error and move on
        INFO() << "Unable to sync pipeline cache in onPipelineCacheDestroy.";
    }

    mPipelineCacheSizeAtLastSync = 0;
    mSkipBlobCacheStore          = false;
}

void BlobCacheIncremental::ensureBlobCacheDataIsLoadedFromDisk()
{
    waitAndResetLoadTask();
}

void BlobCacheIncremental::computeBlobCacheChunkKey(const EntryChunkInfo &entryChunkInfo,
                                                    angle::BlobCacheKey *hashOut)
{
    ASSERT(!mHashSeed.str().empty());
    std::ostringstream hashStream(mHashSeed.str(), std::ios_base::ate);

    // Add entryIndex to generate unique keys for each entry.
    hashStream << std::hex << static_cast<uint32_t>(entryChunkInfo.first);

    // Add chunkIndex to generate unique key for chunks.
    hashStream << std::hex << static_cast<uint32_t>(entryChunkInfo.second);

    const std::string &hashString = hashStream.str();
    angle::base::SHA1HashBytes(reinterpret_cast<const unsigned char *>(hashString.c_str()),
                               hashString.length(), hashOut->data());
}

void BlobCacheIncremental::loadBlobCacheDataFromDisk()
{
    // Clear the blobCache data store that will hold the blob from disk
    reset();

    bool success = getAndDecompressBlobCacheData();
    if (success == false)
    {
        WARN() << "Failed to load pipeline blob cache data from disk. Performance may degrade.";
        // Clear out any data that could have been partially loaded
        reset();
        return;
    }

    ASSERT(success == true);
    INFO() << "Successfully loaded " << mSizeOfBlobCacheDataLoadedFromDisk / 1024.0 / 1024.0
           << " MB of blobcache data from disk.";

    if (mOptions.consolidateMultifileBlobCacheFiles && mKeys.size() > 1)
    {
        consolidateBlobCache();
    }
}

bool BlobCacheIncremental::getKeysData(angle::MemoryBuffer *scratchBuffer,
                                       uint32_t *uncompressedCacheDataSize)
{
    ASSERT(scratchBuffer != nullptr);
    ASSERT(uncompressedCacheDataSize != nullptr);
    ASSERT(mListOfKeysFileHash != kInvalidHash);

    uint32_t dataCRC;
    size_t numChunks;

    scratchBuffer->clear();

    const egl::CacheGetResult cacheResult =
        GetBlobCacheData(mGetBlob, mListOfKeysFileHash, scratchBuffer);
    if (cacheResult == egl::CacheGetResult::NotFound)
    {
        // Nothing in the cache.
        return true;
    }

    if (cacheResult != egl::CacheGetResult::Success)
    {
        // Blob corrupted or only loaded partially.
        // Treat both as a legitimate failure
        return false;
    }

    BlobCacheIncrementalHeader keyHeaderData = {};
    memcpy(&keyHeaderData, scratchBuffer->data(), kBlobCacheIncrementalHeaderSize);
    keyHeaderData.getData(&dataCRC, uncompressedCacheDataSize, &numChunks);

    // The keys file should not have more than 1 chunk
    ASSERT(numChunks == 1);

    // The data must not contain corruption.
    if (*uncompressedCacheDataSize == 0 || numChunks != 1)
    {
        WARN() << "Unexpected values while unpacking chunk index 0: "
               << "uncompressedCacheDataSize = " << *uncompressedCacheDataSize
               << ", numChunks = " << numChunks;

        return false;
    }

    // Extract the list of keys from the blob
    // The blob is made up of the header along with the payload that is the list of keys data
    size_t totalSizeOfEntries = scratchBuffer->size() - kBlobCacheIncrementalHeaderSize;
    size_t numEntries         = totalSizeOfEntries / kBlobCacheIncrementalKeySize;
    ASSERT(numEntries <= kMaxEntries);

    mKeys.resize(numEntries);
    memcpy(mKeys.data(), scratchBuffer->data() + kBlobCacheIncrementalHeaderSize,
           totalSizeOfEntries);

    return ValidateCrc(reinterpret_cast<uint8_t *>(mKeys.data()), totalSizeOfEntries, dataCRC);
}

void BlobCacheIncremental::putKeysData(size_t uncompressedCacheDataSize,
                                       size_t compressedCacheDataSize)
{
    angle::MemoryBuffer listOfKeysFileData;
    const size_t keysSize         = (kBlobCacheIncrementalKeySize * mKeys.size());
    size_t listOfKeysFileDataSize = kBlobCacheIncrementalHeaderSize + keysSize;
    if (!listOfKeysFileData.reserve(listOfKeysFileDataSize))
    {
        WARN() << "Failed to allocate memory for key file.";
        return;
    }

    BlobCacheIncrementalHeader headerData = {};
    const uint32_t dataCRC =
        angle::GenerateCRC32(reinterpret_cast<uint8_t *>(mKeys.data()), keysSize);
    const uint32_t totalUncompressedCacheSize =
        static_cast<uint32_t>(uncompressedCacheDataSize + mUncompressedBlobCacheSize);
    const size_t numChunks = 1;  // Keys is just a single chunk
    headerData.setData(dataCRC, totalUncompressedCacheSize, numChunks);

    // Append the header
    bool appendResult = listOfKeysFileData.appendRaw(reinterpret_cast<uint8_t *>(&headerData),
                                                     kBlobCacheIncrementalHeaderSize);
    ASSERT(appendResult == true);

    // Append all BlobCacheIncrementalKey data
    appendResult =
        listOfKeysFileData.appendRaw(reinterpret_cast<uint8_t *>(mKeys.data()), keysSize);
    ASSERT(appendResult == true);

    ASSERT(listOfKeysFileData.size() == listOfKeysFileDataSize);
    ASSERT(mListOfKeysFileHash != kInvalidHash);

    // Rewrite the Keys file with the existing keys along with the new keys
    mSetBlob(mListOfKeysFileHash.data(), mListOfKeysFileHash.size(), listOfKeysFileData.data(),
             listOfKeysFileData.size());

    mUncompressedBlobCacheSize = totalUncompressedCacheSize;
    mStoredBlobCacheSize += compressedCacheDataSize;
}

bool BlobCacheIncremental::getAndDecompressEntry(uint32_t entryIndex,
                                                 angle::MemoryBuffer *allChunkData,
                                                 angle::MemoryBuffer *uncompressedData)
{
    ASSERT(allChunkData != nullptr);
    ASSERT(uncompressedData != nullptr);

    uint32_t dataCRC;
    size_t numChunks;
    uint32_t expectedEntrySize;

    // Get and unpack the header for the entry.
    ASSERT(mKeys.size() > entryIndex);
    BlobCacheIncrementalHeader &header = mKeys[entryIndex].header;
    header.getData(&dataCRC, &expectedEntrySize, &numChunks);

    angle::MemoryBuffer *entryData =
        mOptions.performBlobCacheDataCompression ? allChunkData : uncompressedData;

    // If compression is enabled, utilize the entryData buffer to hold the compressed data
    // Otherwise, write directly into the uncompressData buffer
    if (mOptions.performBlobCacheDataCompression)
    {
        // Clear the entryData buffer
        if (!entryData->clearAndReserve(expectedEntrySize))
        {
            WARN() << "Unable to allocate buffer for compressed blob data";
            return false;
        }
    }
    ASSERT(entryData->size() + expectedEntrySize <= entryData->capacity());

    const size_t startingOffset = entryData->size();

    // Fetch all chunks
    for (size_t chunkIndex = 0; chunkIndex < numChunks; ++chunkIndex)
    {
        // Compute the hash key for the chunk.
        angle::BlobCacheKey chunkCacheHash;
        computeBlobCacheChunkKey({entryIndex, chunkIndex}, &chunkCacheHash);

        if (GetBlobCacheData(mGetBlob, chunkCacheHash, entryData) != egl::CacheGetResult::Success)
        {
            WARN() << "Failed to load blob cache data chunk: " << chunkIndex
                   << "of total chunks: " << numChunks << " for entry index: " << entryIndex;
            return false;
        }
    }

    const size_t actualEntrySize = entryData->size() - startingOffset;

    // Validate CRC of entry
    if (!ValidateCrc(entryData->data() + startingOffset, actualEntrySize, dataCRC))
    {
        return false;
    }

    // Update the total blob cache size loaded from disk
    mSizeOfBlobCacheDataLoadedFromDisk += actualEntrySize;

    if (mOptions.performBlobCacheDataCompression)
    {
        // Decompress and append entry
        if (!DecompressData(*entryData, expectedEntrySize, uncompressedData))
        {
            WARN() << "Failed to decompress blob cache data. Performance may degrade";
            return false;
        }
    }
    else
    {
        // Verify actual and expected size match
        if (actualEntrySize != expectedEntrySize)
        {
            WARN() << "Expected entry size = " << expectedEntrySize
                   << ", Actual entry size = " << actualEntrySize;
            return false;
        }
    }

    return true;
}

bool BlobCacheIncremental::getAndDecompressBlobCacheData()
{
    bool success = false;

    // MemoryBuffer to hold entry data
    angle::MemoryBuffer entryData;
    // The keys data file cannot be larger than kMaxBlobCacheChunkSize
    // Allocate this amount and reuse entryData when loading the entries
    if (!entryData.reserve(kMaxBlobCacheChunkSize))
    {
        ERR() << "Failed to allocate memory for binary blob";
        return success;
    }

    uint32_t expectedUncompressedSize = 0;
    if (!getKeysData(&entryData, &expectedUncompressedSize))
    {
        return success;
    }

    size_t numEntries = mKeys.size();

    if (numEntries == 0)
    {
        // The List of Keys File is empty. Report success as there is nothing to load
        INFO() << "No binary blob found. Nothing to load.";
        success = true;
        return success;
    }

    // The expectedUncompressedSize in the header of the list-of-keys file is the sum of all
    // entry sizes.
    size_t totalUncompressedCacheDataSize = expectedUncompressedSize;

    if (!mBlobCacheData.clearAndReserve(totalUncompressedCacheDataSize))
    {
        ERR() << "Failed to allocate memory for binary blob";
        return success;
    }

    for (uint32_t entryIndex = 0; entryIndex < numEntries; entryIndex++)
    {
        if (!getAndDecompressEntry(entryIndex, &entryData, &mBlobCacheData))
        {
            return success;
        }
    }

    ASSERT(totalUncompressedCacheDataSize == mBlobCacheData.size());
    mUncompressedBlobCacheSize = totalUncompressedCacheDataSize;
    mStoredBlobCacheSize       = mSizeOfBlobCacheDataLoadedFromDisk;

    success = true;
    return success;
}

angle::Result BlobCacheIncremental::syncPipelineCache(VkDevice device,
                                                      const PipelineCache &pipelineCache)
{
    const SyncPipelineCacheMode mode = mOptions.enableAsyncPipelineCacheCompression
                                           ? SyncPipelineCacheMode::Asynchronous
                                           : SyncPipelineCacheMode::Immediate;

    // Skip this sync if another is already in progress
    ScopedAyncWaitableEvent scopedEvent(mMutex, false, &mSyncInProgressEvent);
    if (!scopedEvent.valid())
    {
        INFO() << "Another thread is already performing a sync, early-return";
        return angle::Result::Continue;
    }

    return syncPipelineCacheImpl(device, pipelineCache, mode);
}

angle::Result BlobCacheIncremental::syncPipelineCacheImpl(VkDevice device,
                                                          const PipelineCache &pipelineCache,
                                                          const SyncPipelineCacheMode mode)
{
    ASSERT(mInitialized);
    ASSERT(pipelineCache.valid());

    // If the last task hasn't finished, skip the sync.
    if (mStoreBlobCacheDataToDiskEvent && !mStoreBlobCacheDataToDiskEvent->isReady())
    {
        return angle::Result::Continue;
    }

    if (mSkipBlobCacheStore)
    {
        INFO() << "Skip syncing compressed pipeline cache data: "
               << mStoredBlobCacheSize / 1024.0 / 1024.0 << " MB"
               << " with a maximum of maxTotalCompressedDataSize: "
               << kMaxTotalCompressedDataSize / 1024.0 / 1024.0 << " MB"
               << " and current entry count of " << mKeys.size() << " with a max entry count of "
               << kMaxEntries;
        // Max disk space limit reached, skip storing
        return angle::Result::Continue;
    }

    size_t pipelineCacheSize = 0;
    VkResult result          = pipelineCache.getCacheData(device, &pipelineCacheSize, nullptr);
    if (result != VK_SUCCESS)
    {
        // Log warning and move on
        WARN() << "Unable to query size of pipeline cache in syncPipelineCacheImpl.";
        return angle::Result::Continue;
    }

    // Make sure we will receive enough data to hold the pipeline cache header
    if (pipelineCacheSize <= kPipelineCacheHeaderSize)
    {
        // No pipeline cache data to read, update threshold tracker and skip the sync.
        GetPipelineCacheStepThreshold(0);
        return angle::Result::Continue;
    }

    ASSERT(pipelineCacheSize >= mPipelineCacheSizeAtLastSync);
    size_t pipelineCacheSizeIncrease = pipelineCacheSize - mPipelineCacheSizeAtLastSync;
    mPipelineCacheSizeAtLastSync     = pipelineCacheSize;

    // Don't check pipeline cache step threshold when either ignorePipelineCacheStepThreshold
    // is enabled or SyncPipelineCacheMode is Immediate
    const bool ignorePipelineCacheStepThreshold =
        mOptions.ignorePipelineCacheStepThreshold || mode == SyncPipelineCacheMode::Immediate;
    if (!ignorePipelineCacheStepThreshold &&
        pipelineCacheSize < GetPipelineCacheStepThreshold(pipelineCacheSizeIncrease))
    {
        // The pipeline cache has not increased in size enough since the last sync to warrant a
        // write to disk, skip the sync.
        return angle::Result::Continue;
    }

    // Reset mPipelineCacheSizeAtLastSync since we are flushing the entire blob to disk
    mPipelineCacheSizeAtLastSync = 0;

    if (mode == SyncPipelineCacheMode::Asynchronous)
    {
        // Create task to compress.
        ASSERT(mThreadPool && mThreadPool->isAsync());
        mStoreBlobCacheDataToDiskEvent = mThreadPool->postWorkerTask(
            std::make_shared<CompressAndStorePipelineCacheTask>(this, device, pipelineCache));
    }
    else
    {
        ASSERT(mode == SyncPipelineCacheMode::Immediate);
        compressAndStorePipelineCache(device, pipelineCache);
    }

    return angle::Result::Continue;
}

void BlobCacheIncremental::storeBlob(const angle::MemoryBuffer &cacheData,
                                     const size_t uncompressedSize)
{
    // If the cacheData.size() is larger than kMaxBlobCacheChunkSize,
    // divide the large blob into several chunks to store seperately. There is no function to query
    // the limit size in android.
    const size_t numChunks =
        UnsignedCeilDivide(static_cast<unsigned int>(cacheData.size()),
                           kMaxBlobCacheChunkSize - kBlobCacheIncrementalHeaderSize);
    ASSERT(numChunks <= UINT16_MAX);
    size_t chunkSize = UnsignedCeilDivide(static_cast<unsigned int>(cacheData.size()),
                                          static_cast<unsigned int>(numChunks));
    uint32_t dataCRC = angle::GenerateCRC32(cacheData.data(), cacheData.size());

    uint32_t entryIndex = static_cast<uint32_t>(mKeys.size());
    size_t offset       = 0;

    // Generate header for entry
    BlobCacheIncrementalHeader headerData = {};
    headerData.setData(dataCRC, static_cast<uint32_t>(uncompressedSize),
                       static_cast<size_t>(numChunks));

    for (size_t chunkIndex = 0; chunkIndex < numChunks; ++chunkIndex)
    {
        if (chunkIndex == numChunks - 1)
        {
            chunkSize = cacheData.size() - offset;
        }

        // Create unique hash key.
        angle::BlobCacheKey chunkCacheHash;
        computeBlobCacheChunkKey({entryIndex, chunkIndex}, &chunkCacheHash);

        if (chunkIndex == 0)
        {
            // Keep track of this new entry to be written to the list-of-keys file
            mKeys.push_back({chunkCacheHash, headerData});
        }

        mSetBlob(chunkCacheHash.data(), chunkCacheHash.size(), cacheData.data() + offset,
                 chunkSize);

        offset += chunkSize;
    }

    ASSERT(offset == cacheData.size());

    putKeysData(uncompressedSize, cacheData.size());
}

void BlobCacheIncremental::compressAndStoreBlob(const angle::MemoryBuffer &pipelineCacheData)
{
    angle::MemoryBuffer compressedDataBuffer;
    const angle::MemoryBuffer *blobCacheData = &pipelineCacheData;
    if (mOptions.performBlobCacheDataCompression)
    {
        // To make it possible to store more pipeline cache data, use compression.
        if (!angle::CompressBlob(pipelineCacheData.size(), pipelineCacheData.data(),
                                 &compressedDataBuffer))
        {
            INFO() << "Skip syncing pipeline cache data as it failed compression.";
            return;
        }

        blobCacheData = &compressedDataBuffer;
    }

    const size_t uncompressedCacheDataSize = pipelineCacheData.size();

    // The compressed pipeline cache will be divided into several chunks to store in blob cache,
    // and the largest total size of blob cache in Android Framework is set to 256MB for release
    // branch, so we could handle big pipeline cache data well enough here. Based on profiling data
    // showing two things below
    //      1. the compressions ratio ranges from 2.5:1 to 5:1
    //      2. the larger pipelineCache size the higher the compression ratio
    //         therefore, the pipelineCache larger than 200MB would be compressed with 2.x:1 ratio.
    // a compressed size limit of 256MB allows an app to store an uncompressed blob of about 640MB.

    // The newTotalBlobCacheSizeOnDisk is the sum of:
    // 1. The size of all the entries stored on disk
    // 2. The entry that Angle is about to store
    // 3. The 10MB of reserved space for Android framework header metadata
    constexpr size_t kMultifileMetadata = 10 * 1024 * 1024;
    const size_t newTotalBlobCacheSizeOnDisk =
        mStoredBlobCacheSize + blobCacheData->size() + kMultifileMetadata;

    if (newTotalBlobCacheSizeOnDisk >= kMaxTotalCompressedDataSize ||
        mKeys.size() + 1 >= kMaxEntries)
    {
        WARN() << "Skip syncing compressed pipeline cache data: "
               << newTotalBlobCacheSizeOnDisk / 1024.0 / 1024.0 << " MB"
               << " with a maximum of maxTotalCompressedDataSize: "
               << kMaxTotalCompressedDataSize / 1024.0 / 1024.0 << " MB"
               << " and current entry count of " << mKeys.size() << " with a max entry count of "
               << kMaxEntries;
        mSkipBlobCacheStore = true;
        return;
    }

    storeBlob(*blobCacheData, uncompressedCacheDataSize);
}

void BlobCacheIncremental::compressAndStorePipelineCache(VkDevice device,
                                                         const PipelineCache &pipelineCache)
{
    ASSERT(pipelineCache.valid());

    // Query pipeline cache size
    size_t pipelineCacheSize = 0;
    VkResult result          = pipelineCache.getCacheData(device, &pipelineCacheSize, nullptr);
    if (result != VK_SUCCESS)
    {
        WARN() << "Unable to obtain pipeline cache size.";
        return;
    }

    // This function should have never been called if the cache does not contain more than just the
    // header data
    ASSERT(pipelineCacheSize > kPipelineCacheHeaderSize);

    angle::MemoryBuffer pipelineCacheData;
    if (!pipelineCacheData.resize(pipelineCacheSize))
    {
        WARN() << "Failed to allocate enough memory for pipeline cache data.";
        return;
    }

    size_t expectedPipelineCacheSize = pipelineCacheSize;
    result = pipelineCache.getCacheData(device, &pipelineCacheSize, pipelineCacheData.data());

    // VK_SEC_pipeline_cache_incremental_mode extension provides the following guarantees:
    //   VK_SUCCESS   : The size of data requested is the same size of data returned
    //   VK_INCOMPLETE: Size of zero bytes will be returned and no data given
    if (result == VK_INCOMPLETE)
    {
        result = pipelineCache.getCacheData(device, &pipelineCacheSize, nullptr);
        WARN() << "Received VK_INCOMPLETE: Expected: " << expectedPipelineCacheSize
               << ", New: " << pipelineCacheSize;

        return;
    }
    else if (result != VK_SUCCESS)
    {
        WARN() << "Unable to obtain pipeline cache data.";
        return;
    }

    ASSERT(pipelineCacheSize == expectedPipelineCacheSize);

    compressAndStoreBlob(pipelineCacheData);

    mSyncBlobCacheTaskCount++;
}

void BlobCacheIncremental::clearBlobCacheFiles()
{
    // Delete all the entry and chunk files in the multifile blobcache directory
    for (uint32_t entryIndex = 0; entryIndex < mKeys.size(); entryIndex++)
    {
        angle::BlobCacheKey chunkKey;
        uint32_t dataCRC;
        size_t numChunks;
        uint32_t expectedSize;

        BlobCacheIncrementalHeader &header = mKeys[entryIndex].header;
        header.getData(&dataCRC, &expectedSize, &numChunks);
        for (uint32_t i = 0; i < numChunks; i++)
        {
            computeBlobCacheChunkKey({entryIndex, i}, &chunkKey);
            // Delete file
            mSetBlob(chunkKey.data(), chunkKey.size(), nullptr, 0);
        }
    }

    // Delete list of keys file
    ASSERT(mListOfKeysFileHash != kInvalidHash);
    mSetBlob(mListOfKeysFileHash.data(), mListOfKeysFileHash.size(), nullptr, 0);

    // Reset member variables affected by consolidation. These values will be
    // set appropriately after the StoreBlob call below.
    mKeys.clear();
    mStoredBlobCacheSize       = 0;
    mUncompressedBlobCacheSize = 0;
    ASSERT(mSyncBlobCacheTaskCount == 0);
}

void BlobCacheIncremental::consolidateBlobCache()
{
    clearBlobCacheFiles();

    ASSERT(!mBlobCacheData.empty());
    compressAndStoreBlob(mBlobCacheData);

    ASSERT(mKeys.size() == 1);
    ASSERT(mStoredBlobCacheSize != 0);
    ASSERT(mUncompressedBlobCacheSize != 0);
}
}  // namespace vk
}  // namespace rx
