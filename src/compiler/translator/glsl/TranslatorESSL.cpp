//
// Copyright 2002 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "compiler/translator/glsl/TranslatorESSL.h"

#include "angle_gl.h"
#include "common/utilities.h"
#include "compiler/translator/IntermNode.h"
#include "compiler/translator/StaticType.h"
#include "compiler/translator/glsl/BuiltInFunctionEmulatorGLSL.h"
#include "compiler/translator/glsl/OutputESSL.h"
#include "compiler/translator/tree_ops/DeclarePerVertexBlocks.h"
#include "compiler/translator/tree_ops/RecordConstantPrecision.h"
#include "compiler/translator/tree_util/FindSymbolNode.h"
#include "compiler/translator/tree_util/IntermNode_util.h"
#include "compiler/translator/tree_util/ReplaceClipCullDistanceVariable.h"
#include "compiler/translator/tree_util/ReplaceVariable.h"
#include "compiler/translator/tree_util/RunAtTheBeginningOfShader.h"
#include "compiler/translator/tree_util/RunAtTheEndOfShader.h"
#include "compiler/translator/util.h"

namespace sh
{

namespace
{

bool EmulateClipOrigin(TCompiler *compiler, TIntermBlock *root, TSymbolTable *symbolTable)
{
    // Skip the operation if gl_Position is not used.
    const TIntermSymbol *positionSymbol = FindSymbolNode(root, ImmutableString("gl_Position"));
    if (!positionSymbol)
    {
        return true;
    }

    const TType *type           = StaticType::Get<EbtFloat, EbpHigh, EvqUniform, 1, 1>();
    const TVariable *clipOrigin = new TVariable(symbolTable, ImmutableString("angle_ClipOrigin"),
                                                type, SymbolType::AngleInternal);

    DeclareGlobalVariable(root, clipOrigin);

    // gl_Position.y *= angle_clipOrigin;
    TIntermSwizzle *positionY =
        new TIntermSwizzle(new TIntermSymbol(&positionSymbol->variable()), {1});
    TIntermBinary *applyOrigin =
        new TIntermBinary(EOpMulAssign, positionY, new TIntermSymbol(clipOrigin));

    return RunAtTheEndOfShader(compiler, root, applyOrigin, symbolTable);
}

const TVariable *RedeclareNumSamples(TCompiler *compiler,
                                     TIntermBlock *root,
                                     TSymbolTable *symbolTable)
{
    const ImmutableString kAngleNumSamplesName("angle_NumSamples");
    // angle_NumSamples replaces gl_NumSamples, so ANGLE can keep the value updated via uniforms.
    // If the shader already has the replacement symbol, just reuse it.
    const TIntermSymbol *existingAngleNumSamples = FindSymbolNode(root, kAngleNumSamplesName);
    if (existingAngleNumSamples)
    {
        return &existingAngleNumSamples->variable();
    }

    const TVariable *glNumSamplesVar = static_cast<const TVariable *>(
        symbolTable->findBuiltIn(ImmutableString("gl_NumSamples"), compiler->getShaderVersion()));
    if (!glNumSamplesVar)
    {
        return nullptr;
    }

    TType *angleNumSamplesType = new TType(glNumSamplesVar->getType());
    angleNumSamplesType->setQualifier(EvqUniform);

    const TVariable *angleNumSamples = new TVariable(
        symbolTable, kAngleNumSamplesName, angleNumSamplesType, SymbolType::AngleInternal);

    DeclareGlobalVariable(root, angleNumSamples);

    // Rewrite every gl_NumSamples reference so the shader now uses angle_NumSamples.
    if (!ReplaceVariable(compiler, root, glNumSamplesVar, angleNumSamples))
    {
        return nullptr;
    }

    return angleNumSamples;
}

bool FixSingleSampleMask(TCompiler *compiler, TIntermBlock *root, TSymbolTable *symbolTable)
{
    const TIntermSymbol *glSampleMaskSymbol =
        FindSymbolNode(root, ImmutableString("gl_SampleMask"));
    if (!glSampleMaskSymbol)
    {
        // Nothing to do if the shader never sees gl_SampleMask.
        return true;
    }

    // Early-return when gl_NumSamples is absent
    const TVariable *glNumSamplesVar = static_cast<const TVariable *>(
        symbolTable->findBuiltIn(ImmutableString("gl_NumSamples"), compiler->getShaderVersion()));
    if (!glNumSamplesVar)
    {
        return true;
    }

    const TVariable *angleNumSamplesVar = RedeclareNumSamples(compiler, root, symbolTable);
    if (!angleNumSamplesVar)
    {
        return false;
    }

    const TVariable *glSampleMaskVar = &glSampleMaskSymbol->variable();
    TType *angleSampleMaskType       = new TType(glSampleMaskVar->getType());
    angleSampleMaskType->setQualifier(EvqGlobal);
    const ImmutableString kAngleSampleMaskName("angle_SampleMask");
    const TVariable *angleSampleMask = new TVariable(
        symbolTable, kAngleSampleMaskName, angleSampleMaskType, SymbolType::AngleInternal);

    DeclareGlobalVariable(root, angleSampleMask);

    // Replace the built-in with angle_SampleMask.
    if (!ReplaceVariable(compiler, root, glSampleMaskVar, angleSampleMask))
    {
        return false;
    }

    // Helper lambda to reference the sample-mask var[0]
    auto sampleMaskElement = [](const TVariable *var) -> TIntermBinary * {
        return new TIntermBinary(EOpIndexDirect, new TIntermSymbol(var), CreateIndexNode(0));
    };

    auto sampleMaskBitZero = [&sampleMaskElement](const TVariable *var) -> TIntermBinary * {
        return new TIntermBinary(EOpBitwiseAnd, sampleMaskElement(var), CreateIndexNode(1));
    };

    TIntermBlock *initializationBlock = new TIntermBlock();
    // Start by copying the driver-provided value into angle_SampleMask.
    initializationBlock->appendStatement(new TIntermBinary(
        EOpAssign, sampleMaskElement(angleSampleMask), sampleMaskElement(glSampleMaskVar)));

    if (!RunAtTheBeginningOfShader(compiler, root, initializationBlock))
    {
        return false;
    }

    // Only clamp the value when the framebuffer is effectively single-sampled.
    TIntermBinary *singleSampleCondition = new TIntermBinary(
        EOpLessThanEqual, new TIntermSymbol(angleNumSamplesVar), CreateIndexNode(1));

    // If != 0, meaning at least one bit was set in the mask.
    TIntermBinary *sampleZeroSet =
        new TIntermBinary(EOpNotEqual, sampleMaskBitZero(angleSampleMask), CreateIndexNode(0));

    // This (0xFFFFFFFF) will be used if sampleZeroSet is true to indicate full coverage.
    TIntermBlock *forceFullMaskBlock = new TIntermBlock();
    forceFullMaskBlock->appendStatement(new TIntermBinary(
        EOpAssign, sampleMaskElement(angleSampleMask), CreateIndexNode(0xFFFFFFFF)));

    // Use '0' if sampleZeroSet is false, meaning no bits were set in the mask.
    TIntermBlock *forceZeroBlock = new TIntermBlock();
    forceZeroBlock->appendStatement(
        new TIntermBinary(EOpAssign, sampleMaskElement(angleSampleMask), CreateIndexNode(0)));

    TIntermIfElse *updatedMask =
        new TIntermIfElse(sampleZeroSet, forceFullMaskBlock, forceZeroBlock);

    TIntermBlock *thenBlock = new TIntermBlock();
    thenBlock->appendStatement(updatedMask);

    TIntermBlock *finalBlock = new TIntermBlock();
    // Inject the updated block, if single-sample configuration.
    finalBlock->appendStatement(new TIntermIfElse(singleSampleCondition, thenBlock, nullptr));

    // Finally write the updated value back into gl_SampleMask.
    finalBlock->appendStatement(new TIntermBinary(EOpAssign, sampleMaskElement(glSampleMaskVar),
                                                  sampleMaskElement(angleSampleMask)));

    if (!RunAtTheEndOfShader(compiler, root, finalBlock, symbolTable))
    {
        return false;
    }
    return true;
}

bool FixSingleSampleMaskIn(TCompiler *compiler, TIntermBlock *root, TSymbolTable *symbolTable)
{
    const TIntermSymbol *glSampleMaskInSymbol =
        FindSymbolNode(root, ImmutableString("gl_SampleMaskIn"));
    if (!glSampleMaskInSymbol)
    {
        return true;
    }

    // Early-return when gl_NumSamples is absent
    const TVariable *glNumSamplesVar = static_cast<const TVariable *>(
        symbolTable->findBuiltIn(ImmutableString("gl_NumSamples"), compiler->getShaderVersion()));
    if (!glNumSamplesVar)
    {
        return true;
    }

    const TVariable *angleNumSamplesVar = RedeclareNumSamples(compiler, root, symbolTable);
    if (!angleNumSamplesVar)
    {
        return false;
    }

    const TVariable *glSampleMaskInVar = &glSampleMaskInSymbol->variable();
    TType *angleSampleMaskType         = new TType(glSampleMaskInVar->getType());
    angleSampleMaskType->setQualifier(EvqGlobal);
    const ImmutableString kAngleSampleMaskInName("angle_SampleMaskIn");
    const TVariable *angleSampleMaskIn = new TVariable(
        symbolTable, kAngleSampleMaskInName, angleSampleMaskType, SymbolType::AngleInternal);

    DeclareGlobalVariable(root, angleSampleMaskIn);

    // angle_SampleMaskIn replaces the built-in gl_SampleMaskIn
    if (!ReplaceVariable(compiler, root, glSampleMaskInVar, angleSampleMaskIn))
    {
        return false;
    }

    // Each shader only has a single 32-bit entry exposed through gl_SampleMaskIn[0].
    auto sampleMaskElement = [](const TVariable *var) -> TIntermBinary * {
        return new TIntermBinary(EOpIndexDirect, new TIntermSymbol(var), CreateIndexNode(0));
    };

    TIntermBlock *initializationBlock = new TIntermBlock();

    // Copy the incoming sample mask and then tweak it below.
    TIntermBinary *copyOriginal = new TIntermBinary(EOpAssign, sampleMaskElement(angleSampleMaskIn),
                                                    sampleMaskElement(glSampleMaskInVar));
    initializationBlock->appendStatement(copyOriginal);

    TIntermBinary *singleSampleCondition = new TIntermBinary(
        EOpLessThanEqual, new TIntermSymbol(angleNumSamplesVar), CreateIndexNode(1));

    TIntermBinary *maskIsNonZero =
        new TIntermBinary(EOpNotEqual, sampleMaskElement(angleSampleMaskIn), CreateIndexNode(0));

    const TIntermSymbol *glSampleIDSymbol = FindSymbolNode(root, ImmutableString("gl_SampleID"));
    const TVariable *glSampleIDVar = glSampleIDSymbol ? &glSampleIDSymbol->variable() : nullptr;

    TIntermTyped *singleSampleBitValue = nullptr;
    if (glSampleIDVar)
    {
        singleSampleBitValue = new TIntermBinary(EOpBitShiftLeft, CreateIndexNode(1),
                                                 new TIntermSymbol(glSampleIDVar));
    }
    else
    {
        singleSampleBitValue = CreateIndexNode(1);
    }

    TIntermBlock *forceOneBlock = new TIntermBlock();
    forceOneBlock->appendStatement(
        new TIntermBinary(EOpAssign, sampleMaskElement(angleSampleMaskIn), singleSampleBitValue));

    TIntermBlock *forceZeroBlock = new TIntermBlock();
    forceZeroBlock->appendStatement(
        new TIntermBinary(EOpAssign, sampleMaskElement(angleSampleMaskIn), CreateIndexNode(0)));

    // angle_SampleMaskIn[0] should become 1 or 0.
    // If the original mask was non-zero, it assigns 1; otherwise it assigns 0.
    TIntermIfElse *clampMask = new TIntermIfElse(maskIsNonZero, forceOneBlock, forceZeroBlock);

    TIntermBlock *thenBlock = new TIntermBlock();
    thenBlock->appendStatement(clampMask);

    // Only run this clamp path when the draw framebuffer is single-sampled.
    initializationBlock->appendStatement(
        new TIntermIfElse(singleSampleCondition, thenBlock, nullptr));

    // Inject the initializationBlock at the start of fragment shader via
    // RunAtTheBeginningOfShader(), so the clamped mask is in place before user code executes.
    if (!RunAtTheBeginningOfShader(compiler, root, initializationBlock))
    {
        return false;
    }

    return true;
}

}  // namespace

TranslatorESSL::TranslatorESSL(sh::GLenum type, ShShaderSpec spec)
    : TCompiler(type, spec, SH_ESSL_OUTPUT)
{}

void TranslatorESSL::initBuiltInFunctionEmulator(BuiltInFunctionEmulator *emu,
                                                 const ShCompileOptions &compileOptions)
{
    if (compileOptions.emulateAtan2FloatFunction)
    {
        InitBuiltInAtanFunctionEmulatorForGLSLWorkarounds(emu);
    }
}

bool TranslatorESSL::translate(TIntermBlock *root,
                               const ShCompileOptions &compileOptions,
                               PerformanceDiagnostics * /*perfDiagnostics*/)
{
    TInfoSinkBase &sink = getInfoSink().obj;

    int shaderVer = getShaderVersion();  // Frontend shader version.
    if (shaderVer == 300)
    {
        // Although ANGLE supports all these extensions with ESSL 3.00,
        // some drivers may support the required functionality only
        // with ESSL 3.10.
        const bool hasExtensionsThatMayRequireES31 =
            getResources().EXT_clip_cull_distance || getResources().ANGLE_clip_cull_distance ||
            getResources().NV_shader_noperspective_interpolation ||
            getResources().OES_shader_multisample_interpolation ||
            getResources().ANGLE_texture_multisample ||
            getResources().OES_texture_storage_multisample_2d_array;

        // When PLS is implemented with shader images,
        // ESSL 3.10 output is required.
        const bool usesShaderImagesForPLS =
            hasPixelLocalStorageUniforms() &&
            compileOptions.pls.type == ShPixelLocalStorageType::ImageLoadStore;

        if (hasExtensionsThatMayRequireES31 || usesShaderImagesForPLS)
        {
            shaderVer = 310;
        }
    }
    if (shaderVer > 100)
    {
        sink << "#version " << shaderVer << " es\n";
    }

    // Write built-in extension behaviors.
    writeExtensionBehavior(compileOptions);

    // Write pragmas after extensions because some drivers consider pragmas
    // like non-preprocessor tokens.
    WritePragma(sink, compileOptions, getPragma());

    if (!RecordConstantPrecision(this, root, &getSymbolTable()))
    {
        return false;
    }

    // Write emulated built-in functions if needed.
    if (!getBuiltInFunctionEmulator().isOutputEmpty())
    {
        sink << "// BEGIN: Generated code for built-in function emulation\n\n";
        if (getShaderType() == GL_FRAGMENT_SHADER)
        {
            sink << "#if defined(GL_FRAGMENT_PRECISION_HIGH)\n"
                 << "#define emu_precision highp\n"
                 << "#else\n"
                 << "#define emu_precision mediump\n"
                 << "#endif\n\n";
        }
        else
        {
            sink << "#define emu_precision highp\n";
        }

        getBuiltInFunctionEmulator().outputEmulatedFunctions(sink);
        sink << "// END: Generated code for built-in function emulation\n\n";
    }

    if (getShaderType() == GL_VERTEX_SHADER)
    {
        // Emulate GL_CLIP_DISTANCEi_EXT state if needed
        if (mMetadataFlags[MetadataFlags::HasClipDistance] &&
            compileOptions.emulateClipDistanceState)
        {
            constexpr const ImmutableString kClipDistanceEnabledName("angle_ClipDistanceEnabled");

            const TType *type = StaticType::Get<EbtUInt, EbpLow, EvqUniform, 1, 1>();
            const TVariable *clipDistanceEnabled = new TVariable(
                &getSymbolTable(), kClipDistanceEnabledName, type, SymbolType::AngleInternal);
            const TIntermSymbol *clipDistanceEnabledSymbol = new TIntermSymbol(clipDistanceEnabled);

            // AngleInternal variables don't get collected
            ShaderVariable uniform;
            uniform.name          = kClipDistanceEnabledName.data();
            uniform.mappedName    = kClipDistanceEnabledName.data();
            uniform.type          = GLVariableType(*type);
            uniform.precision     = GLVariablePrecision(*type);
            uniform.staticUse     = true;
            uniform.active        = true;
            uniform.binding       = type->getLayoutQualifier().binding;
            uniform.location      = type->getLayoutQualifier().location;
            uniform.offset        = type->getLayoutQualifier().offset;
            uniform.rasterOrdered = type->getLayoutQualifier().rasterOrdered;
            uniform.readonly      = type->getMemoryQualifier().readonly;
            uniform.writeonly     = type->getMemoryQualifier().writeonly;
            mUniforms.push_back(uniform);

            DeclareGlobalVariable(root, clipDistanceEnabled);
            if (!ZeroDisabledClipDistanceAssignments(this, root, &getSymbolTable(), getShaderType(),
                                                     clipDistanceEnabledSymbol))
                return false;

            // The previous operation always redeclares gl_ClipDistance
            if (!DeclarePerVertexBlocks(this, root, &getSymbolTable(), nullptr, nullptr))
                return false;
        }
        else if (areClipDistanceOrCullDistanceUsed() &&
                 (IsExtensionEnabled(getExtensionBehavior(), TExtension::EXT_clip_cull_distance) ||
                  IsExtensionEnabled(getExtensionBehavior(), TExtension::ANGLE_clip_cull_distance)))
        {
            // When clip distance state emulation is not needed,
            // the redeclared extension built-ins still should be moved to gl_PerVertex
            if (!DeclarePerVertexBlocks(this, root, &getSymbolTable(), nullptr, nullptr))
                return false;
        }

        if (compileOptions.emulateClipOrigin)
        {
            if (!EmulateClipOrigin(this, root, &getSymbolTable()))
            {
                return false;
            }
        }
    }

    if (getShaderType() == GL_FRAGMENT_SHADER)
    {
        if (!FixSingleSampleMask(this, root, &getSymbolTable()))
        {
            return false;
        }
        if (!FixSingleSampleMaskIn(this, root, &getSymbolTable()))
        {
            return false;
        }

        EmitEarlyFragmentTestsGLSL(*this, sink);
        WriteFragmentShaderLayoutQualifiers(sink, getAdvancedBlendEquations());
    }

    if (getShaderType() == GL_COMPUTE_SHADER)
    {
        EmitWorkGroupSizeGLSL(*this, sink);
    }

    if (getShaderType() == GL_GEOMETRY_SHADER_EXT)
    {
        WriteGeometryShaderLayoutQualifiers(
            sink, getGeometryShaderInputPrimitiveType(), getGeometryShaderInvocations(),
            getGeometryShaderOutputPrimitiveType(), getGeometryShaderMaxVertices());
    }

    // Write translated shader.
    TOutputESSL outputESSL(this, sink, compileOptions);

    root->traverse(&outputESSL);

    return true;
}

bool TranslatorESSL::shouldFlattenPragmaStdglInvariantAll()
{
    // If following the spec to the letter, we should not flatten this pragma.
    // However, the spec's wording means that the pragma applies only to outputs.
    // This contradicts the spirit of using the pragma,
    // because if the pragma is used in a vertex shader,
    // the only way to be able to link it to a fragment shader
    // is to manually qualify each of fragment shader's inputs as invariant.
    // Which defeats the purpose of this pragma - temporarily make all varyings
    // invariant for debugging.
    // Thus, we should be non-conformant to spec's letter here and flatten.
    return true;
}

void TranslatorESSL::writeExtensionBehavior(const ShCompileOptions &compileOptions)
{
    TInfoSinkBase &sink                   = getInfoSink().obj;
    const TExtensionBehavior &extBehavior = getExtensionBehavior();
    for (TExtensionBehavior::const_iterator iter = extBehavior.begin(); iter != extBehavior.end();
         ++iter)
    {
        if (iter->second != EBhUndefined)
        {
            const bool isMultiview = (iter->first == TExtension::OVR_multiview) ||
                                     (iter->first == TExtension::OVR_multiview2);
            if (getResources().NV_draw_buffers && iter->first == TExtension::EXT_draw_buffers)
            {
                sink << "#extension GL_NV_draw_buffers : " << GetBehaviorString(iter->second)
                     << "\n";
            }
            else if (isMultiview)
            {
                // Only either OVR_multiview OR OVR_multiview2 should be emitted.
                if ((iter->first != TExtension::OVR_multiview) ||
                    !IsExtensionEnabled(extBehavior, TExtension::OVR_multiview2))
                {
                    EmitMultiviewGLSL(*this, compileOptions, iter->first, iter->second, sink);
                }
            }
            else if (iter->first == TExtension::EXT_geometry_shader ||
                     iter->first == TExtension::OES_geometry_shader)
            {
                sink << "#ifdef GL_EXT_geometry_shader\n"
                     << "#extension GL_EXT_geometry_shader : " << GetBehaviorString(iter->second)
                     << "\n"
                     << "#elif defined GL_OES_geometry_shader\n"
                     << "#extension GL_OES_geometry_shader : " << GetBehaviorString(iter->second)
                     << "\n";
                if (iter->second == EBhRequire)
                {
                    sink << "#else\n"
                         << "#error \"No geometry shader extensions available.\" // Only generate "
                            "this if the extension is \"required\"\n";
                }
                sink << "#endif\n";
            }
            else if (iter->first == TExtension::ANGLE_multi_draw)
            {
                // Don't emit anything. This extension is emulated
                ASSERT(compileOptions.emulateGLDrawID);
                continue;
            }
            else if (iter->first == TExtension::ANGLE_base_vertex_base_instance_shader_builtin)
            {
                // Don't emit anything. This extension is emulated
                ASSERT(compileOptions.emulateGLBaseVertexBaseInstance);
                continue;
            }
            else if (iter->first == TExtension::EXT_clip_cull_distance ||
                     iter->first == TExtension::ANGLE_clip_cull_distance)
            {
                sink << "#extension GL_EXT_clip_cull_distance : " << GetBehaviorString(iter->second)
                     << "\n";
                if (areClipDistanceOrCullDistanceUsed())
                {
                    sink << "#extension GL_EXT_shader_io_blocks : "
                         << GetBehaviorString(iter->second) << "\n";
                }
            }
            else if (iter->first == TExtension::ANGLE_shader_pixel_local_storage)
            {
                if (compileOptions.pls.type == ShPixelLocalStorageType::FramebufferFetch)
                {
                    // Just enable the extension. Appropriate warnings will be generated by the
                    // frontend compiler for GL_ANGLE_shader_pixel_local_storage, if desired.
                    sink << "#extension GL_EXT_shader_framebuffer_fetch : enable\n";
                }
                continue;
            }
            else if (iter->first == TExtension::EXT_shader_framebuffer_fetch)
            {
                sink << "#extension GL_EXT_shader_framebuffer_fetch : "
                     << GetBehaviorString(iter->second) << "\n";
                continue;
            }
            else if (iter->first == TExtension::EXT_shader_framebuffer_fetch_non_coherent)
            {
                sink << "#extension GL_EXT_shader_framebuffer_fetch_non_coherent : "
                     << GetBehaviorString(iter->second) << "\n";
                continue;
            }
            else if (iter->first == TExtension::ANGLE_texture_multisample)
            {
                // Don't emit anything. This functionality is core in ESSL 3.10.
                continue;
            }
            else if (iter->first == TExtension::WEBGL_video_texture)
            {
                // Don't emit anything. This extension is emulated
                // TODO(crbug.com/776222): support external image.
                continue;
            }
            else
            {
                sink << "#extension " << GetExtensionNameString(iter->first) << " : "
                     << GetBehaviorString(iter->second) << "\n";
            }
        }
    }
}

}  // namespace sh
