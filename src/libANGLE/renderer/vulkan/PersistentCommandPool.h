//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// PersistentCommandPool.h:
//    Defines the class interface for PersistentCommandBuffer
//

#ifndef LIBANGLE_RENDERER_VULKAN_PERSISTENTCOMMANDPOOL_H_
#define LIBANGLE_RENDERER_VULKAN_PERSISTENTCOMMANDPOOL_H_

#include <vector>

#include "libANGLE/renderer/vulkan/vk_utils.h"
#include "libANGLE/renderer/vulkan/vk_wrapper.h"

namespace rx
{

namespace vk
{

class PersistentCommandPool final
{
  public:
    PersistentCommandPool();
    ~PersistentCommandPool();

    void destroy(VkDevice device);
    angle::Result init(ErrorContext *context,
                       ProtectionType protectionType,
                       uint32_t queueFamilyIndex);

    angle::Result allocate(ErrorContext *context, PrimaryCommandBuffer *commandBufferOut);

    void collect(ErrorContext *context, PrimaryCommandBuffer &&buffer)
    {
        mFreeBuffersNeedReset.emplace_back(std::move(buffer));
    }
    angle::Result collectAndReset(ErrorContext *context, PrimaryCommandBuffer &&buffer)
    {
        // VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT NOT set, The CommandBuffer
        // can still hold the memory resource
        ANGLE_VK_TRY(context, buffer.reset());

        mFreeBuffers.emplace_back(std::move(buffer));
        return angle::Result::Continue;
    }

    bool valid() const { return mCommandPool.valid(); }

  private:
    angle::Result allocateCommandBuffer(ErrorContext *context);

    std::deque<PrimaryCommandBuffer> mFreeBuffers;
    std::deque<PrimaryCommandBuffer> mFreeBuffersNeedReset;

    CommandPool mCommandPool;

    static const int kInitBufferNum = 2;
};

}  // namespace vk

}  // namespace rx

#endif
