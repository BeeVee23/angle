//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// GLBackendBlitTest:
//   White-box tests of BlitGL helper paths in the native GL backend.
//

#include "test_utils/ANGLETest.h"
#include "test_utils/angle_test_instantiate.h"

#include "libANGLE/Context.h"
#include "libANGLE/Display.h"
#include "libANGLE/renderer/gl/ContextGL.h"
#include "libANGLE/renderer/gl/FunctionsGL.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"

using namespace angle;

namespace
{

class GLBackendBlitTest : public ANGLETest<>
{
  protected:
    GLBackendBlitTest()
    {
        setWindowWidth(16);
        setWindowHeight(16);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
    }

    gl::Context *hackContext() const
    {
        egl::Display *display   = static_cast<egl::Display *>(getEGLWindow()->getDisplay());
        gl::ContextID contextID = {
            static_cast<GLuint>(reinterpret_cast<uintptr_t>(getEGLWindow()->getContext()))};
        return display->getContext(contextID);
    }

    rx::FunctionsGL *hackFunctionsGL() const
    {
        rx::ContextGL *contextGL = rx::GetImplAs<rx::ContextGL>(hackContext());
        return const_cast<rx::FunctionsGL *>(contextGL->getFunctions());
    }
};

void INTERNAL_GL_APIENTRY StubReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, GLvoid *)
{
    // Intentionally writes nothing to the destination buffer to model a driver that
    // does not produce output for the requested read.
}

// Test that the CPU readback fallback used by CopySubTextureCHROMIUM uses cleared
// staging memory so that prior scratch buffer contents are not observable in the
// destination texture if the native glReadPixels does not produce output.
TEST_P(GLBackendBlitTest, CopySubTextureCPUReadbackUsesClearedStagingMemory)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled("GL_CHROMIUM_copy_texture"));
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled("GL_EXT_sRGB"));

    constexpr GLsizei kSize = 2;

    std::vector<GLColor> srcPixels(kSize * kSize, GLColor::red);

    GLTexture srcTexture;
    glBindTexture(GL_TEXTURE_2D, srcTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 srcPixels.data());
    EXPECT_GL_NO_ERROR();

    // Populate the scratch buffer with known data via a successful CPU readback copy.
    GLTexture warmupTexture;
    glBindTexture(GL_TEXTURE_2D, warmupTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB_ALPHA_EXT, kSize, kSize, 0, GL_SRGB_ALPHA_EXT,
                 GL_UNSIGNED_BYTE, nullptr);
    glCopySubTextureCHROMIUM(srcTexture, 0, GL_TEXTURE_2D, warmupTexture, 0, 0, 0, 0, 0, kSize,
                             kSize, false, false, false);
    EXPECT_GL_NO_ERROR();

    // Override the native glReadPixels for the duration of the next copy so that it
    // produces no output, then perform the same CPU readback copy into a fresh
    // destination.
    rx::FunctionsGL *functions     = hackFunctionsGL();
    PFNGLREADPIXELSPROC realReadPx = functions->readPixels;
    functions->readPixels          = StubReadPixels;

    GLTexture dstTexture;
    glBindTexture(GL_TEXTURE_2D, dstTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB_ALPHA_EXT, kSize, kSize, 0, GL_SRGB_ALPHA_EXT,
                 GL_UNSIGNED_BYTE, nullptr);
    glCopySubTextureCHROMIUM(srcTexture, 0, GL_TEXTURE_2D, dstTexture, 0, 0, 0, 0, 0, kSize, kSize,
                             false, false, false);

    functions->readPixels = realReadPx;
    EXPECT_GL_NO_ERROR();

    // The destination must not contain stale scratch buffer contents.
    GLFramebuffer readFBO;
    glBindFramebuffer(GL_FRAMEBUFFER, readFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dstTexture, 0);
    ASSERT_GL_FRAMEBUFFER_COMPLETE(GL_FRAMEBUFFER);

    std::vector<GLColor> dstPixels(kSize * kSize);
    glReadPixels(0, 0, kSize, kSize, GL_RGBA, GL_UNSIGNED_BYTE, dstPixels.data());
    EXPECT_GL_NO_ERROR();

    for (const GLColor &pixel : dstPixels)
    {
        EXPECT_EQ(GLColor(0, 0, 0, 0), pixel);
    }
}

ANGLE_INSTANTIATE_TEST(GLBackendBlitTest, ES3_OPENGL(), ES3_OPENGLES());
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GLBackendBlitTest);

}  // anonymous namespace
