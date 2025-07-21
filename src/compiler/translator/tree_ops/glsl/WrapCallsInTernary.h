//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// WrapCallsInTernary.h: Rewrite function calls as such to avoid driver bugs:
//
//     f_non_void() -> true_uniform ? f_non_void() : 0; // 0 of the right type
//     f_void() -> true_uniform ? f_void() : v();

#ifndef COMPILER_TRANSLATOR_TREEOPS_GLSL_WRAPCALLSINTERNARY_H_
#define COMPILER_TRANSLATOR_TREEOPS_GLSL_WRAPCALLSINTERNARY_H_

#include "common/angleutils.h"
#include "common/debug.h"

namespace sh
{

class TCompiler;
class TIntermBlock;

#ifdef ANGLE_ENABLE_GLSL
[[nodiscard]] bool WrapCallsInTernary(TCompiler *compiler, TIntermBlock *root);
#else
[[nodiscard]] ANGLE_INLINE bool WrapCallsInTernary(TCompiler *compiler, TIntermBlock *root)
{
    UNREACHABLE();
    return false;
}
#endif

}  // namespace sh

#endif  // COMPILER_TRANSLATOR_TREEOPS_GLSL_WRAPCALLSINTERNARY_H_
