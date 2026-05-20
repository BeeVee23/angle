//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RenameWebGLReservedIdentifiers.cpp:
//   Rename user-defined symbols and fields named "packed" or "shared" to
//   "_webgl_packed" and "_webgl_shared" in WebGL shaders.
//

#include "compiler/translator/tree_ops/RenameWebGLReservedIdentifiers.h"

#include "compiler/translator/Compiler.h"
#include "compiler/translator/ImmutableStringBuilder.h"
#include "compiler/translator/IntermNode.h"
#include "compiler/translator/IntermRebuild.h"
#include "compiler/translator/SymbolTable.h"
#include "compiler/translator/Types.h"

namespace sh
{

namespace
{

class RenameWebGLReservedIdentifiersTraverser : public TIntermRebuild
{
  public:
    RenameWebGLReservedIdentifiersTraverser(TCompiler &compiler, TSymbolTable &symbolTable)
        : TIntermRebuild(compiler, true, true)
    {}

  protected:
    PreResult visitSymbolPre(TIntermSymbol &node) override;
    PostResult visitAggregatePost(TIntermAggregate &node) override;
    PreResult visitFunctionPrototypePre(TIntermFunctionPrototype &node) override;
    PreResult visitGlobalQualifierDeclarationPre(TIntermGlobalQualifierDeclaration &node) override;

  private:
    const TType *getOrCreateRenamedType(const TType &type);
    const TStructure *getOrCreateRenamedStructure(const TStructure *structure);
    const TInterfaceBlock *getOrCreateRenamedInterfaceBlock(const TInterfaceBlock *interfaceBlock);
    const TVariable *getOrCreateRenamedVariable(const TVariable *variable);
    const TFunction *getOrCreateRenamedFunction(const TFunction *func);

    TType CreateRenamedType(const TType &oldType, const TStructure *newStruct);
    TType CreateRenamedInterfaceBlockType(const TType &oldType, const TInterfaceBlock *newBlock);

    std::map<const TStructure *, const TStructure *> mRenamedStructures;
    std::map<const TInterfaceBlock *, const TInterfaceBlock *> mRenamedInterfaceBlocks;
    std::map<const TVariable *, const TVariable *> mRenamedVariables;
    std::map<const TFunction *, const TFunction *> mRenamedFunctions;
    std::set<const TField *> mRenamedFields;
};

TType RenameWebGLReservedIdentifiersTraverser::CreateRenamedType(const TType &oldType,
                                                                 const TStructure *newStruct)
{
    TType newType(newStruct, oldType.isStructSpecifier());
    newType.setPrecision(oldType.getPrecision());
    newType.setQualifier(oldType.getQualifier());
    newType.setInvariant(oldType.isInvariant());
    newType.setPrecise(oldType.isPrecise());
    newType.setMemoryQualifier(oldType.getMemoryQualifier());
    newType.setLayoutQualifier(oldType.getLayoutQualifier());
    if (oldType.isArray())
    {
        newType.makeArrays(oldType.getArraySizes());
    }
    return newType;
}

TType RenameWebGLReservedIdentifiersTraverser::CreateRenamedInterfaceBlockType(
    const TType &oldType,
    const TInterfaceBlock *newBlock)
{
    TType newType(newBlock, oldType.getQualifier(), oldType.getLayoutQualifier());
    newType.setPrecision(oldType.getPrecision());
    newType.setInvariant(oldType.isInvariant());
    newType.setPrecise(oldType.isPrecise());
    newType.setMemoryQualifier(oldType.getMemoryQualifier());
    if (oldType.isArray())
    {
        newType.makeArrays(oldType.getArraySizes());
    }
    return newType;
}

const TStructure *RenameWebGLReservedIdentifiersTraverser::getOrCreateRenamedStructure(
    const TStructure *structure)
{
    if (!structure || structure->symbolType() != SymbolType::UserDefined)
    {
        return structure;
    }

    auto it = mRenamedStructures.find(structure);
    if (it != mRenamedStructures.end())
    {
        return it->second;
    }

    bool needsRename     = false;
    ImmutableString name = structure->name();
    if (name == "packed" || name == "shared")
    {
        needsRename = true;
    }

    const TFieldList &fields = structure->fields();
    TFieldList *newFields    = new TFieldList();
    bool fieldsChanged       = false;
    for (TField *field : fields)
    {
        ImmutableString fieldName = field->name();
        TType *fieldType          = field->type();
        const TType *newFieldType = getOrCreateRenamedType(*fieldType);

        bool fieldNameChanged        = false;
        ImmutableString newFieldName = fieldName;
        if (field->symbolType() == SymbolType::UserDefined &&
            (fieldName == "packed" || fieldName == "shared"))
        {
            newFieldName     = BuildConcatenatedImmutableString("_webgl_", fieldName);
            fieldNameChanged = true;
            needsRename      = true;
        }

        if (newFieldType != fieldType || fieldNameChanged)
        {
            TField *newField = new TField(const_cast<TType *>(newFieldType), newFieldName,
                                          field->line(), field->symbolType());
            newFields->push_back(newField);
            fieldsChanged = true;
        }
        else
        {
            newFields->push_back(field);
        }
    }

    if (needsRename || fieldsChanged)
    {
        ImmutableString newName = name;
        if (name == "packed" || name == "shared")
        {
            newName = BuildConcatenatedImmutableString("_webgl_", name);
        }
        TStructure *newStruct =
            new TStructure(&mSymbolTable, newName, newFields, structure->symbolType());
        mRenamedStructures[structure] = newStruct;
        if (structure->atGlobalScope())
        {
            newStruct->setAtGlobalScope(true);
            bool declared = mSymbolTable.declare(newStruct);
            ASSERT(declared);
        }
        return newStruct;
    }

    return structure;
}

const TInterfaceBlock *RenameWebGLReservedIdentifiersTraverser::getOrCreateRenamedInterfaceBlock(
    const TInterfaceBlock *interfaceBlock)
{
    if (!interfaceBlock || interfaceBlock->symbolType() != SymbolType::UserDefined)
    {
        return interfaceBlock;
    }

    auto it = mRenamedInterfaceBlocks.find(interfaceBlock);
    if (it != mRenamedInterfaceBlocks.end())
    {
        return it->second;
    }

    bool needsRename     = false;
    ImmutableString name = interfaceBlock->name();
    if (name == "packed" || name == "shared")
    {
        needsRename = true;
    }

    const TFieldList &fields = interfaceBlock->fields();
    TFieldList *newFields    = new TFieldList();
    bool fieldsChanged       = false;
    for (TField *field : fields)
    {
        ImmutableString fieldName = field->name();
        TType *fieldType          = field->type();
        const TType *newFieldType = getOrCreateRenamedType(*fieldType);

        bool fieldNameChanged        = false;
        ImmutableString newFieldName = fieldName;
        if (field->symbolType() == SymbolType::UserDefined &&
            (fieldName == "packed" || fieldName == "shared"))
        {
            newFieldName     = BuildConcatenatedImmutableString("_webgl_", fieldName);
            fieldNameChanged = true;
            needsRename      = true;
        }

        if (newFieldType != fieldType || fieldNameChanged)
        {
            TField *newField = new TField(const_cast<TType *>(newFieldType), newFieldName,
                                          field->line(), field->symbolType());
            newFields->push_back(newField);
            fieldsChanged = true;
        }
        else
        {
            newFields->push_back(field);
        }
    }

    if (needsRename || fieldsChanged)
    {
        ImmutableString newName = name;
        if (name == "packed" || name == "shared")
        {
            newName = BuildConcatenatedImmutableString("_webgl_", name);
        }
        TInterfaceBlock *newBlock =
            new TInterfaceBlock(&mSymbolTable, newName, newFields, TLayoutQualifier::Create(),
                                interfaceBlock->symbolType());
        newBlock->setBlockStorage(interfaceBlock->blockStorage());
        newBlock->setBlockBinding(interfaceBlock->blockBinding());
        if (interfaceBlock->isDefaultUniformBlock())
        {
            newBlock->setDefaultUniformBlock();
        }
        mRenamedInterfaceBlocks[interfaceBlock] = newBlock;
        bool declared                           = mSymbolTable.declare(newBlock);
        ASSERT(declared);
        return newBlock;
    }

    return interfaceBlock;
}

const TType *RenameWebGLReservedIdentifiersTraverser::getOrCreateRenamedType(const TType &type)
{
    if (type.getStruct())
    {
        const TStructure *newStruct = getOrCreateRenamedStructure(type.getStruct());
        if (newStruct != type.getStruct())
        {
            TType *newType = new TType(CreateRenamedType(type, newStruct));
            return newType;
        }
    }
    else if (type.getInterfaceBlock())
    {
        const TInterfaceBlock *newBlock =
            getOrCreateRenamedInterfaceBlock(type.getInterfaceBlock());
        if (newBlock != type.getInterfaceBlock())
        {
            TType *newType = new TType(CreateRenamedInterfaceBlockType(type, newBlock));
            return newType;
        }
    }
    return &type;
}

const TVariable *RenameWebGLReservedIdentifiersTraverser::getOrCreateRenamedVariable(
    const TVariable *variable)
{
    if (!variable || variable->symbolType() != SymbolType::UserDefined)
    {
        return variable;
    }

    auto it = mRenamedVariables.find(variable);
    if (it != mRenamedVariables.end())
    {
        return it->second;
    }

    ImmutableString name = variable->name();
    const TType &type    = variable->getType();
    const TType *newType = getOrCreateRenamedType(type);

    bool needsRename = (name == "packed" || name == "shared");

    if (needsRename || newType != &type)
    {
        ImmutableString newName = name;
        if (needsRename)
        {
            newName = BuildConcatenatedImmutableString("_webgl_", name);
        }
        TVariable *newVar = new TVariable(&mSymbolTable, newName, newType, variable->symbolType(),
                                          variable->extensions());
        if (variable->getConstPointer())
        {
            newVar->shareConstPointer(variable->getConstPointer());
        }
        mRenamedVariables[variable] = newVar;
        return newVar;
    }

    return variable;
}

const TFunction *RenameWebGLReservedIdentifiersTraverser::getOrCreateRenamedFunction(
    const TFunction *func)
{
    if (!func || func->symbolType() != SymbolType::UserDefined)
    {
        return func;
    }

    auto it = mRenamedFunctions.find(func);
    if (it != mRenamedFunctions.end())
    {
        return it->second;
    }

    ImmutableString name    = func->name();
    const TType &retType    = func->getReturnType();
    const TType *newRetType = getOrCreateRenamedType(retType);

    bool needsRename = (name == "packed" || name == "shared");

    bool paramsChanged = false;
    TVector<const TVariable *> newParams;
    for (size_t i = 0; i < func->getParamCount(); ++i)
    {
        const TVariable *param    = func->getParam(i);
        const TVariable *newParam = getOrCreateRenamedVariable(param);
        newParams.push_back(newParam);
        if (newParam != param)
        {
            paramsChanged = true;
        }
    }

    if (needsRename || newRetType != &retType || paramsChanged)
    {
        ImmutableString newName = name;
        if (needsRename)
        {
            newName = BuildConcatenatedImmutableString("_webgl_", name);
        }
        TFunction *newFunc = new TFunction(&mSymbolTable, newName, func->symbolType(), newRetType,
                                           func->isKnownToNotHaveSideEffects());
        for (const TVariable *param : newParams)
        {
            newFunc->addParameter(param);
        }
        if (func->isDefined())
        {
            newFunc->setDefined();
        }
        if (func->hasPrototypeDeclaration())
        {
            newFunc->setHasPrototypeDeclaration();
        }
        if (func->hasVoidParameter())
        {
            newFunc->setHasVoidParameter();
        }
        mRenamedFunctions[func] = newFunc;
        mSymbolTable.declareUserDefinedFunction(newFunc, true);
        return newFunc;
    }

    return func;
}

TIntermRebuild::PreResult RenameWebGLReservedIdentifiersTraverser::visitSymbolPre(
    TIntermSymbol &node)
{
    const TVariable &variable = node.variable();
    const TVariable *newVar   = &variable;
    if (variable.symbolType() == SymbolType::UserDefined)
    {
        newVar = getOrCreateRenamedVariable(&variable);

        // If this is a declaration, declare it in the symbol table.
        TIntermNode *parent = getParentNode();
        if (parent && parent->getAsDeclarationNode())
        {
            if (getParentFunction() == nullptr)  // Global scope
            {
                mSymbolTable.declare(const_cast<TVariable *>(newVar));
            }
        }
    }
    else if (variable.symbolType() == SymbolType::Empty ||
             variable.symbolType() == SymbolType::AngleInternal)
    {
        const TType &type    = variable.getType();
        const TType *newType = getOrCreateRenamedType(type);
        if (newType != &type)
        {
            newVar = new TVariable(&mSymbolTable, variable.name(), newType, variable.symbolType(),
                                   variable.extensions());
        }
    }

    if (newVar != &variable)
    {
        return new TIntermSymbol(newVar);
    }
    return &node;
}

TIntermRebuild::PostResult RenameWebGLReservedIdentifiersTraverser::visitAggregatePost(
    TIntermAggregate &node)
{
    bool changed             = false;
    const TFunction *newFunc = node.getFunction();
    if (node.getFunction())
    {
        newFunc = getOrCreateRenamedFunction(node.getFunction());
        if (newFunc != node.getFunction())
        {
            changed = true;
        }
    }

    const TType *newType = getOrCreateRenamedType(node.getType());
    if (newType != &node.getType())
    {
        changed = true;
    }

    if (changed)
    {
        TIntermSequence *args     = node.getSequence();
        TIntermAggregate *newNode = nullptr;
        if (node.isFunctionCall())
        {
            newNode = TIntermAggregate::CreateFunctionCall(*newFunc, args);
        }
        else if (node.isConstructor())
        {
            newNode = TIntermAggregate::CreateConstructor(*newType, args);
        }
        else
        {
            newNode = TIntermAggregate::CreateBuiltInFunctionCall(*newFunc, args);
        }
        return newNode;
    }

    return &node;
}

TIntermRebuild::PreResult RenameWebGLReservedIdentifiersTraverser::visitFunctionPrototypePre(
    TIntermFunctionPrototype &node)
{
    const TFunction *newFunc = getOrCreateRenamedFunction(node.getFunction());
    if (newFunc != node.getFunction())
    {
        return new TIntermFunctionPrototype(newFunc);
    }
    return &node;
}

TIntermRebuild::PreResult
RenameWebGLReservedIdentifiersTraverser::visitGlobalQualifierDeclarationPre(
    TIntermGlobalQualifierDeclaration &node)
{
    TIntermSymbol *symbol   = node.getSymbol();
    const TVariable *newVar = getOrCreateRenamedVariable(&symbol->variable());
    if (newVar != &symbol->variable())
    {
        TIntermSymbol *newSymbol = new TIntermSymbol(newVar);
        return new TIntermGlobalQualifierDeclaration(newSymbol, node.isPrecise(), node.getLine());
    }
    return &node;
}

}  // anonymous namespace

bool RenameWebGLReservedIdentifiers(TCompiler *compiler,
                                    TIntermBlock *root,
                                    TSymbolTable *symbolTable)
{
    RenameWebGLReservedIdentifiersTraverser traverser(*compiler, *symbolTable);
    return traverser.rebuildRoot(*root);
}

}  // namespace sh
