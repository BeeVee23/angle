//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Bridge to IR operations and code generation in Rust.
//

#ifndef COMPILER_TRANSLATOR_IR_SRC_COMPILE_H_
#define COMPILER_TRANSLATOR_IR_SRC_COMPILE_H_

#include <vector>

namespace sh
{
class TType;
class TVariable;
class TIntermNode;
class TIntermTyped;
class TIntermBlock;
class TCompiler;
struct ShCompileOptions;
struct ShaderVariable;

namespace ir
{
struct Output
{
    TIntermBlock *root = nullptr;
    std::vector<ShaderVariable> TODOvariables;
};

#ifdef ANGLE_IR
// TODO, pass in the Box<IR>
Output GenerateAST(TCompiler *compiler, const ShCompileOptions &options);
#else
Output GenerateAST(TCompiler *compiler, const ShCompileOptions &options)
{
    return {};
}
#endif
}  // namespace ir
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_IR_SRC_COMPILE_H_
