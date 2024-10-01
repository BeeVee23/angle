// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Output legacy AST from the IR.  This generator will no longer be needed once the translator is
// entirely converted to IR.
//
// TODO: AST has lots of restrictions for what can be a constant, maybe tweak astify further with a
// flag to more aggressively turn constants into variables. Arrays, and large structs/matrices
// should be constants, but TBH just make anything that is not a scalar/vector constant a variable.
// Maybe astify doesn't need to be modified either, just declare constants as global variables
// right here.

use crate::ir::*;
use crate::*;

#[cxx::bridge(namespace = "sh::ir::ffi")]
mod ffi {
    unsafe extern "C++" {
        include!("src/compiler/translator/ir/src/builder.rs.h");
        include!("compiler/translator/ir/src/output/ir_to_legacy.h");

        // Forward the legacy AST types from builder since it already defines the same types.
        type ASTPrecision = crate::ir::builder::ffi::ASTPrecision;
        type ASTBasicType = crate::ir::builder::ffi::ASTBasicType;
        type ASTQualifier = crate::ir::builder::ffi::ASTQualifier;
        type ASTLayoutImageInternalFormat = crate::ir::builder::ffi::ASTLayoutImageInternalFormat;
        type ASTLayoutMatrixPacking = crate::ir::builder::ffi::ASTLayoutMatrixPacking;
        type ASTLayoutBlockStorage = crate::ir::builder::ffi::ASTLayoutBlockStorage;
        type ASTLayoutDepth = crate::ir::builder::ffi::ASTLayoutDepth;
        type ASTYuvCscStandardEXT = crate::ir::builder::ffi::ASTYuvCscStandardEXT;
        type ASTLayoutPrimitiveType = crate::ir::builder::ffi::ASTLayoutPrimitiveType;
        type ASTLayoutTessEvaluationType = crate::ir::builder::ffi::ASTLayoutTessEvaluationType;
        type ASTShaderType = crate::ir::builder::ffi::ASTShaderType;
        type ASTLayoutQualifier = crate::ir::builder::ffi::ASTLayoutQualifier;
        type ASTMemoryQualifier = crate::ir::builder::ffi::ASTMemoryQualifier;
        type ASTType = crate::ir::builder::ffi::ASTType;
        type ASTField = crate::ir::builder::ffi::ASTField;
        type ASTStruct<'a> = crate::ir::builder::ffi::ASTStruct<'a>;

        #[namespace = "sh"]
        type TType;
        #[namespace = "sh"]
        type TVariable;
        #[namespace = "sh"]
        type TIntermNode;
        #[namespace = "sh"]
        type TIntermTyped;
        #[namespace = "sh"]
        type TIntermBlock;

        // TODO: add the functions for IR to call
        fn test(t: ASTPrecision) -> *mut TType;
    }
}

pub struct Generator {
    // The IR types are mapped to a base TType; which are augmented with layout qualifiers etc when
    // variables / functions are declared.
    types: HashMap<TypeId, *mut CPPType>,
    // Small constants are stored in TIntermConstantUnion
    constants: HashMap<ConstantId, *mut ffi::CPPIntermTyped>,
    // Larger constants are stored in a global variable (TVariable)
    constant_variables: HashMap<ConstantId, *mut ffi::CPPVariable>,
    variables: HashMap<VariableId, *mut ffi::CPPVariable>,
    functions: HashMap<FunctionId, *mut ffi::CPPFunction>,

    // Global nodes like layout(early_fragment_tests).
    preamble: Vec<*mut CPPIntermNode>,
    // Struct type declarations
    type_declarations: Vec<*mut CPPIntermNode>,
    // List of global variables
    global_variables: Vec<*mut CPPVariable>,
    // The functions (TIntermFunctionDeclaration) in call DAG order
    function_declarations: Vec<*mut CPPIntermNode>,

    // Every register is a typed value, mapped to a TIntermTyped.  Later when the register is used,
    // the corresponding node is used as child of a new node.  The first use of the node can
    // directly use the pointer, but consecutive uses need to deepCopy() the node.  Unconditional
    // deepCopy() is simpler, but can lead to lots of unnecessary copies.  `needs_deep_copy` tracks
    // this.
    expressions: HashMap<RegisterId, *mut CPPIntermTyped>,
    needs_deep_copy: HashSet<RegisterId>,
}

// TODO: Add the generator, needs to make ffi::foo calls.  Gather everything in *mut ffi::TType,
// *mut ffi::TIntermNode etc.
