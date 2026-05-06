//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// VertexArrayVkUAFTest.cpp:
//   Reproduction test for b/502812366.
//

#include "test_utils/ANGLETest.h"
#include "test_utils/gl_raii.h"

using namespace angle;

class VertexArrayVkUAFTest : public ANGLETest<>
{
  protected:
    VertexArrayVkUAFTest()
    {
        setWindowWidth(128);
        setWindowHeight(128);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
    }
};

// Reproduction for b/502812366.
TEST_P(VertexArrayVkUAFTest, DefaultAttribResizeUAF)
{
    // Program 1: Uses attribute 0.
    ANGLE_GL_PROGRAM(prog1,
                     "#version 300 es\n"
                     "layout(location = 0) in vec4 pos;\n"
                     "void main() { gl_Position = pos; gl_PointSize = 1.0; }",
                     "#version 300 es\n"
                     "precision mediump float;\n"
                     "out vec4 col;\n"
                     "void main() { col = vec4(1); }");

    // Program 2: Uses attribute 5.
    ANGLE_GL_PROGRAM(prog2,
                     "#version 300 es\n"
                     "layout(location = 5) in vec4 pos;\n"
                     "void main() { gl_Position = pos; gl_PointSize = 1.0; }",
                     "#version 300 es\n"
                     "precision mediump float;\n"
                     "out vec4 col;\n"
                     "void main() { col = vec4(1); }");

    GLVertexArray vao1, vao2;
    GLBuffer buf;

    // 1. Bind VAO 1 and cache a default attribute 0 pointer.
    glBindVertexArray(vao1);
    glUseProgram(prog1);
    glDisableVertexAttribArray(0);
    glVertexAttrib4f(0, 0, 0, 0, 1);
    glDrawArrays(GL_POINTS, 0, 1);
    ASSERT_GL_NO_ERROR();

    // 2. Bind VAO 2 and force a resize of DynamicBuffer[0].
    glBindVertexArray(vao2);
    glUseProgram(prog1);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(0, 300);

    // Draw enough instances to force a large allocation in mStreamedVertexBuffers[0].
    glDrawArraysInstanced(GL_POINTS, 0, 1, 2000);
    ASSERT_GL_NO_ERROR();

    // 3. Flush commands.
    glFinish();

    // 4. Trigger UAF.
    glBindVertexArray(vao1);
    glUseProgram(prog2);
    glDrawArrays(GL_POINTS, 0, 1);
    ASSERT_GL_NO_ERROR();
}

// Test that a program with NO default attributes still triggers a refresh if needed.
// If the new program has all its attributes enabled, it might skip setting
// DIRTY_BIT_DEFAULT_ATTRIBS, but its maxAttrib might still be high enough to
// visit a dangling pointer for an attribute it DOESN'T use.
TEST_P(VertexArrayVkUAFTest, DefaultAttribResizeUAFNoDefaultAttribsInNewProgram)
{
    // Program 1: Uses attribute 0.
    ANGLE_GL_PROGRAM(prog1,
                     "#version 300 es\n"
                     "layout(location = 0) in vec4 pos;\n"
                     "void main() { gl_Position = pos; gl_PointSize = 1.0; }",
                     "#version 300 es\n"
                     "precision mediump float;\n"
                     "out vec4 col;\n"
                     "void main() { col = vec4(1); }");

    // Program 2: Uses attribute 5.
    ANGLE_GL_PROGRAM(prog2,
                     "#version 300 es\n"
                     "layout(location = 5) in vec4 pos;\n"
                     "void main() { gl_Position = pos; gl_PointSize = 1.0; }",
                     "#version 300 es\n"
                     "precision mediump float;\n"
                     "out vec4 col;\n"
                     "void main() { col = vec4(1); }");

    GLVertexArray vao1, vao2;
    GLBuffer buf;

    // 1. Initialize VAO 1 with default attribute 0.
    glBindVertexArray(vao1);
    glUseProgram(prog1);
    glDisableVertexAttribArray(0);
    glVertexAttrib4f(0, 0, 0, 0, 1);
    glDrawArrays(GL_POINTS, 0, 1);
    ASSERT_GL_NO_ERROR();

    // 2. Force a resize of DynamicBuffer[0] using VAO 2.
    glBindVertexArray(vao2);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(0, 300);
    glDrawArraysInstanced(GL_POINTS, 0, 1, 2000);
    ASSERT_GL_NO_ERROR();

    // 3. Clear DIRTY_BIT_DEFAULT_ATTRIBS.
    glDrawArraysInstanced(GL_POINTS, 0, 1, 2000);
    ASSERT_GL_NO_ERROR();

    // 4. Flush commands.
    glFinish();

    // 5. Bind VAO 1 and enable attribute 5.
    glBindVertexArray(vao1);
    glEnableVertexAttribArray(5);
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, 0, nullptr);

    // 6. Use Program 2. It uses ONLY attribute 5, which is ENABLED.
    // So getActiveDefaultAttribsMask() will be EMPTY.
    // DIRTY_BIT_DEFAULT_ATTRIBS will NOT be set.
    glUseProgram(prog2);

    // 7. Trigger UAF. maxAttrib is 6, so index 0 is visited.
    glDrawArrays(GL_POINTS, 0, 1);
    ASSERT_GL_NO_ERROR();
}

ANGLE_INSTANTIATE_TEST_ES3(VertexArrayVkUAFTest);
