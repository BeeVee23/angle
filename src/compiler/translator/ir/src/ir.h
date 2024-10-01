//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Bridge to IR in Rust.  If ANGLE_IR is disabled, all functions are no-op; otherwise it converts
// between AST-based enums and types to IR's types.  Once migration to IR is complete, ANGLE could
// directly use the IR types to avoid most of this sort of conversion.
//

#ifndef COMPILER_TRANSLATOR_IR_SRC_IR_H_
#define COMPILER_TRANSLATOR_IR_SRC_IR_H_

#include <GLSLANG/ShaderVars.h>

#include "common/PackedEnums.h"
#include "common/span.h"
#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/Common.h"
#include "compiler/translator/ImmutableString.h"

#ifdef ANGLE_IR
#    include "compiler/translator/ir/src/builder.rs.h"
#endif

namespace sh
{
class TField;
class TType;
class TConstantUnion;

namespace ir
{
#ifdef ANGLE_IR
using IR         = rust::Box<ffi::IR>;
using TypeId     = ffi::TypeId;
using ConstantId = ffi::ConstantId;
using VariableId = ffi::VariableId;
using FunctionId = ffi::FunctionId;

class Builder
{
  public:
    Builder(gl::ShaderType shaderType);
    static IR destroy(Builder &&builder);

    TypeId getBasicTypeId(TBasicType basicType, uint32_t primarySize, uint32_t secondarySize);
    TypeId getStructTypeId(const ImmutableString &name,
                           const angle::Span<TField *> &fields,
                           bool isInterfaceBlock);
    TypeId getArrayTypeId(TypeId elementTypeId, const angle::Span<unsigned int> &arraySizes);

    // TODO: probably unnecessary
    ConstantId getConstant(const TConstantUnion *constant);
    ConstantId getConstantComposite(TypeId typeId, const angle::Span<ConstantId> &components);

    void setEarlyFragmentTests(bool value);
    void setAdvancedBlendEquations(uint32_t value);
    void setTcsVertices(uint32_t value);
    void setTesPrimitive(TLayoutTessEvaluationType value);
    void setTesVertexSpacing(TLayoutTessEvaluationType value);
    void setTesOrdering(TLayoutTessEvaluationType value);
    void setTesPointMode(TLayoutTessEvaluationType value);
    void setGsPrimitiveIn(TLayoutPrimitiveType value);
    void setGsPrimitiveOut(TLayoutPrimitiveType value);
    void setGsInvocations(uint32_t value);
    void setGsMaxVertices(uint32_t value);

    VariableId declareInterfaceVariable(const ImmutableString &name,
                                        TypeId typeId,
                                        const TType &type);
    VariableId declareTempVariable(const ImmutableString &name, TypeId typeId, const TType &type);
    FunctionId newFunction(const ImmutableString &name,
                           TypeId returnTypeId,
                           const TType &returnType);
    void beginFunction(FunctionId id,
                       const angle::Span<VariableId> &params,
                       const angle::Span<TQualifier> &paramDirections);
    VariableId declareFunctionParam(const ImmutableString &name, TypeId typeId, const TType &type);
    void endFunction();
    void store();
    void initialize(VariableId id);
    void beginIfTrueBlock();
    void endIfTrueBlock();
    void beginIfFalseBlock();
    void endIfFalseBlock();
    void endIf();
    void beginTernaryTrueExpression();
    void endTernaryTrueExpression();
    void beginTernaryFalseExpression();
    void endTernaryFalseExpression();
    void endTernary();
    void beginShortCircuitOr();
    void endShortCircuitOr();
    void beginShortCircuitAnd();
    void endShortCircuitAnd();
    void beginLoopCondition();
    void endLoopCondition();
    void endLoopContinue();
    void endLoop();
    void beginDoLoop();
    void beginDoLoopCondition();
    void endDoLoop();
    void beginSwitch();
    void beginCase();
    void beginDefault();
    void endCase();
    void endSwitch();
    void branchDiscard();
    void branchReturn();
    void branchReturnValue();
    void branchBreak();
    void branchContinue();
    void branchPassthrough();
    void endStatementWithValue();
    void pushConstantFloat(float value);
    void pushConstantInt(int32_t value);
    void pushConstantUint(uint32_t value);
    void pushConstantBool(bool value);
    void pushConstantYuvCscStandard(TYuvCscStandardEXT value);
    void pushVariable(VariableId id);
    void callFunction(FunctionId id);
    void vectorComponent(uint32_t component);
    void vectorComponentMulti(const angle::Span<uint32_t> &components);
    void index();
    void structField(uint32_t fieldIndex);
    void construct(TypeId typeId, size_t argCount);
    void onGlClipDistanceSized(VariableId id, uint32_t length);
    void onGlCullDistanceSized(VariableId id, uint32_t length);
    void arrayLength();
    void negate();
    void add();
    void addAssign();
    void sub();
    void subAssign();
    void mul();
    void mulAssign();
    void vectorTimesScalar();
    void vectorTimesScalarAssign();
    void matrixTimesScalar();
    void matrixTimesScalarAssign();
    void vectorTimesMatrix();
    void vectorTimesMatrixAssign();
    void matrixTimesVector();
    void matrixTimesMatrix();
    void matrixTimesMatrixAssign();
    void div();
    void divAssign();
    void imod();
    void imodAssign();
    void logicalNot();
    void logicalXor();
    void equal();
    void notEqual();
    void lessThan();
    void greaterThan();
    void lessThanEqual();
    void greaterThanEqual();
    void bitwiseNot();
    void bitShiftLeft();
    void bitShiftLeftAssign();
    void bitShiftRight();
    void bitShiftRightAssign();
    void bitwiseOr();
    void bitwiseOrAssign();
    void bitwiseXor();
    void bitwiseXorAssign();
    void bitwiseAnd();
    void bitwiseAndAssign();

  private:
    rust::Box<ffi::BuilderWrapper> mBuilder;
};

#else
using IR         = void *;
using TypeId     = uint8_t;
using ConstantId = uint8_t;
using VariableId = uint8_t;
using FunctionId = uint8_t;

class Builder
{
  public:
    Builder(gl::ShaderType shaderType) {}
    static IR destroy(Builder &&builder) { return nullptr; }

    TypeId getBasicTypeId(TBasicType basicType, uint32_t primarySize, uint32_t secondarySize)
    {
        return 0;
    }
    TypeId getStructTypeId(const ImmutableString &name,
                           const angle::Span<TField> &fields,
                           bool isInterfaceBlock)
    {
        return 0;
    }
    TypeId getArrayTypeId(TypeId elementTypeId, const angle::Span<unsigned int> &arraySizes)
    {
        return 0;
    }

    ConstantId getConstant(const TConstantUnion *constant) { return 0; }
    ConstantId getConstantComposite(TypeId typeId, const angle::Span<ConstantId> &components)
    {
        return 0;
    }

    void setEarlyFragmentTests(bool value) {}
    void setAdvancedBlendEquations(uint32_t value) {}
    void setTcsVertices(uint32_t value) {}
    void setTesPrimitive(TLayoutTessEvaluationType value) {}
    void setTesVertexSpacing(TLayoutTessEvaluationType value) {}
    void setTesOrdering(TLayoutTessEvaluationType value) {}
    void setTesPointMode(TLayoutTessEvaluationType value) {}
    void setGsPrimitiveIn(TLayoutPrimitiveType value) {}
    void setGsPrimitiveOut(TLayoutPrimitiveType value) {}
    void setGsInvocations(uint32_t value) {}
    void setGsMaxVertices(uint32_t value) {}

    VariableId declareInterfaceVariable(const ImmutableString &name,
                                        TypeId typeId,
                                        const TType &type)
    {
        return 0;
    }
    VariableId declareTempVariable(const ImmutableString &name, TypeId typeId, const TType &type)
    {
        return 0;
    }
    FunctionId newFunction(const ImmutableString &name,
                           TypeId returnTypeId,
                           const TType &returnType)
    {
        return 0;
    }
    void beginFunction(FunctionId id,
                       const angle::Span<VariableId> &params,
                       const angle::Span<TQualifier> &paramDirections)
    {}
    VariableId declareFunctionParam(const ImmutableString &name, TypeId typeId, const TType &type)
    {
        return 0;
    }
    void endFunction() {}
    void store() {}
    void initialize(VariableId id) {}
    void beginIfTrueBlock() {}
    void endIfTrueBlock() {}
    void beginIfFalseBlock() {}
    void endIfFalseBlock() {}
    void endIf() {}
    void beginTernaryTrueExpression() {}
    void endTernaryTrueExpression() {}
    void beginTernaryFalseExpression() {}
    void endTernaryFalseExpression() {}
    void endTernary() {}
    void beginShortCircuitOr() {}
    void endShortCircuitOr() {}
    void beginShortCircuitAnd() {}
    void endShortCircuitAnd() {}
    void beginLoopCondition() {}
    void endLoopCondition() {}
    void endLoopContinue() {}
    void endLoop() {}
    void beginDoLoop() {}
    void beginDoLoopCondition() {}
    void endDoLoop() {}
    void beginSwitch() {}
    void beginCase() {}
    void beginDefault() {}
    void endCase() {}
    void endSwitch() {}
    void branchDiscard() {}
    void branchReturn() {}
    void branchReturnValue() {}
    void branchBreak() {}
    void branchContinue() {}
    void branchPassthrough() {}
    void endStatementWithValue() {}
    void pushConstantFloat(float value) {}
    void pushConstantInt(int32_t value) {}
    void pushConstantUint(uint32_t value) {}
    void pushConstantBool(bool value) {}
    void pushConstantYuvCscStandard(TYuvCscStandardEXT value) {}
    void pushVariable(VariableId id) {}
    void callFunction(FunctionId id) {}
    void vectorComponent(uint32_t component) {}
    void vectorComponentMulti(const angle::Span<uint32_t> &components) {}
    void index() {}
    void structField(uint32_t fieldIndex) {}
    void construct(TypeId typeId, size_t argCount) {}
    void onGlClipDistanceSized(VariableId id, uint32_t length) {}
    void onGlCullDistanceSized(VariableId id, uint32_t length) {}
    void arrayLength() {}
    void negate() {}
    void add() {}
    void addAssign() {}
    void sub() {}
    void subAssign() {}
    void mul() {}
    void mulAssign() {}
    void vectorTimesScalar() {}
    void vectorTimesScalarAssign() {}
    void matrixTimesScalar() {}
    void matrixTimesScalarAssign() {}
    void vectorTimesMatrix() {}
    void vectorTimesMatrixAssign() {}
    void matrixTimesVector() {}
    void matrixTimesMatrix() {}
    void matrixTimesMatrixAssign() {}
    void div() {}
    void divAssign() {}
    void imod() {}
    void imodAssign() {}
    void logicalNot() {}
    void logicalXor() {}
    void equal() {}
    void notEqual() {}
    void lessThan() {}
    void greaterThan() {}
    void lessThanEqual() {}
    void greaterThanEqual() {}
    void bitwiseNot() {}
    void bitShiftLeft() {}
    void bitShiftLeftAssign() {}
    void bitShiftRight() {}
    void bitShiftRightAssign() {}
    void bitwiseOr() {}
    void bitwiseOrAssign() {}
    void bitwiseXor() {}
    void bitwiseXorAssign() {}
    void bitwiseAnd() {}
    void bitwiseAndAssign() {}
};
#endif
}  // namespace ir
}  // namespace sh

#endif  // COMPILER_TRANSLATOR_IR_SRC_IR_H_
