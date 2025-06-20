//
// Created by yuxinhu on 6/18/25.
//

#ifndef PACKNONHIGHPRECISIONUNIFORM_H
#define PACKNONHIGHPRECISIONUNIFORM_H

namespace sh
{

class TCompiler;
class TIntermBlock;
class TSymbolTable;

[[nodiscard]] bool PackMediumpAndLowpUniform(TCompiler *compiler,
                                             TIntermBlock *root,
                                             TSymbolTable *symbolTable);

}  // namespace sh

#endif  // PACKNONHIGHPRECISIONUNIFORM_H
