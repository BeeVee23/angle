//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// EGLContextPassthroughShadersTest.cpp:
//  Tests of the EXT_ANGLE_create_context_passthrough_shaders extension.
//

#include <gtest/gtest.h>

#include "GLES2/gl2.h"
#include "test_utils/ANGLETest.h"
#include "test_utils/angle_test_instantiate.h"
#include "test_utils/angle_test_platform.h"
#include "util/gles_loader_autogen.h"

using namespace angle;

class EGLContextPassthroughShadersTest : public ANGLETest<>
{
  public:
    EGLContextPassthroughShadersTest() : mDisplay(EGL_NO_DISPLAY) {}

    void testSetUp() override
    {
        EGLint dispattrs[] = {EGL_PLATFORM_ANGLE_TYPE_ANGLE, GetParam().getRenderer(), EGL_NONE};
        mDisplay           = eglGetPlatformDisplayEXT(
            EGL_PLATFORM_ANGLE_ANGLE, reinterpret_cast<void *>(EGL_DEFAULT_DISPLAY), dispattrs);
        EXPECT_TRUE(mDisplay != EGL_NO_DISPLAY);
        EXPECT_EGL_TRUE(eglInitialize(mDisplay, nullptr, nullptr) != EGL_FALSE);

        EGLint attribs[] = {EGL_RED_SIZE,
                            8,
                            EGL_GREEN_SIZE,
                            8,
                            EGL_BLUE_SIZE,
                            8,
                            EGL_ALPHA_SIZE,
                            8,
                            EGL_RENDERABLE_TYPE,
                            EGL_OPENGL_ES2_BIT,
                            EGL_SURFACE_TYPE,
                            EGL_PBUFFER_BIT,
                            EGL_NONE};

        EGLint count = 0;
        EXPECT_EGL_TRUE(eglChooseConfig(mDisplay, attribs, &mConfig, 1, &count));
        ANGLE_SKIP_TEST_IF(mConfig == EGL_NO_CONFIG_KHR);
        EXPECT_GT(count, 0);

        EGLint pBufferAttribs[] = {EGL_WIDTH, 32, EGL_HEIGHT, 32, EGL_NONE};
        mSurface                = eglCreatePbufferSurface(mDisplay, mConfig, pBufferAttribs);
        EXPECT_NE(mSurface, EGL_NO_SURFACE);
    }

    void testTearDown() override
    {
        if (mDisplay != EGL_NO_DISPLAY)
        {
            eglTerminate(mDisplay);
            eglReleaseThread();
            mDisplay = EGL_NO_DISPLAY;
        }
        ASSERT_EGL_SUCCESS() << "Error during test TearDown";
    }

    bool supportsPassthroughShadersExtension()
    {
        return IsEGLDisplayExtensionEnabled(mDisplay,
                                            "EXT_ANGLE_create_context_passthrough_shaders");
    }

    EGLDisplay mDisplay;
    EGLConfig mConfig;
    EGLSurface mSurface;
};

// Test creating a context with passthrough shaders enabled and verify by querying translated
// shaders source
TEST_P(EGLContextPassthroughShadersTest, CreateContext)
{
    ANGLE_SKIP_TEST_IF(!supportsPassthroughShadersExtension());

    EGLint ctxAttribs[] = {EGL_CONTEXT_MAJOR_VERSION, 2, EGL_CONTEXT_PASSTHROUGH_SHADERS_ANGLE,
                           EGL_TRUE, EGL_NONE};
    EGLContext context  = eglCreateContext(mDisplay, mConfig, nullptr, ctxAttribs);
    EXPECT_NE(context, EGL_NO_CONTEXT);

    EXPECT_EGL_TRUE(eglMakeCurrent(mDisplay, mSurface, mSurface, context));

    constexpr const char kFragmentShader[] = R"(
            precision highp float;
            uniform sampler2D tex;
            varying vec2 texcoord;

            #define TEST_MACRO_THAT_WOULD_BE_REMOVED

            void main()
            {
                gl_FragColor = texture2D(tex, texcoord);
            }
        )";
    GLuint shader                          = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);

    EXPECT_TRUE(EnsureGLExtensionEnabled("GL_ANGLE_translated_shader_source"));
    std::array<char, std::size(kFragmentShader) + 1> translatedSourceBuffer;
    glGetTranslatedShaderSourceANGLE(shader, static_cast<GLsizei>(translatedSourceBuffer.size()),
                                     nullptr, translatedSourceBuffer.data());
    EXPECT_EQ(std::string(kFragmentShader), std::string(translatedSourceBuffer.data()));
}

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(EGLContextPassthroughShadersTest);
ANGLE_INSTANTIATE_TEST(EGLContextPassthroughShadersTest,
                       WithNoFixture(ES2_D3D9()),
                       WithNoFixture(ES2_D3D11()),
                       WithNoFixture(ES2_OPENGL()),
                       WithNoFixture(ES2_OPENGLES()),
                       WithNoFixture(ES2_VULKAN()),
                       WithNoFixture(ES3_D3D11()),
                       WithNoFixture(ES3_OPENGL()),
                       WithNoFixture(ES3_OPENGLES()),
                       WithNoFixture(ES3_VULKAN()));
