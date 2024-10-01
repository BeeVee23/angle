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
#include "compiler/translator/ir/src/builder.rs.h"

namespace sh
{
namespace ir
{
#ifdef ANGLE_IR
using Builder = rust::Box<ffi::Builder>;
using IR      = rust::Box<ffi::IR>;

namespace builder
{
Builder create(gl::ShaderType shaderType);
IR destroy(Builder &&builder);
}  // namespace builder
#else

using Builder = void *;
using IR      = void *;

namespace builder
{
Builder create(gl::ShaderType shaderType)
{
    return nullptr;
}
IR destroy(Builder &&builder)
{
    return nullptr;
}
}  // namespace builder
#endif
}  // namespace ir
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_IR_SRC_IR_H_
