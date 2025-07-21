//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// WrapCallsInTernary.h: Rewrite function calls as such to avoid driver bugs

#include "compiler/translator/tree_ops/glsl/RewriteRepeatedAssignToSwizzled.h"

#include "compiler/translator/Compiler.h"
#include "compiler/translator/IntermRebuild.h"
#include "compiler/translator/StaticType.h"
#include "compiler/translator/tree_util/IntermNode_util.h"
#include "compiler/translator/util.h"

namespace sh
{

namespace
{

constexpr const ImmutableString kTrueUniform("trueUniform");

class Rewriter : public TIntermRebuild
{
  public:
    Rewriter(TCompiler &compiler, const TVariable *trueUniform, const TFunction *voidFunction)
        : TIntermRebuild(compiler, false, true),
          mTrueUniform(trueUniform),
          mVoidFunction(voidFunction)
    {}

    PostResult visitAggregatePost(TIntermAggregate &node) override
    {
        if (node.getOp() != EOpCallFunctionInAST)
        {
            return node;
        }

        TIntermSequence trueUniform = {new TIntermSymbol(mTrueUniform)};
        TIntermTyped *trueCondition = TIntermAggregate::CreateConstructor(
            *StaticType::GetBasic<EbtBool, EbpUndefined>(), &trueUniform);

        TIntermSequence noArgs;
        TIntermTyped *falseValue =
            node.getType().getBasicType() == EbtVoid
                ? TIntermAggregate::CreateFunctionCall(*mVoidFunction, &noArgs)
                : CreateZeroNode(node.getType());

        return new TIntermTernary(trueCondition, &node, falseValue);
    }

  private:
    const TVariable *mTrueUniform;
    const TFunction *mVoidFunction;
};

}  // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

bool WrapCallsInTernary(TCompiler *compiler, TIntermBlock *root)
{
    // Add a uniform variable that must be set to true.
    const TType *intType         = StaticType::GetQualified<EbtInt, EbpLow, EvqUniform>();
    const TVariable *trueUniform = new TVariable(&compiler->getSymbolTable(), kTrueUniform, intType,
                                                 SymbolType::AngleInternal);
    DeclareGlobalVariable(root, trueUniform);

    // Add an empty void function.
    TFunction *voidFunction =
        new TFunction(&compiler->getSymbolTable(), kEmptyImmutableString, SymbolType::AngleInternal,
                      StaticType::GetBasic<EbtVoid, EbpUndefined>(), true);
    TIntermFunctionDefinition *functionDef =
        CreateInternalFunctionDefinitionNode(*voidFunction, new TIntermBlock);
    root->insertStatement(0, functionDef);

    Rewriter rewriter(*compiler, trueUniform, voidFunction);
    if (!rewriter.rebuildRoot(*root))
    {
        return false;
    }
    return true;
}

}  // namespace sh
