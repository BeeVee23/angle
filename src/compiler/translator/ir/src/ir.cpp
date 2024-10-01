//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/ir/src/ir.h"

#include "compiler/translator/ConstantUnion.h"
#include "compiler/translator/Symbol.h"
#include "compiler/translator/Types.h"

namespace sh
{
namespace ir
{
namespace
{
template <typename T, template <typename> typename Span>
rust::Slice<const T> Slice(const Span<T> &span)
{
    return rust::Slice(const_cast<const T *>(span.data()), span.size());
}

template <typename T, typename U, template <typename> typename Span>
rust::Slice<const T> SliceCast(const Span<U> &span)
{
    return rust::Slice(reinterpret_cast<const T *>(span.data()), span.size());
}

rust::Str Str(const ImmutableString &str)
{
    return rust::Str(str.data(), str.length());
}

ffi::ASTLayoutQualifier MakeASTLayoutQualifier(const TLayoutQualifier &qualifier)
{
    return ffi::ASTLayoutQualifier{
        qualifier.location,
        static_cast<ffi::ASTLayoutMatrixPacking>(qualifier.matrixPacking),
        static_cast<ffi::ASTLayoutBlockStorage>(qualifier.blockStorage),
        qualifier.binding,
        qualifier.offset,
        static_cast<ffi::ASTLayoutDepth>(qualifier.depth),
        static_cast<ffi::ASTLayoutImageInternalFormat>(qualifier.imageInternalFormat),
        qualifier.numViews,
        qualifier.yuv,
        qualifier.index,
        qualifier.noncoherent,
    };
}

ffi::ASTMemoryQualifier MakeASTMemoryQualifier(const TMemoryQualifier &qualifier)
{
    return ffi::ASTMemoryQualifier{
        qualifier.readonly,          qualifier.writeonly,         qualifier.coherent,
        qualifier.restrictQualifier, qualifier.volatileQualifier,
    };
}

ffi::ASTType MakeASTType(const TType &type)
{
    return ffi::ASTType{
        type.typeId(),
        static_cast<ffi::ASTQualifier>(type.getQualifier()),
        static_cast<ffi::ASTPrecision>(type.getPrecision()),
        MakeASTLayoutQualifier(type.getLayoutQualifier()),
        MakeASTMemoryQualifier(type.getMemoryQualifier()),
        type.isInvariant(),
        type.isPrecise(),
        type.isInterpolant(),
    };
}
}  // anonymous namespace

Builder::Builder(gl::ShaderType shaderType)
    :  // C++ and Rust enums are identically defined.
      mBuilder(ffi::builder_new(static_cast<ffi::ASTShaderType>(shaderType)))

{}

// static
IR Builder::destroy(Builder &&builder)
{
    return ffi::builder_finish(std::move(builder.mBuilder));
}

TypeId Builder::getBasicTypeId(TBasicType basicType, uint32_t primarySize, uint32_t secondarySize)
{
    return mBuilder->get_basic_type_id(static_cast<ffi::ASTBasicType>(basicType), primarySize,
                                       secondarySize);
}

TypeId Builder::getStructTypeId(const ImmutableString &name,
                                const angle::Span<TField *> &fields,
                                bool isInterfaceBlock)
{
    TVector<ffi::ASTField> astFields;

    for (const TField *field : fields)
    {
        astFields.emplace_back(ffi::ASTField{
            Str(field->name()),
            MakeASTType(*field->type()),
        });
    }

    ffi::ASTStruct astStruct = {
        Str(name),
        Slice(astFields),
        isInterfaceBlock,
    };

    return mBuilder->get_struct_type_id(astStruct);
}
TypeId Builder::getArrayTypeId(TypeId elementTypeId, const angle::Span<unsigned int> &arraySizes)
{
    return mBuilder->get_array_type_id(elementTypeId, Slice(arraySizes));
}

ConstantId Builder::getConstant(const TConstantUnion *constant)
{
    switch (constant->getType())
    {
        case EbtFloat:
            return mBuilder->get_constant_float(constant->getFConst());
        case EbtInt:
            return mBuilder->get_constant_int(constant->getIConst());
        case EbtUInt:
            return mBuilder->get_constant_uint(constant->getUConst());
        case EbtBool:
            return mBuilder->get_constant_bool(constant->getBConst());
        case EbtYuvCscStandardEXT:
            return mBuilder->get_constant_yuv_csc_standard(
                static_cast<ffi::ASTYuvCscStandardEXT>(constant->getYuvCscStandardEXTConst()));
        default:
            UNREACHABLE();
            return {0};
    }
}

ConstantId Builder::getConstantComposite(TypeId typeId, const angle::Span<ConstantId> &components)
{
    return mBuilder->get_constant_composite(typeId, Slice(components));
}

void Builder::setEarlyFragmentTests(bool value)
{
    mBuilder->set_early_fragment_tests(value);
}

void Builder::setAdvancedBlendEquations(uint32_t value)
{
    mBuilder->set_advanced_blend_equations(value);
}

void Builder::setTcsVertices(uint32_t value)
{
    mBuilder->set_tcs_vertices(value);
}

void Builder::setTesPrimitive(TLayoutTessEvaluationType value)
{
    mBuilder->set_tes_primitive(static_cast<ffi::ASTLayoutTessEvaluationType>(value));
}

void Builder::setTesVertexSpacing(TLayoutTessEvaluationType value)
{
    mBuilder->set_tes_vertex_spacing(static_cast<ffi::ASTLayoutTessEvaluationType>(value));
}

void Builder::setTesOrdering(TLayoutTessEvaluationType value)
{
    mBuilder->set_tes_ordering(static_cast<ffi::ASTLayoutTessEvaluationType>(value));
}

void Builder::setTesPointMode(TLayoutTessEvaluationType value)
{
    mBuilder->set_tes_point_mode(static_cast<ffi::ASTLayoutTessEvaluationType>(value));
}

void Builder::setGsPrimitiveIn(TLayoutPrimitiveType value)
{
    mBuilder->set_gs_primitive_in(static_cast<ffi::ASTLayoutPrimitiveType>(value));
}

void Builder::setGsPrimitiveOut(TLayoutPrimitiveType value)
{
    mBuilder->set_gs_primitive_out(static_cast<ffi::ASTLayoutPrimitiveType>(value));
}

void Builder::setGsInvocations(uint32_t value)
{
    mBuilder->set_gs_invocations(value);
}

void Builder::setGsMaxVertices(uint32_t value)
{
    mBuilder->set_gs_max_vertices(value);
}

VariableId Builder::declareInterfaceVariable(const ImmutableString &name,
                                             TypeId typeId,
                                             const TType &type)
{
    return mBuilder->declare_interface_variable(
        Str(name), typeId, static_cast<ffi::ASTPrecision>(type.getPrecision()), MakeASTType(type));
}

VariableId Builder::declareTempVariable(const ImmutableString &name,
                                        TypeId typeId,
                                        const TType &type)
{
    return mBuilder->declare_temp_variable(
        Str(name), typeId, static_cast<ffi::ASTPrecision>(type.getPrecision()), MakeASTType(type));
}

FunctionId Builder::newFunction(const ImmutableString &name,
                                TypeId returnTypeId,
                                const TType &returnType)
{
    return mBuilder->new_function(Str(name), returnTypeId,
                                  static_cast<ffi::ASTPrecision>(returnType.getPrecision()));
}

void Builder::beginFunction(FunctionId id,
                            const angle::Span<VariableId> &params,
                            const angle::Span<TQualifier> &paramDirections)
{
    mBuilder->begin_function(id, Slice(params), SliceCast<ffi::ASTQualifier>(paramDirections));
}

VariableId Builder::declareFunctionParam(const ImmutableString &name,
                                         TypeId typeId,
                                         const TType &type)
{
    return mBuilder->declare_function_param(Str(name), typeId,
                                            static_cast<ffi::ASTPrecision>(type.getPrecision()));
}

void Builder::endFunction()
{
    mBuilder->end_function();
}

void Builder::store()
{
    mBuilder->store();
}

void Builder::initialize(VariableId id)
{
    mBuilder->initialize(id);
}

void Builder::beginIfTrueBlock()
{
    mBuilder->begin_if_true_block();
}

void Builder::endIfTrueBlock()
{
    mBuilder->end_if_true_block();
}

void Builder::beginIfFalseBlock()
{
    mBuilder->begin_if_false_block();
}

void Builder::endIfFalseBlock()
{
    mBuilder->end_if_false_block();
}

void Builder::endIf()
{
    mBuilder->end_if();
}

void Builder::beginTernaryTrueExpression()
{
    mBuilder->begin_ternary_true_expression();
}

void Builder::endTernaryTrueExpression()
{
    mBuilder->end_ternary_true_expression();
}

void Builder::beginTernaryFalseExpression()
{
    mBuilder->begin_ternary_false_expression();
}

void Builder::endTernaryFalseExpression()
{
    mBuilder->end_ternary_false_expression();
}

void Builder::endTernary()
{
    mBuilder->end_ternary();
}

void Builder::beginShortCircuitOr()
{
    mBuilder->begin_short_circuit_or();
}

void Builder::endShortCircuitOr()
{
    mBuilder->end_short_circuit_or();
}

void Builder::beginShortCircuitAnd()
{
    mBuilder->begin_short_circuit_and();
}

void Builder::endShortCircuitAnd()
{
    mBuilder->end_short_circuit_and();
}

void Builder::beginLoopCondition()
{
    mBuilder->begin_loop_condition();
}

void Builder::endLoopCondition()
{
    mBuilder->end_loop_condition();
}

void Builder::endLoopContinue()
{
    mBuilder->end_loop_continue();
}

void Builder::endLoop()
{
    mBuilder->end_loop();
}

void Builder::beginDoLoop()
{
    mBuilder->begin_do_loop();
}

void Builder::beginDoLoopCondition()
{
    mBuilder->begin_do_loop_condition();
}

void Builder::endDoLoop()
{
    mBuilder->end_do_loop();
}

void Builder::beginSwitch()
{
    mBuilder->begin_switch();
}

void Builder::beginCase()
{
    mBuilder->begin_case();
}

void Builder::beginDefault()
{
    mBuilder->begin_default();
}

void Builder::endCase()
{
    mBuilder->end_case();
}

void Builder::endSwitch()
{
    mBuilder->end_switch();
}

void Builder::branchDiscard()
{
    mBuilder->branch_discard();
}

void Builder::branchReturn()
{
    mBuilder->branch_return();
}

void Builder::branchReturnValue()
{
    mBuilder->branch_return_value();
}

void Builder::branchBreak()
{
    mBuilder->branch_break();
}

void Builder::branchContinue()
{
    mBuilder->branch_continue();
}

void Builder::branchPassthrough()
{
    mBuilder->branch_passthrough();
}

void Builder::endStatementWithValue()
{
    mBuilder->end_statement_with_value();
}

void Builder::pushConstantFloat(float value)
{
    mBuilder->push_constant_float(value);
}

void Builder::pushConstantInt(int32_t value)
{
    mBuilder->push_constant_int(value);
}

void Builder::pushConstantUint(uint32_t value)
{
    mBuilder->push_constant_uint(value);
}

void Builder::pushConstantBool(bool value)
{
    mBuilder->push_constant_bool(value);
}

void Builder::pushConstantYuvCscStandard(TYuvCscStandardEXT value)
{
    mBuilder->push_constant_yuv_csc_standard(static_cast<ffi::ASTYuvCscStandardEXT>(value));
}

void Builder::pushVariable(VariableId id)
{
    mBuilder->push_variable(id);
}

void Builder::callFunction(FunctionId id)
{
    mBuilder->call_function(id);
}

void Builder::vectorComponent(uint32_t component)
{
    mBuilder->vector_component(component);
}

void Builder::vectorComponentMulti(const angle::Span<uint32_t> &components)
{
    mBuilder->vector_component_multi(Slice(components));
}

void Builder::index()
{
    mBuilder->index();
}

void Builder::structField(uint32_t fieldIndex)
{
    mBuilder->struct_field(fieldIndex);
}

void Builder::construct(TypeId typeId, size_t argCount)
{
    mBuilder->construct(typeId, argCount);
}

void Builder::onGlClipDistanceSized(VariableId id, uint32_t length)
{
    mBuilder->on_gl_clip_distance_sized(id, length);
}

void Builder::onGlCullDistanceSized(VariableId id, uint32_t length)
{
    mBuilder->on_gl_cull_distance_sized(id, length);
}

void Builder::arrayLength()
{
    mBuilder->array_length();
}

void Builder::negate()
{
    mBuilder->negate();
}

void Builder::add()
{
    mBuilder->add();
}

void Builder::addAssign()
{
    mBuilder->add_assign();
}

void Builder::sub()
{
    mBuilder->sub();
}

void Builder::subAssign()
{
    mBuilder->sub_assign();
}

void Builder::mul()
{
    mBuilder->mul();
}

void Builder::mulAssign()
{
    mBuilder->mul_assign();
}

void Builder::vectorTimesScalar()
{
    mBuilder->vector_times_scalar();
}

void Builder::vectorTimesScalarAssign()
{
    mBuilder->vector_times_scalar_assign();
}

void Builder::matrixTimesScalar()
{
    mBuilder->matrix_times_scalar();
}

void Builder::matrixTimesScalarAssign()
{
    mBuilder->matrix_times_scalar_assign();
}

void Builder::vectorTimesMatrix()
{
    mBuilder->vector_times_matrix();
}

void Builder::vectorTimesMatrixAssign()
{
    mBuilder->vector_times_matrix_assign();
}

void Builder::matrixTimesVector()
{
    mBuilder->matrix_times_vector();
}

void Builder::matrixTimesMatrix()
{
    mBuilder->matrix_times_matrix();
}

void Builder::matrixTimesMatrixAssign()
{
    mBuilder->matrix_times_matrix_assign();
}

void Builder::div()
{
    mBuilder->div();
}

void Builder::divAssign()
{
    mBuilder->div_assign();
}

void Builder::imod()
{
    mBuilder->imod();
}

void Builder::imodAssign()
{
    mBuilder->imod_assign();
}

void Builder::logicalNot()
{
    mBuilder->logical_not();
}

void Builder::logicalXor()
{
    mBuilder->logical_xor();
}

void Builder::equal()
{
    mBuilder->equal();
}

void Builder::notEqual()
{
    mBuilder->not_equal();
}

void Builder::lessThan()
{
    mBuilder->less_than();
}

void Builder::greaterThan()
{
    mBuilder->greater_than();
}

void Builder::lessThanEqual()
{
    mBuilder->less_than_equal();
}

void Builder::greaterThanEqual()
{
    mBuilder->greater_than_equal();
}

void Builder::bitwiseNot()
{
    mBuilder->bitwise_not();
}

void Builder::bitShiftLeft()
{
    mBuilder->bit_shift_left();
}

void Builder::bitShiftLeftAssign()
{
    mBuilder->bit_shift_left_assign();
}

void Builder::bitShiftRight()
{
    mBuilder->bit_shift_right();
}

void Builder::bitShiftRightAssign()
{
    mBuilder->bit_shift_right_assign();
}

void Builder::bitwiseOr()
{
    mBuilder->bitwise_or();
}

void Builder::bitwiseOrAssign()
{
    mBuilder->bitwise_or_assign();
}

void Builder::bitwiseXor()
{
    mBuilder->bitwise_xor();
}

void Builder::bitwiseXorAssign()
{
    mBuilder->bitwise_xor_assign();
}

void Builder::bitwiseAnd()
{
    mBuilder->bitwise_and();
}

void Builder::bitwiseAndAssign()
{
    mBuilder->bitwise_and_assign();
}

}  // namespace ir
}  // namespace sh
