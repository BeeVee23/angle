// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// UtilsWgpu.h:
//   Helper methods for the WebGPU backend.

#ifndef LIBANGLE_RENDERER_WGPU_UTILSWGPU_H_
#define LIBANGLE_RENDERER_WGPU_UTILSWGPU_H_

#include <map>
#include "libANGLE/renderer/wgpu/wgpu_utils.h"

namespace rx
{
class ContextWgpu;
namespace webgpu
{

enum class WgpuShader : uint32_t
{
    ImageCopy,
    ImageClear,
};

enum class WgpuCopyShaderFormatFlag : uint32_t
{
    SrcIsFloat    = 0x1,
    SrcIsSint     = 0x2,
    SrcIsUint     = 0x4,
    DstIsFloat    = 0x8,
    DstIsSint     = 0x10,
    DstIsUint     = 0x20,
    DstHasNoAlpha = 0x40,
};

class UtilsWgpu : angle::NonCopyable
{
  public:
    UtilsWgpu();
    ~UtilsWgpu();

    angle::Result copyImage(ContextWgpu *context,
                            webgpu::TextureViewHandle src,
                            webgpu::TextureViewHandle dst,
                            const WGPUExtent3D &size,
                            WGPUTextureFormat format,
                            bool flipY,
                            uint32_t flags);

  private:
    angle::Result getShaderModule(ContextWgpu *context,
                                  WgpuShader shaderId,
                                  uint32_t flags,
                                  webgpu::ShaderModuleHandle *shaderModuleOut);

    std::map<uint32_t, webgpu::ShaderModuleHandle> mShaderModuleCache;
};

}  // namespace webgpu
}  // namespace rx

#endif  // LIBANGLE_RENDERER_WGPU_UTILSWGPU_H_
