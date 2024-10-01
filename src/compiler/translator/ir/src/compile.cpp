//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/ir/src/compile.h"

#include <GLSLANG/ShaderLang.h>
// #include "compiler/translator/Compiler.h"

#ifdef ANGLE_IR
#    include "compiler/translator/ir/src/compile.rs.h"
#endif

namespace sh
{
namespace ir
{
Output GenerateAST(TCompiler *compiler, const ShCompileOptions &options)
{
    ffi::CompileOptions opt;
    opt.TODO_output_version = 100;
    opt.TODO_is_webgl       = false;
    opt.TODO_flags          = false;

    ffi::Output output = ffi::generate_ast(compiler, opt);

    Output out;
    out.root          = output.ast;
    out.TODOvariables = out.TODOvariables;

    return out;
}
}  // namespace ir
}  // namespace sh
