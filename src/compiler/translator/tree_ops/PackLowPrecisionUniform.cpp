//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
#include "compiler/translator/IntermRebuild.h"
#include "compiler/translator/tree_ops/SeparateDeclarations.h"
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
    PreResult visitDeclarationPre(TIntermDeclaration &declartionNode) override
    {
        INFO() << "Yuxin Debug visitDeclarationPre";
        return {declartionNode, VisitBits::Both};
    }

    PostResult visitDeclarationPost(TIntermDeclaration &declartionNode) override
    {
        INFO() << "Yuxin Debug visitDeclarationPost";
        return declartionNode;
    }

    PreResult visitSymbolPre(TIntermSymbol &symbolNode) override
    {
        INFO() << "Yuxin Debug visitSymbolPre";
        return {symbolNode, VisitBits::Both};
    }

    PostResult visitSymbolPost(TIntermSymbol &symbolNode) override
    {
        INFO() << "Yuxin Debug visitSymbolPost";
        return symbolNode;
    }
};

}  // namespace

bool PackLowPrecisionUniform(TCompiler &compiler, TIntermBlock &root)
{
    PackLowPrecisionUniformRebuild packLowPrecisionUniformRebuild(compiler);
    return packLowPrecisionUniformRebuild.rebuildRoot(root);
}
}  // namespace sh
