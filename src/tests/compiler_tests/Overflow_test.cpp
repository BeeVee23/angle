//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Overflow_test.cpp:
//   Tests for integer overflows during constant folding.
//

#include "gtest/gtest.h"
#include "tests/test_utils/ShaderCompileTreeTest.h"

using namespace sh;

class OverflowTest : public ShaderCompileTreeTest
{
  public:
    OverflowTest() {}

  protected:
    ::GLenum getShaderType() const override { return GL_FRAGMENT_SHADER; }
    ShShaderSpec getShaderSpec() const override { return SH_WEBGL2_SPEC; }
    void initResources(ShBuiltInResources *resources) override { resources->MaxDrawBuffers = 8; }
};

// Test that a large variable declaration is rejected even if rejection is enabled.
TEST_F(OverflowTest, LargeVariableRejected)
{
    // 2GB + 1 byte (or something that exceeds kWebGLMaxVariableSizeInBytes)
    // kWebGLMaxVariableSizeInBytes = 2 * 1024 * 1024 * 1024
    // Each float is 4 bytes. 2^31 / 4 = 2^29.
    // 536870912 floats = 2GB.
    // 536870913 floats > 2GB.
    const std::string shaderString =
        "#version 300 es\n"
        "precision highp float;\n"
        "float big_array[536870913];\n"
        "void main() {\n"
        "  gl_FragColor = vec4(big_array[0]);\n"
        "}\n";

    mCompileOptions.rejectWebglShadersWithLargeVariables = true;
    bool result                                          = compile(shaderString);
    EXPECT_FALSE(result);
    EXPECT_NE(mInfoLog.find("Size of declared variable exceeds implementation-defined limit"),
              std::string::npos);
}

// Test that a private variable exceeding 64KB is rejected when requested.
TEST_F(OverflowTest, LargePrivateVariableRejected)
{
    // kWebGLMaxPrivateVariableSizeInBytes = 64 * 1024 = 65536
    // 16384 floats = 65536 bytes.
    // 16385 floats = 65540 bytes > 64KB.
    const std::string shaderString =
        "#version 300 es\n"
        "precision highp float;\n"
        "void main() {\n"
        "  float small_big_array[16385];\n"
        "  gl_FragColor = vec4(small_big_array[0]);\n"
        "}\n";

    mCompileOptions.rejectWebglShadersWithLargeVariables = true;
    bool result                                          = compile(shaderString);
    EXPECT_FALSE(result);
    EXPECT_NE(
        mInfoLog.find("Size of declared private variable exceeds implementation-defined limit"),
        std::string::npos);
}
