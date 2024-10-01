// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// The compile process, including IR transformations and output generation.

#[cxx::bridge(namespace = "sh::ir::ffi")]
mod ffi {
    // TODO: Compile options
    struct CompileOptions {
        // Flags controlling the output
        TODO_output_version: u32, // TODO: only valid for GLSL?
        TODO_is_webgl: bool, // TODO: needed?

        // TODO: ShBuiltInResources stuff, if any is needed (like clip/cull array count?)

        // ShCompileOptions flags
        TODO_flags: bool,
    }

    struct ShaderVariable {
        TODO: i32,
    }

    struct Output {
        // TODO: For now, generate always results in an AST. Eventually either text or binary
        // should be returned.
        ast: *mut TIntermBlock,
        // TODO: Reflection data collected by the IR (equivalent to what CollectVariables
        // produces).
        TODOvariables: Vec<ShaderVariable>,
    }

    extern "C++" {
        include!("compiler/translator/ir/src/output/legacy.h");

        #[namespace = "sh"]
        type TCompiler;

        #[namespace = "sh"]
        type TIntermBlock;
    }
    extern "Rust" {
        unsafe fn generate_ast(compiler: *mut TCompiler, options: &CompileOptions) -> Output;
    }
}

unsafe fn generate_ast(_compiler: *mut ffi::TCompiler, _options: &ffi::CompileOptions) -> ffi::Output {
    // TODO: need to pass the IR to this function!
    // TODO: should ffi be moved to another file? compile.rs maybe? This file is just the IR
    // definition itself.
    ffi::Output {
        #[allow(invalid_value)]
        ast: unsafe { std::mem::MaybeUninit::uninit().assume_init() },
        TODOvariables: vec![],
    }
}
