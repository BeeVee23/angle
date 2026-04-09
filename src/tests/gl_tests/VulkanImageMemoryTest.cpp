//
// Copyright 2020 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// VulkanImageMemoryTest:
//   Tests to validate our Vulkan framebuffer image allocation.
//

#include "test_utils/ANGLETest.h"
#include "test_utils/angle_test_instantiate.h"
// 'None' is defined as 'struct None {};' in
// third_party/googletest/src/googletest/include/gtest/internal/gtest-type-util.h.
// But 'None' is also defined as a numeric constant 0L in <X11/X.h>.
// So we need to include ANGLETest.h first to avoid this conflict.

#include "libANGLE/Context.h"
#include "libANGLE/Display.h"
#include "libANGLE/angletypes.h"
#include "libANGLE/renderer/vulkan/ContextVk.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"

using namespace angle;

namespace
{

class VulkanImageMemoryTest : public ANGLETest<>
{
  protected:
    gl::Context *hackContext() const
    {
        egl::Display *display   = static_cast<egl::Display *>(getEGLWindow()->getDisplay());
        gl::ContextID contextID = {
            static_cast<GLuint>(reinterpret_cast<uintptr_t>(getEGLWindow()->getContext()))};
        return display->getContext(contextID);
    }

    rx::ContextVk *hackANGLE() const
    {
        // Hack the angle!
        return rx::GetImplAs<rx::ContextVk>(hackContext());
    }

    uint64_t getTrackedAllocatedImageMemory() const
    {
        constexpr uint32_t kImageMemoryAllocationTypeIndex =
            ToUnderlying(rx::vk::MemoryAllocationType::TextureImage);
        rx::ContextVk *contextVk                   = hackANGLE();
        rx::vk::Renderer *renderer                 = contextVk->getRenderer();
        rx::MemoryAllocationTracker *memoryTracker = renderer->getMemoryAllocationTracker();
        return memoryTracker->getActiveMemoryAllocationsSize(kImageMemoryAllocationTypeIndex);
    }

    void runTestFor2DImage(gl::Extents extents, GLenum format, uint32_t mipCount);
    void runTestFor3DImage(gl::Extents extents, GLenum format, uint32_t mipCount);

    void checkMemoryRequirement(uint64_t allocatedSize,
                                gl::Extents extents,
                                uint32_t formatSize,
                                uint32_t mipCount);
};

void VulkanImageMemoryTest::checkMemoryRequirement(uint64_t allocatedSize,
                                                   gl::Extents extents,
                                                   uint32_t formatSize,
                                                   uint32_t mipCount)
{
    ASSERT_NE(formatSize, 0u);
    ASSERT_NE(mipCount, 0u);

    const size_t texWidth  = static_cast<size_t>(extents.width);
    const size_t texHeight = static_cast<size_t>(extents.height);
    const size_t texDepth  = static_cast<size_t>(extents.depth);
    uint64_t idealSize     = 0;
    for (uint32_t i = 0; i < mipCount; i++)
    {
        size_t width  = (texWidth >> i == 0) ? 1 : texWidth >> i;
        size_t height = (texHeight >> i == 0) ? 1 : texHeight >> i;
        size_t depth  = (texDepth >> i == 0) ? 1 : texDepth >> i;

        idealSize += width * height * depth * formatSize;
    }
    ASSERT_NE(idealSize, 0u);
    ASSERT_GE(allocatedSize, idealSize);
    uint64_t sizeDiff = allocatedSize - idealSize;
    float sizeError   = static_cast<float>(sizeDiff) / static_cast<float>(idealSize) * 100.0;

    constexpr uint64_t kDiffThreshold = 16 * 1024;
    constexpr float kErrorThreshold   = 10.0;
    if (sizeDiff > kDiffThreshold && sizeError > kErrorThreshold)
    {
        WARN() << "Allocated memory larger than expected:" << std::endl
               << "Checking image with extents of " << texWidth << " x " << texHeight << " x "
               << texDepth << " | Format size: " << formatSize << " | Mip count: " << mipCount
               << std::endl
               << "Ideal size: " << idealSize << " | Allocated size: " << allocatedSize << std::endl
               << "Diff: " << sizeDiff << " | Error: " << sizeError << "%";
    }

    EXPECT_TRUE(sizeDiff <= kDiffThreshold || sizeError <= kErrorThreshold)
        << "Allocated memory larger than expected:" << std::endl
        << "Checking image with extents of " << texWidth << " x " << texHeight << " x " << texDepth
        << " | Format size: " << formatSize << " | Mip count: " << mipCount << std::endl
        << "Ideal size: " << idealSize << " | Allocated size: " << allocatedSize << std::endl
        << "Diff: " << sizeDiff << " | Error: " << sizeError << "%";
}

void VulkanImageMemoryTest::runTestFor2DImage(gl::Extents extents, GLenum format, uint32_t mipCount)
{
    ASSERT_EQ(extents.depth, 1);
    rx::ContextVk *contextVk   = hackANGLE();
    rx::vk::Renderer *renderer = contextVk->getRenderer();

    GLuint formatSize = renderer->getFormat(format)
                            .getActualImageFormat(rx::vk::ImageFormatSupport::Renderable)
                            .pixelBytes;
    size_t texWidth  = static_cast<size_t>(extents.width);
    size_t texHeight = static_cast<size_t>(extents.height);

    GLTexture texture;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexStorage2D(GL_TEXTURE_2D, mipCount, format, texWidth, texHeight);
    ASSERT_GL_NO_ERROR();

    uint64_t allocatedSize = getTrackedAllocatedImageMemory();
    checkMemoryRequirement(allocatedSize, extents, formatSize, mipCount);
}

void VulkanImageMemoryTest::runTestFor3DImage(gl::Extents extents, GLenum format, uint32_t mipCount)
{
    rx::ContextVk *contextVk   = hackANGLE();
    rx::vk::Renderer *renderer = contextVk->getRenderer();

    GLuint formatSize = renderer->getFormat(format)
                            .getActualImageFormat(rx::vk::ImageFormatSupport::Renderable)
                            .pixelBytes;
    size_t texWidth  = static_cast<size_t>(extents.width);
    size_t texHeight = static_cast<size_t>(extents.height);
    size_t texDepth  = static_cast<size_t>(extents.depth);

    GLTexture texture;
    glBindTexture(GL_TEXTURE_3D, texture);
    glTexStorage3D(GL_TEXTURE_3D, mipCount, format, texWidth, texHeight, texDepth);
    ASSERT_GL_NO_ERROR();

    uint64_t allocatedSize = getTrackedAllocatedImageMemory();
    checkMemoryRequirement(allocatedSize, extents, formatSize, mipCount);
}

// Test memory allocation for single-level RGBA 2D images.
TEST_P(VulkanImageMemoryTest, AllocateRGBA2DTexture)
{
    ASSERT_EQ(getTrackedAllocatedImageMemory(), 0u);

    constexpr gl::Extents kExtentsList[] = {
        gl::Extents(8, 8, 1),       gl::Extents(16, 16, 1),   gl::Extents(32, 32, 1),
        gl::Extents(64, 64, 1),     gl::Extents(128, 128, 1), gl::Extents(256, 256, 1),
        gl::Extents(257, 257, 1),   gl::Extents(512, 512, 1), gl::Extents(513, 512, 1),
        gl::Extents(512, 513, 1),   gl::Extents(513, 513, 1), gl::Extents(1024, 1024, 1),
        gl::Extents(2048, 2048, 1),
    };
    for (const gl::Extents &extents : kExtentsList)
    {
        runTestFor2DImage(extents, GL_RGBA8, 1);
    }
}

// Test memory allocation for mipmap RGBA 2D images.
TEST_P(VulkanImageMemoryTest, AllocateRGBA2DMipTexture)
{
    ASSERT_EQ(getTrackedAllocatedImageMemory(), 0u);

    for (uint32_t mipCount = 1; mipCount <= 8; mipCount++)
    {
        runTestFor2DImage(gl::Extents(256, 256, 1), GL_RGBA8, mipCount);
        runTestFor2DImage(gl::Extents(257, 257, 1), GL_RGBA8, mipCount);
    }
}

// Test memory allocation for single-level RGBA 3D images.
TEST_P(VulkanImageMemoryTest, AllocateRGBA3DTexture)
{
    ASSERT_EQ(getTrackedAllocatedImageMemory(), 0u);

    constexpr gl::Extents kExtentsList[] = {
        gl::Extents(8, 8, 1),       gl::Extents(8, 8, 8),       gl::Extents(8, 1, 8),
        gl::Extents(8, 1, 16),      gl::Extents(16, 16, 1),     gl::Extents(16, 16, 2),
        gl::Extents(16, 1, 16),     gl::Extents(16, 2, 16),     gl::Extents(16, 16, 16),
        gl::Extents(32, 32, 1),     gl::Extents(32, 32, 32),    gl::Extents(64, 64, 1),
        gl::Extents(64, 64, 64),    gl::Extents(128, 128, 128), gl::Extents(129, 129, 129),
        gl::Extents(256, 256, 256),
    };
    for (const gl::Extents &extents : kExtentsList)
    {
        runTestFor3DImage(extents, GL_RGBA8, 1);
    }
}

// Test memory allocation for mipmap RGBA 3D images.
TEST_P(VulkanImageMemoryTest, AllocateRGBA3DMipTexture)
{
    ASSERT_EQ(getTrackedAllocatedImageMemory(), 0u);

    for (uint32_t mipCount = 1; mipCount <= 8; mipCount++)
    {
        runTestFor3DImage(gl::Extents(256, 256, 8), GL_RGBA8, mipCount);
        runTestFor3DImage(gl::Extents(257, 257, 8), GL_RGBA8, mipCount);
    }
}

ANGLE_INSTANTIATE_TEST(VulkanImageMemoryTest, ES3_VULKAN());
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(VulkanImageMemoryTest);

}  // anonymous namespace
