//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "SizeClipCullDistance.h"

#include "compiler/translator/SymbolTable.h"
#include "compiler/translator/tree_util/IntermTraverse.h"
#include "compiler/translator/tree_util/ReplaceVariable.h"
#include "compiler/translator/util.h"

namespace sh
{
namespace
{
// Detects references to |var| that are not subscripted, queried with .length(), or part of a bare
// declaration.  In those contexts the built-in's pre-declared array size participates in type
// checking (initializers, assignments, function arguments, comparisons, etc.) and the array must
// not be shrunk.
class WholeArrayUseTraverser : public TIntermTraverser
{
  public:
    WholeArrayUseTraverser(const TVariable *var)
        : TIntermTraverser(true, false, false), mVar(var), mFound(false)
    {}

    bool found() const { return mFound; }

    void visitSymbol(TIntermSymbol *node) override
    {
        if (mFound || node->variable().uniqueId() != mVar->uniqueId())
        {
            return;
        }

        TIntermNode *parent = getParentNode();
        if (parent == nullptr || parent->getAsDeclarationNode() != nullptr)
        {
            return;
        }

        if (TIntermBinary *binary = parent->getAsBinaryNode())
        {
            if ((binary->getOp() == EOpIndexDirect || binary->getOp() == EOpIndexIndirect) &&
                binary->getLeft() == node)
            {
                return;
            }
        }

        if (TIntermUnary *unary = parent->getAsUnaryNode())
        {
            if (unary->getOp() == EOpArrayLength)
            {
                return;
            }
        }

        mFound = true;
    }

  private:
    const TVariable *mVar;
    bool mFound;
};
}  // anonymous namespace

bool SizeClipCullDistance(TCompiler *compiler,
                          TIntermBlock *root,
                          const ImmutableString &name,
                          uint8_t *size)
{
    const TVariable *var = static_cast<const TVariable *>(
        compiler->getSymbolTable().findBuiltIn(name, compiler->getShaderVersion()));
    ASSERT(var != nullptr);

    if (*size != var->getType().getOutermostArraySize())
    {
        WholeArrayUseTraverser wholeArrayUse(var);
        root->traverse(&wholeArrayUse);
        if (wholeArrayUse.found())
        {
            *size = static_cast<uint8_t>(var->getType().getOutermostArraySize());
        }
    }

    if (*size != var->getType().getOutermostArraySize())
    {
        TType *resizedType = new TType(var->getType());
        resizedType->setArraySize(0, *size);
        TVariable *resizedVar =
            new TVariable(&compiler->getSymbolTable(), name, resizedType, SymbolType::BuiltIn);
        if (!ReplaceVariable(compiler, root, var, resizedVar))
        {
            return false;
        }
        var = resizedVar;
    }

    TIntermDeclaration *globalDecl = new TIntermDeclaration();
    globalDecl->appendDeclarator(new TIntermSymbol(var));
    root->insertStatement(0, globalDecl);

    return compiler->validateAST(root);
}
}  // namespace sh
