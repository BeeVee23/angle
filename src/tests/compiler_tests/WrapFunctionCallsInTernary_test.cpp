//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// WrapFunctionCallsInTernary_test.cpp:
//   Test for WrapFunctionCallsInTernary feature
//

#include "GLSLANG/ShaderLang.h"
#include "gtest/gtest.h"
#include "tests/test_utils/compiler_test.h"

using namespace sh;

class WrapFunctionCallsInTernaryTest : public MatchOutputCodeTest
{
  public:
    WrapFunctionCallsInTernaryTest() : MatchOutputCodeTest(GL_VERTEX_SHADER, SH_ESSL_OUTPUT)
    {
        ShCompileOptions options           = {};
        options.wrapFunctionCallsInTernary = true;
        setDefaultCompileOptions(options);
    }
};

TEST_F(WrapFunctionCallsInTernaryTest, UniformAdded)
{
    addOutputType(SH_ESSL_OUTPUT);

    const std::string &shaderString =
        "mediump float global;\n"
        "void func() {\n"
        "    global = 5.0;\n"
        "}\n"
        "void main() {\n"
        "   func();\n"
        "   gl_Position = vec4(global, 0.0, 0.0, 1.0);\n"
        "}\n";

    compile(shaderString);

    // Expect that the trueUniform is declared once and used once
    EXPECT_TRUE(foundInCode("uniform lowp int trueUniform;", 1));
    EXPECT_TRUE(foundInCode("((bool(trueUniform)) ?", 1));
}
