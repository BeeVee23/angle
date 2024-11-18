//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RewriteStructSamplers_test.cpp: Tests RewriteStructSamplers pass.
//

#include "common/angleutils.h"

#include "compiler/translator/OutputTree.h"
#include "compiler/translator/SymbolTable.h"
#include "compiler/translator/glsl/TranslatorESSL.h"
#include "compiler/translator/tree_ops/SeparateCompoundExpressions.h"
#include "tests/test_utils/ShaderCompileTreeTest.h"

namespace sh
{

namespace
{

class SeparateCompoundExpressionsTest : public ShaderCompileTreeTest
{
  public:
    SeparateCompoundExpressionsTest()
    {
        mCompileOptions.intermediateTree = true;
        mCompileOptions.validateAST      = true;
    }
    std::string outputTree() const
    {
        TInfoSinkBase sink;
        OutputTree(mASTRoot, sink);
        return sink.str();
    }

  protected:
    GLenum getShaderType() const override { return GL_FRAGMENT_SHADER; }
    ShShaderSpec getShaderSpec() const override { return SH_WEBGL2_SPEC; }
};

TEST_F(SeparateCompoundExpressionsTest, IfAnd)
{
    const char kShader[]   = R"(#version 300 es
precision highp float;
uniform bool d0;
uniform bool d1;
out vec4 o;
void main() {
    if (d0 && d1)
        o = vec4(1);
})";
    const char kExpected[] = R"(0:2: Code block
0:3:   Declaration
0:3:     'd0' (symbol id 3001) (uniform bool)
0:4:   Declaration
0:4:     'd1' (symbol id 3002) (uniform bool)
0:5:   Declaration
0:5:     'o' (symbol id 3003) (out highp 4-component vector of float)
0:6:   Function Definition:
0:6:     Function Prototype: 'main' (symbol id 3004) (void)
0:6:     Code block
0:? :       Declaration
0:? :         initialize first child with second child (bool)
0:? :           #sbbd (symbol id 3005) (bool)
0:7:           'd0' (symbol id 3001) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           #sbbd (symbol id 3005) (bool)
0:? :         true case
0:? :           Code block
0:? :             move second child to first child (bool)
0:? :               #sbbd (symbol id 3005) (bool)
0:7:               'd1' (symbol id 3002) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           #sbbd (symbol id 3005) (bool)
0:? :         true case
0:8:           Code block
0:8:             move second child to first child (highp 4-component vector of float)
0:8:               'o' (symbol id 3003) (out highp 4-component vector of float)
0:8:               Constant union (const highp 4-component vector of float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
)";
    ASSERT_TRUE(compile(kShader));
    bool result = SeparateCompoundExpressions(*mTranslator, *mASTRoot);
    EXPECT_TRUE(result);
    EXPECT_EQ(kExpected, outputTree());
}

TEST_F(SeparateCompoundExpressionsTest, IfOr)
{
    const char kShader[]   = R"(#version 300 es
precision highp float;
uniform bool d0;
uniform bool d1;
out vec4 o;
void main() {
    if (d0 || d1)
        o = vec4(1);
})";
    const char kExpected[] = R"(0:2: Code block
0:3:   Declaration
0:3:     'd0' (symbol id 3001) (uniform bool)
0:4:   Declaration
0:4:     'd1' (symbol id 3002) (uniform bool)
0:5:   Declaration
0:5:     'o' (symbol id 3003) (out highp 4-component vector of float)
0:6:   Function Definition:
0:6:     Function Prototype: 'main' (symbol id 3004) (void)
0:6:     Code block
0:? :       Declaration
0:? :         initialize first child with second child (bool)
0:? :           #sbbd (symbol id 3005) (bool)
0:7:           'd0' (symbol id 3001) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           negation (bool)
0:? :             #sbbd (symbol id 3005) (bool)
0:? :         true case
0:? :           Code block
0:? :             move second child to first child (bool)
0:? :               #sbbd (symbol id 3005) (bool)
0:7:               'd1' (symbol id 3002) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           #sbbd (symbol id 3005) (bool)
0:? :         true case
0:8:           Code block
0:8:             move second child to first child (highp 4-component vector of float)
0:8:               'o' (symbol id 3003) (out highp 4-component vector of float)
0:8:               Constant union (const highp 4-component vector of float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
0:8:                 1.0 (const float)
)";
    ASSERT_TRUE(compile(kShader));
    bool result = SeparateCompoundExpressions(*mTranslator, *mASTRoot);
    EXPECT_TRUE(result);
    EXPECT_EQ(kExpected, outputTree());
}

TEST_F(SeparateCompoundExpressionsTest, IfAndOr)
{
    const char kShader[]   = R"(#version 300 es
precision highp float;
uniform bool d0;
uniform bool d1;
uniform bool d2;
out vec4 o;
void main() {
    if (d0 && d1 || d2)
        o = vec4(1);
})";
    const char kExpected[] = R"(0:2: Code block
0:3:   Declaration
0:3:     'd0' (symbol id 3001) (uniform bool)
0:4:   Declaration
0:4:     'd1' (symbol id 3002) (uniform bool)
0:5:   Declaration
0:5:     'd2' (symbol id 3003) (uniform bool)
0:6:   Declaration
0:6:     'o' (symbol id 3004) (out highp 4-component vector of float)
0:7:   Function Definition:
0:7:     Function Prototype: 'main' (symbol id 3005) (void)
0:7:     Code block
0:? :       Declaration
0:? :         initialize first child with second child (bool)
0:? :           #sbbe (symbol id 3006) (bool)
0:8:           'd0' (symbol id 3001) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           #sbbe (symbol id 3006) (bool)
0:? :         true case
0:? :           Code block
0:? :             move second child to first child (bool)
0:? :               #sbbe (symbol id 3006) (bool)
0:8:               'd1' (symbol id 3002) (uniform bool)
0:? :       Declaration
0:? :         initialize first child with second child (bool)
0:? :           #sbbf (symbol id 3007) (bool)
0:? :           #sbbe (symbol id 3006) (bool)
0:? :       If test
0:? :         Condition
0:? :           negation (bool)
0:? :             #sbbf (symbol id 3007) (bool)
0:? :         true case
0:? :           Code block
0:? :             move second child to first child (bool)
0:? :               #sbbf (symbol id 3007) (bool)
0:8:               'd2' (symbol id 3003) (uniform bool)
0:? :       If test
0:? :         Condition
0:? :           #sbbf (symbol id 3007) (bool)
0:? :         true case
0:9:           Code block
0:9:             move second child to first child (highp 4-component vector of float)
0:9:               'o' (symbol id 3004) (out highp 4-component vector of float)
0:9:               Constant union (const highp 4-component vector of float)
0:9:                 1.0 (const float)
0:9:                 1.0 (const float)
0:9:                 1.0 (const float)
0:9:                 1.0 (const float)
)";
    ASSERT_TRUE(compile(kShader));
    bool result = SeparateCompoundExpressions(*mTranslator, *mASTRoot);
    EXPECT_TRUE(result);
    EXPECT_EQ(kExpected, outputTree());
}

}  // namespace

}  // namespace sh
