//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/ir/src/ir.h"

namespace sh
{
namespace ir
{
namespace builder
{
Builder create(gl::ShaderType shaderType)
{
    // C++ and Rust enums are identically defined.
    const ffi::ASTShaderType astShaderType = static_cast<ffi::ASTShaderType>(shaderType);
    return ffi::builder_new(astShaderType);
}
IR destroy(Builder &&builder)
{
    return ffi::builder_finish(std::move(builder));
}
}  // namespace builder
}  // namespace ir
}  // namespace sh
