//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/ir/src/compile.h"

#include "compiler/translator/Compiler.h"
#include "compiler/translator/PoolAlloc.h"

namespace sh
{
namespace ir
{
Output GenerateAST(IR ir, TCompiler *compiler, const ShCompileOptions &options)
{
    ffi::CompileOptions opt;
    opt.is_es1 = compiler->getShaderVersion() == 100;

    ffi::Output output = ffi::generate_ast(std::move(ir), compiler, GetGlobalPoolAllocator(), opt);

    Output out;
    out.root          = output.ast;
    out.TODOvariables = {};

    return out;
}
}  // namespace ir
}  // namespace sh
