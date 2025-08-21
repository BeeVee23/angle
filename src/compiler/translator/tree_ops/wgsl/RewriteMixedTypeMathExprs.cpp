//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RewriteMixedTypeMathExprs: TODO XXX
//

#include "compiler/translator/tree_ops/wgsl/RewriteMixedTypeMathExprs.h"

#include "common/log_utils.h"
#include "compiler/translator/BaseTypes.h"
#include "compiler/translator/IntermNode.h"
#include "compiler/translator/Operator_autogen.h"
#include "compiler/translator/tree_util/DriverUniform.h"
#include "compiler/translator/tree_util/IntermNode_util.h"
#include "compiler/translator/tree_util/IntermTraverse.h"

namespace sh
{
namespace
{

// TODO XXX may make sense to recombine with ScalarizeVecAndMatConstructors.
// But, it works on binary and unary math and bit expressions instead of constructor aggregates, and
// converts single scalars into bigger ones. For matrices, we want every component to be set to the
// scalar, whereas with constructors we want only the diagonal components to be the scalar.

// TODO XXX dedupe or inline.
const TType *GetHelperType(const TType &type, TQualifier qualifier)
{
    // If the type does not have a precision, it means that non of the parameters of the constructor
    // have precision (for example because they are constants, or bool), and there is any precision
    // propagation happening from nearby operands.  In that case, assign a highp precision to them;
    // the driver will inline and eliminate the call anyway, and the precision does not affect
    // anything.
    constexpr TPrecision kDefaultPrecision = EbpHigh;

    TType *newType = new TType(type.getBasicType(), type.getNominalSize(), type.getSecondarySize());
    if (type.getBasicType() != EbtBool)
    {
        newType->setPrecision(type.getPrecision() != EbpUndefined ? type.getPrecision()
                                                                  : kDefaultPrecision);
    }
    newType->setQualifier(qualifier);

    return newType;
}

// TODO XXX ripped, dedupe or inline.
// Cast a scalar to the basic type of type. No-ops if scalar is already the right type.
TIntermNode *CastScalar(const TType &type, TIntermTyped *scalar)
{
    const TBasicType basicType = type.getBasicType();
    if (scalar->getType().getBasicType() == basicType)
    {
        return scalar;
    }

    TType castDestType(basicType, type.getPrecision());
    return TIntermAggregate::CreateConstructor(castDestType, {scalar});
}

class MixedTypeMathExprTraverser : public TIntermTraverser
{
  public:
    MixedTypeMathExprTraverser(TSymbolTable *symbolTable)
        : TIntermTraverser(true, false, false, symbolTable)
    {}

    bool visitBinary(Visit visit, TIntermBinary *node) override;
    bool visitUnary(Visit visit, TIntermUnary *node) override;

    bool update(TCompiler *compiler, TIntermBlock *root);

  private:
    // Create a helper function that will just construct a matrix with every element set to the
    // scalar.
    // TODO XXX could also generate this elsewhere. E.g. add user-defined matrix constructors
    // directly in the WGSL text so we don't have to add a bunch of helpers.
    const TFunction *createMatrixConstructorHelper(const TType &matrixType)
    {
        ASSERT(matrixType.isMatrix());

        // TODO XXX inline GetHelperType.

        TFunction *helper =
            new TFunction(mSymbolTable, kEmptyImmutableString, SymbolType::AngleInternal,
                          GetHelperType(matrixType, EvqTemporary), true);

        TType scalarType(matrixType);
        scalarType.toComponentType();
        const TType *argType = GetHelperType(scalarType, EvqParamIn);

        TVariable *argVar =
            new TVariable(mSymbolTable, kEmptyImmutableString, argType, SymbolType::AngleInternal);
        helper->addParameter(argVar);

        TIntermSequence constructorArgs;
        TIntermTyped *scalar = new TIntermSymbol(argVar);

        // Create a matrix with every element set to the scalar.
        for (uint8_t i = 0; i < matrixType.getCols() * matrixType.getRows(); ++i)
        {
            // TODO XXX should really just cast before sending to the helper function.
            constructorArgs.push_back(CastScalar(matrixType, scalar->deepCopy()));
        }

        TIntermBlock *body = new TIntermBlock;
        body->appendStatement(new TIntermBranch(
            EOpReturn, TIntermAggregate::CreateConstructor(matrixType, &constructorArgs)));

        mFunctionsToAdd.push_back(
            new TIntermFunctionDefinition(new TIntermFunctionPrototype(helper), body));

        return helper;
    }

    // Converts a scalar into a nonscalar type that has every element set to be the scalar.
    // This guarantees that `scalar` is added as a child of the returned node, so
    // queueReplacementWithParent() can use BECOMES_CHILD and it will automatically be traversed by
    // this traverser.
    TIntermTyped *convertScalarToNonScalar(const TType &nonScalarType, TIntermTyped *scalar)
    {
        ASSERT(!nonScalarType.isScalar());
        ASSERT(scalar->isScalar());

        if (nonScalarType.isVector())
        {
            // In WGSL, vectors have constructors that take a single scalar and fill the vector with
            // that scalar.
            return TIntermAggregate::CreateConstructor(nonScalarType, {scalar});
        }
        else if (nonScalarType.isMatrix())
        {
            // In WGSL, matrices do not have constructors that take a single scalar at all, and in
            // the future if they did, they would probably only initialize the diagonal. So, create
            // a helper function that does this.
            const TFunction *helper = createMatrixConstructorHelper(nonScalarType);
            return TIntermAggregate::CreateFunctionCall(*helper, new TIntermSequence{scalar});
        }
        else
        {
            UNREACHABLE();
            return nullptr;
        }
    }

    TIntermSequence mFunctionsToAdd;
};

bool IsMixedTypeOkayInWgsl(const TType &nonScalarType, TOperator op)
{
    if (nonScalarType.isVector())
    {
        switch (op)
        {
            case EOpAdd:
            case EOpSub:
            case EOpMul:
            case EOpDiv:
            case EOpIMod:
                return true;
            default:
                return false;
        }
    }

    if (nonScalarType.isMatrix() && op == EOpMatrixTimesScalar)
    {
        return true;
    }

    return false;
}

bool MixedTypeMathExprTraverser::visitUnary(Visit vist, TIntermUnary *unaryNode)
{
    // TODO XXX possibly here, switch increments and decrements into += 1.

    // case EOpNegative:
    // case EOpPositive:
    // case EOpBitwiseNot:

    // TODO XXX what do i do with
    // -(-(x)). Do I want BECOMES_CHILD or IS_DROPPED.
    // previsit to first:
    // replacements = (parent = block, original = first - (with operand as direct child),
    // replacement = func call (with operand as direct child)) Then previsit to second -:
    // replacements += (parent = first - (with operand as direct child), original = second - (with x
    // operand as direct child), replacement = second func call (with x operand as direct child))
    //
    // Looping through replacements:
    // After first:
    // -(-(x)) -> negate(-(x))
    // which is a func call with operand as direct child.
    // Then looking at second replacement: the first - is gone. So the original node IS dropped. But
    // if we fix up parents with IS_DROPPED: we change the second replacement into (parent = func
    // call (with operand as direct child) (first replacement), original = second - (with x operand
    // as direct child), replacement = second func call (with x operand as direct child)) This
    // works, but ONLY because the direct child still exists. Otherwise we could not continue to
    // recurse. Sort of strange.

    // TODO XXX do I really want this here? I will need to write separate functions that yield
    // values and I will probably do that in the WGSL generator. I suppose it shouldn't have to
    // handle increments/decrements specifically, especially since WGSL doesn't support them on
    // matrices or vectors. However, if I move all of the functionality of the AST traverser into
    // the WGSL generator.... E.g. any mixed type arithmetic can be handled by wrapping the correct
    // operand in a constructor or a generated WGSL functions. And then increments can be handled
    // with a similar generated WGSL thing. I might leave this as a TODO to convert this AST
    // traverser into a WGSL-generator thing. But for now this is probably useful.
    switch (unaryNode->getOp())
    {

        case EOpPostIncrement:
        case EOpPostDecrement:
        case EOpPreIncrement:
        case EOpPreDecrement:
        {
            const TType &operandType = unaryNode->getOperand()->getType();

            // TODO XXX maybe just rewrite all increments/decrements as += 1 so I don't need to
            // generate functions for ++ as an expression.
            if (operandType.isScalar())
            {
                // Works in WGSL.
                break;
            }

            TType componentType = operandType;
            componentType.toComponentType();

            if (getParentNode()->getAsBlock() != getParentBlock())
            {
                // WGSL does not allow increments/decrements as expressions, nor does it allow
                // assignment modifiers (+=, etc.) as expressions. So in a pre-pass,
                // increments/decrements should be pulled into their own statement.
                // TODO XXX(comment): switch this to UNREACHABLE(); or perhaps just let the WGSL
                // generator handle this.
                UNIMPLEMENTED();
                return false;
            }

            TIntermTyped *one = convertScalarToNonScalar(operandType, CreateOneNode(componentType));

            bool isIncrement =
                unaryNode->getOp() == EOpPostIncrement || unaryNode->getOp() == EOpPreIncrement;
            TIntermBinary *newBinNode = new TIntermBinary(isIncrement ? EOpAddAssign : EOpSubAssign,
                                                          unaryNode->getOperand(), one);

            // Replace this unaryNode with a binary node that does something similar.
            queueReplacement(newBinNode, OriginalNode::IS_DROPPED);
        }
        break;

        default:
            break;
    }
    return true;
}

bool MixedTypeMathExprTraverser::visitBinary(Visit visit, TIntermBinary *binNode)
{
    switch (binNode->getOp())
    {
        // All of the following can operate on mixed types.
        case EOpAdd:
        case EOpSub:
        case EOpMul:
        case EOpDiv:
        case EOpIMod:
        case EOpVectorTimesScalar:
        case EOpBitShiftLeft:
        case EOpBitShiftRight:
        case EOpBitwiseAnd:
        case EOpBitwiseXor:
        case EOpBitwiseOr:
        // Assignments work the same.
        case EOpAddAssign:
        case EOpSubAssign:
        case EOpMulAssign:
        case EOpDivAssign:
        case EOpIModAssign:
        case EOpVectorTimesScalarAssign:
        case EOpBitShiftLeftAssign:
        case EOpBitShiftRightAssign:
        case EOpBitwiseAndAssign:
        case EOpBitwiseXorAssign:
        case EOpBitwiseOrAssign:
        {
            TIntermTyped *scalarNode    = nullptr;
            TIntermTyped *nonScalarNode = nullptr;
            if (binNode->getLeft()->isScalar() && !binNode->getRight()->isScalar())
            {
                scalarNode    = binNode->getLeft();
                nonScalarNode = binNode->getRight();
            }
            else if (!binNode->getLeft()->isScalar() && binNode->getRight()->isScalar())
            {
                nonScalarNode = binNode->getLeft();
                scalarNode    = binNode->getRight();
            }
            else
            {
                break;
            }

            if (IsMixedTypeOkayInWgsl(nonScalarNode->getType(), binNode->getOp()))
            {
                break;
            }

            // TODO XXX(comment): WGSL does not support component-wise matrix division.
            if (nonScalarNode->isMatrix() &&
                (binNode->getOp() == EOpDiv || binNode->getOp() == EOpDivAssign))
            {
                UNIMPLEMENTED();
            }

            TIntermNode *nonScalarConstructor =
                convertScalarToNonScalar(nonScalarNode->getType(), scalarNode);
            queueReplacementWithParent(binNode, scalarNode, nonScalarConstructor,
                                       OriginalNode::BECOMES_CHILD);

            break;
        }

        // All legal in WGSL:
        case EOpVectorTimesMatrix:
        case EOpMatrixTimesVector:
        case EOpMatrixTimesScalar:
        case EOpMatrixTimesMatrix:
        case EOpVectorTimesMatrixAssign:
        case EOpMatrixTimesScalarAssign:
        case EOpMatrixTimesMatrixAssign:
            break;

        // The types must always match for both operands in GLSL comparisons.
        case EOpEqual:
        case EOpNotEqual:
        case EOpLessThan:
        case EOpGreaterThan:
        case EOpLessThanEqual:
        case EOpGreaterThanEqual:
            ASSERT(binNode->getLeft()->getType() == binNode->getRight()->getType());
            break;
        // Only operate on booleans.
        case EOpLogicalOr:
        case EOpLogicalXor:
        case EOpLogicalAnd:
        case EOpLogicalNot:
            ASSERT(binNode->getLeft()->getBasicType() == EbtBool &&
                   binNode->getRight()->getBasicType() == EbtBool);
            break;
        default:
            return true;
    }

    return true;
}

bool MixedTypeMathExprTraverser::update(TCompiler *compiler, TIntermBlock *root)
{
    // Insert any added function definitions at the tope of the block
    root->insertChildNodes(0, mFunctionsToAdd);

    // Apply updates and validate
    return updateTree(compiler, root);
}
}  // anonymous namespace

bool RewriteMixedTypeMathExprs(TCompiler *compiler, TIntermBlock *root)
{
    MixedTypeMathExprTraverser traverser(&compiler->getSymbolTable());
    root->traverse(&traverser);
    return traverser.update(compiler, root);
}
}  // namespace sh
