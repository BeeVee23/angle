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
        TIntermTyped *typeNode = declarationNode.getSequence()->front()->getAsTyped();

        if (typeNode != nullptr && typeNode->getQualifier() == TQualifier::EvqUniform &&
            typeNode->getBasicType() == EbtFloat &&
            typeNode->getPrecision() < TPrecision::EbpHigh && typeNode->getNominalSize() == 4 &&
            typeNode->getSecondarySize() == 1 && !typeNode->isArray())
        {
            Declaration decl     = ViewDeclaration(declarationNode, 0);
            const TVariable &var = decl.symbol.variable();
            TType *newVarType    = new TType(var.getType());
            newVarType->setBasicType(EbtUInt);
            newVarType->setPrecision(EbpHigh);
            newVarType->setPrimarySize(2);
            newVarType->setSecondarySize(1);
            TVariable *newVar =
                new TVariable(&mSymbolTable, var.name(), newVarType, var.symbolType());
            mPackedVec4UniformVariableMap.insert(std::make_pair(&var, newVar));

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

    PreResult visitSymbolPre(TIntermSymbol &symbolNode) override
    {
        auto it = mPackedVec4UniformVariableMap.find(&symbolNode.variable());
        if (it == mPackedVec4UniformVariableMap.end())
        {
            return {symbolNode, VisitBits::Both};
        }

        // We need to replace the uniform uniformVar with:
        // vec4(unpackHalf2x16(uniformVar.x), unpackHalf2x16(uniformVar.y))
        TIntermSymbol *packedVec4UniformSymbolNodeX = new TIntermSymbol(it->second);
        TIntermSwizzle *packedVec4UniformSwizzleNodeX =
            new TIntermSwizzle(packedVec4UniformSymbolNodeX, {0});
        TIntermSequence packedVec4UniformX;
        packedVec4UniformX.push_back(packedVec4UniformSwizzleNodeX);
        TIntermUnary *unpackVec4UniformUnaryNodeX =
            CreateBuiltInFunctionCallNode("unpackHalf2x16", &packedVec4UniformX, mSymbolTable, 300)
                ->getAsUnaryNode();
        ASSERT(unpackVec4UniformUnaryNodeX != nullptr);

        TIntermSymbol *packedVec4UniformSymbolNodeY = new TIntermSymbol(it->second);
        TIntermSwizzle *packedVec4UniformSwizzleNodeY =
            new TIntermSwizzle(packedVec4UniformSymbolNodeY, {1});
        TIntermSequence packedVec4UniformY;
        packedVec4UniformY.push_back(packedVec4UniformSwizzleNodeY);
        TIntermTyped *unpackVec4UniformUnaryNodeY =
            CreateBuiltInFunctionCallNode("unpackHalf2x16", &packedVec4UniformY, mSymbolTable, 300)
                ->getAsUnaryNode();
        ASSERT(unpackVec4UniformUnaryNodeY != nullptr);

        TIntermSequence *unpackUniformSequence = new TIntermSequence();
        unpackUniformSequence->push_back(unpackVec4UniformUnaryNodeX);
        unpackUniformSequence->push_back(unpackVec4UniformUnaryNodeY);

        TIntermAggregate *constructNode = TIntermAggregate::CreateConstructor(
            TType(EbtFloat, EbpMedium, EvqTemporary, 4, 1), unpackUniformSequence);
        return {constructNode, VisitBits::Neither};
    }

    // old uniform variable to new uniform variable mapping
    angle::HashMap<const TVariable *, TVariable *> mPackedVec4UniformVariableMap;
};

}  // namespace

bool PackLowPrecisionUniform(TCompiler &compiler, TIntermBlock &root)
{
    PackLowPrecisionUniformRebuild packLowPrecisionUniformRebuild(compiler);
    return packLowPrecisionUniformRebuild.rebuildRoot(root);
}
}  // namespace sh
