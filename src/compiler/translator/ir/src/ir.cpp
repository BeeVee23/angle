//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/ir/src/ir.h"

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

}  // namespace ir
}  // namespace sh
