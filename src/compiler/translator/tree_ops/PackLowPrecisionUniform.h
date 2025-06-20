//
// Created by yuxinhu on 6/24/25.
//

#ifndef PACKLOWPRECISIONUNIFORM_H
#define PACKLOWPRECISIONUNIFORM_H

namespace sh
{
class TCompiler;
class TIntermBlock;

[[nodiscard]] bool PackLowPrecisionUniform(TCompiler &compiler, TIntermBlock &root);
}  // namespace sh
#endif  // PACKLOWPRECISIONUNIFORM_H
