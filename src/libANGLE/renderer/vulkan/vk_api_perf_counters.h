//
// Copyright 2025 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// vk_api_perf_counters:
//    Functionality for storing and collecting Vulkan API Performance Counters
//

#ifndef LIBANGLE_RENDERER_VULKAN_API_PERF_COUNTERS_H_
#define LIBANGLE_RENDERER_VULKAN_API_PERF_COUNTERS_H_

#include "common/PackedEnums.h"
#include "common/system_utils.h"

namespace rx
{
namespace vk
{
using VulkanApiGroupPerfCounters = angle::PackedEnumMap<angle::VulkanApiPerfCounterType, uint64_t>;
using VulkanApiPerfCounters =
    angle::PackedEnumMap<angle::VulkanApiPerfCounterGroup, VulkanApiGroupPerfCounters>;

// Returns counters for the current thread.
VulkanApiPerfCounters &GetCurrentThreadVulkanApiPerfCounters();

namespace priv
{
enum class VulkanApiPerfTimerState
{
    Disabled,
    CompilerEnabled,
    RuntimeEnabled,
};

template <VulkanApiPerfTimerState State>
class ScopedVulkanApiPerfTimerImpl;

template <>
class [[nodiscard]] ScopedVulkanApiPerfTimerImpl<VulkanApiPerfTimerState::Disabled> final
    : angle::NonCopyable
{
  public:
    static void TryEnable() {}
    static bool IsEnabled() { return false; }

    ANGLE_INLINE ScopedVulkanApiPerfTimerImpl(angle::VulkanApiPerfCounterGroup group) {}
};

class ScopedVulkanApiPerfTimerBase : angle::NonCopyable
{
  protected:
    ScopedVulkanApiPerfTimerBase()  = default;
    ~ScopedVulkanApiPerfTimerBase() = default;

    ANGLE_INLINE void beginScope(angle::VulkanApiPerfCounterGroup group)
    {
        mGroup     = group;
        mBeginTime = angle::GetPerformanceTimeNs();
    }

    ANGLE_INLINE void endScope() const
    {
        const uint64_t diff                       = (angle::GetPerformanceTimeNs() - mBeginTime);
        VulkanApiGroupPerfCounters &groupCounters = GetCurrentThreadVulkanApiPerfCounters()[mGroup];
        groupCounters[angle::VulkanApiPerfCounterType::WallTimeNs] += diff;
        ++groupCounters[angle::VulkanApiPerfCounterType::Samples];
    }

  private:
    angle::VulkanApiPerfCounterGroup mGroup;
    uint64_t mBeginTime;
};

template <>
class [[nodiscard]] ScopedVulkanApiPerfTimerImpl<VulkanApiPerfTimerState::CompilerEnabled> final
    : protected ScopedVulkanApiPerfTimerBase
{
  public:
    static void TryEnable() {}
    static bool IsEnabled() { return true; }

    ANGLE_INLINE ScopedVulkanApiPerfTimerImpl(angle::VulkanApiPerfCounterGroup group)
    {
        beginScope(group);
    }
    ANGLE_INLINE ~ScopedVulkanApiPerfTimerImpl() { endScope(); }
};

template <>
class [[nodiscard]] ScopedVulkanApiPerfTimerImpl<VulkanApiPerfTimerState::RuntimeEnabled> final
    : protected ScopedVulkanApiPerfTimerBase
{
  public:
    static void TryEnable() { sIsEnabled = true; }
    static bool IsEnabled() { return sIsEnabled; }

    ANGLE_INLINE ScopedVulkanApiPerfTimerImpl(angle::VulkanApiPerfCounterGroup group)
    {
        if (sIsEnabled)
        {
            beginScope(group);
        }
    }
    ANGLE_INLINE ~ScopedVulkanApiPerfTimerImpl()
    {
        if (sIsEnabled)
        {
            endScope();
        }
    }

  private:
    static bool sIsEnabled;
};
}  // namespace priv

#if ANGLE_VULKAN_API_PERF_COUNTERS_MODE != 0
#    if ANGLE_VULKAN_API_PERF_COUNTERS_MODE == 1
using ScopedVulkanApiPerfTimer =
    priv::ScopedVulkanApiPerfTimerImpl<priv::VulkanApiPerfTimerState::CompilerEnabled>;
#    elif ANGLE_VULKAN_API_PERF_COUNTERS_MODE == 2
using ScopedVulkanApiPerfTimer =
    priv::ScopedVulkanApiPerfTimerImpl<priv::VulkanApiPerfTimerState::RuntimeEnabled>;
#    else
#        error "Unknown angle_vulkan_api_perf_counters_mode"
#    endif
#else
using ScopedVulkanApiPerfTimer =
    priv::ScopedVulkanApiPerfTimerImpl<priv::VulkanApiPerfTimerState::Disabled>;
#endif

}  // namespace vk
}  // namespace rx

#if ANGLE_VULKAN_API_PERF_COUNTERS_MODE != 0
#    if defined(ANGLE_PLATFORM_APPLE)
#        error "angle_vulkan_api_perf_counters_mode currently does not have Apple platforms support"
#    endif
// Tracking individual secondary |vkCmd*| calls has too much CPU overhead and is not supported.
#    if !ANGLE_USE_CUSTOM_VULKAN_OUTSIDE_RENDER_PASS_CMD_BUFFERS
#        error \
            "using angle_vulkan_api_perf_counters_mode requires \
angle_enable_custom_vulkan_outside_render_pass_cmd_buffers"
#    endif
#    if !ANGLE_USE_CUSTOM_VULKAN_RENDER_PASS_CMD_BUFFERS
#        error \
            "using angle_vulkan_api_perf_counters_mode requires \
angle_enable_custom_vulkan_render_pass_cmd_buffers"
#    endif
// For wrapping all Vulkan API calls (except secondary command buffer commands, which are handled
// separately).
#    define ANGLE_VK_CALL(perf_counter_group, command)                                    \
        [&]() {                                                                           \
            rx::vk::ScopedVulkanApiPerfTimer ANGLE_VK_API_PERF_TIMER(perf_counter_group); \
            return command;                                                               \
        }()
// For Vulkan commands that may only be recorded into Vulkan secondary command buffers (which are
// not expected to be called when using ANGLE custom secondary command buffers).
#    define ANGLE_VK_SECONDARY_CMD_CALL(command) \
        [&]() {                                  \
            UNREACHABLE();                       \
            command;                             \
        }()
#else
#    define ANGLE_VK_CALL(perf_counter_group, command) command
#    define ANGLE_VK_SECONDARY_CMD_CALL(command) command
#endif

#endif  // LIBANGLE_RENDERER_VULKAN_API_PERF_COUNTERS_H_
