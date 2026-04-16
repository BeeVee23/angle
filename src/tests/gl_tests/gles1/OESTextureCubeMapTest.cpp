//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// OESTextureCubeMapTest:
//   Tests for GL_OES_texture_cube_map in OpenGL ES 1.1.

#include "test_utils/ANGLETest.h"
#include "test_utils/gl_raii.h"

using namespace angle;

class OESTextureCubeMapTest : public ANGLETest<>
{
  protected:
    OESTextureCubeMapTest()
    {
        setWindowWidth(128);
        setWindowHeight(128);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
    }
};

// Test pure GL_TEXTURE_CUBE_MAP_OES base level sampling without LOD features or mipmaps.
TEST_P(OESTextureCubeMapTest, CubeMapBasicRender)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_OES_texture_cube_map"));

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_TEXTURE_CUBE_MAP_OES);
    GLTexture texture;
    glBindTexture(GL_TEXTURE_CUBE_MAP_OES, texture);

    // Define 6 distinct colors for the 6 faces
    std::vector<GLColor> colors = {
        GLColor::red,      // +X
        GLColor::green,    // -X
        GLColor::blue,     // +Y
        GLColor::yellow,   // -Y
        GLColor::cyan,     // +Z
        GLColor::magenta,  // -Z
    };

    for (int i = 0; i < 6; ++i)
    {
        GLenum face = GL_TEXTURE_CUBE_MAP_POSITIVE_X_OES + i;
        std::vector<GLColor> faceData(4 * 4, colors[i]);
        glTexImage2D(face, 0, GL_RGBA, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, faceData.data());
    }

    // Use non-mipmapped filters to test absolute base level functionality
    glTexParameteri(GL_TEXTURE_CUBE_MAP_OES, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP_OES, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    EXPECT_GL_NO_ERROR();

    std::array<float, 12> quadPositions = {
        -1.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f, -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f,
    };

    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, quadPositions.data());
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glViewport(0, 0, 4, 4);

    std::vector<std::array<float, 3>> faceDirections = {
        {1.0f, 0.0f, 0.0f},   // +X
        {-1.0f, 0.0f, 0.0f},  // -X
        {0.0f, 1.0f, 0.0f},   // +Y
        {0.0f, -1.0f, 0.0f},  // -Y
        {0.0f, 0.0f, 1.0f},   // +Z
        {0.0f, 0.0f, -1.0f},  // -Z
    };

    for (size_t i = 0; i < 6; ++i)
    {
        std::array<float, 12> texCoords;
        for (int v = 0; v < 4; ++v)
        {
            texCoords[v * 3 + 0] = faceDirections[i][0];
            texCoords[v * 3 + 1] = faceDirections[i][1];
            texCoords[v * 3 + 2] = faceDirections[i][2];
        }
        glTexCoordPointer(3, GL_FLOAT, 0, texCoords.data());
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        GLColor actualColor = ReadColor(0, 0);
        EXPECT_EQ(colors[i], actualColor) << "Mismatch on face " << i;
    }

    glDisable(GL_TEXTURE_CUBE_MAP_OES);
}

ANGLE_INSTANTIATE_TEST_ES1(OESTextureCubeMapTest);
