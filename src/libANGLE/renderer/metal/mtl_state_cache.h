//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// mtl_state_cache.h:
//    Defines the class interface for StateCache, RenderPipelineCache and various
//    C struct versions of Metal sampler, depth stencil, render pass, render pipeline descriptors.
//

#ifndef LIBANGLE_RENDERER_METAL_MTL_STATE_CACHE_H_
#define LIBANGLE_RENDERER_METAL_MTL_STATE_CACHE_H_

#import <Metal/Metal.h>

#include <unordered_map>

#include "common/hash_utils.h"
#include "libANGLE/State.h"
#include "libANGLE/angletypes.h"
#include "libANGLE/renderer/metal/mtl_common.h"
#include "libANGLE/renderer/metal/mtl_context_device.h"
#include "libANGLE/renderer/metal/mtl_resources.h"

static inline bool operator==(const MTLClearColor &lhs, const MTLClearColor &rhs);

namespace angle
{
struct FeaturesMtl;
}

namespace rx
{
class ContextMtl;

namespace mtl
{

struct alignas(1) StencilDesc
{
    void reset() { *this = {}; }
    bool operator==(const StencilDesc &rhs) const;
    size_t hash() const;

    // Use uint8_t instead of MTLStencilOperation to compact space
    uint8_t stencilFailureOperation : 3   = static_cast<uint8_t>(MTLStencilOperationKeep);
    uint8_t depthFailureOperation : 3     = static_cast<uint8_t>(MTLStencilOperationKeep);
    uint8_t depthStencilPassOperation : 3 = static_cast<uint8_t>(MTLStencilOperationKeep);

    // Use uint8_t instead of MTLCompareFunction to compact space
    uint8_t stencilCompareFunction : 3 = static_cast<uint8_t>(MTLCompareFunctionAlways);

    uint8_t readMask  = mtl::kStencilMaskAll;
    uint8_t writeMask = mtl::kStencilMaskAll;
};

inline bool StencilDesc::operator==(const StencilDesc &rhs) const
{
    return stencilFailureOperation == rhs.stencilFailureOperation &&
           depthFailureOperation == rhs.depthFailureOperation &&
           depthStencilPassOperation == rhs.depthStencilPassOperation &&
           stencilCompareFunction == rhs.stencilCompareFunction && readMask == rhs.readMask &&
           writeMask == rhs.writeMask;
}

inline size_t StencilDesc::hash() const
{
    return angle::HashMultiple(stencilFailureOperation, depthFailureOperation,
                               depthStencilPassOperation, stencilCompareFunction, readMask,
                               writeMask);
}

struct alignas(4) DepthStencilDesc
{
    // Default is depth/stencil test disabled. Depth/stencil write enabled.
    void reset() { *this = {}; }

    bool operator==(const DepthStencilDesc &rhs) const;
    size_t hash() const;

    void updateDepthTestEnabled(const gl::DepthStencilState &dsState);
    void updateDepthWriteEnabled(const gl::DepthStencilState &dsState);
    void updateDepthCompareFunc(const gl::DepthStencilState &dsState);
    void updateStencilTestEnabled(const gl::DepthStencilState &dsState);
    void updateStencilFrontOps(const gl::DepthStencilState &dsState);
    void updateStencilBackOps(const gl::DepthStencilState &dsState);
    void updateStencilFrontFuncs(const gl::DepthStencilState &dsState);
    void updateStencilBackFuncs(const gl::DepthStencilState &dsState);
    void updateStencilFrontWriteMask(const gl::DepthStencilState &dsState);
    void updateStencilBackWriteMask(const gl::DepthStencilState &dsState);

    StencilDesc backFaceStencil;
    StencilDesc frontFaceStencil;

    // Use uint8_t instead of MTLCompareFunction to compact space
    uint8_t depthCompareFunction : 3 = static_cast<uint8_t>(MTLCompareFunctionAlways);
    uint8_t depthWriteEnabled : 1    = true;
};

inline bool DepthStencilDesc::operator==(const DepthStencilDesc &rhs) const
{
    return backFaceStencil == rhs.backFaceStencil && frontFaceStencil == rhs.frontFaceStencil &&
           depthCompareFunction == rhs.depthCompareFunction &&
           depthWriteEnabled == rhs.depthWriteEnabled;
}

inline size_t DepthStencilDesc::hash() const
{
    return angle::HashMultiple(backFaceStencil, frontFaceStencil, depthCompareFunction,
                               static_cast<bool>(depthWriteEnabled));
}

struct alignas(4) SamplerDesc
{
    SamplerDesc()                       = default;
    SamplerDesc(const SamplerDesc &src) = default;
    SamplerDesc(SamplerDesc &&src)      = default;

    explicit SamplerDesc(const gl::SamplerState &glState);
    SamplerDesc &operator=(const SamplerDesc &src) = default;
    SamplerDesc &operator=(SamplerDesc &&src)      = default;

    // Set default values. All filters are nearest, and addresModes are clamp to edge.
    void reset() { *this = {}; }

    bool operator==(const SamplerDesc &rhs) const;
    size_t hash() const;

    // Use uint8_t instead of MTLSamplerAddressMode to compact space
    uint8_t rAddressMode : 3 = static_cast<uint8_t>(MTLSamplerAddressModeClampToEdge);
    uint8_t sAddressMode : 3 = static_cast<uint8_t>(MTLSamplerAddressModeClampToEdge);
    uint8_t tAddressMode : 3 = static_cast<uint8_t>(MTLSamplerAddressModeClampToEdge);

    // Use uint8_t instead of MTLSamplerMinMagFilter to compact space
    uint8_t minFilter : 1 = static_cast<uint8_t>(MTLSamplerMinMagFilterNearest);
    uint8_t magFilter : 1 = static_cast<uint8_t>(MTLSamplerMinMagFilterNearest);
    uint8_t mipFilter : 2 = static_cast<uint8_t>(MTLSamplerMipFilterNearest);

    uint8_t maxAnisotropy : 5 = 1;

    // Use uint8_t instead of MTLCompareFunction to compact space
    uint8_t compareFunction : 3 = static_cast<uint8_t>(MTLCompareFunctionNever);
};

inline bool SamplerDesc::operator==(const SamplerDesc &rhs) const
{
    return rAddressMode == rhs.rAddressMode && sAddressMode == rhs.sAddressMode &&
           tAddressMode == rhs.tAddressMode && minFilter == rhs.minFilter &&
           magFilter == rhs.magFilter && mipFilter == rhs.mipFilter &&
           maxAnisotropy == rhs.maxAnisotropy && compareFunction == rhs.compareFunction;
}

inline size_t SamplerDesc::hash() const
{
    return angle::HashMultiple(rAddressMode, sAddressMode, tAddressMode, minFilter, magFilter,
                               mipFilter, maxAnisotropy, compareFunction);
}

struct VertexAttributeDesc
{
    bool operator==(const VertexAttributeDesc &rhs) const;
    inline bool operator!=(const VertexAttributeDesc &rhs) const { return !(*this == rhs); }
    size_t hash() const;

    // Use uint8_t instead of MTLVertexFormat to compact space
    uint8_t format : 6 = 0;
    // Offset is only used for default attributes buffer. So 8 bits are enough.
    uint8_t offset : 8      = 0;
    uint8_t bufferIndex : 5 = 0;
};

inline bool VertexAttributeDesc::operator==(const VertexAttributeDesc &rhs) const
{
    return format == rhs.format && offset == rhs.offset && bufferIndex == rhs.bufferIndex;
}

inline size_t VertexAttributeDesc::hash() const
{
    return angle::HashMultiple(format, offset, bufferIndex);
}

struct VertexBufferLayoutDesc
{
    bool operator==(const VertexBufferLayoutDesc &rhs) const;
    inline bool operator!=(const VertexBufferLayoutDesc &rhs) const { return !(*this == rhs); }
    size_t hash() const;

    uint32_t stepRate = 0;
    uint32_t stride   = 0;

    // Use uint8_t instead of MTLVertexStepFunction to compact space
    uint8_t stepFunction = static_cast<uint8_t>(MTLVertexStepFunctionConstant);
};

inline bool VertexBufferLayoutDesc::operator==(const VertexBufferLayoutDesc &rhs) const
{
    return stepRate == rhs.stepRate && stride == rhs.stride && stepFunction == rhs.stepFunction;
}

inline size_t VertexBufferLayoutDesc::hash() const
{
    return angle::HashMultiple(stepRate, stride, stepFunction);
}

struct VertexDesc
{
    bool operator==(const VertexDesc &rhs) const;
    size_t hash() const;

    VertexAttributeDesc attributes[kMaxVertexAttribs];
    VertexBufferLayoutDesc layouts[kMaxVertexAttribs];

    uint8_t numAttribs       = 0;
    uint8_t numBufferLayouts = 0;
};

inline bool VertexDesc::operator==(const VertexDesc &rhs) const
{
    if (numAttribs != rhs.numAttribs || numBufferLayouts != rhs.numBufferLayouts)
        return false;
    for (uint8_t i = 0; i < numAttribs; ++i)
    {
        if (attributes[i] != rhs.attributes[i])
            return false;
    }
    for (uint8_t i = 0; i < numBufferLayouts; ++i)
    {
        if (layouts[i] != rhs.layouts[i])
            return false;
    }
    return true;
}

inline size_t VertexDesc::hash() const
{
    size_t hash = 0;
    angle::HashCombine(hash, numAttribs);
    angle::HashCombine(hash, numBufferLayouts);
    for (uint8_t i = 0; i < numAttribs; ++i)
    {
        angle::HashCombine(hash, attributes[i]);
    }
    for (uint8_t i = 0; i < numBufferLayouts; ++i)
    {
        angle::HashCombine(hash, layouts[i]);
    }
    return hash;
}

struct BlendDesc
{
    bool operator==(const BlendDesc &rhs) const;
    size_t hash() const;

    // Set default values
    void reset() { *this = {}; }
    void reset(MTLColorWriteMask mask)
    {
        reset();
        writeMask = mask;
    }

    void updateWriteMask(uint8_t angleMask);

    // Use uint8_t instead of MTLColorWriteMask to compact space
    uint8_t writeMask : 4 = static_cast<uint8_t>(MTLColorWriteMaskAll);

    // Use uint8_t instead of MTLBlendOperation to compact space
    uint8_t alphaBlendOperation : 3 = static_cast<uint8_t>(MTLBlendOperationAdd);
    uint8_t rgbBlendOperation : 3   = static_cast<uint8_t>(MTLBlendOperationAdd);

    // Use uint8_t instead of MTLBlendFactor to compact space
    uint8_t destinationAlphaBlendFactor : 5 = static_cast<uint8_t>(MTLBlendFactorZero);
    uint8_t destinationRGBBlendFactor : 5   = static_cast<uint8_t>(MTLBlendFactorZero);
    uint8_t sourceAlphaBlendFactor : 5      = static_cast<uint8_t>(MTLBlendFactorOne);
    uint8_t sourceRGBBlendFactor : 5        = static_cast<uint8_t>(MTLBlendFactorOne);

    uint8_t blendingEnabled : 1 = false;
};

inline bool BlendDesc::operator==(const BlendDesc &rhs) const
{
    return writeMask == rhs.writeMask && alphaBlendOperation == rhs.alphaBlendOperation &&
           rgbBlendOperation == rhs.rgbBlendOperation &&
           destinationAlphaBlendFactor == rhs.destinationAlphaBlendFactor &&
           destinationRGBBlendFactor == rhs.destinationRGBBlendFactor &&
           sourceAlphaBlendFactor == rhs.sourceAlphaBlendFactor &&
           sourceRGBBlendFactor == rhs.sourceRGBBlendFactor &&
           blendingEnabled == rhs.blendingEnabled;
}

inline size_t BlendDesc::hash() const
{
    return angle::HashMultiple(writeMask, alphaBlendOperation, rgbBlendOperation,
                               destinationAlphaBlendFactor, destinationRGBBlendFactor,
                               sourceAlphaBlendFactor, sourceRGBBlendFactor,
                               static_cast<bool>(blendingEnabled));
}

using BlendDescArray = std::array<BlendDesc, kMaxRenderTargets>;
using WriteMaskArray = std::array<uint8_t, kMaxRenderTargets>;

struct alignas(2) RenderPipelineColorAttachmentDesc : public BlendDesc
{
    bool operator==(const RenderPipelineColorAttachmentDesc &rhs) const;
    inline bool operator!=(const RenderPipelineColorAttachmentDesc &rhs) const
    {
        return !(*this == rhs);
    }
    size_t hash() const;

    // Set default values
    void reset() { *this = {}; }
    void reset(MTLPixelFormat format)
    {
        reset();
        pixelFormat = format;
    }
    void reset(MTLPixelFormat format, MTLColorWriteMask writeMask);
    void reset(MTLPixelFormat format, const BlendDesc &blendDesc);

    // Use uint16_t instead of MTLPixelFormat to compact space
    uint16_t pixelFormat = static_cast<uint16_t>(MTLPixelFormatInvalid);
};

inline bool RenderPipelineColorAttachmentDesc::operator==(
    const RenderPipelineColorAttachmentDesc &rhs) const
{
    return BlendDesc::operator==(rhs) && pixelFormat == rhs.pixelFormat;
}

inline size_t RenderPipelineColorAttachmentDesc::hash() const
{
    size_t hash = BlendDesc::hash();
    angle::HashCombine(hash, pixelFormat);
    return hash;
}

struct RenderPipelineOutputDesc
{
    bool operator==(const RenderPipelineOutputDesc &rhs) const;
    size_t hash() const;

    void updateEnabledDrawBuffers(gl::DrawBufferMask enabledBuffers);

    std::array<RenderPipelineColorAttachmentDesc, kMaxRenderTargets> colorAttachments;

    // Use uint16_t instead of MTLPixelFormat to compact space
    uint16_t depthAttachmentPixelFormat   = 0;
    uint16_t stencilAttachmentPixelFormat = 0;
    uint16_t numColorAttachments          = 0;
    uint16_t rasterSampleCount            = 1;
};

enum class RenderPipelineRasterization : uint8_t
{
    // This flag is used for vertex shader not writing any stage output (e.g gl_Position).
    // This will disable fragment shader stage. This is useful for transform feedback ouput vertex
    // shader.
    Disabled,

    // Fragment shader is enabled.
    Enabled,

    // This flag is for rasterization discard emulation when vertex shader still writes to stage
    // output. Disabled flag cannot be used in this case since Metal doesn't allow that. The
    // emulation would insert a code snippet to move gl_Position out of clip space's visible area to
    // simulate the discard.
    EmulatedDiscard,

    EnumCount,
};

template <typename T>
using RenderPipelineRasterStateMap = angle::PackedEnumMap<RenderPipelineRasterization, T>;

struct alignas(4) RenderPipelineDesc
{
    bool operator==(const RenderPipelineDesc &rhs) const;
    size_t hash() const;
    bool rasterizationEnabled() const;

    angle::ObjCPtr<MTLRenderPipelineDescriptor> createMetalDesc(
        id<MTLFunction> vertexShader,
        id<MTLFunction> fragmentShader) const;

    VertexDesc vertexDescriptor;

    RenderPipelineOutputDesc outputDescriptor;

    // Use uint8_t instead of MTLPrimitiveTopologyClass to compact space.
    uint8_t inputPrimitiveTopology : 2 = static_cast<uint8_t>(MTLPrimitiveTopologyClassUnspecified);
    uint8_t alphaToCoverageEnabled : 1 = false;

    // These flags are for emulation and do not correspond to any flags in
    // MTLRenderPipelineDescriptor descriptor. These flags should be used by
    // RenderPipelineCacheSpecializeShaderFactory.
    RenderPipelineRasterization rasterizationType : 2 = RenderPipelineRasterization::Enabled;
};

inline bool RenderPipelineDesc::operator==(const RenderPipelineDesc &rhs) const
{
    return vertexDescriptor == rhs.vertexDescriptor && outputDescriptor == rhs.outputDescriptor &&
           inputPrimitiveTopology == rhs.inputPrimitiveTopology &&
           alphaToCoverageEnabled == rhs.alphaToCoverageEnabled &&
           rasterizationType == rhs.rasterizationType;
}

inline size_t RenderPipelineDesc::hash() const
{
    return angle::HashMultiple(vertexDescriptor, outputDescriptor, inputPrimitiveTopology,
                               static_cast<bool>(alphaToCoverageEnabled), rasterizationType);
}

struct alignas(4) ProvokingVertexComputePipelineDesc
{
    bool operator==(const ProvokingVertexComputePipelineDesc &rhs) const;
    size_t hash() const;

    gl::PrimitiveMode primitiveMode = gl::PrimitiveMode::InvalidEnum;
    uint8_t elementType             = 0;
    bool primitiveRestartEnabled    = false;
    bool generateIndices            = false;
};

inline bool ProvokingVertexComputePipelineDesc::operator==(
    const ProvokingVertexComputePipelineDesc &rhs) const
{
    return primitiveMode == rhs.primitiveMode && elementType == rhs.elementType &&
           primitiveRestartEnabled == rhs.primitiveRestartEnabled &&
           generateIndices == rhs.generateIndices;
}

inline size_t ProvokingVertexComputePipelineDesc::hash() const
{
    return angle::HashMultiple(primitiveMode, elementType, primitiveRestartEnabled,
                               generateIndices);
}

struct RenderPassAttachmentDesc
{
    // Set default values
    void reset() { *this = {}; }

    bool equalIgnoreLoadStoreOptions(const RenderPassAttachmentDesc &other) const;
    bool operator==(const RenderPassAttachmentDesc &other) const;

    ANGLE_INLINE bool hasImplicitMSTexture() const { return implicitMSTexture.get(); }

    const TextureRef &getImplicitMSTextureIfAvailOrTexture() const
    {
        return hasImplicitMSTexture() ? implicitMSTexture : texture;
    }

    TextureRef texture;
    // Implicit multisample texture that will be rendered into and discarded at the end of
    // a render pass. Its result will be resolved into normal texture above.
    TextureRef implicitMSTexture;
    MipmapNativeLevel level = mtl::kZeroNativeMipLevel;
    uint32_t sliceOrDepth   = 0;

    // This attachment is blendable or not.
    bool blendable                           = false;
    MTLLoadAction loadAction                 = MTLLoadActionLoad;
    MTLStoreAction storeAction               = MTLStoreActionStore;
    MTLStoreActionOptions storeActionOptions = MTLStoreActionOptionNone;
};

struct RenderPassColorAttachmentDesc : public RenderPassAttachmentDesc
{
    inline bool operator==(const RenderPassColorAttachmentDesc &other) const
    {
        return RenderPassAttachmentDesc::operator==(other) && clearColor == other.clearColor;
    }
    inline bool operator!=(const RenderPassColorAttachmentDesc &other) const
    {
        return !(*this == other);
    }
    MTLClearColor clearColor = {0, 0, 0, 0};
};

struct RenderPassDepthAttachmentDesc : public RenderPassAttachmentDesc
{
    inline bool operator==(const RenderPassDepthAttachmentDesc &other) const
    {
        return RenderPassAttachmentDesc::operator==(other) && clearDepth == other.clearDepth;
    }
    inline bool operator!=(const RenderPassDepthAttachmentDesc &other) const
    {
        return !(*this == other);
    }

    double clearDepth = 1.0;
};

struct RenderPassStencilAttachmentDesc : public RenderPassAttachmentDesc
{
    inline bool operator==(const RenderPassStencilAttachmentDesc &other) const
    {
        return RenderPassAttachmentDesc::operator==(other) && clearStencil == other.clearStencil;
    }
    inline bool operator!=(const RenderPassStencilAttachmentDesc &other) const
    {
        return !(*this == other);
    }
    uint32_t clearStencil = 0;
};

//
// This is C++ equivalent of Objective-C MTLRenderPassDescriptor.
// We could use MTLRenderPassDescriptor directly, however, using C++ struct has benefits of fast
// copy, stack allocation, inlined comparing function, etc.
//
struct RenderPassDesc
{
    std::array<RenderPassColorAttachmentDesc, kMaxRenderTargets> colorAttachments;
    RenderPassDepthAttachmentDesc depthAttachment;
    RenderPassStencilAttachmentDesc stencilAttachment;

    void convertToMetalDesc(MTLRenderPassDescriptor *objCDesc,
                            uint32_t deviceMaxRenderTargets) const;

    // This will populate the RenderPipelineOutputDesc with default blend state and
    // MTLColorWriteMaskAll
    void populateRenderPipelineOutputDesc(RenderPipelineOutputDesc *outDesc) const;
    // This will populate the RenderPipelineOutputDesc with default blend state and the specified
    // MTLColorWriteMask
    void populateRenderPipelineOutputDesc(const WriteMaskArray &writeMaskArray,
                                          RenderPipelineOutputDesc *outDesc) const;
    // This will populate the RenderPipelineOutputDesc with the specified blend state
    void populateRenderPipelineOutputDesc(const BlendDescArray &blendDescArray,
                                          RenderPipelineOutputDesc *outDesc) const;

    bool equalIgnoreLoadStoreOptions(const RenderPassDesc &other) const;
    bool operator==(const RenderPassDesc &other) const;
    inline bool operator!=(const RenderPassDesc &other) const { return !(*this == other); }

    uint32_t numColorAttachments = 0;
    uint32_t rasterSampleCount   = 1;
    uint32_t defaultWidth        = 0;
    uint32_t defaultHeight       = 0;
};

}  // namespace mtl
}  // namespace rx

namespace std
{

template <>
struct hash<rx::mtl::StencilDesc>
{
    size_t operator()(const rx::mtl::StencilDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::DepthStencilDesc>
{
    size_t operator()(const rx::mtl::DepthStencilDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::SamplerDesc>
{
    size_t operator()(const rx::mtl::SamplerDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::VertexAttributeDesc>
{
    size_t operator()(const rx::mtl::VertexAttributeDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::VertexBufferLayoutDesc>
{
    size_t operator()(const rx::mtl::VertexBufferLayoutDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::VertexDesc>
{
    size_t operator()(const rx::mtl::VertexDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::BlendDesc>
{
    size_t operator()(const rx::mtl::BlendDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::RenderPipelineColorAttachmentDesc>
{
    size_t operator()(const rx::mtl::RenderPipelineColorAttachmentDesc &key) const
    {
        return key.hash();
    }
};

template <>
struct hash<rx::mtl::RenderPipelineOutputDesc>
{
    size_t operator()(const rx::mtl::RenderPipelineOutputDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::RenderPipelineDesc>
{
    size_t operator()(const rx::mtl::RenderPipelineDesc &key) const { return key.hash(); }
};

template <>
struct hash<rx::mtl::ProvokingVertexComputePipelineDesc>
{
    size_t operator()(const rx::mtl::ProvokingVertexComputePipelineDesc &key) const
    {
        return key.hash();
    }
};

}  // namespace std

namespace rx
{
namespace mtl
{

class StateCache final : angle::NonCopyable
{
  public:
    StateCache(const angle::FeaturesMtl &features);
    ~StateCache();

    // Null depth stencil state has depth/stecil read & write disabled.
    angle::ObjCPtr<id<MTLDepthStencilState>> getNullDepthStencilState(
        const mtl::ContextDevice &device);
    angle::ObjCPtr<id<MTLDepthStencilState>> getDepthStencilState(const mtl::ContextDevice &device,
                                                                  const DepthStencilDesc &desc);
    angle::ObjCPtr<id<MTLSamplerState>> getSamplerState(const mtl::ContextDevice &device,
                                                        const SamplerDesc &desc);
    // Null sampler state uses default SamplerDesc
    angle::ObjCPtr<id<MTLSamplerState>> getNullSamplerState(ContextMtl *context);
    angle::ObjCPtr<id<MTLSamplerState>> getNullSamplerState(const mtl::ContextDevice &device);
    void clear();

  private:
    const angle::FeaturesMtl &mFeatures;

    angle::ObjCPtr<id<MTLDepthStencilState>> mNullDepthStencilState = nil;
    angle::HashMap<DepthStencilDesc, angle::ObjCPtr<id<MTLDepthStencilState>>> mDepthStencilStates;
    angle::HashMap<SamplerDesc, angle::ObjCPtr<id<MTLSamplerState>>> mSamplerStates;
};

}  // namespace mtl
}  // namespace rx

static inline bool operator==(const rx::mtl::VertexDesc &lhs, const rx::mtl::VertexDesc &rhs)
{
    if (lhs.numAttribs != rhs.numAttribs || lhs.numBufferLayouts != rhs.numBufferLayouts)
    {
        return false;
    }
    for (uint8_t i = 0; i < lhs.numAttribs; ++i)
    {
        if (lhs.attributes[i] != rhs.attributes[i])
        {
            return false;
        }
    }
    for (uint8_t i = 0; i < lhs.numBufferLayouts; ++i)
    {
        if (lhs.layouts[i] != rhs.layouts[i])
        {
            return false;
        }
    }
    return true;
}

static inline bool operator==(const MTLClearColor &lhs, const MTLClearColor &rhs)
{
    return lhs.red == rhs.red && lhs.green == rhs.green && lhs.blue == rhs.blue &&
           lhs.alpha == rhs.alpha;
}

#endif /* LIBANGLE_RENDERER_METAL_MTL_STATE_CACHE_H_ */
