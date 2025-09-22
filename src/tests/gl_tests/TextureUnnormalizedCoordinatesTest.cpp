//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// TextureUnnormalizedCoordinatesTest: Tests for GL_ARM_texture_unnormalized_coordinates

#include "test_utils/ANGLETest.h"
#include "test_utils/gl_raii.h"

namespace angle
{

class TextureUnnormalizedCoordinatesTest : public ANGLETest<>
{
  protected:
    void testSetUp() override
    {
        glGenTextures(1, &mTexture);
        glBindTexture(GL_TEXTURE_2D, mTexture);
        glGenSamplers(1, &mSampler);
    }
    void testTearDown() override
    {
        glDeleteTextures(1, &mTexture);
        glDeleteSamplers(1, &mSampler);
    }

  protected:
    GLuint mTexture;
    GLuint mSampler;
};

// Test basic get and set functions.
TEST_P(TextureUnnormalizedCoordinatesTest, BasicUsage)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ARM_texture_unnormalized_coordinates"));

    float texParamsGetF = 1.0f;
    int texParamsGetI = 1, texParamsSetI = 1;

    // TexParameter set and get test
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, 1.0f);
    glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, &texParamsGetF);

    glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, &texParamsSetI);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, &texParamsGetI);
    EXPECT_EQ(texParamsGetI, 1);
    ASSERT_GL_NO_ERROR();

    int samplerParamsGetI = 1;

    // SamplerParameter set and get test
    glGetSamplerParameteriv(mSampler, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, &samplerParamsGetI);
    EXPECT_EQ(samplerParamsGetI, 0);
    glSamplerParameteri(mSampler, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, 1);
    glGetSamplerParameteriv(mSampler, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, &samplerParamsGetI);
    EXPECT_EQ(samplerParamsGetI, 1);
}

// Test draws with unnormalized coordinates with texture parameter.
TEST_P(TextureUnnormalizedCoordinatesTest, RenderingWithTexParameterUnnormalizedCoordinates)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ARM_texture_unnormalized_coordinates"));

    constexpr int kWidth     = 2;
    constexpr int kHeight    = 2;
    constexpr float width    = 2.0f;
    constexpr float height   = 2.0f;
    const GLchar *vertString = R"(#version 300 es
precision highp float;
in vec4 a_position;
in vec2 in_texCoord;
out vec2 texCoord;
void main()
{
    gl_Position = a_position;
    texCoord = in_texCoord;
})";

    // Limited usage: textureLod instead of texture is used here because texture
    // function in GLSL is translated to spirv OpImageSampleImplicitLod, but vulkan spec:
    // VUID-vkCmdDraw-None-08610
    // If a VkSampler created with unnormalizedCoordinates equal to VK_TRUE is used to
    // sample a VkImageView as a result of this command, then the sampler must not be
    // used with any of the SPIR-V OpImageSample* or OpImageSparseSample* instructions
    // with ImplicitLod, Dref or Proj in their name
    // VUID-vkCmdDraw-None-08611
    // If a VkSampler created with unnormalizedCoordinates equal to VK_TRUE is used to
    // sample a VkImageView as a result of this command, then the sampler must not be
    // used with any of the SPIR-V OpImageSample* or OpImageSparseSample* instructions
    // that includes a LOD bias or any offset values
    const GLchar *fragString = R"(#version 300 es
precision highp float;
in vec2 texCoord;
uniform sampler2D tex;
out vec4 my_FragColor;
void main()
{
    my_FragColor = textureLod(tex, texCoord, 0.0);
})";

    const std::array<Vector2, 6> texPositions        = {{
        Vector2(0.0f, height),
        Vector2(0.0f, 0.0f),
        Vector2(width, 0.0f),
        Vector2(0.0f, height),
        Vector2(width, 0.0f),
        Vector2(width, height),
    }};
    std::array<GLColor, kWidth * kHeight> fourColors = {
        {GLColor::yellow, GLColor::red, GLColor::green, GLColor::blue}};

    glBindTexture(GL_TEXTURE_2D, mTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 fourColors.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLProgram program;
    program.makeRaster(vertString, fragString);
    ASSERT_NE(0u, program);
    glUseProgram(program);

    glViewport(0, 0, kWidth, kHeight);
    std::array<Vector3, 6> quadVertices = ANGLETestBase::GetQuadVertices();
    GLint positionLocation              = glGetAttribLocation(program, "a_position");
    GLint texCoordLocation              = glGetAttribLocation(program, "in_texCoord");
    GLint samplerLocation               = glGetUniformLocation(program, "tex");
    glUniform1i(samplerLocation, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mTexture);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(positionLocation, 3, GL_FLOAT, GL_FALSE, 0, quadVertices.data());
    glVertexAttribPointer(texCoordLocation, 2, GL_FLOAT, GL_FALSE, 0, texPositions.data());
    glEnableVertexAttribArray(positionLocation);
    glEnableVertexAttribArray(texCoordLocation);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    glDisableVertexAttribArray(positionLocation);
    glDisableVertexAttribArray(texCoordLocation);
    glVertexAttribPointer(positionLocation, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    ASSERT_GL_NO_ERROR();

    EXPECT_PIXEL_RECT_EQ(0, 0, 1, 1, GLColor::yellow);
    EXPECT_PIXEL_RECT_EQ(1, 0, 1, 1, GLColor::red);
    EXPECT_PIXEL_RECT_EQ(0, 1, 1, 1, GLColor::green);
    EXPECT_PIXEL_RECT_EQ(1, 1, 1, 1, GLColor::blue);
    ASSERT_GL_NO_ERROR();
}

// Test draws with unnormalized coordinates with sampler parameter.
TEST_P(TextureUnnormalizedCoordinatesTest, RenderingWithSamplerParameterUnnormalizedCoordinates)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ARM_texture_unnormalized_coordinates"));

    constexpr int kWidth     = 2;
    constexpr int kHeight    = 2;
    const GLchar *vertString = R"(#version 300 es
precision highp float;
in vec2 a_position;
out vec2 texCoord;
const float width = 2.0;
const float height = 2.0;
void main()
{
    gl_Position = vec4(a_position.x, a_position.y, 0.0, 1.0);
    texCoord = vec2((a_position.x * 0.5 + 0.5)*width, (a_position.y * 0.5 + 0.5)*height);
})";

    const GLchar *fragString = R"(#version 300 es
precision highp float;
in vec2 texCoord;
uniform sampler2D tex;
out vec4 my_FragColor;
void main()
{
    my_FragColor = textureLod(tex, texCoord, 0.0);
})";

    std::array<GLColor, kWidth * kHeight> fourColors = {
        {GLColor::yellow, GLColor::red, GLColor::green, GLColor::blue}};

    glBindTexture(GL_TEXTURE_2D, mTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 fourColors.data());

    GLProgram program;
    program.makeRaster(vertString, fragString);
    ASSERT_NE(0u, program);
    glUseProgram(program);

    GLint location = glGetUniformLocation(program, "tex");
    ASSERT_NE(location, -1);
    glUniform1i(location, 0);
    ASSERT_GL_NO_ERROR();

    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, mSampler);
    glSamplerParameterf(mSampler, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, 1.0);
    glSamplerParameteri(mSampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(mSampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(mSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(mSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(mSampler, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    glViewport(0, 0, kWidth, kHeight);
    ASSERT_GL_NO_ERROR();
    drawQuad(program, "a_position", 0.5f);
    ASSERT_GL_NO_ERROR();
    EXPECT_PIXEL_RECT_EQ(0, 0, 1, 1, GLColor::yellow);
    EXPECT_PIXEL_RECT_EQ(1, 0, 1, 1, GLColor::red);
    EXPECT_PIXEL_RECT_EQ(0, 1, 1, 1, GLColor::green);
    EXPECT_PIXEL_RECT_EQ(1, 1, 1, 1, GLColor::blue);
    ASSERT_GL_NO_ERROR();
}

// Test draws with GL_CLAMP_TO_BORDER with and without unnormalized coordinates.
TEST_P(TextureUnnormalizedCoordinatesTest, RenderingWithClampToBorder)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ARM_texture_unnormalized_coordinates"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_OES_texture_border_clamp"));

    constexpr int kWidth     = 2;
    constexpr int kHeight    = 2;
    const GLchar *vertString = R"(#version 300 es
precision highp float;
in vec2 a_position;
out vec2 texCoord;
const float width = 2.0;
const float height = 2.0;
void main()
{
    gl_Position = vec4(a_position.x, a_position.y, 0.0, 1.0);
    texCoord = vec2((a_position.x + 0.5), (a_position.y + 0.5));
})";

    const GLchar *fragString = R"(#version 300 es
precision highp float;
in vec2 texCoord;
uniform sampler2D tex;
out vec4 my_FragColor;
void main()
{
    my_FragColor = textureLod(tex, texCoord, 0.0);
})";

    std::array<GLColor, kWidth * kHeight> redColors = {
        {GLColor::red, GLColor::red, GLColor::red, GLColor::red}};

    glBindTexture(GL_TEXTURE_2D, mTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 redColors.data());

    // Test border color without unnormalized coordinates
    GLProgram program;
    program.makeRaster(vertString, fragString);
    ASSERT_NE(0u, program);
    glUseProgram(program);

    GLint location = glGetUniformLocation(program, "tex");
    ASSERT_NE(location, -1);
    glUniform1i(location, 0);
    ASSERT_GL_NO_ERROR();

    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, mSampler);
    glSamplerParameteri(mSampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(mSampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(mSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glSamplerParameteri(mSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glSamplerParameterfv(mSampler, GL_TEXTURE_BORDER_COLOR, &kFloatGreen.R);
    glSamplerParameteri(mSampler, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    ASSERT_GL_NO_ERROR();
    drawQuad(program, "a_position", 0.5f);
    ASSERT_GL_NO_ERROR();
    EXPECT_PIXEL_COLOR_EQ(getWindowWidth() / 2, getWindowHeight() / 2, GLColor::red);
    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
    EXPECT_PIXEL_COLOR_EQ(getWindowWidth() - 1, getWindowHeight() - 1, GLColor::green);
    ASSERT_GL_NO_ERROR();
    glUseProgram(0);

    // Test border color with unnormalized coordinates
    const GLchar *vertStringUC = R"(#version 300 es
precision highp float;
in vec2 a_position;
out vec2 texCoord;
const float width = 2.0;
const float height = 2.0;
void main()
{
    gl_Position = vec4(a_position.x, a_position.y, 0.0, 1.0);
    texCoord = vec2((a_position.x + 0.5)*width, (a_position.y + 0.5)*height);
})";

    GLProgram newProgram;
    newProgram.makeRaster(vertStringUC, fragString);
    ASSERT_NE(0u, newProgram);
    glUseProgram(newProgram);

    GLint texLocation = glGetUniformLocation(newProgram, "tex");
    ASSERT_NE(texLocation, -1);
    glUniform1i(texLocation, 0);
    ASSERT_GL_NO_ERROR();

    glSamplerParameterf(mSampler, GL_TEXTURE_UNNORMALIZED_COORDINATES_ARM, 1.0);
    drawQuad(newProgram, "a_position", 0.5f);
    ASSERT_GL_NO_ERROR();
    EXPECT_PIXEL_COLOR_EQ(getWindowWidth() / 2, getWindowHeight() / 2, GLColor::red);
    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
    EXPECT_PIXEL_COLOR_EQ(getWindowWidth() - 1, getWindowHeight() - 1, GLColor::green);
    ASSERT_GL_NO_ERROR();
}

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(TextureUnnormalizedCoordinatesTest);
ANGLE_INSTANTIATE_TEST_ES3_AND(TextureUnnormalizedCoordinatesTest);

}  // namespace angle
