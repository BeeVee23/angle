//
// Copyright 2020 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// VulkanFramebufferTest:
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
#include "libANGLE/renderer/vulkan/ProgramVk.h"
#include "libANGLE/renderer/vulkan/TextureVk.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"
#include "util/shader_utils.h"

using namespace angle;

namespace rx
{
// Defined in ContextVk.cpp.  Test-only fault-injection: when >0, the next
// flushCommandsAndEndRenderPassWithoutSubmit() call returns
// VK_ERROR_OUT_OF_HOST_MEMORY immediately AFTER endRenderPass() succeeds (i.e.
// after the per-helper RenderTargetAttachment entry has been removed from the
// depth ImageHelper) but BEFORE RenderPassCommandBufferHelper::reset() runs.
// This simulates the production OOM window at vkCreateRenderPass /
// vkCreateFramebuffer / vkAllocateCommandBuffers.
extern int gPOCForceOOMAfterEndRenderPass;
}  // namespace rx

namespace
{

class VulkanFramebufferTest : public ANGLETest<>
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

    rx::TextureVk *hackTexture(GLuint handle) const
    {
        // Hack the angle!
        const gl::Context *context = hackContext();
        const gl::Texture *texture = context->getTexture({handle});
        return rx::vk::GetImpl(texture);
    }
};

// Test that framebuffer can be created from a mip-incomplete texture, and that its allocation only
// includes the framebuffer's attached mip.
TEST_P(VulkanFramebufferTest, TextureAttachmentMipIncomplete)
{
    GLFramebuffer framebuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

    GLTexture texture;
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 100, 100, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexImage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexImage2D(GL_TEXTURE_2D, 2, GL_RGBA8, 5, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    // Set framebuffer to mip 0.  Framebuffer should be complete, and make the texture allocate
    // an image of only 1 level.
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    EXPECT_GL_FRAMEBUFFER_COMPLETE(GL_FRAMEBUFFER);

    glClearColor(0, 0, 0, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::black);

    rx::TextureVk *textureVk = hackTexture(texture);
    EXPECT_EQ(textureVk->getImage().getLevelCount(), 1u);
}

// Test ensure that a R4G4B4A4 format sample only will actually uses R4G4B4A4 format instead of
// R8G8B8A8.
TEST_P(VulkanFramebufferTest, R4G4B4A4TextureSampleOnlyActuallyUses444Format)
{
    rx::ContextVk *contextVk   = hackANGLE();
    rx::vk::Renderer *renderer = contextVk->getRenderer();
    angle::FormatID formatID   = angle::FormatID::R4G4B4A4_UNORM;

    // Check if R4G4B4A4_UNORM is supported format.
    bool isTexturable = renderer->hasImageFormatFeatureBits(
        formatID,
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
    ANGLE_SKIP_TEST_IF(!isTexturable);

    static constexpr GLsizei kTexWidth  = 100;
    static constexpr GLsizei kTexHeight = 100;
    GLTexture texture;
    glBindTexture(GL_TEXTURE_2D, texture);

    const GLushort u16Color = 0xF00F;  // red
    std::vector<GLushort> pixels(kTexWidth * kTexHeight, u16Color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA4, kTexWidth, kTexHeight, 0, GL_RGBA,
                 GL_UNSIGNED_SHORT_4_4_4_4, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    ANGLE_GL_PROGRAM(program, essl3_shaders::vs::Texture2DLod(), essl3_shaders::fs::Texture2DLod());
    glUseProgram(program);
    GLint textureLocation = glGetUniformLocation(program, essl3_shaders::Texture2DUniform());
    ASSERT_NE(-1, textureLocation);
    GLint lodLocation = glGetUniformLocation(program, essl3_shaders::LodUniform());
    ASSERT_NE(-1, lodLocation);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform1f(lodLocation, 0);
    drawQuad(program, essl3_shaders::PositionAttrib(), 0.5f);
    EXPECT_PIXEL_EQ(getWindowWidth() / 2, getWindowHeight() / 2, 255, 0, 0, 255);
    ASSERT_GL_NO_ERROR();

    rx::TextureVk *textureVk = hackTexture(texture);
    EXPECT_EQ(textureVk->getImage().getActualFormatID(), formatID);
}

// POC: Regression test for the function-level early-return in
// RenderPassCommandBufferHelper::finalizeImageLayout() which now also gates
// the depth/stencil/depth-resolve/stencil-resolve/FSR slot resets.  After
// endRenderPass() removes the per-helper RenderTargetAttachment entry, an OOM
// from one of the three subsequent ANGLE_TRY sites in
// flushCommandsAndEndRenderPassWithoutSubmit() leaves the helper with
// mRenderPassStarted==true and a populated bare mDepthAttachment.mImage whose
// hasAttachmentUsage() is now false.  Both safety nets
// (ShareGroupVk::finalizeImageLayoutInAllSharedContexts and
// RenderPassCommandBufferHelper::finalizeImageLayout) early-return, so deleting
// the renderbuffer SafeDelete()s the ImageHelper while the helper still holds
// the dangling pointer.  The next flush re-runs endRenderPass() and
// dereferences/writes the freed ImageHelper.
//
// Under ASAN this triggers heap-use-after-free in
// finalizeDepthStencilImageLayout().
TEST_P(VulkanFramebufferTest, DepthStencilFinalizeImageLayoutUAFAfterOOM)
{
    // 1) FBO with a color texture and a DEPTH24_STENCIL8 renderbuffer.
    constexpr GLsizei kSize = 16;

    GLTexture color;
    glBindTexture(GL_TEXTURE_2D, color);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, kSize, kSize);

    GLuint depthRb = 0;
    glGenRenderbuffers(1, &depthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, kSize, kSize);

    GLFramebuffer fbo;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                              depthRb);
    ASSERT_GL_FRAMEBUFFER_COMPLETE(GL_FRAMEBUFFER);
    ASSERT_GL_NO_ERROR();

    // 2) Open a render pass with the depth attachment populated and depth
    //    write enabled (so mDepthAttachment.mImage is set and the depth
    //    ImageHelper's per-helper RenderTargetAttachment flag is set).
    glViewport(0, 0, kSize, kSize);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_ALWAYS);
    ANGLE_GL_PROGRAM(prog, essl1_shaders::vs::Simple(), essl1_shaders::fs::Red());
    drawQuad(prog, essl1_shaders::PositionAttrib(), 0.5f);
    ASSERT_GL_NO_ERROR();

    // 3) Inject OOM in the post-endRenderPass window.  Use a count >1 so any
    //    incidental flush during deletion (e.g. via FramebufferCache release)
    //    that re-enters flushCommandsAndEndRenderPassWithoutSubmit on the
    //    still-live image also fails before reset() can run.
    rx::gPOCForceOOMAfterEndRenderPass = 4;

    // First flush: endRenderPass() succeeds -> removes the per-helper entry
    // from the depth ImageHelper's ImageRenderPassUsage; injected OOM bails
    // before reset().  Helper retains started()==true and the bare
    // mDepthAttachment.mImage.  (Default reset strategy is
    // GL_NO_RESET_NOTIFICATION_EXT, so the context is *not* lost on OOM.)
    glFinish();
    EXPECT_EQ(static_cast<GLenum>(GL_OUT_OF_MEMORY), glGetError());

    // 4) Delete the depth renderbuffer.  RenderbufferVk::releaseAndDeleteImage
    //    -> releaseImage -> ShareGroupVk::finalizeImageLayoutInAllSharedContexts
    //    short-circuits (hasAttachmentUsage()==false), and
    //    finalizeImageLayout() early-returns at the new RenderTargetAttachment
    //    gate, so mDepthAttachment is *not* reset.  SafeDelete(mImage) then
    //    frees the ImageHelper C++ object -> mDepthAttachment.mImage dangles.
    glDeleteRenderbuffers(1, &depthRb);

    // 5) Stop injecting and re-enter endRenderPass on the dangling slot.
    rx::gPOCForceOOMAfterEndRenderPass = 0;

    // ASAN: heap-use-after-free in
    // RenderPassCommandBufferHelper::finalizeDepthStencilImageLayout
    // (vk_helpers.cpp) when reading getRenderPassUsage().getFlags(this) /
    // getActualFormat() and writing via updateImageLayoutAndBarrier() /
    // restoreContent().
    glFinish();

    // Unreached under ASAN.
    while (glGetError() != GL_NO_ERROR)
    {
    }
}

ANGLE_INSTANTIATE_TEST(VulkanFramebufferTest, ES3_VULKAN(), ES3_VULKAN_SWIFTSHADER());
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(VulkanFramebufferTest);

}  // anonymous namespace
