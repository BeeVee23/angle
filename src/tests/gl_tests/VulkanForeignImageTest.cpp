//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// VulkanForeignImageTest:
//   Regression test for ContextVk foreign image stale pointer UAF.
//

#include "test_utils/ANGLETest.h"
#include "test_utils/VulkanHelper.h"
#include "test_utils/gl_raii.h"

#include "libANGLE/Context.h"
#include "libANGLE/renderer/vulkan/ContextVk.h"
#include "libANGLE/renderer/vulkan/vk_utils.h"

namespace angle
{

class VulkanForeignImageTest : public ANGLETest<>
{
  protected:
    VulkanForeignImageTest()
    {
        setWindowWidth(64);
        setWindowHeight(64);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
    }

    void testSetUp() override { mVulkanHelper.initialize(isSwiftshader(), enableDebugLayers()); }

    void testTearDown() override {}

    VulkanHelper mVulkanHelper;
};

// Test that ContextVk cleans up foreign images on submission error.
TEST_P(VulkanForeignImageTest, SubmissionErrorCleansUpForeignImages)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled("GL_EXT_memory_object_fd"));

    // 1. Create a foreign image and import it into GL.
    VkImage image                 = VK_NULL_HANDLE;
    VkDeviceMemory deviceMemory   = VK_NULL_HANDLE;
    VkDeviceSize deviceMemorySize = 0;
    VkExtent3D extent             = {64, 64, 1};
    VkFormat format               = VK_FORMAT_R8G8B8A8_UNORM;

    VkResult result = mVulkanHelper.createImage2DOpaqueFd(
        format, 0,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
            VK_IMAGE_USAGE_SAMPLED_BIT,
        nullptr, extent, &image, &deviceMemory, &deviceMemorySize);
    ASSERT_EQ(result, VK_SUCCESS);

    int fd = -1;
    result = mVulkanHelper.exportMemoryOpaqueFd(deviceMemory, &fd);
    ASSERT_EQ(result, VK_SUCCESS);
    ASSERT_NE(fd, -1);

    {
        GLMemoryObject memoryObject;
        glImportMemoryFdEXT(memoryObject, deviceMemorySize, GL_HANDLE_TYPE_OPAQUE_FD_EXT, fd);

        GLTexture texture;
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexStorageMem2DEXT(GL_TEXTURE_2D, 1, GL_RGBA8, extent.width, extent.height, memoryObject,
                             0);
        ASSERT_GL_NO_ERROR();

        // 2. Use the texture in a draw call to populate mForeignImagesInUse.
        ANGLE_GL_PROGRAM(prog, essl1_shaders::vs::Simple(), essl1_shaders::fs::Red());
        glUseProgram(prog);
        drawQuad(prog, essl1_shaders::PositionAttrib(), 0.5f);

        // 3. Inject a Vulkan submission error.
        rx::ContextVk *contextVk =
            rx::GetImplAs<rx::ContextVk>(static_cast<gl::Context *>(getEGLWindow()->getContext()));
        contextVk->injectVulkanSubmitErrorForTesting();

        // 4. Trigger a flush. It should fail and call forgetAllForeignImagesOnError().
        glFlush();

        // 5. Delete the texture. The ImageHelper will be destroyed/recycled.
    }

    // 6. Clean up Vulkan resources.
    vkDestroyImage(mVulkanHelper.getDevice(), image, nullptr);
    vkFreeMemory(mVulkanHelper.getDevice(), deviceMemory, nullptr);

    // 7. Trigger another flush. If the fix works, it shouldn't crash (no stale pointers).
    glFlush();

    // We don't check for GL error here because the injected error might have set a persistent error
    // state.
}

ANGLE_INSTANTIATE_TEST_ES3(VulkanForeignImageTest);

}  // namespace angle
