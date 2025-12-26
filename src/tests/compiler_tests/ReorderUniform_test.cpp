//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// ReorderUniforms_test.cpp:
//   Tests that shader code is valid after reordering uniforms
//

#include "GLSLANG/ShaderLang.h"
#include "angle_gl.h"
#include "tests/test_utils/compiler_test.h"

using namespace sh;

namespace
{

class ReorderUniformTest : public MatchOutputCodeTest
{
  public:
    ReorderUniformTest() : MatchOutputCodeTest(GL_FRAGMENT_SHADER, SH_ESSL_OUTPUT)
    {
        ShCompileOptions defaultCompileOptions = {};
        defaultCompileOptions.validateAST      = true;
        setDefaultCompileOptions(defaultCompileOptions);
    }
};

// Test that if the uniform struct specifier is referenced by non-uniform variables, the
// sortUniforms() step does not reorder the uniform struct specifier and place it after where it is
// referenced.
TEST_F(ReorderUniformTest, UniformStructSpecifierIsReferencedLater)
{
    const char kShader[] = R"(
precision mediump float;
uniform
struct b{vec2 S;}t;struct{b       x;};void main(){})";

    compile(kShader);
}
}  // namespace
