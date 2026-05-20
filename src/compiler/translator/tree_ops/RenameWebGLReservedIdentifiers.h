//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RenameWebGLReservedIdentifiers.h:
//   Rename user-defined symbols and fields named "packed" or "shared" to
//   "_webgl_packed" and "_webgl_shared" in WebGL shaders.
//

#ifndef COMPILER_TRANSLATOR_TREEOPS_RENAMEWEBGLRESERVEDIDENTIFIERS_H_
#define COMPILER_TRANSLATOR_TREEOPS_RENAMEWEBGLRESERVEDIDENTIFIERS_H_

#include "common/angleutils.h"

namespace sh
{
class TCompiler;
class TIntermBlock;
class TSymbolTable;

[[nodiscard]] bool RenameWebGLReservedIdentifiers(TCompiler *compiler,
                                                  TIntermBlock *root,
                                                  TSymbolTable *symbolTable);
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_TREEOPS_RENAMEWEBGLRESERVEDIDENTIFIERS_H_
