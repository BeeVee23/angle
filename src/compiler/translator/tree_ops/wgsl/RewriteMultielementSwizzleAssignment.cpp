//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RewriteMultielemntSwizzleAssignment: WGSL does not support assignment to multielement swizzles.
// This splits them into mutliple assignments to single-element swizzles.
//

#include "compiler/translator/tree_ops/wgsl/RewriteMultielementSwizzleAssignment.h"
#include "common/log_utils.h"
#include "compiler/translator/IntermNode.h"

#include "compiler/translator/SymbolTable.h"
#include "compiler/translator/tree_util/DriverUniform.h"
#include "compiler/translator/tree_util/IntermNode_util.h"
#include "compiler/translator/tree_util/IntermTraverse.h"

namespace sh
{
namespace
{
// Splits multielement swizzles into single-element swizzles.
class MultielementSwizzleAssignmentTraverser : public TIntermTraverser
{
  public:
    MultielementSwizzleAssignmentTraverser(TCompiler *compiler)
        : TIntermTraverser(true, false, false), mCompiler(compiler)
    {}

    bool visitBinary(Visit visit, TIntermBinary *node) override;

  private:
    TCompiler *mCompiler;
};

bool MultielementSwizzleAssignmentTraverser::visitBinary(Visit visit, TIntermBinary *parentBinNode)
{
    ASSERT(visit == Visit::PreVisit);

    if (!parentBinNode->isAssignment())
    {
        return true;
    }

    TIntermSwizzle *leftSwizzleNode = parentBinNode->getLeft()->getAsSwizzleNode();
    if (!leftSwizzleNode || leftSwizzleNode->getSwizzleOffsets().size() <= 1)
    {
        return true;
    }

    // TODO XXX doesn't work for certain assignments like multiplying by a matrix. Need to swizzle
    // the right side correctly in that case.

    TIntermSequence singleElementSwizzleAssignments;
    for (uint32_t i = 0; i < leftSwizzleNode->getSwizzleOffsets().size(); i++)
    {
        TIntermTyped *swizzleOperandCopy = leftSwizzleNode->getOperand()->deepCopy();
        // TODO XXX could also do multiple iterations.
        MultielementSwizzleAssignmentTraverser subTraverser(mCompiler);
        subTraverser.traverse(swizzleOperandCopy->getAsNode());
        if (!subTraverser.updateTree(mCompiler, swizzleOperandCopy))
        {
            ASSERT(false);
        }  // TODO
        TIntermSwizzle *leftSideNewSwizzle =
            new TIntermSwizzle(swizzleOperandCopy, {leftSwizzleNode->getSwizzleOffsets()[i]});
        // Swizzle doesn't need folding here because it would've already been folded, this just
        // turned it from a multielement into a single element swizzle.

        TIntermTyped *rightSideCopy = parentBinNode->getRight()->deepCopy();
        subTraverser.traverse(rightSideCopy->getAsNode());
        if (!subTraverser.updateTree(mCompiler, rightSideCopy))
        {
            ASSERT(false);
        }  // TODO
        TIntermTyped *newRightSide = rightSideCopy;
        // TODO XXX do something about matrices as well. Look through other combos of operators.
        if (newRightSide->getType().isVector())
        {
            // If the right size is a vector, it needs to be swizzled to select the i-th element.
            newRightSide = new TIntermSwizzle(rightSideCopy, {i});
            // Fold because we might be swizzling a swizzle.
            newRightSide = newRightSide->getAsSwizzleNode()->fold(nullptr);
        }

        // TODO XXX do types need to be fixed up???
        singleElementSwizzleAssignments.emplace_back(
            new TIntermBinary(parentBinNode->getOp(), leftSideNewSwizzle, newRightSide));
    }

    // TODO XXX might not be a parent block, or even a block?
    ASSERT(getParentNode()->getAsBlock());
    mMultiReplacements.emplace_back(getParentNode()->getAsBlock(), parentBinNode,
                                    std::move(singleElementSwizzleAssignments));

    // Already traversed the left and right sides above.
    return false;
}
}  // anonymous namespace

bool RewriteMultielementSwizzleAssignment(TCompiler *compiler, TIntermBlock *root)
{
    MultielementSwizzleAssignmentTraverser traverser(compiler);
    root->traverse(&traverser);
    return traverser.updateTree(compiler, root);
}
}  // namespace sh
