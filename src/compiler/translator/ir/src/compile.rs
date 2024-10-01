// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// The compile process, including IR transformations and output generation.

use crate::ir::*;
use crate::*;

#[cxx::bridge(namespace = "sh::ir::ffi")]
mod ffi {
    // TODO(http://anglebug.com/349994211): equivalent enums to the options in ShaderLang.h, eventually all options need to be
    // passed to IR: add them as the translator is converted to IR.

    // TODO(http://anglebug.com/349994211): equivalent to ShBuiltInResources, or at least the parts that the compiler really uses:
    // add as needed.

    struct CompileOptions {
        // Flags controlling the output:

        // Whether this is an ES1 shader.  This is used while the output is AST.  Eventually, an
        // enum equivalent to ShShaderOutput should be used to instead indicate what the _output_
        // version is, not the input.
        is_es1: bool,
        // TODO(http://anglebug.com/349994211): equivalent to ShBuiltInResources
        // TODO(http://anglebug.com/349994211): equivalent to ShCompileOptions flags
    }

    // TODO(http://anglebug.com/349994211): Equivalent to sh::ShaderVariable, to be done after
    // CollectVariables is implemented in the IR.
    struct ShaderVariable {
        todo: i32,
    }

    struct Output {

        // Note: For now, generate always results in an AST. Eventually either text or binary
        // should be returned.
        ast: *mut TIntermBlock,
        // TODO(http://anglebug.com/349994211): Reflection data collected by the IR (equivalent to
        // what CollectVariables produces).
        variables: Vec<ShaderVariable>,
    }

    extern "C++" {
        include!("compiler/translator/ir/src/output/legacy.h");

        #[namespace = "sh"]
        type TCompiler = crate::output::legacy::ffi::TCompiler;

        #[namespace = "sh"]
        type TIntermBlock = crate::output::legacy::ffi::TIntermBlock;

        // Work around an issue similar to http://crbug.com/418073233 where the translator is
        // statically linked to both libGLESv2.so and angle_end2end_tests, and crossing the
        // C++->Rust boundary somehow jumps between the two copies, messing up global variables.
        #[namespace = "angle"]
        type PoolAllocator;

        include!("compiler/translator/ir/src/builder.rs.h");
        type IR = crate::ir::IR;

        include!("compiler/translator/ir/src/pool_alloc.h");
        unsafe fn initialize_global_pool_index();
        unsafe fn free_global_pool_index();
        unsafe fn set_global_pool_allocator(allocator: *mut PoolAllocator);
    }
    extern "Rust" {
        unsafe fn generate_ast(
            mut ir: Box<IR>,
            compiler: *mut TCompiler,
            allocator: *mut PoolAllocator,
            options: &CompileOptions,
        ) -> Output;

        fn initialize_global_pool_index_workaround();
        fn free_global_pool_index_workaround();
    }
}

unsafe fn generate_ast(
    mut ir: Box<IR>,
    compiler: *mut ffi::TCompiler,
    allocator: *mut ffi::PoolAllocator,
    options: &ffi::CompileOptions,
) -> ffi::Output {
    unsafe { ffi::set_global_pool_allocator(allocator) };

    // Passes required before AST can be generated:
    transform::dealias::run(&mut ir);
    transform::astify::run(&mut ir);

    let mut ast_gen = output::legacy::Generator::new(compiler, options.is_es1);
    let mut generator = ast::Generator::new(&ir.meta);
    let ast = generator.generate(&ir.function_entries, &mut ast_gen);

    ffi::Output { ast, variables: vec![] }
}

fn initialize_global_pool_index_workaround() {
    unsafe { ffi::initialize_global_pool_index() };
}
fn free_global_pool_index_workaround() {
    unsafe { ffi::free_global_pool_index() };
}
