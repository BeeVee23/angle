//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
#include <chrono>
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

        if (typeNode != nullptr && typeNode->getType().getQualifier() == TQualifier::EvqUniform &&
            typeNode->getType().getBasicType() == EbtFloat &&
            typeNode->getPrecision() < TPrecision::EbpHigh && typeNode->getNominalSize() == 4 &&
            typeNode->getSecondarySize() == 1 && !typeNode->isArray())
        {
            Declaration decl     = ViewDeclaration(declarationNode, 0);
            const TVariable &var = decl.symbol.variable();
            const TType varType  = var.getType();
            TType *newVarType    = new TType(varType);
            newVarType->setBasicType(EbtUInt);
            newVarType->setPrecision(EbpHigh);
            newVarType->setPrimarySize(2);
            newVarType->setSecondarySize(1);
            TVariable *newVar =
                new TVariable(&mSymbolTable, var.name(), newVarType, var.symbolType());
            mPackedUniformVariableMap.insert(std::make_pair(&var, newVar));

            // Create a new local variable to store the unpacked result.
            TType *localType = new TType(var.getType());
            localType->setQualifier(EvqTemporary);
            const std::string localUnpackedUniformVarNameStr =
                std::string("unpacked_") + std::string(var.name().data());
            ImmutableString localUnpackedUniformVarName =
                ImmutableString(localUnpackedUniformVarNameStr.c_str());
            TVariable *localVar = new TVariable(&mSymbolTable, localUnpackedUniformVarName,
                                                localType, SymbolType::UserDefined);
            mUnpackedLocalVariableMap.insert(std::make_pair(&var, localVar));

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

    PostResult visitFunctionDefinitionPost(TIntermFunctionDefinition &node) override
    {
        if (!node.getFunction()->isMain())
        {
            return PostResult(node);
        }

        TIntermBlock *body = node.getBody();
        ASSERT(body);

        // Insert the new declarations of temp vars that store the unpacked uniform values
        TIntermSequence localUnpackUniformsDeclarations = TIntermSequence();
        for (auto const &[oldUniformVar, newPackedVar] : mPackedUniformVariableMap)
        {
            // 1. Get the local variable created in visitDeclarationPre.
            auto it = mUnpackedLocalVariableMap.find(oldUniformVar);
            ASSERT(it != mUnpackedLocalVariableMap.end());
            TVariable *localVariable = it->second;

            // 2. Build the initializer expression:
            // vec4 unpack_uniformVar = vec4(unpackHalf2x16(uniformVar.x),
            // unpackHalf2x16(uniformVar.y)) 2a. construct unpackHalf2x16(uniformVar.x)
            TIntermSymbol *packedUniformSymbolNode1 = new TIntermSymbol(newPackedVar);
            TIntermSwizzle *packedUniformSwizzleNode1 =
                new TIntermSwizzle(packedUniformSymbolNode1, {0});
            TIntermSequence args1;
            args1.push_back(packedUniformSwizzleNode1);
            TIntermUnary *unpackUniformUnaryNode1 =
                CreateBuiltInFunctionCallNode("unpackHalf2x16", &args1, mSymbolTable, 300)
                    ->getAsUnaryNode();
            ASSERT(unpackUniformUnaryNode1 != nullptr);

            // 2b. construct unpackHalf2x16(uniformVar.y)
            TIntermSymbol *packedUniformSymbolNode2 = new TIntermSymbol(newPackedVar);
            TIntermSwizzle *packedUniformSwizzleNode2 =
                new TIntermSwizzle(packedUniformSymbolNode2, {1});
            TIntermSequence args2;
            args2.push_back(packedUniformSwizzleNode2);
            TIntermTyped *unpackUniformUnaryNode2 =
                CreateBuiltInFunctionCallNode("unpackHalf2x16", &args2, mSymbolTable, 300)
                    ->getAsUnaryNode();
            ASSERT(unpackUniformUnaryNode2 != nullptr);

            // 2c. construct vec4(unpackHalf2x16(uniformVar.x), unpackHalf2x16(uniformVar.y))
            TIntermSequence *unpackUniformSequence = new TIntermSequence();
            unpackUniformSequence->push_back(unpackUniformUnaryNode1);
            unpackUniformSequence->push_back(unpackUniformUnaryNode2);
            TIntermAggregate *constructNode = TIntermAggregate::CreateConstructor(
                localVariable->getType(), unpackUniformSequence);

            // 2d.construct declaration node for the local variable unpack_uniformVar
            TIntermDeclaration *localUnpackUniformDeclarationNode = new TIntermDeclaration();
            TIntermSymbol *localSymbol = new TIntermSymbol(localVariable);
            TIntermBinary *initializationNode =
                new TIntermBinary(TOperator::EOpInitialize, localSymbol, constructNode);
            localUnpackUniformDeclarationNode->appendDeclarator(initializationNode);

            localUnpackUniformsDeclarations.push_back(localUnpackUniformDeclarationNode);
        }
        body->insertChildNodes(0, localUnpackUniformsDeclarations);
        return PostResult(node);
    }

    PreResult visitSymbolPre(TIntermSymbol &symbolNode) override
    {
        auto it = mUnpackedLocalVariableMap.find(&symbolNode.variable());
        if (it == mUnpackedLocalVariableMap.end())
        {
            return {symbolNode, VisitBits::Both};
        }

        // We need to replace the uniform uniformVar with unpack_uniformVar
        TVariable *localVariable       = it->second;
        TIntermSymbol *localSymbolNode = new TIntermSymbol(localVariable);
        return {localSymbolNode, VisitBits::Neither};
    }

    // old uniform variable to new uniform variable mapping
    angle::HashMap<const TVariable *, TVariable *> mPackedUniformVariableMap;
    angle::HashMap<const TVariable *, TVariable *> mUnpackedLocalVariableMap;
};

}  // namespace

bool PackLowPrecisionUniform(TCompiler &compiler, TIntermBlock &root)
{
    PackLowPrecisionUniformRebuild packLowPrecisionUniformRebuild(compiler);
    return packLowPrecisionUniformRebuild.rebuildRoot(root);
}
}  // namespace sh
