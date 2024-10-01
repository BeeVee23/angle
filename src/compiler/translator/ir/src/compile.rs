// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// The compile process, including IR transformations and output generation.

use crate::ir::*;
use crate::*;

#[cxx::bridge(namespace = "sh::ir::ffi")]
mod ffi {
    // TODO: equivalent enums to the options in ShaderLang.h, eventually all options need to be
    // passed to IR: add them as the translator is converted to IR.

    // TODO: equivalent to ShBuiltInResources, or at least the parts that the compiler really uses:
    // add as needed.

    struct CompileOptions {
        // Flags controlling the output:

        // Whether this is an ES1 shader.  This is used while the output is AST.  Eventually, an
        // enum equivalent to ShShaderOutput should be used to instead indicate what the _output_
        // version is, not the input.
        is_es1: bool,
        // TODO: equivalent to ShBuiltInResources
        // TODO: equivalent to ShCompileOptions flags
    }

    // TODO
    struct ShaderVariable {
        todo: i32,
    }

    struct Output {
        // TODO: For now, generate always results in an AST. Eventually either text or binary
        // should be returned.
        ast: *mut TIntermBlock,
        // TODO: Reflection data collected by the IR (equivalent to what CollectVariables
        // produces).
        todo_variables: Vec<ShaderVariable>,
    }

    extern "C++" {
        include!("compiler/translator/ir/src/output/legacy.h");

        #[namespace = "sh"]
        type TCompiler = crate::output::legacy::ffi::TCompiler;

        #[namespace = "sh"]
        type TIntermBlock = crate::output::legacy::ffi::TIntermBlock;
    }
    extern "Rust" {
        // TODO: doesn't compile, says conflicting type with builder's type.
        type IR;
        // TODO: doesn't compile, alias not supported in extern "Rust".
        //type IR = crate::builder::ffi::IR;

        unsafe fn generate_ast(
            ir: Box<IR>,
            compiler: *mut TCompiler,
            options: &CompileOptions,
        ) -> Output;
    }
}

unsafe fn generate_ast(
    mut ir: Box<IR>,
    compiler: *mut ffi::TCompiler,
    options: &ffi::CompileOptions,
) -> ffi::Output {
    // Passes required before AST can be generated:
    transform::dealias::run(&mut ir);
    transform::astify::run(&mut ir);

    let mut ast_gen = output::legacy::Generator::new(compiler, options.is_es1);
    let mut generator = ast::Generator::new(&ir.meta);
    let ast = generator.generate(&ir.function_entries, &mut ast_gen);

    ffi::Output { ast, todo_variables: vec![] }
}
