// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// UtilsWgpu.cpp:
//   Helper methods for the WebGPU backend.
//

#include "libANGLE/renderer/wgpu/UtilsWgpu.h"

#include <sstream>
#include "libANGLE/renderer/wgpu/ContextWgpu.h"

namespace rx
{
namespace
{
constexpr char kImageCopy[] = R"(@vertex
fn vs_main(@builtin(vertex_index) vertex_index : u32) -> @builtin(position) vec4<f32> {
    var pos = array<vec2<f32>, 4>(
        vec2<f32>(-1.0, 1.0),
        vec2<f32>(-1.0, -1.0),
        vec2<f32>(1.0, 1.0),
        vec2<f32>(1.0, -1.0)
    );
    return vec4<f32>(pos[vertex_index], 0.0, 1.0);
}

@group(0) @binding(0) )";
}  // namespace

namespace webgpu
{

UtilsWgpu::UtilsWgpu() = default;

UtilsWgpu::~UtilsWgpu() = default;

angle::Result UtilsWgpu::getShaderModule(ContextWgpu *context,
                                         WgpuShader shaderId,
                                         uint32_t flags,
                                         webgpu::ShaderModuleHandle *shaderModuleOut)
{
    auto it = mShaderModuleCache.find(flags);
    if (it != mShaderModuleCache.end())
    {
        *shaderModuleOut = it->second;
        return angle::Result::Continue;
    }

    std::stringstream ss;
    if (shaderId == WgpuShader::ImageCopy)
    {
        ss << kImageCopy;

        std::string srcType;
        if (flags & static_cast<uint32_t>(WgpuCopyShaderFormatFlag::SrcIsFloat))
        {
            ss << "var t_source: texture_2d<f32>;\n";
            srcType = "vec4<f32>";
        }
        else if (flags & static_cast<uint32_t>(WgpuCopyShaderFormatFlag::SrcIsSint))
        {
            ss << "var t_source: texture_2d<i32>;\n";
            srcType = "vec4<i32>";
        }
        else
        {  // Uint
            ss << "var t_source: texture_2d<u32>;\n";
            srcType = "vec4<u32>";
        }

        ss << "\n@fragment\n";

        std::string dstType;
        if (flags & static_cast<uint32_t>(WgpuCopyShaderFormatFlag::DstIsFloat))
        {
            ss << "fn fs_main(@builtin(position) frag_coord: vec4<f32>) -> @location(0) vec4<f32> "
                  "{\n";
            dstType = "vec4<f32>";
        }
        else if (flags & static_cast<uint32_t>(WgpuCopyShaderFormatFlag::DstIsSint))
        {
            ss << "fn fs_main(@builtin(position) frag_coord: vec4<f32>) -> @location(0) vec4<i32> "
                  "{\n";
            dstType = "vec4<i32>";
        }
        else
        {  // Uint
            ss << "fn fs_main(@builtin(position) frag_coord: vec4<f32>) -> @location(0) vec4<u32> "
                  "{\n";
            dstType = "vec4<u32>";
        }

        ss << "    var texel_coords: vec2<i32> = vec2<i32>(floor(frag_coord.xy));\n";
        ss << "    var srcValue = textureLoad(t_source, texel_coords, 0);\n";
        if (flags & static_cast<uint32_t>(WgpuCopyShaderFormatFlag::DstHasNoAlpha))
        {
            ss << "    srcValue.a = 1.0;\n";
        }
        ss << "    return " << dstType << "(srcValue);\n";
        ss << "}\n";
    }
    else
    {
        UNREACHABLE();
    }

    std::string shaderSource      = ss.str();
    WGPUShaderSourceWGSL wgslDesc = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgslDesc.code                 = {shaderSource.c_str(), shaderSource.length()};

    WGPUShaderModuleDescriptor shaderModuleDescriptor = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    shaderModuleDescriptor.nextInChain                = &wgslDesc.chain;

    *shaderModuleOut = webgpu::ShaderModuleHandle::Acquire(
        context->getProcs(), context->getProcs()->deviceCreateShaderModule(
                                 context->getDevice().get(), &shaderModuleDescriptor));

    mShaderModuleCache[flags] = *shaderModuleOut;

    return angle::Result::Continue;
}

angle::Result UtilsWgpu::copyImage(ContextWgpu *context,
                                   webgpu::TextureViewHandle src,
                                   webgpu::TextureViewHandle dst,
                                   const WGPUExtent3D &size,
                                   WGPUTextureFormat format,
                                   bool flipY,
                                   uint32_t flags)
{
    webgpu::ShaderModuleHandle shaderModule;
    ANGLE_TRY(getShaderModule(context, WgpuShader::ImageCopy, flags, &shaderModule));

    // TODO: Cache pipelines as well.
    WGPURenderPipelineDescriptor pipelineDesc = {};
    pipelineDesc.primitive.topology           = WGPUPrimitiveTopology_TriangleStrip;
    pipelineDesc.multisample.count            = 1;

    pipelineDesc.vertex.bufferCount = 0;
    pipelineDesc.vertex.buffers     = nullptr;
    pipelineDesc.vertex.module      = shaderModule.get();
    pipelineDesc.vertex.entryPoint  = {"vs_main", sizeof("vs_main") - 1};

    WGPUFragmentState fragmentState       = {};
    fragmentState.module                  = shaderModule.get();
    fragmentState.entryPoint              = {"fs_main", sizeof("fs_main") - 1};
    WGPUColorTargetState colorTargetState = {};
    colorTargetState.format               = format;
    fragmentState.targetCount             = 1;
    fragmentState.targets                 = &colorTargetState;
    pipelineDesc.fragment                 = &fragmentState;

    webgpu::RenderPipelineHandle pipeline;
    WGPUDevice device = context->getDevice().get();
    pipeline          = webgpu::RenderPipelineHandle::Acquire(
        context->getProcs(),
        context->getProcs()->deviceCreateRenderPipeline(device, &pipelineDesc));

    WGPUBindGroupDescriptor bgDesc = {};
    WGPUBindGroupEntry bgEntry     = {};
    bgEntry.binding                = 0;
    bgEntry.textureView            = src.get();
    bgDesc.entryCount              = 1;
    bgDesc.entries                 = &bgEntry;
    bgDesc.layout = context->getProcs()->renderPipelineGetBindGroupLayout(pipeline.get(), 0);

    webgpu::BindGroupHandle bindGroup;
    bindGroup = webgpu::BindGroupHandle::Acquire(
        context->getProcs(), context->getProcs()->deviceCreateBindGroup(device, &bgDesc));

    webgpu::CommandEncoderHandle encoder;
    WGPUCommandEncoderDescriptor encoderDesc = {};
    encoder                                  = webgpu::CommandEncoderHandle::Acquire(
        context->getProcs(),
        context->getProcs()->deviceCreateCommandEncoder(context->getDevice().get(), &encoderDesc));

    WGPURenderPassColorAttachment colorAttachment = {};
    colorAttachment.view                          = dst.get();
    colorAttachment.loadOp                        = WGPULoadOp_Load;
    colorAttachment.storeOp                       = WGPUStoreOp_Store;
    colorAttachment.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;

    WGPURenderPassDescriptor passDesc = {};
    passDesc.colorAttachmentCount     = 1;
    passDesc.colorAttachments         = &colorAttachment;

    webgpu::RenderPassEncoderHandle pass;
    pass = webgpu::RenderPassEncoderHandle::Acquire(
        context->getProcs(),
        context->getProcs()->commandEncoderBeginRenderPass(encoder.get(), &passDesc));

    context->getProcs()->renderPassEncoderSetPipeline(pass.get(), pipeline.get());
    context->getProcs()->renderPassEncoderSetBindGroup(pass.get(), 0, bindGroup.get(), 0, nullptr);
    context->getProcs()->renderPassEncoderDraw(pass.get(), 4, 1, 0, 0);
    context->getProcs()->renderPassEncoderEnd(pass.get());

    webgpu::CommandBufferHandle commandBuffer;
    WGPUCommandBufferDescriptor cmdBufDesc = {};
    commandBuffer                          = webgpu::CommandBufferHandle::Acquire(
        context->getProcs(), context->getProcs()->commandEncoderFinish(encoder.get(), &cmdBufDesc));

    WGPUQueue queue = context->getQueue().get();
    context->getProcs()->queueSubmit(queue, 1, &commandBuffer.get());

    return angle::Result::Continue;
}

}  // namespace webgpu
}  // namespace rx
