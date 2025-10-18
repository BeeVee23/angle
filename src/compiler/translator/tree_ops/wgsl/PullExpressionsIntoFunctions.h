//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// PullExpressionsIntoFunctions: TODO XXX
//

#ifndef COMPILER_TRANSLATOR_TREEOPS_WGSL_PULLEXPRESSIONSINTOFUNCTIONS_H_
#define COMPILER_TRANSLATOR_TREEOPS_WGSL_PULLEXPRESSIONSINTOFUNCTIONS_H_

#include "common/angleutils.h"
#include "compiler/translator/Compiler.h"

namespace sh
{
class TCompiler;
class TIntermBlock;
class TSymbolTable;

[[nodiscard]] bool PullExpressionsIntoFunctions(TCompiler *compiler, TIntermBlock *root);
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_TREEOPS_WGSL_PULLEXPRESSIONSINTOFUNCTIONS_H_
