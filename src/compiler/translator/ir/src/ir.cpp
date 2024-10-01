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
                                const TSpan<TField *> &fields,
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
TypeId Builder::getArrayTypeId(TypeId elementTypeId, const TSpan<unsigned int> &arraySizes)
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

ConstantId Builder::getConstantComposite(TypeId typeId, const TSpan<ConstantId> &components)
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

}  // namespace ir
}  // namespace sh
