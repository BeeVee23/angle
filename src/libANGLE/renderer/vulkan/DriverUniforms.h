//
// Copyright 2016 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// ContextVk.h:
//    Defines the class interface for ContextVk, implementing ContextImpl.
//

#ifndef LIBANGLE_RENDERER_VULKAN_DRIVER_UNIFORMS_H_
#define LIBANGLE_RENDERER_VULKAN_DRIVER_UNIFORMS_H_

#include <condition_variable>

#include "GLSLANG/ShaderLang.h"
#include "common/PackedEnums.h"
#include "libANGLE/RefCountObject.h"
#include "libANGLE/angletypes.h"
#include "libANGLE/renderer/vulkan/vk_renderer.h"

namespace
{
uint32_t MakeFlipUniform(bool flipX, bool flipY, bool invertViewport)
{
    // Create snorm values of either -1 or 1, based on whether flipping is enabled or not
    // respectively.
    constexpr uint8_t kSnormOne      = 0x7F;
    constexpr uint8_t kSnormMinusOne = 0x81;

    // .xy are flips for the fragment stage.
    uint32_t x = flipX ? kSnormMinusOne : kSnormOne;
    uint32_t y = flipY ? kSnormMinusOne : kSnormOne;

    // .zw are flips for the vertex stage.
    uint32_t z = x;
    uint32_t w = flipY != invertViewport ? kSnormMinusOne : kSnormOne;

    return x | y << 8 | z << 16 | w << 24;
}
}  // namespace

namespace rx
{
// For shader uniforms such as gl_DepthRange and the viewport size.
class GraphicsDriverUniforms
{
  public:
    GraphicsDriverUniforms() = default;

    void updateDepthRange(float nearPlane, float farPlane)
    {
        mUniformData.depthRange = {nearPlane, farPlane};
        mDirtyBits.set(DIRTY_BIT_DEPTH_RANGE);
    }

    void updateRenderArea(int width, int height)
    {
        static_assert(gl::IMPLEMENTATION_MAX_FRAMEBUFFER_SIZE <= 0xFFFF,
                      "Not enough bits for render area");
        static_assert(gl::IMPLEMENTATION_MAX_RENDERBUFFER_SIZE <= 0xFFFF,
                      "Not enough bits for render area");

        uint16_t renderAreaWidth, renderAreaHeight;
        SetBitField(renderAreaWidth, width);
        SetBitField(renderAreaHeight, height);
        mUniformData.renderArea = renderAreaHeight << 16 | renderAreaWidth;
        mDirtyBits.set(DIRTY_BIT_RENDER_AREA);
    }

    void updateflipXY(SurfaceRotation rotation,
                      bool viewportFlipped,
                      uint32_t numSamples,
                      uint32_t isLayered)
    {
        bool flipX = false;
        bool flipY = false;
        // Y-axis flipping only comes into play with the default framebuffer (i.e. a swapchain
        // image). For 0-degree rotation, an FBO or pbuffer could be the draw framebuffer, and so we
        // must check whether flipY should be positive or negative.  All other rotations, will be to
        // the default framebuffer, and so the value of isViewportFlipEnabledForDrawFBO() is assumed
        // true; the appropriate flipY value is chosen such that gl_FragCoord is positioned at the
        // lower-left corner of the window.
        switch (rotation)
        {
            case SurfaceRotation::Identity:
                flipY = viewportFlipped;
                break;
            case SurfaceRotation::Rotated90Degrees:
                ASSERT(viewportFlipped);
                break;
            case SurfaceRotation::Rotated180Degrees:
                ASSERT(viewportFlipped);
                flipX = true;
                break;
            case SurfaceRotation::Rotated270Degrees:
                ASSERT(viewportFlipped);
                flipX = true;
                flipY = true;
                break;
            default:
                UNREACHABLE();
                break;
        }

        mUniformData.flipXY = MakeFlipUniform(flipX, flipY, viewportFlipped);
        mDirtyBits.set(DIRTY_BIT_FLIP_XY);

        ASSERT((numSamples & ~sh::vk::kDriverUniformsMiscSampleCountMask) == 0);
        mUniformData.misc =
            swapXY |
            advancedBlendEquation << sh::vk::kDriverUniformsMiscAdvancedBlendEquationOffset |
            numSamples << sh::vk::kDriverUniformsMiscSampleCountOffset |
            enabledClipDistances << sh::vk::kDriverUniformsMiscEnabledClipPlanesOffset |
            transformDepth << sh::vk::kDriverUniformsMiscTransformDepthOffset |
            isLayered << sh::vk::kDriverUniformsMiscLayeredFramebufferOffset;
    }

    void updateAtomicCounterBufferOffset(vk::Renderer *renderer,
                                         size_t atomicCounterBufferCount,
                                         const gl::BufferVector &atomicCounterBuffers)
    {
        const VkDeviceSize offsetAlignment =
            renderer->getPhysicalDeviceProperties().limits.minStorageBufferOffsetAlignment;

        ASSERT(atomicCounterBufferCount <= mUniformData.acbBufferOffsets.size() * 4);

        for (uint32_t bufferIndex = 0; bufferIndex < atomicCounterBufferCount; ++bufferIndex)
        {
            uint32_t offsetDiff = 0;
            const gl::OffsetBindingPointer<gl::Buffer> *atomicCounterBuffer =
                &atomicCounterBuffers[bufferIndex];

            if (atomicCounterBuffer->get())
            {
                VkDeviceSize offset        = atomicCounterBuffer->getOffset();
                VkDeviceSize alignedOffset = (offset / offsetAlignment) * offsetAlignment;

                // GL requires the atomic counter buffer offset to be aligned with uint.
                ASSERT((offset - alignedOffset) % sizeof(uint32_t) == 0);
                offsetDiff = static_cast<uint32_t>((offset - alignedOffset) / sizeof(uint32_t));

                // We expect offsetDiff to fit in an 8-bit value.  The maximum difference is
                // minStorageBufferOffsetAlignment / 4, where minStorageBufferOffsetAlignment
                // currently has a maximum value of 256 on any device.
                ASSERT(offsetDiff < (1 << 8));
            }

            // The output array is already cleared prior to this call.
            ASSERT(bufferIndex % 4 != 0 || mUniformData.acbBufferOffsets[bufferIndex / 4] == 0);

            mUniformData.acbBufferOffsets[bufferIndex / 4] |= static_cast<uint8_t>(offsetDiff)
                                                              << ((bufferIndex % 4) * 8);
        }
        mDirtyBits.set(DIRTY_BIT_ATOMIC_COUNTER_BUFFER);
    }

    void updateEmulatedDitherControl(uint32_t emulatedDitherControl)
    {
        mUniformData.dither = emulatedDitherControl;
        mDirtyBits.set(DIRTY_BIT_EMULATED_DITHER_CONTROL);
    }

    void updateMisc(vk::Renderer *renderer)
    {
        FramebufferVk *drawFramebufferVk = getDrawFramebuffer();

        uint32_t advancedBlendEquation = 0;
        if (renderer->getFeatures().emulateAdvancedBlendEquations.enabled &&
            mState.isBlendEnabled())
        {
            // Pass the advanced blend equation to shader as-is.  If the equation is not one of the
            // advanced ones, 0 is expected.
            const gl::BlendStateExt &blendStateExt = mState.getBlendStateExt();
            if (blendStateExt.getUsesAdvancedBlendEquationMask().test(0))
            {
                advancedBlendEquation =
                    static_cast<uint32_t>(getState().getBlendStateExt().getEquationColorIndexed(0));
            }
        }

        const uint32_t swapXY               = IsRotatedAspectRatio(mCurrentRotationDrawFramebuffer);
        const uint32_t enabledClipDistances = mState.getEnabledClipDistances().bits();
        const uint32_t transformDepth = renderer->getFeatures().supportsDepthClipControl.enabled
                                            ? 0
                                            : !mState.isClipDepthModeZeroToOne();

        static_assert(angle::BitMask<uint32_t>(gl::IMPLEMENTATION_MAX_CLIP_DISTANCES) <=
                          sh::vk::kDriverUniformsMiscEnabledClipPlanesMask,
                      "Not enough bits for enabled clip planes");

        ASSERT((swapXY & ~sh::vk::kDriverUniformsMiscSwapXYMask) == 0);
        ASSERT((advancedBlendEquation & ~sh::vk::kDriverUniformsMiscAdvancedBlendEquationMask) ==
               0);
        ASSERT((enabledClipDistances & ~sh::vk::kDriverUniformsMiscEnabledClipPlanesMask) == 0);
        ASSERT((transformDepth & ~sh::vk::kDriverUniformsMiscTransformDepthMask) == 0);

        mUniformData.misc =
            swapXY |
            advancedBlendEquation << sh::vk::kDriverUniformsMiscAdvancedBlendEquationOffset |
            numSamples << sh::vk::kDriverUniformsMiscSampleCountOffset |
            enabledClipDistances << sh::vk::kDriverUniformsMiscEnabledClipPlanesOffset |
            transformDepth << sh::vk::kDriverUniformsMiscTransformDepthOffset |
            isLayered << sh::vk::kDriverUniformsMiscLayeredFramebufferOffset;
    }

  private:
    enum DirtyBitType
    {
        DIRTY_BIT_DEPTH_RANGE,
        DIRTY_BIT_RENDER_AREA,
        DIRTY_BIT_FLIP_XY,
        DIRTY_BIT_ATOMIC_COUNTER_BUFFER,
        DIRTY_BIT_EMULATED_DITHER_CONTROL,
        DIRTY_BIT_MAX,
    };
    using DirtyBits = angle::BitSet<DIRTY_BIT_MAX>;

    struct UniformData
    {
        // Contain packed 8-bit values for atomic counter buffer offsets.  These offsets are within
        // Vulkan's minStorageBufferOffsetAlignment limit and are used to support unaligned offsets
        // allowed in GL.
        std::array<uint32_t, 2> acbBufferOffsets;

        // .x is near, .y is far
        std::array<float, 2> depthRange;

        // Used to flip gl_FragCoord.  Packed uvec2
        uint32_t renderArea;

        // Packed vec4 of snorm8
        uint32_t flipXY;

        // Only the lower 16 bits used
        uint32_t dither;

        // Various bits of state:
        // - Surface rotation
        // - Advanced blend equation
        // - Sample count
        // - Enabled clip planes
        // - Depth transformation
        // - layered FBO
        uint32_t misc;
    } UniformData;

    static_assert(sizeof(UniformData) % (sizeof(uint32_t) * 4) == 0,
                  "GraphicsDriverUniforms should be 16bytes aligned");

    struct UniformData mUniformData;
    DirtyBits mDirtyBits;
};

// Only used when transform feedback is emulated.
struct XFBEmulationGraphicsDriverUniforms
{
    std::array<int32_t, 4> xfbBufferOffsets;
    int32_t xfbVerticesPerInstance;
    int32_t padding[3];
};
static_assert(sizeof(XFBEmulationGraphicsDriverUniforms) % (sizeof(uint32_t) * 4) == 0,
              "GraphicsDriverUniformsExtended should be 16bytes aligned");
// Driver uniforms are updated using push constants and Vulkan spec guarantees universal support for
// 128 bytes worth of push constants. For maximum compatibility ensure
// GraphicsDriverUniforms plus extended size are within that limit.
static_assert(sizeof(GraphicsDriverUniforms) + sizeof(XFBEmulationGraphicsDriverUniforms) <= 128,
              "Only 128 bytes are guaranteed for push constants");

struct ComputeDriverUniforms
{
    // Atomic counter buffer offsets with the same layout as in GraphicsDriverUniforms.
    std::array<uint32_t, 4> acbBufferOffsets;
};
}  // namespace rx
#endif  // LIBANGLE_RENDERER_VULKAN_DRIVER_UNIFORMS_H_
