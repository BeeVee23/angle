//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// BlobCacheIncrementalTest.cpp:
//   Tests relating to the incremental blob cache feature

#ifdef UNSAFE_BUFFERS_BUILD
#    pragma allow_unsafe_buffers
#endif

#include <gtest/gtest.h>

#include "common/base/anglebase/no_destructor.h"
#include "common/hash_utils.h"
#include "test_utils/ANGLETest.h"
#include "test_utils/angle_test_configs.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"
#include "util/test_utils.h"

using namespace angle;

namespace
{

constexpr size_t kKeySize = 20;
// Assume blobs are less than 8Mb
constexpr size_t kBlobValueMax = 8 * 1024 * 1024;

using BlobCacheKey = std::array<uint8_t, kKeySize>;

struct BlobCacheManager
{
  public:
    BlobCacheManager() : mMutex(), mData(), mKeys(), mLoadCount(0), mCacheMissCount(0) {}

    void reset()
    {
        const std::lock_guard<std::mutex> lock(mMutex);
        mData.clear();
        mKeys.clear();
        mLoadCount      = 0;
        mCacheMissCount = 0;
    }

    void corruptAllBlobs()
    {
        const std::lock_guard<std::mutex> lock(mMutex);
        for (std::pair<const size_t, std::vector<uint8_t>> &entry : mData)
        {
            std::vector<uint8_t> &blobData = std::get<1>(entry);
            blobData[0]                    = 0xDE;
            blobData[1]                    = 0xAD;
            blobData[2]                    = 0xBE;
            blobData[3]                    = 0xEF;
        }
    }

    void setBlob(const void *key,
                 EGLsizeiANDROID keySize,
                 const void *value,
                 EGLsizeiANDROID valueSize)
    {
        const std::lock_guard<std::mutex> lock(mMutex);

        EXPECT_TRUE(key != nullptr);
        EXPECT_TRUE(keySize == kKeySize);

        BlobCacheKey keyToAdd;
        memcpy(keyToAdd.data(), key, keySize);

        const size_t hash =
            ComputeGenericHash(angle::Span(static_cast<const uint8_t *>(key), keySize));

        // Null data without a size means to delete the entry
        if (value == nullptr && valueSize == 0)
        {
            mKeys.erase(keyToAdd);
            mData.erase(hash);
            return;
        }

        bool newBlobInserted = std::get<bool>(mKeys.insert(keyToAdd));
        if (newBlobInserted)
        {
            ++mCacheMissCount;
        }

        EXPECT_TRUE(value != nullptr);
        EXPECT_TRUE(valueSize > 0 && static_cast<size_t>(valueSize) <= kBlobValueMax);
        mData[hash].resize(valueSize);
        memcpy(mData[hash].data(), value, valueSize);
    }

    EGLsizeiANDROID getBlob(const void *key,
                            EGLsizeiANDROID keySize,
                            void *value,
                            EGLsizeiANDROID valueSize)
    {

        const std::lock_guard<std::mutex> lock(mMutex);

        EXPECT_TRUE(key != nullptr);
        EXPECT_TRUE(keySize == kKeySize);

        ++mLoadCount;

        BlobCacheKey keyToFind;
        memcpy(keyToFind.data(), key, keySize);

        const size_t hash =
            ComputeGenericHash(angle::Span(static_cast<const uint8_t *>(key), keySize));
        if (mKeys.contains(keyToFind))
        {
            // Check if querying just the size
            if (value == nullptr)
            {
                return mData[hash].size();
            }
            EXPECT_TRUE(valueSize > 0 && static_cast<size_t>(valueSize) == mData[hash].size());
            memcpy(value, mData[hash].data(), mData[hash].size());
            return mData[hash].size();
        }
        return 0;
    }

    size_t getNumberOfBlobs()
    {
        const std::lock_guard<std::mutex> lock(mMutex);
        ASSERT(mKeys.size() == mData.size());
        return mData.size();
    }

    uint32_t getLoads() { return mLoadCount.load(); }

    uint32_t getCacheMisses() { return mCacheMissCount.load(); }

    void resetStats()
    {
        mLoadCount      = 0;
        mCacheMissCount = 0;
    }

  private:
    std::mutex mMutex;
    std::unordered_map<size_t, std::vector<uint8_t>> mData;
    std::set<BlobCacheKey> mKeys;
    std::atomic_uint mLoadCount;
    std::atomic_uint mCacheMissCount;
};

BlobCacheManager &getBlobCacheManager()
{
    static angle::base::NoDestructor<std::unique_ptr<BlobCacheManager>> sBlobCacheManager(
        new BlobCacheManager());
    return **sBlobCacheManager;
}

void setBlob(const void *key, EGLsizeiANDROID keySize, const void *value, EGLsizeiANDROID valueSize)
{
    getBlobCacheManager().setBlob(key, keySize, value, valueSize);
}
EGLsizeiANDROID getBlob(const void *key,
                        EGLsizeiANDROID keySize,
                        void *value,
                        EGLsizeiANDROID valueSize)
{
    return getBlobCacheManager().getBlob(key, keySize, value, valueSize);
}

class BlobCacheIncrementalMultithreadingTest : public ANGLETest<>
{
  public:
    void testSetUp() override { getBlobCacheManager().reset(); }

    bool chooseConfig(EGLDisplay dpy, EGLConfig *config) const
    {
        bool result          = false;
        EGLint count         = 0;
        EGLint clientVersion = EGL_OPENGL_ES3_BIT;
        EGLint attribs[]     = {EGL_RED_SIZE,
                                8,
                                EGL_GREEN_SIZE,
                                8,
                                EGL_BLUE_SIZE,
                                8,
                                EGL_ALPHA_SIZE,
                                8,
                                EGL_RENDERABLE_TYPE,
                                clientVersion,
                                EGL_SURFACE_TYPE,
                                EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
                                EGL_NONE};

        result = eglChooseConfig(dpy, attribs, config, 1, &count);
        EXPECT_EGL_TRUE(result && (count > 0));
        return result;
    }

    bool createContext(EGLDisplay dpy, EGLConfig config, EGLContext *context)
    {
        bool result      = false;
        EGLint attribs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE};

        *context = eglCreateContext(dpy, config, nullptr, attribs);
        result   = (*context != EGL_NO_CONTEXT);
        EXPECT_TRUE(result);
        return result;
    }

    std::string getFS(int interation, int totalSteps)
    {
        const float alpha = static_cast<float>(interation) / totalSteps;

        std::ostringstream fsStream;
        fsStream << R"(#version 300 es
precision highp float;
out vec4 my_FragColor;
void main()
{
    vec3 color = vec3()"
                 << alpha << R"(, )" << (1.0f - alpha) << R"(, 0);
    my_FragColor = vec4(color, 1.0);
})";

        return fsStream.str();
    }
};

// Simple test where multiple threads try to access blobcache simultaneously
TEST_P(BlobCacheIncrementalMultithreadingTest, Basic)
{
    std::vector<const char *> enabledFeatureOverrides;
    enabledFeatureOverrides.push_back("ignorePipelineCacheStepThreshold");
    enabledFeatureOverrides.push_back(nullptr);

    EGLAttrib dispattrs[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE,
                             GetParam().getRenderer(),
                             EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE,
                             GetParam().getDeviceType(),
                             EGL_FEATURE_OVERRIDES_ENABLED_ANGLE,
                             reinterpret_cast<EGLAttrib>(enabledFeatureOverrides.data()),
                             EGL_NONE};
    EGLDisplay dpy;
    dpy = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE,
                                reinterpret_cast<void *>(EGL_DEFAULT_DISPLAY), dispattrs);
    EXPECT_TRUE(dpy != EGL_NO_DISPLAY);

    EXPECT_EGL_TRUE(eglInitialize(dpy, nullptr, nullptr));

    eglSetBlobCacheFuncsANDROID(dpy, setBlob, getBlob);
    EXPECT_EGL_SUCCESS();

    EGLConfig config = EGL_NO_CONFIG_KHR;
    EXPECT_TRUE(chooseConfig(dpy, &config));

    constexpr int kThreadCount        = 100;
    std::atomic<uint32_t> threadIndex = 0;

    auto threadLoop = [&](int iteration, int totalThreadCount) {
        EGLContext ctx;
        EXPECT_TRUE(createContext(dpy, config, &ctx));

        EXPECT_EGL_TRUE(eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx));

        ANGLE_GL_PROGRAM(program, essl3_shaders::vs::Simple(),
                         getFS(iteration, totalThreadCount).c_str());

        glFinish();
        EXPECT_GL_NO_ERROR();

        threadIndex++;
        if (threadIndex == kThreadCount)
        {
            eglTerminate(dpy);
            EXPECT_EGL_SUCCESS();
        }
    };

    std::array<std::thread, kThreadCount> threads;
    for (int i = 0; i < kThreadCount; i++)
    {
        threads[i] = std::thread(threadLoop, i, kThreadCount);
    }

    for (std::thread &t : threads)
    {
        t.join();
    }
}

enum class CompressionMode
{
    Uncompressed,
    Compressed,
    AsyncCompressed
};

enum class RepeatMode
{
    NoRepeat,
    RepeatSteps,
    CorruptThenRepeatSteps
};

enum class ShaderUsageMode
{
    Unused,
    LinkOnly,
    LinkAndDraw
};

using BlobCacheIncrementalTestParams = std::tuple<PlatformParameters,  // base params
                                                  CompressionMode,     // compression+async
                                                  bool,                // consolidation
                                                  RepeatMode,          // repetition+corruption,
                                                  ShaderUsageMode      // link, link+draw
                                                  >;

std::string PrintBlobCacheParamsToString(
    const ::testing::TestParamInfo<BlobCacheIncrementalTestParams> &info)
{
    PlatformParameters platformParams     = std::get<0>(info.param);
    CompressionMode compressionMode       = std::get<1>(info.param);
    const bool useConsolidation           = std::get<2>(info.param);
    const RepeatMode repeatMode           = std::get<3>(info.param);
    const ShaderUsageMode shaderUsageMode = std::get<4>(info.param);

    std::stringstream ss;
    ss << platformParams << "_";

    switch (compressionMode)
    {
        case CompressionMode::Uncompressed:
            ss << "_NoCompression";
            break;
        case CompressionMode::Compressed:
            ss << "_Compressed";
            break;
        case CompressionMode::AsyncCompressed:
            ss << "_AsyncCompressed";
            break;
    }

    if (useConsolidation)
    {
        ss << "_Consolidate";
    }

    switch (repeatMode)
    {
        case RepeatMode::NoRepeat:
            break;
        case RepeatMode::RepeatSteps:
            ss << "_Repeat";
            break;
        case RepeatMode::CorruptThenRepeatSteps:
            ss << "_CorruptThenRepeat";
            break;
    }

    switch (shaderUsageMode)
    {
        case ShaderUsageMode::Unused:
            ss << "_NoShaders";
            break;
        case ShaderUsageMode::LinkOnly:
            ss << "_LinkOnly";
            break;
        case ShaderUsageMode::LinkAndDraw:
            ss << "_LinkAndDraw";
            break;
    }

    return ss.str();
}

class BlobCacheIncrementalTest : public ANGLETest<BlobCacheIncrementalTestParams>
{
  public:
    BlobCacheIncrementalTest()
        : mCompressionMode(CompressionMode::Uncompressed),
          mUseConsolidation(false),
          mRepeatMode(RepeatMode::NoRepeat),
          mShaderUsageMode(ShaderUsageMode::Unused),
          mDisplay(),
          mSurface(),
          mContext(),
          mEnabledFeatureOverrides(),
          mDisabledFeatureOverrides()
    {}

    void testSetUp() override
    {
        getBlobCacheManager().reset();

        mCompressionMode  = std::get<1>(GetParam());
        mUseConsolidation = std::get<2>(GetParam());
        mRepeatMode       = std::get<3>(GetParam());
        mShaderUsageMode  = std::get<4>(GetParam());
        configureFeatureOverrides();

        setupDisplay();
        EXPECT_TRUE(mDisplay != EGL_NO_DISPLAY);
        eglInitialize(mDisplay, nullptr, nullptr);
    }

    void testTearDown() override
    {
        EXPECT_EGL_TRUE(eglMakeCurrent(mDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
        eglTerminate(mDisplay);
    }

    bool chooseConfig(EGLDisplay dpy, EGLConfig *config) const
    {
        bool result          = false;
        EGLint count         = 0;
        EGLint clientVersion = EGL_OPENGL_ES3_BIT;
        EGLint attribs[]     = {EGL_RED_SIZE,
                                8,
                                EGL_GREEN_SIZE,
                                8,
                                EGL_BLUE_SIZE,
                                8,
                                EGL_ALPHA_SIZE,
                                8,
                                EGL_RENDERABLE_TYPE,
                                clientVersion,
                                EGL_SURFACE_TYPE,
                                EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
                                EGL_NONE};

        result = eglChooseConfig(dpy, attribs, config, 1, &count);
        EXPECT_EGL_TRUE(result && (count > 0));
        return result;
    }

    bool createContext(EGLDisplay dpy, EGLConfig config, EGLContext *context)
    {
        bool result      = false;
        EGLint attribs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE};

        *context = eglCreateContext(dpy, config, nullptr, attribs);
        result   = (*context != EGL_NO_CONTEXT);
        EXPECT_TRUE(result);
        return result;
    }

    bool createPbufferSurface(EGLDisplay dpy,
                              EGLConfig config,
                              EGLint width,
                              EGLint height,
                              EGLSurface *surface)
    {
        bool result      = false;
        EGLint attribs[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};

        *surface = eglCreatePbufferSurface(dpy, config, attribs);
        result   = (*surface != EGL_NO_SURFACE);
        EXPECT_TRUE(result);
        return result;
    }

    void linkAndDraw(size_t iteration)
    {
        ASSERT(iteration < 4);

        const char *fragmentShaderMap[] = {essl1_shaders::fs::Red(), essl1_shaders::fs::Green(),
                                           essl1_shaders::fs::Blue(),
                                           essl1_shaders::fs::Checkered()};

        ANGLE_GL_PROGRAM(program, essl1_shaders::vs::Passthrough(), fragmentShaderMap[iteration]);
        if (mShaderUsageMode == ShaderUsageMode::LinkAndDraw)
        {
            drawQuad(program, essl1_shaders::PositionAttrib(), 0.0f);
        }
        EXPECT_GL_NO_ERROR();
    }

    void setupDisplay()
    {
        const PlatformParameters params = std::get<PlatformParameters>(GetParam());

        EGLAttrib displayAttribs[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE,
                                      params.getRenderer(),
                                      EGL_PLATFORM_ANGLE_DEVICE_TYPE_ANGLE,
                                      params.getDeviceType(),
                                      EGL_FEATURE_OVERRIDES_ENABLED_ANGLE,
                                      reinterpret_cast<EGLAttrib>(mEnabledFeatureOverrides.data()),
                                      EGL_FEATURE_OVERRIDES_DISABLED_ANGLE,
                                      reinterpret_cast<EGLAttrib>(mDisabledFeatureOverrides.data()),
                                      EGL_NONE};

        mDisplay = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE,
                                         reinterpret_cast<void *>(EGL_DEFAULT_DISPLAY),
                                         &displayAttribs[0]);
        EXPECT_NE(mDisplay, nullptr);
    }

    void iterationSetUp()
    {
        EXPECT_EGL_TRUE(eglInitialize(mDisplay, nullptr, nullptr));

        eglSetBlobCacheFuncsANDROID(mDisplay, setBlob, getBlob);
        EXPECT_EGL_SUCCESS();

        EGLConfig config = EGL_NO_CONFIG_KHR;

        EXPECT_TRUE(chooseConfig(mDisplay, &config));

        EXPECT_TRUE(createPbufferSurface(mDisplay, config, 2560, 1080, &mSurface));
        EXPECT_EGL_SUCCESS();

        EXPECT_TRUE(createContext(mDisplay, config, &mContext));
        EXPECT_EGL_TRUE(eglMakeCurrent(mDisplay, mSurface, mSurface, mContext));
        EXPECT_EGL_SUCCESS();
    }

    void iterate(size_t iteration)
    {
        if (mShaderUsageMode == ShaderUsageMode::Unused)
        {
            return;
        }
        linkAndDraw(iteration);
    }

    void stepImpl(size_t iteration, size_t repetition, bool verifyAndResetStats)
    {
        iterationSetUp();
        iterate(iteration);
        iterationTearDown();

        if (verifyAndResetStats)
        {
            verifyBlobCacheLoads(iteration, repetition);
            verifyBlobCacheMisses(iteration, repetition);
            verifyBlobCacheCount(iteration, repetition);
            getBlobCacheManager().resetStats();
        }
    }

    void step(size_t iteration, size_t repetition) { stepImpl(iteration, repetition, false); }

    void stepAndVerifyStats(size_t iteration, size_t repetition)
    {
        stepImpl(iteration, repetition, true);
    }

    void iterationTearDown()
    {
        EXPECT_EGL_TRUE(eglMakeCurrent(mDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
        EXPECT_EGL_TRUE(eglDestroyContext(mDisplay, mContext));
        EXPECT_EGL_TRUE(eglDestroySurface(mDisplay, mSurface));
        EXPECT_EGL_TRUE(eglTerminate(mDisplay));
        EXPECT_EGL_SUCCESS();
    }

    void configureFeatureOverrides()
    {
        // Enable ignorePipelineCacheStepThreshold to ensure a blob will be sent regardless of size
        mEnabledFeatureOverrides.push_back("ignorePipelineCacheStepThreshold");

        switch (mCompressionMode)
        {
            case CompressionMode::Uncompressed:
                mDisabledFeatureOverrides.push_back("enablePipelineCacheDataCompression");
                break;
            case CompressionMode::Compressed:
                mEnabledFeatureOverrides.push_back("enablePipelineCacheDataCompression");
                mDisabledFeatureOverrides.push_back("enableAsyncPipelineCacheCompression");
                break;
            case CompressionMode::AsyncCompressed:
                mEnabledFeatureOverrides.push_back("enablePipelineCacheDataCompression");
                mEnabledFeatureOverrides.push_back("enableAsyncPipelineCacheCompression");
                break;
        }
        if (mUseConsolidation)
        {
            mEnabledFeatureOverrides.push_back("consolidateMultifileBlobCacheFiles");
        }
        else
        {
            mDisabledFeatureOverrides.push_back("consolidateMultifileBlobCacheFiles");
        }
        mEnabledFeatureOverrides.push_back(nullptr);
        mDisabledFeatureOverrides.push_back(nullptr);
    }

    bool isIncrementalModeSupported() const
    {
        EGLAttrib value   = -1;
        EGLBoolean result = eglQueryDisplayAttribANGLE(mDisplay, EGL_FEATURE_COUNT_ANGLE, &value);
        if (!result)
        {
            return false;
        }

        for (uint32_t i = 0; i < value; i++)
        {
            const char *name   = eglQueryStringiANGLE(mDisplay, EGL_FEATURE_NAME_ANGLE, i);
            const char *status = eglQueryStringiANGLE(mDisplay, EGL_FEATURE_STATUS_ANGLE, i);
            if (strcmp(name, "pipelineCacheIncrementalMode") == 0)
            {
                return strcmp(status, "enabled") == 0;
            }
        }

        return false;
    }

    void drawWithAllShadersAndVerifyStats(size_t iterations)
    {
        ASSERT(mShaderUsageMode != ShaderUsageMode::Unused);

        // This final check should always perform a draw
        mShaderUsageMode = ShaderUsageMode::LinkAndDraw;

        iterationSetUp();
        for (size_t iteration = 0; iteration < iterations; iteration++)
        {
            linkAndDraw(iteration);
        }
        iterationTearDown();

        // The final iteration only re-uses shaders, so we should have no cache misses
        // If consolidation is enabled, though, we may we may miss twice depending on RepeatMode:
        // once for the list-of-keys file and once for the new consolidated blob
        size_t expectedCacheMisses =
            (mUseConsolidation ? (mRepeatMode == RepeatMode::NoRepeat ? 2 : 0) : 0);
        uint32_t cacheMisses = getBlobCacheManager().getCacheMisses();
        EXPECT_TRUE(cacheMisses == expectedCacheMisses)
            << "Final Iteration: expected " << expectedCacheMisses << " cache misses but observed "
            << cacheMisses << " cache misses";
    }

    void verifyBlobCacheLoads(size_t iteration, size_t repetition) const
    {
        const size_t loads   = getBlobCacheManager().getLoads();
        const bool firstStep = (iteration == 0 && repetition == 0);

        // Verify that we do not trigger a cache load if no pipeline caches have been created since
        // the previous step
        if (mShaderUsageMode == ShaderUsageMode::Unused && !firstStep)
        {

            EXPECT_TRUE(loads == 0)
                << "Iteration " << iteration << "+" << repetition
                << ": expected load to be skipped but observed " << loads << " loads";
        }
    }

    void verifyBlobCacheMisses(size_t iteration, size_t repetition) const
    {
        // Don't check cache misses if we are not using shaders, or when we are corrupting the blob
        // cache on purpose
        if (mShaderUsageMode == ShaderUsageMode::Unused ||
            mRepeatMode == RepeatMode::CorruptThenRepeatSteps)
        {
            return;
        }

        constexpr size_t kExpectedMissesWithoutConsolidation[8]       = {2, 0, 1, 0, 1, 0, 1, 0};
        constexpr size_t kExpectedMissesWithConsolidationAndRepeat[8] = {2, 0, 1, 2, 1, 2, 1, 2};
        // Every odd expectation is meaningless because this will not be used with repeat enabled
        constexpr size_t kExpectedMissesWithConsolidationWithoutRepeat[8] = {2, 0, 1, 0,
                                                                             3, 0, 3, 0};

        const size_t *expectedPattern = kExpectedMissesWithoutConsolidation;
        if (mUseConsolidation)
        {
            expectedPattern =
                (mRepeatMode == RepeatMode::NoRepeat ? kExpectedMissesWithConsolidationWithoutRepeat
                                                     : kExpectedMissesWithConsolidationAndRepeat);
        }

        size_t expectedMisses = expectedPattern[iteration * 2 + repetition];

        uint32_t actualCacheMisses = getBlobCacheManager().getCacheMisses();
        EXPECT_TRUE(actualCacheMisses == expectedMisses)
            << "Iteration " << iteration << "+" << repetition << ": expected " << expectedMisses
            << " cache misses but observed " << actualCacheMisses << " cache misses";
    }

    void verifyBlobCacheCount(size_t iteration, size_t repetition) const
    {
        size_t blobCacheCount = getBlobCacheManager().getNumberOfBlobs();

        if (mShaderUsageMode == ShaderUsageMode::Unused)
        {
            EXPECT_TRUE(blobCacheCount == 0)
                << "Iteration " << iteration << "+" << repetition
                << ": expected 0 blobs but observed " << blobCacheCount << " blobs";
            return;
        }

        constexpr size_t kExpectedBlobCacheCountWithoutConsolidation[8] = {2, 2, 3, 3, 4, 4, 5, 5};
        constexpr size_t kExpectedBlobCacheCountWithCorruption[8]       = {2, 2, 3, 3, 3, 3, 3, 3};
        constexpr size_t kExpectedBlobCacheCountWithConsolidation[8]    = {2, 2, 3, 2, 3, 2, 3, 2};

        const size_t *expectedPattern =
            (mUseConsolidation ? kExpectedBlobCacheCountWithConsolidation
                               : kExpectedBlobCacheCountWithoutConsolidation);
        if (mRepeatMode == RepeatMode::CorruptThenRepeatSteps)
        {
            expectedPattern = kExpectedBlobCacheCountWithCorruption;
        }

        size_t expectedBlobCount = expectedPattern[iteration * 2 + repetition];

        EXPECT_TRUE(blobCacheCount == expectedBlobCount)
            << "Iteration " << iteration << "+" << repetition << ": expected " << expectedBlobCount
            << " blobs but observed " << blobCacheCount << " blobs";
    }

    CompressionMode mCompressionMode;
    bool mUseConsolidation;
    RepeatMode mRepeatMode;
    ShaderUsageMode mShaderUsageMode;

    EGLDisplay mDisplay;
    EGLSurface mSurface;
    EGLContext mContext;
    std::vector<const char *> mEnabledFeatureOverrides;
    std::vector<const char *> mDisabledFeatureOverrides;
};

// Simple test verifying the functionality of blobcache with incremental mode
TEST_P(BlobCacheIncrementalTest, Basic)
{
    ANGLE_SKIP_TEST_IF(!isIncrementalModeSupported());

    constexpr size_t kIterationCount = 2;

    const std::map<ShaderUsageMode, size_t> iterationCountMap = {
        {ShaderUsageMode::Unused, kIterationCount},
        {ShaderUsageMode::LinkOnly, kIterationCount},
        {ShaderUsageMode::LinkAndDraw, kIterationCount * 2}};

    for (size_t iteration = 0; iteration < iterationCountMap.at(mShaderUsageMode); iteration++)
    {
        stepAndVerifyStats(iteration, 0);

        if (mRepeatMode != RepeatMode::NoRepeat)
        {
            if (mRepeatMode == RepeatMode::CorruptThenRepeatSteps)
            {
                getBlobCacheManager().corruptAllBlobs();
            }
            stepAndVerifyStats(iteration, 1);
        }
    }

    // If we are not using shaders, or if we are corrupting the blob cache on purpose, don't verify
    // that the blob cache contains the previously-used shaders (because it won't)
    if (mShaderUsageMode == ShaderUsageMode::Unused ||
        mRepeatMode == RepeatMode::CorruptThenRepeatSteps)
    {
        return;
    }

    drawWithAllShadersAndVerifyStats(iterationCountMap.at(mShaderUsageMode));
}

}  // anonymous namespace

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(BlobCacheIncrementalMultithreadingTest);
ANGLE_INSTANTIATE_TEST(BlobCacheIncrementalMultithreadingTest,
                       WithNoFixture(ES2_VULKAN()),
                       WithNoFixture(ES3_VULKAN()),
                       WithNoFixture(ES31_VULKAN()),
                       WithNoFixture(ES32_VULKAN()));

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(BlobCacheIncrementalTest);
ANGLE_INSTANTIATE_TEST_COMBINE_4(BlobCacheIncrementalTest,
                                 PrintBlobCacheParamsToString,
                                 testing::Values(CompressionMode::Uncompressed,
                                                 CompressionMode::Compressed,
                                                 CompressionMode::AsyncCompressed),
                                 testing::Bool(),
                                 testing::Values(RepeatMode::NoRepeat,
                                                 RepeatMode::RepeatSteps,
                                                 RepeatMode::CorruptThenRepeatSteps),
                                 testing::Values(ShaderUsageMode::Unused,
                                                 ShaderUsageMode::LinkOnly,
                                                 ShaderUsageMode::LinkAndDraw),
                                 WithNoFixture(ES31_VULKAN()));
