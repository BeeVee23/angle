//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// EGLMemoryUsageReportTest:
//   Tests pertaining to EGL_ANGLE_memory_usage_report extension.
//

#include <gtest/gtest.h>

#include "test_utils/ANGLETest.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"

using namespace angle;

class EGLMemoryUsageReportTest : public ANGLETest<>
{
  protected:
    bool hasEGLDisplayExtension(const char *extname) const
    {
        return IsEGLDisplayExtensionEnabled(getEGLWindow()->getDisplay(), extname);
    }

    bool hasMemoryUsageReportExtension() const
    {
        return hasEGLDisplayExtension("EGL_ANGLE_memory_usage_report");
    }
};

TEST_P(EGLMemoryUsageReportTest, BasicQuery)
{
    ANGLE_SKIP_TEST_IF(!hasMemoryUsageReportExtension());

    constexpr GLint kTextureDim              = 1024;
    constexpr GLuint kTextureSize            = kTextureDim * kTextureDim * 4;
    constexpr GLuint kBufferSize             = 4096;
    constexpr GLint kRenderbufferDim         = 512;
    constexpr GLuint kRenderbufferSize       = kRenderbufferDim * kRenderbufferDim * 4;
    constexpr GLuint kTotalObjectsMemorySize = kBufferSize + kRenderbufferSize + kTextureSize;

    EGLDisplay display = getEGLWindow()->getDisplay();
    EGLContext context = getEGLWindow()->getContext();

    EGLuint64ANGLE memorySize1 = eglGetContextMemoryUsageANGLE(display, context);
    EGLuint64ANGLE memorySize2;

    {
        GLBuffer buffer;
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, kBufferSize, nullptr, GL_STATIC_DRAW);

        GLTexture texture;
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 1, GL_RGBA8, kTextureDim, kTextureDim, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);

        GLRenderbuffer rbo;
        glBindRenderbuffer(GL_RENDERBUFFER, rbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, kRenderbufferDim, kRenderbufferDim);

        memorySize2 = eglGetContextMemoryUsageANGLE(display, context);

        EXPECT_EQ(memorySize2 - memorySize1, kTotalObjectsMemorySize);
    }

    EGLuint64ANGLE memorySize3 = eglGetContextMemoryUsageANGLE(display, context);
    EXPECT_EQ(memorySize2 - memorySize3, kTotalObjectsMemorySize);
}

// Test that querying memory usage of a context that is not current works.
TEST_P(EGLMemoryUsageReportTest, QueryNonCurrentContext)
{
    ANGLE_SKIP_TEST_IF(!hasMemoryUsageReportExtension());

    constexpr GLint kTextureDim   = 1024;
    constexpr GLuint kTextureSize = kTextureDim * kTextureDim * 4;

    EGLWindow *window  = getEGLWindow();
    EGLDisplay display = window->getDisplay();

    // Create a 2nd context.
    EGLContext context2 = window->createContext(EGL_NO_CONTEXT, nullptr);

    EGLuint64ANGLE context2MemorySize1 = eglGetContextMemoryUsageANGLE(display, context2);

    {
        EXPECT_EGL_TRUE(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context2));
        GLTexture texture;
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 1, GL_RGBA8, kTextureDim, kTextureDim, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);

        // Make default context current.
        EXPECT_TRUE(window->makeCurrent());
        EXPECT_NE(eglGetCurrentContext(), context2);

        // Query 2nd context's memory size
        EGLuint64ANGLE context2MemorySize2 = eglGetContextMemoryUsageANGLE(display, context2);

        EXPECT_EQ(context2MemorySize2 - context2MemorySize1, kTextureSize);
    }

    EXPECT_EGL_TRUE(eglDestroyContext(display, context2));
}

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(EGLMemoryUsageReportTest);
ANGLE_INSTANTIATE_TEST_ES31(EGLMemoryUsageReportTest);
