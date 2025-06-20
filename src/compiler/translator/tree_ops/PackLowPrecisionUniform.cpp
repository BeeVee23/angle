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
#include "compiler/translator/tree_util/IntermNode_util.h"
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
            TType *newVarType = new TType(EbtUInt, TPrecision::EbpHigh, varType.getQualifier(), 2,
                                          1, varType.getArraySizes(), varType.getMangledName());
            TVariable *newVar =
                new TVariable(&mSymbolTable, var.name(), newVarType, var.symbolType());
            mPackedUniformVariableMap.insert(std::make_pair(&var, newVar));

            // Replace the children node with new symbol node of newVarType
            TIntermSequence newChildren;
            TIntermSymbol *packedUniformSymbolNode = new TIntermSymbol(newVar);
            newChildren.push_back(packedUniformSymbolNode);
            auto *const children = declarationNode.getSequence();
            *children            = std::move(newChildren);
            return {declarationNode, VisitBits::Neither};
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
            return {symbolNode, VisitBits::Both};
        }

        // We need to replace the uniform uniformVar with:
        // vec4(unpackHalf2x16(uniformVar.x), unpackHalf2x16(uniformVar.y))
        TIntermSymbol *packedUniformSymbolNode1 = new TIntermSymbol(it->second);
        TIntermSwizzle *packedUniformSwizzleNode1 =
            new TIntermSwizzle(packedUniformSymbolNode1, {0});
        TIntermSequence args1;
        args1.push_back(packedUniformSwizzleNode1);
        TIntermUnary *unpackUniformUnaryNode1 =
            CreateBuiltInFunctionCallNode("unpackHalf2x16", &args1, mSymbolTable, 300)
                ->getAsUnaryNode();
        ASSERT(unpackUniformUnaryNode1 != nullptr);

        TIntermSymbol *packedUniformSymbolNode2 = new TIntermSymbol(it->second);
        TIntermSwizzle *packedUniformSwizzleNode2 =
            new TIntermSwizzle(packedUniformSymbolNode2, {1});
        TIntermSequence args2;
        args2.push_back(packedUniformSwizzleNode2);
        TIntermTyped *unpackUniformUnaryNode2 =
            CreateBuiltInFunctionCallNode("unpackHalf2x16", &args2, mSymbolTable, 300)
                ->getAsUnaryNode();
        ASSERT(unpackUniformUnaryNode2 != nullptr);

        TIntermSequence *unpackUniformSequence = new TIntermSequence();
        unpackUniformSequence->push_back(unpackUniformUnaryNode1);
        unpackUniformSequence->push_back(unpackUniformUnaryNode2);

        TIntermAggregate *constructNode = TIntermAggregate::CreateConstructor(
            TType(EbtFloat, EbpMedium, EvqTemporary, 4, 1), unpackUniformSequence);
        return {constructNode, VisitBits::Neither};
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
