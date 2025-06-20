//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
#include "common/hash_containers.h"
#include "compiler/translator/IntermRebuild.h"
#include "compiler/translator/Symbol.h"
#include "compiler/translator/Types.h"
#include "compiler/translator/tree_ops/SeparateDeclarations.h"
#include "compiler/translator/util.h"
namespace sh
{
namespace
{
class PackLowPrecisionUniformRebuild final : private TIntermRebuild
{
  public:
    PackLowPrecisionUniformRebuild(TCompiler &compiler) : TIntermRebuild(compiler, true, true) {}
    using TIntermRebuild::rebuildRoot;

  private:
    PreResult visitDeclarationPre(TIntermDeclaration &declarationNode) override
    {
        INFO() << "Yuxin Debug visitDeclarationPre";
        TIntermTyped *typeNode = declarationNode.getSequence()->front()->getAsTyped();
        if (typeNode != nullptr && typeNode->getType().getQualifier() == TQualifier::EvqUniform &&
            typeNode->getPrecision() < TPrecision::EbpHigh && typeNode->getNominalSize() == 4 &&
            typeNode->getSecondarySize() == 1)
        {
            Declaration decl     = ViewDeclaration(declarationNode, 0);
            const TVariable &var = decl.symbol.variable();
            const TType &varType = var.getType();
            TVariable *newVar =
                new TVariable(&mSymbolTable, var.name(), &varType, var.symbolType());
            mPackedUniformVariableMap.insert(std::make_pair(&var, newVar));
        }
        return {declarationNode, VisitBits::Both};
    }

    PostResult visitDeclarationPost(TIntermDeclaration &declartionNode) override
    {
        INFO() << "Yuxin Debug visitDeclarationPost";
        return declartionNode;
    }

    PreResult visitSymbolPre(TIntermSymbol &symbolNode) override
    {
        INFO() << "Yuxin Debug visitSymbolPre";
        // INFO() << "symbolNode name: " << symbolNode.getName() << " variable: " <<
        // &(symbolNode.variable());
        auto it = mPackedUniformVariableMap.find(&symbolNode.variable());
        if (it == mPackedUniformVariableMap.end())
        {
            return symbolNode;
        }
        return *new TIntermSymbol(it->second);
    }

    PostResult visitSymbolPost(TIntermSymbol &symbolNode) override
    {
        INFO() << "Yuxin Debug visitSymbolPost";
        return symbolNode;
    }

    // old uniform variable to new uniform variable mapping
    angle::HashMap<const TVariable *, TVariable *> mPackedUniformVariableMap;
};

}  // namespace

bool PackLowPrecisionUniform(TCompiler &compiler, TIntermBlock &root)
{
    PackLowPrecisionUniformRebuild packLowPrecisionUniformRebuild(compiler);
    return packLowPrecisionUniformRebuild.rebuildRoot(root);
}
}  // namespace sh
