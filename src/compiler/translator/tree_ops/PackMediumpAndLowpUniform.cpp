//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// MonomorphizeUnsupportedFunctions: Monomorphize functions that are called with
// parameters that are incompatible with both Vulkan GLSL and Metal.
//

#include "compiler/translator/tree_ops/PackMediumpAndLowpUniform.h"
#include "compiler/translator/Compiler.h"
#include "compiler/translator/SymbolTable.h"
#include "compiler/translator/tree_util/IntermTraverse.h"

namespace sh
{

namespace
{
class PackMediumpAndLowpUniformTraverser : public TIntermTraverser
{
  public:
    PackMediumpAndLowpUniformTraverser(TSymbolTable *symbolTable);

  protected:
    void visitSymbol(TIntermSymbol *node) override;
};

PackMediumpAndLowpUniformTraverser::PackMediumpAndLowpUniformTraverser(TSymbolTable *symbolTable)
    : TIntermTraverser(true, false, false, symbolTable)
{}

void PackMediumpAndLowpUniformTraverser::visitSymbol(TIntermSymbol *node)
{
    const TType type = node->getType();
    if (type.getQualifier() == sh::TQualifier::EvqUniform &&
        type.getPrecision() < sh::TPrecision::EbpHigh &&
        type.getBasicType() == sh::TBasicType::EbtFloat && type.getNominalSize() == 4 &&
        type.getSecondarySize() == 1)
    {
        INFO() << "Yuxin Debug " << node->getName().data();
        INFO() << "If it is declaration, replace it with uvec2";
        INFO() << "If it is inside main function, replace it with vec4(unpackHalf2x16(uniform.x), "
                  "unpackHalf2x16(uniform.y))";
    }
}
}  // namespace

bool PackMediumpAndLowpUniform(TCompiler *compiler, TIntermBlock *root, TSymbolTable *symbolTable)
{
    PackMediumpAndLowpUniformTraverser traverser(symbolTable);
    root->traverse(&traverser);
    return compiler->validateAST(root);
}
}  // namespace sh
