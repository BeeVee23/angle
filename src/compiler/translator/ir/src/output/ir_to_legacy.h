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

namespace sh {
class TType;
class TVariable;
class TIntermNode;
class TIntermTyped;
class TIntermBlock;

namespace ir {
namespace ffi {
enum class ASTPrecision : ::std::uint32_t;

TType *test(::sh::ir::ffi::ASTPrecision);
}
}
}

#endif  // COMPILER_TRANSLATOR_IR_SRC_IR_TO_LEGACY_H_
