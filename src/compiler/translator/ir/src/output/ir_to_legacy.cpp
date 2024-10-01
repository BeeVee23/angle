//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#define ANGLE_IR_TO_LEGACY_CPP 1
#include "compiler/translator/ir/src/output/ir_to_legacy.h"

#include "compiler/translator/ir/src/output/legacy.rs.h"

#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/Compiler.h"
#include "compiler/translator/ImmutableStringBuilder.h"
#include "compiler/translator/IntermNode.h"
#include "compiler/translator/Types.h"
#include "compiler/translator/tree_util/IntermNode_util.h"

#include <vector>

namespace sh
{
namespace ir
{
namespace ffi
{

namespace
{
ImmutableString Str(rust::Str str)
{
    ImmutableStringBuilder builder(str.length());
    builder << ImmutableString(str.data(), str.length());
    return builder;
}

ImmutableString Str(const SymbolName &name)
{
    constexpr uint32_t kNoId = 0xFFFF'FFFF;
    const bool appendId      = name.id != kNoId;
    ImmutableStringBuilder builder(name.name.length() + (appendId ? 1 + 11 : 0));
    builder << ImmutableString(name.name.data(), name.name.length());
    if (appendId)
    {
        builder << '_';
        builder << name.id;
    }
    return builder;
}

TType *Type(const TType *baseType, const ASTType &astType)
{
    TType *completeType = new TType(*baseType);

    TLayoutQualifier layoutQualifier             = completeType->getLayoutQualifier();
    const ASTLayoutQualifier &astLayoutQualifier = astType.layout_qualifier;
    layoutQualifier.location                     = astLayoutQualifier.location;
    layoutQualifier.locationsSpecified           = layoutQualifier.location >= 0;
    layoutQualifier.matrixPacking =
        static_cast<TLayoutMatrixPacking>(astLayoutQualifier.matrix_packing);
    layoutQualifier.blockStorage =
        static_cast<TLayoutBlockStorage>(astLayoutQualifier.block_storage);
    layoutQualifier.binding      = astLayoutQualifier.binding;
    layoutQualifier.offset       = astLayoutQualifier.offset;
    layoutQualifier.pushConstant = astLayoutQualifier.push_constant;
    layoutQualifier.depth        = static_cast<TLayoutDepth>(astLayoutQualifier.depth);
    layoutQualifier.imageInternalFormat =
        static_cast<TLayoutImageInternalFormat>(astLayoutQualifier.image_internal_format);
    layoutQualifier.numViews             = astLayoutQualifier.num_views;
    layoutQualifier.yuv                  = astLayoutQualifier.yuv;
    layoutQualifier.index                = astLayoutQualifier.index;
    layoutQualifier.inputAttachmentIndex = astLayoutQualifier.input_attachment_index;
    layoutQualifier.noncoherent          = astLayoutQualifier.noncoherent;
    layoutQualifier.rasterOrdered        = astLayoutQualifier.raster_ordered;

    TMemoryQualifier memoryQualifier             = completeType->getMemoryQualifier();
    const ASTMemoryQualifier &astMemoryQualifier = astType.memory_qualifier;
    memoryQualifier.readonly                     = astMemoryQualifier.readonly;
    memoryQualifier.writeonly                    = astMemoryQualifier.writeonly;
    memoryQualifier.coherent                     = astMemoryQualifier.coherent;
    memoryQualifier.restrictQualifier            = astMemoryQualifier.restrict_qualifier;
    memoryQualifier.volatileQualifier            = astMemoryQualifier.volatile_qualifier;

    completeType->setQualifier(static_cast<TQualifier>(astType.qualifier));
    completeType->setPrecision(static_cast<TPrecision>(astType.precision));
    completeType->setInvariant(astType.invariant);
    completeType->setPrecise(astType.precise);
    completeType->setInterpolant(astType.interpolant);
    completeType->setLayoutQualifier(layoutQualifier);
    completeType->setMemoryQualifier(memoryQualifier);

    return completeType;
}
}  // namespace

TType *make_basic_type(ASTBasicType basicType)
{
    return new TType(static_cast<TBasicType>(basicType));
}

TType *make_vector_type(const TType *scalarType, uint32_t count)
{
    return new TType(scalarType->getBasicType(), EbpHigh, EvqTemporary, count);
}

TType *make_matrix_type(const TType *vectorType, uint32_t count)
{
    return new TType(vectorType->getBasicType(), EbpHigh, EvqTemporary, count,
                     vectorType->getNominalSize());
}

TType *make_array_type(const TType *elementType, uint32_t count)
{
    TType *arrayType = new TType(*elementType);
    arrayType->makeArray(count);
    return arrayType;
}

TType *make_unsized_array_type(const TType *elementType)
{
    return make_array_type(elementType, 0);
}

TType *make_struct_type(TCompiler *compiler,
                        const SymbolName &name,
                        rust::Slice<const ASTFieldInfo> fields,
                        bool isInterfaceBlock)
{
    const SymbolType fieldSymbolType =
        name.name == "gl_PerVertex" ? SymbolType::BuiltIn : SymbolType::UserDefined;

    TFieldList *fieldList = new TFieldList();
    fieldList->reserve(fields.size());
    for (const ASTFieldInfo &fieldInfo : fields)
    {
        TType *fieldType = Type(fieldInfo.base_type, fieldInfo.ast_type);
        if (fieldSymbolType == SymbolType::BuiltIn)
        {
            if (fieldInfo.name == "gl_Position")
            {
                fieldType->setQualifier(EvqPosition);
            }
            if (fieldInfo.name == "gl_PointSize")
            {
                fieldType->setQualifier(EvqPointSize);
            }
            if (fieldInfo.name == "gl_ClipDistance")
            {
                fieldType->setQualifier(EvqClipDistance);
            }
            if (fieldInfo.name == "gl_CullDistance")
            {
                fieldType->setQualifier(EvqCullDistance);
            }
        }

        fieldList->push_back(
            new TField(fieldType, Str(fieldInfo.name), TSourceLoc(), fieldSymbolType));
    }

    if (isInterfaceBlock)
    {
        // Note: Information expected in TLayoutQualifier is set when the interface block type is
        // used to declare a variable, where the decorations are.
        TInterfaceBlock *interfaceBlock =
            new TInterfaceBlock(&compiler->getSymbolTable(), Str(name), fieldList,
                                TLayoutQualifier{}, static_cast<SymbolType>(name.symbol_type));
        // Same with qualifier and layoutQualifier.
        return new TType(interfaceBlock, EvqTemporary, TLayoutQualifier{});
    }
    else
    {
        TStructure *structure = new TStructure(&compiler->getSymbolTable(), Str(name), fieldList,
                                               static_cast<SymbolType>(name.symbol_type));
        return new TType(structure, false);
    }
}

TIntermNode *declare_struct(TCompiler *compiler, const TType *structType)
{
    TType *structSpecifierType = new TType(structType->getStruct(), true);
    structSpecifierType->setQualifier(EvqGlobal);

    TVariable *structVariable = new TVariable(&compiler->getSymbolTable(), kEmptyImmutableString,
                                              structSpecifierType, SymbolType::Empty);
    TIntermSymbol *structDeclarator       = new TIntermSymbol(structVariable);
    TIntermDeclaration *structDeclaration = new TIntermDeclaration;
    structDeclaration->appendDeclarator(structDeclarator);

    return structDeclaration;
}

TIntermTyped *make_float_constant(float f)
{
    return CreateFloatNode(f, EbpUndefined);
}

TIntermTyped *make_int_constant(int32_t i)
{
    return CreateIndexNode(i);
}

TIntermTyped *make_uint_constant(uint32_t u)
{
    return CreateUIntNode(u);
}

TIntermTyped *make_bool_constant(bool b)
{
    return CreateBoolNode(b);
}

TIntermTyped *make_yuv_csc_constant(ASTYuvCscStandardEXT yuvCsc)
{
    return CreateYuvCscNode(static_cast<TYuvCscStandardEXT>(yuvCsc));
}

TIntermTyped *make_composite_constant(rust::Slice<TIntermTyped *const> elements,
                                      const TType *constantType)
{
    TIntermSequence args(elements.begin(), elements.end());
    return TIntermAggregate::CreateConstructor(*constantType, &args);
}

TIntermTyped *make_constant_variable(TCompiler *compiler, const TType *constantType)
{
    TVariable *variable = new TVariable(&compiler->getSymbolTable(), kEmptyImmutableString,
                                        constantType, SymbolType::Empty);
    return new TIntermSymbol(variable);
}

// TODO: Adjust the TInterfaceBlock's block blockStorage and binding, as well as TType's qualifier
// and layoutQualifier.
TIntermTyped *make_variable(TCompiler *compiler,
                            const SymbolName &name,
                            const TType *baseType,
                            const ASTType &astType)
{
    SymbolType symbolType     = static_cast<SymbolType>(name.symbol_type);
    const TVariable *variable = nullptr;
    if (symbolType == SymbolType::BuiltIn)
    {
        variable = static_cast<const TVariable *>(
            compiler->getSymbolTable().findBuiltIn(Str(name.name), compiler->getShaderVersion()));
        ASSERT(variable != nullptr);
    }
    else
    {
        // If the variable is an interface block, AST specifies some variable information in
        // TInterfaceBlock too.  Adjust the TInterfaceBlock right now, overriding const-ness knowing
        // that the interface block is paired with a single variable anyway.
        TType *varType = Type(baseType, astType);
        if (varType->isInterfaceBlock())
        {
            TInterfaceBlock *block = const_cast<TInterfaceBlock *>(varType->getInterfaceBlock());
            block->setBlockStorage(varType->getLayoutQualifier().blockStorage);
            block->setBlockBinding(varType->getLayoutQualifier().binding);
        }

        // TODO: Check TParseContext, I think if the interface block name is empty, then a TVariable
        // is created for each field... Ideally, IR->AST can get rid of this nonesense by using a
        // temp name. If GL backend requires the variable names to be gone, that's fine, detect
        // empty interface block variable name and remove it in codegen.
        variable = new TVariable(&compiler->getSymbolTable(), Str(name), varType, symbolType);
    }
    return new TIntermSymbol(variable);
}

TIntermNode *declare_variable(TIntermTyped *variable)
{
    TIntermDeclaration *declaration = new TIntermDeclaration;
    declaration->appendDeclarator(variable->getAsSymbolNode());
    return declaration;
}

TIntermNode *declare_variable_with_initializer(TIntermTyped *variable, TIntermTyped *value)
{
    TIntermDeclaration *declaration = new TIntermDeclaration;
    TIntermBinary *init = new TIntermBinary(EOpInitialize, variable->getAsSymbolNode(), value);
    declaration->appendDeclarator(init);
    return declaration;
}

TFunction *make_function(TCompiler *compiler,
                         const SymbolName &name,
                         const TType *returnType,
                         const ASTType &returnAstType,
                         rust::Slice<TIntermTyped *const> params,
                         rust::Slice<const ffi::ASTQualifier> paramDirections)
{
    // TODO: check that main() doesn't get id appended to it.
    TFunction *function = new TFunction(&compiler->getSymbolTable(), Str(name),
                                        static_cast<SymbolType>(name.symbol_type),
                                        Type(returnType, returnAstType), false);

    ASSERT(params.size() == paramDirections.size());
    for (size_t paramIndex = 0; paramIndex < params.size(); ++paramIndex)
    {
        const TVariable *param = &params[paramIndex]->getAsSymbolNode()->variable();

        // Update the qualifier of function param variables to the correct EvqParamIn/Out/InOut,
        // ignoring const-ness since each param is given its own TType.
        const TQualifier qualifier = static_cast<TQualifier>(paramDirections[paramIndex]);
        const_cast<TType &>(param->getType()).setQualifier(qualifier);

        function->addParameter(param);
    }

    return function;
}

TIntermNode *declare_function(const TFunction *function, TIntermBlock *body)
{
    return new TIntermFunctionDefinition(new TIntermFunctionPrototype(function), body);
}

TIntermBlock *make_interm_block()
{
    return new TIntermBlock;
}

void append_instructions_to_block(TIntermBlock *block, rust::Slice<TIntermNode *const> nodes)
{
    block->getSequence()->insert(block->getSequence()->end(), nodes.begin(), nodes.end());
}

void append_blocks_to_block(TIntermBlock *block, rust::Slice<TIntermBlock *const> blocksToAppend)
{
    for (const TIntermBlock *toAppend : blocksToAppend)
    {
        block->getSequence()->insert(block->getSequence()->end(), toAppend->getSequence()->begin(),
                                     toAppend->getSequence()->end());
    }
}
}  // namespace ffi
}  // namespace ir
}  // namespace sh
