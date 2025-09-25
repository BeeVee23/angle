//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// PullExpressionsIntoFunctions: certains patterns must be pulled into
// functions.
//

#include "compiler/translator/tree_ops/wgsl/PullExpressionsIntoFunctions.h"

#include "common/log_utils.h"
#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/Compiler.h"
#include "compiler/translator/ImmutableString.h"
#include "compiler/translator/ImmutableStringBuilder.h"
#include "compiler/translator/IntermNode.h"
#include "compiler/translator/Operator_autogen.h"
#include "compiler/translator/OutputTree.h"
#include "compiler/translator/SymbolUniqueId.h"
#include "compiler/translator/Types.h"
#include "compiler/translator/tree_util/DriverUniform.h"
#include "compiler/translator/tree_util/IntermNode_util.h"
#include "compiler/translator/tree_util/IntermTraverse.h"
#include "compiler/translator/tree_util/ReplaceVariable.h"
#include "compiler/translator/tree_util/Visit.h"
#include "compiler/translator/util.h"

namespace sh
{
namespace
{

const TType *GetHelperType(const TType &type, std::optional<TQualifier> qualifier)
{
    // If the type does not have a precision, it typically means that none of the values that
    // comprise the typed expression have precision (for example because they are constants, or
    // bool), and there isn't any precision propagation happening from nearby operands.  In that
    // case, assign a highp precision to them; the driver will probably inline and eliminate the
    // call anyway, and the precision does not affect anything.
    constexpr TPrecision kDefaultPrecision = EbpHigh;

    TType *newType = new TType(type);
    if (IsPrecisionApplicableToType(type.getBasicType()))
    {
        newType->setPrecision(type.getPrecision() != EbpUndefined ? type.getPrecision()
                                                                  : kDefaultPrecision);
    }
    if (qualifier.has_value())
    {
        newType->setQualifier(qualifier.value());
    }

    return newType;
}

// `expr` must be an lvalue. This will return the root variable, e.g. the root variable of
// `a[0].b[0].xy` is `a`,
const TVariable *FindRootVariable(TIntermNode *expr)
{
    if (TIntermBinary *binNode = expr->getAsBinaryNode())
    {
        return FindRootVariable(binNode->getLeft());
    }
    if (TIntermSwizzle *swizzle = expr->getAsSwizzleNode())
    {
        return FindRootVariable(swizzle->getOperand());
    }

    TIntermSymbol *sym = expr->getAsSymbolNode();
    ASSERT(sym);
    return &sym->variable();
}

// Converts a ternary into an if/else block within a new function.
// Adds a new function prototype and a new function definition to the respective TIntermSequences.
TFunction *ReplaceTernary(TIntermTernary *ternary,
                          TSymbolTable *symbolTable,
                          TIntermSequence &newFunctionPrototypes,
                          TIntermSequence &newFunctionDefinitions)
{
    // Pull into function with if/else, should work because all global vars.
    // Can just use ternary->getTrueExpression() and ternary->getCondition() etc. directly
    // because they should not reference any temporaries, and they do not need to be
    // deepCopied because they are moving rather than being copied.
    TIntermBranch *retTrueCase =
        new TIntermBranch(TOperator::EOpReturn, ternary->getTrueExpression());
    TIntermBranch *retFalseCase =
        new TIntermBranch(TOperator::EOpReturn, ternary->getFalseExpression());
    TIntermIfElse *ifElse = new TIntermIfElse(
        ternary->getCondition(), new TIntermBlock({retTrueCase}), new TIntermBlock({retFalseCase}));
    TIntermBlock *substituteFunctionBody = new TIntermBlock({ifElse});

    TFunction *substituteFunction =
        new TFunction(symbolTable, kEmptyImmutableString, SymbolType::AngleInternal,
                      GetHelperType(ternary->getType(), EvqTemporary), !ternary->hasSideEffects());

    // Make sure to insert new function definitions and prototypes.
    newFunctionPrototypes.push_back(new TIntermFunctionPrototype(substituteFunction));
    newFunctionDefinitions.push_back(new TIntermFunctionDefinition(
        new TIntermFunctionPrototype(substituteFunction), substituteFunctionBody));

    return substituteFunction;
}

TFunction *ReplaceCallToFuncWithOutparams(TIntermAggregate *funcCall,
                                          TSymbolTable *symbolTable,
                                          TIntermSequence &newFunctionPrototypes,
                                          TIntermSequence &newFunctionDefinitions)
{
    TIntermSequence callSequence;
    TIntermSequence newCallArgs;

    // Create temporaries for all the parameters (TODO XXX re-evluate if all params are necessary).
    const TFunction *callee = funcCall->getFunction();
    for (size_t i = 0; i < callee->getParamCount(); i++)
    {
        TIntermTyped *arg = funcCall->getChildNode(i)->getAsTyped();
        ASSERT(arg);
        const TVariable *param = callee->getParam(i);
        // Create temp variable and initialize it with arg, which will only reference globals.
        TVariable *newArg = CreateTempVariable(symbolTable, &param->getType(), EvqTemporary);
        callSequence.push_back(CreateTempInitDeclarationNode(newArg, arg));
        newCallArgs.push_back(new TIntermSymbol(newArg));
    }

    TIntermAggregate *newCall = TIntermAggregate::CreateFunctionCall(*callee, &newCallArgs);
    callSequence.push_back(new TIntermBranch(TOperator::EOpReturn, newCall));

    // TODO XXX a lot of duplicates with the Ternary case.
    TIntermBlock *substituteFunctionBody = new TIntermBlock(std::move(callSequence));

    TFunction *substituteFunction =
        new TFunction(symbolTable, kEmptyImmutableString, SymbolType::AngleInternal,
                      GetHelperType(funcCall->getFunction()->getReturnType(), std::nullopt),
                      funcCall->getFunction()->isKnownToNotHaveSideEffects());

    // Make sure to insert new function definitions and prototypes.
    newFunctionPrototypes.push_back(new TIntermFunctionPrototype(substituteFunction));
    newFunctionDefinitions.push_back(new TIntermFunctionDefinition(
        new TIntermFunctionPrototype(substituteFunction), substituteFunctionBody));

    return substituteFunction;
}

class PullExpressionsIntoFunctionsTraverser : public TIntermTraverser
{
  public:
    PullExpressionsIntoFunctionsTraverser(TSymbolTable *symbolTable)
        : TIntermTraverser(true, false, true, symbolTable)
    {}

    void visitSymbol(TIntermSymbol *symbol) override
    {
        if (mUntranslatableConstructDepth > 0 && symbol->getType().getQualifier() == EvqTemporary)
        {
            mSymbolsInsideUntranslatableConstructs.insert(&symbol->variable());
        }
    }

    bool visitDeclaration(Visit visit, TIntermDeclaration *decl) override
    {
        if (visit != PreVisit)
        {
            return true;
        }

        // No need to replace variables declared inside the untranslatable construct.
        Declaration declView = ViewDeclaration(*decl);
        std::cout << "Seen declaration: " << declView.symbol.getName()
                  << ", untranslatable construct depth: " << mUntranslatableConstructDepth
                  << " and quali = " << declView.symbol.getType().getQualifier() << std::endl;
        if (mUntranslatableConstructDepth == 0 &&
            declView.symbol.getType().getQualifier() == EvqTemporary)
        {
            std::cout << "Adding to decl cache: " << declView.symbol.getName() << std::endl;
            // Declarations should always be split into individual declarations before
            ASSERT(decl->getChildCount() == 1);
            mDeclarationCache[&declView.symbol.variable()] = {decl, getParentNode()};
            // TODO XXX record if only a struct specifier?
        }

        return true;
    }

    bool visitTernary(Visit visit, TIntermTernary *ternary) override
    {
        if (visit == PostVisit)
        {
            mUntranslatableConstructDepth--;
            return true;
        }

        ASSERT(visit == PreVisit);

        // If inside another untranslatable construct, continue to traverse to find symbols and
        // declarations but do not record more untranslatable constructs. One layer at a time!
        if (mUntranslatableConstructDepth++ > 0)
        {
            return true;
        }

        // Pull all ternaries out, including ones without side effects.
        // TODO XXX could "optimize" to not pull out ones that only reference symbols or const
        // unions.
        mTernaries.push_back({ternary, getParentNode()});
        return true;
    }

    bool visitAggregate(Visit visit, TIntermAggregate *aggregate) override
    {
        const TFunction *calledFunction = aggregate->getFunction();
        if (aggregate->getOp() != EOpCallFunctionInAST || !calledFunction)
        {
            return true;
        }

        TSet<const TVariable *> outparamVars;
        bool foundIncompatibleOutparam = false;
        for (size_t i = 0; i < calledFunction->getParamCount(); ++i)
        {
            TQualifier paramQualifier = calledFunction->getParam(i)->getType().getQualifier();
            if (IsParamOut(paramQualifier))
            {
                const TVariable *argRootVariable = FindRootVariable(aggregate->getChildNode(i));
                // Any global vars as outparams can conflict (in terms of WGSL's pointer alias
                // analysis) with accesses to the actual global var, so to be safe, any
                // non-temporary vars as outparams are consider to be incompatible.
                // WGSL also requires pointer to specifiy whether they are pointers to temporaries
                // or module-scope variables, which makes WGSL output more complicated unless we
                // only ever allow temporaries as outparams.
                if (argRootVariable->getType().getQualifier() != EvqTemporary)
                {
                    foundIncompatibleOutparam = true;
                    break;
                }
                // Different temporary variables can all be used as outparams to the same function.
                // In fact this is what the translation will do for incompatible calls.
                if (!outparamVars.insert(argRootVariable).second)
                {
                    foundIncompatibleOutparam = true;
                    break;
                }
            }
        }
        if (!foundIncompatibleOutparam)
        {
            return true;
        }

        // Untranslatable construct.
        // TODO XXX maybe use a variant and an IsUntranslatableConstruct() helper. Also the rest of
        // this structure is duplicated below.
        if (visit == PostVisit)
        {
            mUntranslatableConstructDepth--;
            return true;
        }

        ASSERT(visit == PreVisit);

        // If inside another untranslatable construct, continue to traverse to find symbols and
        // declarations but do not record more untranslatable constructs. One layer at a time!
        if (mUntranslatableConstructDepth++ > 0)
        {
            return true;
        }

        mFunctionCallsWithOutparams.push_back({aggregate, getParentNode()});
        return true;
    }

    bool foundUntranslatableConstruct() const
    {
        return !mTernaries.empty() || !mFunctionCallsWithOutparams.empty();
    }

    bool update(TCompiler *compiler, TIntermBlock *root)
    {
        return replaceTempVarsWithGlobals(compiler, root) &&
               pullUntranslatableConstructsIntoFunctions(compiler, root) &&
               updateTree(compiler, root);
    }

  private:
    bool replaceTempVarsWithGlobals(TCompiler *compiler, TIntermBlock *root)
    {
        TIntermSequence globalDeclarations;
        VariableReplacementMap tempToGlobal;
        std::cout << "mSymbolsInsideUntranslatableConstructs.size() = "
                  << mSymbolsInsideUntranslatableConstructs.size() << std::endl;
        for (const TVariable *var : mSymbolsInsideUntranslatableConstructs)
        {
            auto declIt = mDeclarationCache.find(var);
            if (declIt == mDeclarationCache.end())
            {
                std::cout << "Not in decl cache! " << var->name() << std::endl;
                // If the declaration is inside the untranslatable construct, it won't be in the map
                // because it does not need to be replaced with a global.
                continue;
            }
            TIntermDeclaration *decl = declIt->second.first;

            TType *globalType = new TType(var->getType());
            globalType->setQualifier(EvqGlobal);

            const TVariable *replacementVariable =
                new TVariable(mSymbolTable, var->name(), globalType, var->symbolType());

            // Make sure to declare global variable replacement. Ignore the init expression, that
            // will be done in the same place as the temporary declaration.
            globalDeclarations.push_back(new TIntermDeclaration({replacementVariable}));

            if (TIntermBinary *binaryInitExpr = decl->getChildNode(0)->getAsBinaryNode())
            {
                ASSERT(binaryInitExpr->getOp() == EOpInitialize);
                TIntermBinary *newAssignment = new TIntermBinary(
                    EOpAssign, new TIntermSymbol(replacementVariable), binaryInitExpr->getRight());
                // Replace the declaration with the binary init expression.
                queueReplacementWithParent(declIt->second.second, decl, newAssignment,
                                           OriginalNode::IS_DROPPED);

                // The untranslatable constructs that were the RHS of this binary initialization
                // expression now have a new parent, the new binary assignment expression.
                for (size_t i = 0; i < mTernaries.size(); i++)
                {
                    if (mTernaries[i].second == binaryInitExpr)
                    {
                        mTernaries[i].second = newAssignment;
                    }
                }
                for (size_t i = 0; i < mFunctionCallsWithOutparams.size(); i++)
                {
                    if (mFunctionCallsWithOutparams[i].second == binaryInitExpr)
                    {
                        mFunctionCallsWithOutparams[i].second = newAssignment;
                    }
                }
            }

            // For ReplaceVariables() to replace the temp variable with a reference to the global.
            tempToGlobal[var->uniqueId()] = new TIntermSymbol(replacementVariable);
        }

        // Insert the global declarations.
        std::cout << "Num globalDeclarations: " << globalDeclarations.size() << std::endl;
        if (globalDeclarations.size() > 0)
        {
            std::cout
                << "first: "
                << ViewDeclaration(*globalDeclarations[0]->getAsDeclarationNode()).symbol.getName()
                << std::endl;
        }

        const size_t firstFunctionIndex = FindFirstFunctionDefinitionIndex(root);
        root->insertChildNodes(firstFunctionIndex, std::move(globalDeclarations));

        // Replace the variables with references to the new global ones.
        if (!ReplaceVariablesIgnoreDeclarators(compiler, root, tempToGlobal))
        {
            return false;
        }

        return true;
    }

    bool pullUntranslatableConstructsIntoFunctions(TCompiler *compiler, TIntermBlock *root)
    {
        TIntermSequence newFunctionPrototypes;
        TIntermSequence newFunctionDefinitions;

        for (auto &ternaryAndParent : mTernaries)
        {
            TIntermTernary *ternary = ternaryAndParent.first;

            TFunction *substituteFunction = ReplaceTernary(
                ternary, mSymbolTable, newFunctionPrototypes, newFunctionDefinitions);

            // Queue replacement of ternary with function call.
            queueReplacementWithParent(
                ternaryAndParent.second, ternary,
                TIntermAggregate::CreateFunctionCall(*substituteFunction, {}),
                OriginalNode::IS_DROPPED);
        }

        for (auto &funcCallWithOutParamAndParent : mFunctionCallsWithOutparams)
        {
            TIntermAggregate *aggregate = funcCallWithOutParamAndParent.first;

            TFunction *substituteFunction = ReplaceCallToFuncWithOutparams(
                aggregate, mSymbolTable, newFunctionPrototypes, newFunctionDefinitions);

            // Queue replacement of ternary with function call.
            queueReplacementWithParent(
                funcCallWithOutParamAndParent.second, aggregate,
                TIntermAggregate::CreateFunctionCall(*substituteFunction, {}),
                OriginalNode::IS_DROPPED);
        }

        // Insert new function prototypes so they are defined for all the following functions.
        const size_t firstFunctionIndex = FindFirstFunctionDefinitionIndex(root);
        root->insertChildNodes(firstFunctionIndex, newFunctionPrototypes);
        // And insert the function definitions at the end so all called functions are
        // legal.
        root->insertChildNodes(root->getChildCount(), newFunctionDefinitions);

        return true;
    }

    size_t mUntranslatableConstructDepth = 0;

    // All ternaries and their parent nodes.
    TVector<std::pair<TIntermTernary *, TIntermNode *>> mTernaries;
    // All calls to functions with outparams.
    TVector<std::pair<TIntermAggregate *, TIntermNode *>> mFunctionCallsWithOutparams;

    // Keeps track of all temporary variables used in untranslatable constructs.
    TSet<const TVariable *> mSymbolsInsideUntranslatableConstructs;
    // Keeps track of all declaration of temporary variables anywhere outside of untranslatable
    // constructs, as well as the parent nodes of those temp vars.
    TMap<const TVariable *, std::pair<TIntermDeclaration *, TIntermNode *>> mDeclarationCache;
};

}  // anonymous namespace

bool PullExpressionsIntoFunctions(TCompiler *compiler, TIntermBlock *root)
{
    // Correct the first level of untranslatable constructs. There may be nested untranslatable
    // constructs, and those are handled with subsequent iterations.
    size_t iters = 1;
    do
    {
        // TODO XXX
        std::cout << "Iteration: " << iters++ << std::endl;
        TInfoSinkBase treeOut;
        OutputTree(root, treeOut);
        std::cout << treeOut.c_str() << std::endl;
        PullExpressionsIntoFunctionsTraverser traverser(&compiler->getSymbolTable());
        root->traverse(&traverser);
        if (traverser.foundUntranslatableConstruct())
        {
            if (!traverser.update(compiler, root))
            {
                return false;
            }
        }
        else
        {
            break;
        }
    } while (true);

    return true;
}
}  // namespace sh
