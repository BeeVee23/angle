//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// VulkanForeignImageTest:
//   Regression test for ContextVk foreign image stale pointer UAF.
//

#include "test_utils/ANGLETest.h"
#include "test_utils/gl_raii.h"

#include "libANGLE/Context.h"
#include "libANGLE/Display.h"
#include "libANGLE/Texture.h"
#include "libANGLE/renderer/vulkan/ContextVk.h"
#include "libANGLE/renderer/vulkan/TextureVk.h"
#include "libANGLE/renderer/vulkan/vk_helpers.h"
#include "libANGLE/renderer/vulkan/vk_utils.h"

namespace angle
{

class VulkanForeignImageTest : public ANGLETest<>
{
  protected:
    gl::Context *getGLContext() const
    {
        egl::Display *display = static_cast<egl::Display *>(getEGLWindow()->getDisplay());
        if (!display)
        {
            return nullptr;
        }
        gl::ContextID contextID = {
            static_cast<GLuint>(reinterpret_cast<uintptr_t>(getEGLWindow()->getContext()))};
        return display->getContext(contextID);
    }
};

// Test that ContextVk cleans up foreign images on submission error.
TEST_P(VulkanForeignImageTest, SubmissionErrorCleansUpForeignImages)
{
    // This test targets ContextVk specifically.
    ANGLE_SKIP_TEST_IF(!IsVulkan());

    // 1. Create a normal texture with storage.
    {
        GLTexture texture;
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 64, 64);
        ASSERT_GL_NO_ERROR();

        // 2. Get the internal context and texture implementation.
        gl::Context *context = getGLContext();
        ASSERT_NE(context, nullptr);
        rx::ContextVk *contextVk = rx::GetImplAs<rx::ContextVk>(context);

        gl::Texture *glTexture = context->getTexture({texture});
        ASSERT_NE(glTexture, nullptr);
        rx::TextureVk *textureVk = rx::vk::GetImpl(glTexture);

        // Ensure image is allocated.
        rx::vk::ImageHelper &imageHelper = textureVk->getImage();

        // 3. Mark the image as foreign and put it in use.
        // This simulates what would happen if it were a real foreign image.
        imageHelper.setForeignImageForTesting(true);
        contextVk->onForeignImageUse(&imageHelper);

        // 4. Inject a Vulkan submission error.
        contextVk->injectVulkanSubmitErrorForTesting();

        // 5. Trigger a flush. It should fail and call forgetAllForeignImagesOnError() if fixed.
        glFlush();

        // 6. Delete the texture. The ImageHelper will be destroyed/recycled.
        // If the fix is NOT present, contextVk->mForeignImagesInUse still holds a pointer to
        // imageHelper.
        imageHelper.setForeignImageForTesting(false);  // Reset to avoid issues during destruction.
    }

    // 7. Trigger another flush.
    // If the fix is NOT present, finalizeAllForeignImages() will dereference the stale pointer.
    glFlush();
}

ANGLE_INSTANTIATE_TEST(VulkanForeignImageTest, ES3_VULKAN());
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(VulkanForeignImageTest);

}  // namespace angle
