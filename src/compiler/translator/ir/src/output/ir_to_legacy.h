//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Bridge from IR in Rust.  Forward declares callbacks from IR to generate a legacy AST.
//

#ifndef COMPILER_TRANSLATOR_IR_SRC_IR_TO_LEGACY_H_
#define COMPILER_TRANSLATOR_IR_SRC_IR_TO_LEGACY_H_

#include <cstdint>

// There are complex dependencies that can be mostly solved by forward declaring the ffi types,
// except rust::Slice that needs to actually be included.  builder.rs.h includes this type and is
// outside this complex depdendency, so that's used here.
//
// However, this file is included from both gen/src/.../output/legacy.rs.cc and
// src/.../output/ir_to_legacy.cpp, with one file needing a src/ prefix in the include path and the
// other not.  This can be solved by adding `-Ibuild/output/gen`, but this #if hack is used instead
// to avoid adding that include path to many cpp files.
#if ANGLE_IR_TO_LEGACY_CPP
#    include "compiler/translator/ir/src/builder.rs.h"
#else
#    include "src/compiler/translator/ir/src/builder.rs.h"
#endif

namespace sh
{
class TCompiler;
class TType;
class TFunction;
class TVariable;
class TIntermNode;
class TIntermTyped;
class TIntermBlock;

namespace ir
{
namespace ffi
{
struct SymbolName;
struct ASTFieldInfo;

TType *make_basic_type(ASTBasicType basicType);
TType *make_vector_type(const TType *scalarType, uint32_t count);
TType *make_matrix_type(const TType *vectorType, uint32_t count);
TType *make_array_type(const TType *elementType, uint32_t count);
TType *make_unsized_array_type(const TType *elementType);
TType *make_struct_type(TCompiler *compiler,
                        const SymbolName &name,
                        rust::Slice<const ASTFieldInfo> fields,
                        bool isInterfaceBlock);
TIntermNode *declare_struct(TCompiler *compiler, const TType *structType);

TIntermTyped *make_float_constant(float f);
TIntermTyped *make_int_constant(int32_t i);
TIntermTyped *make_uint_constant(uint32_t u);
TIntermTyped *make_bool_constant(bool b);
TIntermTyped *make_yuv_csc_constant(ASTYuvCscStandardEXT yuvCsc);
TIntermTyped *make_composite_constant(rust::Slice<TIntermTyped *const> elements,
                                      const TType *constantType);
TIntermTyped *make_constant_variable(TCompiler *compiler, const TType *constantType);

TIntermTyped *make_variable(TCompiler *compiler,
                            const SymbolName &name,
                            const TType *baseType,
                            const ASTType &astType);
TIntermNode *declare_variable(TIntermTyped *variable);
TIntermNode *declare_variable_with_initializer(TIntermTyped *variable, TIntermTyped *value);

TFunction *make_function(TCompiler *compiler,
                         const SymbolName &name,
                         const TType *returnType,
                         const ASTType &returnAstType,
                         rust::Slice<TIntermTyped *const> params,
                         rust::Slice<const ffi::ASTQualifier> paramDirections);
TIntermNode *declare_function(const TFunction *function, TIntermBlock *body);

TIntermBlock *make_interm_block();
void append_instructions_to_block(TIntermBlock *block, rust::Slice<TIntermNode *const> nodes);
void append_blocks_to_block(TIntermBlock *block, rust::Slice<TIntermBlock *const> blocksToAppend);
}  // namespace ffi
}  // namespace ir
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_IR_SRC_IR_TO_LEGACY_H_
