//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/wgsl/WGSLProgramPrelude.h"
#include "common/log_utils.h"
#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/ImmutableString.h"
#include "compiler/translator/ImmutableStringBuilder.h"
#include "compiler/translator/util.h"
#include "compiler/translator/wgsl/Utils.h"

namespace sh
{

namespace
{
constexpr ImmutableString kEndParanthesis = ImmutableString(")");

void EmitConstructorList(TInfoSinkBase &sink, const TType &type, ImmutableString scalar)
{
    ASSERT(!type.isArray());
    ASSERT(!type.getStruct());

    sink << "(";
    size_t numScalars = 1;
    if (type.isMatrix())
    {
        numScalars = type.getCols() * type.getRows();
    }
    for (size_t i = 0; i < numScalars; i++)
    {
        if (i != 0)
        {
            sink << ", ";
        }
        sink << scalar;
    }
    sink << ")";
}

ImmutableString ConcatBuiltinTypeName(const char *prefix, const TType &type)
{
    return BuildConcatenatedImmutableString(prefix, '_', type.getBuiltInTypeNameString());
}
}  // namespace

WGSLWrapperFunction WGSLProgramPrelude::preIncrement(const TType &incrementedType)
{
    ASSERT(incrementedType.getBasicType() == EbtInt || incrementedType.getBasicType() == EbtUInt ||
           incrementedType.getBasicType() == EbtFloat);

    mPreIncrementedTypes.insert(incrementedType);
    switch (GetWgslAddressSpaceForPointer(incrementedType))
    {
        case WgslPointerAddressSpace::Function:
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("preIncFunc", incrementedType), "(&"),
                    kEndParanthesis};
        case WgslPointerAddressSpace::Private:
            // EvqGlobal and various other shader outputs/builtins are all globals.
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("preIncPriv", incrementedType), "(&"),
                    kEndParanthesis};
    }
}

WGSLWrapperFunction WGSLProgramPrelude::preDecrement(const TType &decrementedType)
{
    mPreDecrementedTypes.insert(decrementedType);
    switch (GetWgslAddressSpaceForPointer(decrementedType))
    {
        case WgslPointerAddressSpace::Function:
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("preDecFunc", decrementedType), "(&"),
                    kEndParanthesis};
        case WgslPointerAddressSpace::Private:
            // EvqGlobal and various other shader outputs/builtins are all globals.
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("preDecPriv", decrementedType), "(&"),
                    kEndParanthesis};
    }
}

WGSLWrapperFunction WGSLProgramPrelude::postIncrement(const TType &incrementedType)
{
    mPostIncrementedTypes.insert(incrementedType);
    switch (GetWgslAddressSpaceForPointer(incrementedType))
    {
        case WgslPointerAddressSpace::Function:
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("postIncFunc", incrementedType), "(&"),
                    kEndParanthesis};
        case WgslPointerAddressSpace::Private:
            // EvqGlobal and various other shader outputs/builtins are all globals.
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("postIncPriv", incrementedType), "(&"),
                    kEndParanthesis};
    }
}

WGSLWrapperFunction WGSLProgramPrelude::postDecrement(const TType &decrementedType)
{
    mPostDecrementedTypes.insert(decrementedType);
    switch (GetWgslAddressSpaceForPointer(decrementedType))
    {
        case WgslPointerAddressSpace::Function:
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("postDecFunc", decrementedType), "(&"),
                    kEndParanthesis};
        case WgslPointerAddressSpace::Private:
            // EvqGlobal and various other shader outputs/builtins are all globals.
            return {BuildConcatenatedImmutableString(
                        ConcatBuiltinTypeName("postDecPriv", decrementedType), "(&"),
                    kEndParanthesis};
    }
}

void WGSLProgramPrelude::outputPrelude(TInfoSinkBase &sink)
{
    auto genPreIncOrDec = [&](ImmutableString addressSpace, const TType &type, ImmutableString op,
                              ImmutableString funcName) {
        TStringStream typeStr;
        WriteWgslType(typeStr, type, {});

        sink << "fn " << funcName << "(x : ptr<" << addressSpace << ", " << typeStr.str()
             << ">) -> " << typeStr.str() << " {\n";
        sink << "  (*x) " << op << " " << typeStr.str();
        EmitConstructorList(sink, type, ImmutableString("1"));
        sink << ";\n";
        sink << "  return *x;\n";
        sink << "}\n";
    };
    for (const TType &type : mPreIncrementedTypes)
    {

        // NOTE: it's easiest just to generate increments and decrements functions for variables
        // that live in either the function-local scope or the module-local scope. TType holds a
        // qualifier, but its operator== and operator< ignore the qualifier. We could keep track of
        // the qualifiers used but that's overkill.
        genPreIncOrDec(ImmutableString("private"), type, ImmutableString("+="),
                       ConcatBuiltinTypeName("preIncPriv", type));
        genPreIncOrDec(ImmutableString("function"), type, ImmutableString("+="),
                       ConcatBuiltinTypeName("preIncFunc", type));
    }
    for (const TType &type : mPreDecrementedTypes)
    {

        // NOTE: it's easiest just to generate increments and decrements functions for variables
        // that live in either the function-local scope or the module-local scope. TType holds a
        // qualifier, but its operator== and operator< ignore the qualifier. We could keep track of
        // the qualifiers used but that's overkill.
        genPreIncOrDec(ImmutableString("private"), type, ImmutableString("-="),
                       ConcatBuiltinTypeName("preDecPriv", type));
        genPreIncOrDec(ImmutableString("function"), type, ImmutableString("-="),
                       ConcatBuiltinTypeName("preDecFunc", type));
    }

    auto genPostIncOrDec = [&](ImmutableString addressSpace, const TType &type, ImmutableString op,
                               ImmutableString funcName) {
        TStringStream typeStr;
        WriteWgslType(typeStr, type, {});

        sink << "fn " << funcName << "(x : ptr<" << addressSpace << ", " << typeStr.str()
             << ">) -> " << typeStr.str() << " {\n";
        sink << "  var old = *x;\n";
        sink << "  (*x) " << op << " " << typeStr.str();
        EmitConstructorList(sink, type, ImmutableString("1"));
        sink << ";\n";
        sink << "  return old;\n";
        sink << "}\n";
    };
    for (const TType &type : mPostIncrementedTypes)
    {
        // NOTE: it's easiest just to generate increments and decrements functions for variables
        // that live in either the function-local scope or the module-local scope. TType holds a
        // qualifier, but its operator== and operator< ignore the qualifier. We could keep track of
        // the qualifiers used but that's overkill.
        genPostIncOrDec(ImmutableString("private"), type, ImmutableString("+="),
                        ConcatBuiltinTypeName("postIncPriv", type));
        genPostIncOrDec(ImmutableString("function"), type, ImmutableString("+="),
                        ConcatBuiltinTypeName("postIncFunc", type));
    }
    for (const TType &type : mPostDecrementedTypes)
    {
        // NOTE: it's easiest just to generate increments and decrements functions for variables
        // that live in either the function-local scope or the module-local scope. TType holds a
        // qualifier, but its operator== and operator< ignore the qualifier. We could keep track of
        // the qualifiers used but that's overkill.
        genPostIncOrDec(ImmutableString("private"), type, ImmutableString("-="),
                        ConcatBuiltinTypeName("postDecPriv", type));
        genPostIncOrDec(ImmutableString("function"), type, ImmutableString("-="),
                        ConcatBuiltinTypeName("postDecFunc", type));
    }
}

}  // namespace sh
