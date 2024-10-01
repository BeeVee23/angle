//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Bridge to IR in Rust.  If ANGLE_IR is disabled, all functions are no-op; otherwise it converts
// between AST-based enums and types to IR's types.  Once migration to IR is complete, ANGLE could
// directly use the IR types to avoid most of this sort of conversion.
//

#ifndef COMPILER_TRANSLATOR_IR_SRC_IR_H_
#define COMPILER_TRANSLATOR_IR_SRC_IR_H_

#include <GLSLANG/ShaderVars.h>

#include "common/PackedEnums.h"
#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/Common.h"
#include "compiler/translator/ImmutableString.h"
#include "compiler/translator/ir/src/builder.rs.h"

namespace sh
{
class TField;

namespace ir
{
#ifdef ANGLE_IR
using IR     = rust::Box<ffi::IR>;
using TypeId = ffi::TypeId;

class Builder
{
  public:
    Builder(gl::ShaderType shaderType);
    static IR destroy(Builder &&builder);

    TypeId getBasicTypeId(TBasicType basicType, uint32_t primarySize, uint32_t secondarySize);
    TypeId getStructTypeId(const ImmutableString &name,
                           const TSpan<TField *> &fields,
                           bool isInterfaceBlock);
    TypeId getArrayTypeId(TypeId elementTypeId, const TSpan<unsigned int> &arraySizes);

  private:
    rust::Box<ffi::BuilderWrapper> mBuilder;
};

#else
using IR     = void *;
using TypeId = uint32_t;

class Builder
{
  public:
    Builder(gl::ShaderType shaderType) {}
    static IR destroy(Builder &&builder) { return nullptr; }

    TypeId getBasicTypeId(TBasicType basicType, uint32_t primarySize, uint32_t secondarySize)
    {
        return 0;
    }
    TypeId getStructTypeId(const ImmutableString &name,
                           const TSpan<TField> &fields,
                           bool isInterfaceBlock)
    {
        return 0;
    }
    TypeId getArrayTypeId(TypeId elementTypeId, const TSpan<unsigned int> &arraySizes) { return 0; }
};
#endif
}  // namespace ir
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_IR_SRC_IR_H_
