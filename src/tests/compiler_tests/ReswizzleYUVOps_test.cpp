//
// Copyright 2026 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// ReswizzleYUVOps_test.cpp:
//   Test that the SPIR-V translator's YUV output reswizzle targets the correct fragment output
//   declaration even when a function-local variable shadows the output's name.
//

#include <map>
#include <set>

#include "GLSLANG/ShaderLang.h"
#include "angle_gl.h"
#include "common/spirv/spirv_instruction_parser_autogen.h"
#include "gtest/gtest.h"

namespace spirv = angle::spirv;

namespace
{
class ReswizzleYUVOpsTest : public testing::Test
{
  public:
    void SetUp() override
    {
        sh::InitBuiltInResources(&mResources);
        mResources.EXT_YUV_target = 1;
    }

    void TearDown() override { DestroyCompiler(); }

    void DestroyCompiler()
    {
        if (mCompiler)
        {
            sh::Destruct(mCompiler);
            mCompiler = nullptr;
        }
    }

    void InitializeCompiler()
    {
        DestroyCompiler();

        mCompiler = sh::ConstructCompiler(GL_FRAGMENT_SHADER, SH_GLES3_SPEC, SH_SPIRV_VULKAN_OUTPUT,
                                          &mResources);
        ASSERT_TRUE(mCompiler != nullptr) << "Compiler could not be constructed.";
    }

    testing::AssertionResult TestShaderCompile(const char *shaderSource)
    {
        const char *shaderStrings[] = {shaderSource};

        ShCompileOptions options        = {};
        options.objectCode              = true;
        options.removeInactiveVariables = true;

        bool success = sh::Compile(mCompiler, shaderStrings, 1, options);
        if (success)
        {
            return ::testing::AssertionSuccess();
        }
        return ::testing::AssertionFailure() << sh::GetInfoLog(mCompiler);
    }

    void CompileAndValidate(const char *shaderSource)
    {
        InitializeCompiler();
        ASSERT_TRUE(TestShaderCompile(shaderSource));

        const spirv::Blob &blob = sh::GetObjectBinaryBlob(mCompiler);
        ValidateVectorShuffleOperands(blob);
    }

    // Walks the SPIR-V module and verifies that every OpVectorShuffle's operands have a vector
    // result type, and that every OpStore stores a value whose type matches the pointer's
    // pointee type.
    void ValidateVectorShuffleOperands(const spirv::Blob &blob);

  private:
    ShBuiltInResources mResources;
    ShHandle mCompiler = nullptr;
};

void ReswizzleYUVOpsTest::ValidateVectorShuffleOperands(const spirv::Blob &blob)
{
    std::set<uint32_t> vectorTypeIds;
    std::map<uint32_t, uint32_t> pointerTypeToPointee;
    std::map<uint32_t, uint32_t> resultIdToType;

    size_t currentWord = spirv::kHeaderIndexInstructions;

    while (currentWord < blob.size())
    {
        uint32_t wordCount;
        spv::Op opCode;
        const uint32_t *instruction = &blob[currentWord];
        spirv::GetInstructionOpAndLength(instruction, &opCode, &wordCount);

        switch (opCode)
        {
            case spv::OpTypeVector:
            {
                spirv::IdResult id;
                spirv::IdRef componentType;
                spirv::LiteralInteger componentCount;
                spirv::ParseTypeVector(instruction, &id, &componentType, &componentCount);
                vectorTypeIds.insert(id);
                break;
            }
            case spv::OpTypePointer:
            {
                spirv::IdResult id;
                spv::StorageClass storageClass;
                spirv::IdRef pointee;
                spirv::ParseTypePointer(instruction, &id, &storageClass, &pointee);
                pointerTypeToPointee[id] = pointee;
                break;
            }
            case spv::OpVariable:
            {
                // OpVariable: word[1]=resultType (pointer type), word[2]=resultId
                resultIdToType[instruction[2]] = instruction[1];
                break;
            }
            case spv::OpLoad:
            {
                spirv::IdResultType resultType;
                spirv::IdResult resultId;
                spirv::IdRef pointer;
                spirv::ParseLoad(instruction, &resultType, &resultId, &pointer, nullptr);
                resultIdToType[resultId] = resultType;
                break;
            }
            case spv::OpVectorShuffle:
            {
                spirv::IdResultType resultType;
                spirv::IdResult resultId;
                spirv::IdRef vector1;
                spirv::IdRef vector2;
                spirv::LiteralIntegerList components;
                spirv::ParseVectorShuffle(instruction, &resultType, &resultId, &vector1, &vector2,
                                          &components);
                resultIdToType[resultId] = resultType;

                EXPECT_TRUE(vectorTypeIds.count(resultType) != 0)
                    << "OpVectorShuffle result type %" << uint32_t(resultType)
                    << " is not a vector type";

                for (const spirv::IdRef &operand : {vector1, vector2})
                {
                    auto it = resultIdToType.find(operand);
                    if (it != resultIdToType.end())
                    {
                        EXPECT_TRUE(vectorTypeIds.count(it->second) != 0)
                            << "OpVectorShuffle operand %" << uint32_t(operand)
                            << " has non-vector type %" << it->second;
                    }
                }
                break;
            }
            case spv::OpStore:
            {
                spirv::IdRef pointer;
                spirv::IdRef object;
                spirv::ParseStore(instruction, &pointer, &object, nullptr);

                auto pointerIt = resultIdToType.find(pointer);
                auto objectIt  = resultIdToType.find(object);
                if (pointerIt != resultIdToType.end() && objectIt != resultIdToType.end())
                {
                    auto pointeeIt = pointerTypeToPointee.find(pointerIt->second);
                    if (pointeeIt != pointerTypeToPointee.end())
                    {
                        EXPECT_EQ(pointeeIt->second, objectIt->second)
                            << "OpStore into pointer of type %" << pointeeIt->second
                            << " with value of type %" << objectIt->second;
                    }
                }
                break;
            }
            default:
                break;
        }

        currentWord += wordCount;
    }
}

// Test that the YUV output reswizzle is applied to the global fragment output, not to a
// function-local variable that happens to share its name.
TEST_F(ReswizzleYUVOpsTest, OutputShadowedByLocalMatrix)
{
    constexpr char kFS[] = R"(#version 300 es
#extension GL_EXT_YUV_target : require
precision mediump float;
layout(yuv) out vec4 color;
void main()
{
    color = vec4(1.0);
    mat4 color;
    color[0] = vec4(0.0);
})";

    CompileAndValidate(kFS);
}

// Same as above but the local that shadows the output is an array of vectors.
TEST_F(ReswizzleYUVOpsTest, OutputShadowedByLocalArray)
{
    constexpr char kFS[] = R"(#version 300 es
#extension GL_EXT_YUV_target : require
precision mediump float;
layout(yuv) out vec4 color;
void main()
{
    color = vec4(1.0);
    vec4 color[8];
    color[0] = vec4(0.0);
})";

    CompileAndValidate(kFS);
}

// Same as above but the local that shadows the output is a scalar.
TEST_F(ReswizzleYUVOpsTest, OutputShadowedByLocalScalar)
{
    constexpr char kFS[] = R"(#version 300 es
#extension GL_EXT_YUV_target : require
precision mediump float;
layout(yuv) out vec4 color;
void main()
{
    color = vec4(1.0);
    float color;
    color = 0.0;
})";

    CompileAndValidate(kFS);
}

// Baseline: a YUV output without any shadowing local should always be valid.
TEST_F(ReswizzleYUVOpsTest, OutputWithoutShadowing)
{
    constexpr char kFS[] = R"(#version 300 es
#extension GL_EXT_YUV_target : require
precision mediump float;
layout(yuv) out vec4 color;
void main()
{
    color = vec4(1.0);
})";

    CompileAndValidate(kFS);
}

}  // anonymous namespace
